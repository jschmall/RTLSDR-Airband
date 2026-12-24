"""
test_broadcastify_calls.py — native Broadcastify Calls uploads.

Fork-specific feature (src/broadcastify_calls.cpp, requires -DBROADCASTIFY_CALLS=ON).
Runs the binary against a local stand-in for the upload API; nothing is sent to the
real service.

The end of a call and its age are real time, so these tests replay the IQ file at
1x speed, for the same reason as test_rdio_scanner_output.py. Tests that need time
after a call use max_call_seconds: the 10 s tone is then cut into calls of 3, 3, 3
and about 1 s, and the first ones end long before the program does.
"""

from __future__ import annotations

import io
import shutil
import signal
import socket
import subprocess
import tempfile
import time
from pathlib import Path

import pytest
from conftest import BinaryUnderTest, rtl_airband_cmd, run_rtl_airband
from helpers import config_writer, iq_generator, output_validator
from helpers.control_socket_client import send_command, wait_for_socket
from helpers.fake_broadcastify_server import FakeBroadcastifyServer
from helpers.interactive_runner import run_rtl_airband_interactive
from mutagen.mp3 import MP3, BitrateMode

CENTERFREQ_HZ = 120_000_000
CHANNEL_OFFSET_HZ = 25_000
FREQ_HZ = CENTERFREQ_HZ + CHANNEL_OFFSET_HZ
DURATION_S = 10.0
TIMEOUT_S = (DURATION_S + 2 * iq_generator.NOISE_PAD_S) * 3 + 30

SYSTEM_ID = 1234
API_KEY = "test-api-key"
SLOT = 7
SPLIT = {"max_call_seconds": 3}


def pytest_generate_tests(metafunc):
    """The format test runs on all binaries, the upload tests on the first one."""
    if "binary_under_test" in metafunc.fixturenames:
        bins: list[BinaryUnderTest] = metafunc.config._rtlsdr_am_binaries
        if metafunc.function is not test_call_is_registered_and_uploaded:
            bins = bins[:1]
        metafunc.parametrize("binary_under_test", bins, ids=[b.label for b in bins])


def calls_output(endpoint: str, **options) -> str:
    settings = {
        "system_id": SYSTEM_ID,
        "api_key": f'"{API_KEY}"',
        "slot": SLOT,
        "endpoint": f'"{endpoint}"',
        **options,
    }
    lines = "".join(f" {key} = {value};" for key, value in settings.items())
    return f'        {{ type = "broadcastify_calls";{lines} }}'


class Setup:
    """Config file, stats file and IQ input of one test."""

    def __init__(self, binary: BinaryUnderTest, output_dir: Path, cache_dir: Path):
        self.binary = binary.path
        self.output_dir = output_dir
        self.config = output_dir / "rtl_airband.conf"
        self.stats_file = output_dir / "stats.txt"
        self.iq_file = iq_generator.get_or_generate_am(
            offset_hz=CHANNEL_OFFSET_HZ,
            audio_hz=1_000,
            duration_s=DURATION_S,
            cache_dir=cache_dir,
        )

    def write(self, channels: list[dict], **kwargs) -> None:
        config_writer.write_config(
            config_path=self.config,
            iq_filepath=self.iq_file,
            sample_rate=iq_generator.SAMPLE_RATE,
            centerfreq_hz=CENTERFREQ_HZ,
            channels=channels,
            output_dir=self.output_dir,
            speedup_factor=1.0,
            stats_filepath=self.stats_file,
            mp3_tmp_dir=self.output_dir,
            **kwargs,
        )

    def channel(self, *blocks: str) -> dict:
        return {
            "freq_hz": FREQ_HZ,
            "output_filename_template": "local",
            "extra_output_blocks": list(blocks),
        }

    def run(self, endpoint: str, **options) -> str:
        """Run to the end of the IQ file. Returns the log."""
        self.write([self.channel(calls_output(endpoint, **options))])
        result = run_rtl_airband(self.binary, self.config, timeout_s=TIMEOUT_S)
        assert API_KEY not in result.stdout + result.stderr
        return result.stdout + result.stderr

    def stat(self, name: str) -> int:
        for line in self.stats_file.read_text().splitlines():
            if line.startswith(f"broadcastify_calls_{name}_count\t"):
                return int(line.split("\t")[1])
        raise AssertionError(f"no {name} counter in the stats file")


@pytest.fixture
def setup(
    binary_under_test: BinaryUnderTest, test_output_dir: Path, cache_dir: Path
) -> Setup:
    return Setup(binary_under_test, test_output_dir, cache_dir)


def test_call_is_registered_and_uploaded(setup: Setup) -> None:
    """Fields, time stamps and audio format match the API. The file output is unchanged."""
    with FakeBroadcastifyServer() as server:
        setup.run(server.endpoint)

    assert [c["apiKey"] for c in server.checks] == [API_KEY.encode()]
    assert len(server.registrations) == 1
    registration = server.registrations[0]
    fields = {k: v.decode() for k, v in registration.fields.items()}
    duration = float(fields.pop("callDuration"))
    ts = int(fields.pop("ts"))
    assert float(fields.pop("freq")) == FREQ_HZ / 1e6
    assert fields == {
        "systemId": str(SYSTEM_ID),
        "apiKey": API_KEY,
        "tg": str(SLOT),
        "enc": "mp3",
    }
    assert duration == pytest.approx(DURATION_S, abs=0.6)
    # Sent about 0.5 s after the end. The start is a whole second, rounded down.
    assert -0.5 < registration.received_at - (ts + duration) < 3.0

    assert len(server.uploads) == 1
    upload = server.uploads[0]
    assert upload.path == "/audio/0?sig=a%2Fb"
    assert upload.content_type == "audio/mpeg"
    audio = MP3(io.BytesIO(upload.body)).info
    assert audio.sample_rate == 22050
    assert audio.channels == 1
    assert audio.bitrate == 32000
    assert audio.bitrate_mode != BitrateMode.VBR
    assert audio.length == pytest.approx(duration, abs=0.2)

    output_validator.validate_mp3(setup.output_dir, "local", DURATION_S, 0.1)


def test_uploaded_audio_is_the_tone(setup: Setup) -> None:
    """A decoder reads the whole call without errors."""
    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg is None:
        pytest.skip("ffmpeg is not installed")
    with FakeBroadcastifyServer() as server:
        setup.run(server.endpoint, bitrate=16)
    call = setup.output_dir / "call.mp3"
    call.write_bytes(server.uploads[0].body)
    decoded = subprocess.run(
        [ffmpeg, "-v", "error", "-i", str(call), "-f", "s16le", "-"],
        capture_output=True,
        check=True,
    )
    assert decoded.stderr == b""
    samples = memoryview(decoded.stdout).cast("h")
    middle = samples[len(samples) // 4 : len(samples) // 2]
    crossings = sum((a < 0) != (b < 0) for a, b in zip(middle, middle[1:]))
    assert crossings / 2 / (len(middle) / 22050) == pytest.approx(1000, rel=0.02)


def test_duplicate_is_not_uploaded_and_not_an_error(setup: Setup) -> None:
    with FakeBroadcastifyServer(
        on_register=lambda n: "1 SKIPPED---ALREADY-RECEIVED-THIS-CALL"
    ) as server:
        log = setup.run(server.endpoint)
    assert len(server.registrations) == 1
    assert not server.uploads
    assert "could not" not in log


def test_bad_key_stops_uploads(setup: Setup) -> None:
    """After a refused credential check no call is sent, and the program goes on."""
    with FakeBroadcastifyServer(test_answer="1 Invalid-API-Key") as server:
        log = setup.run(server.endpoint, **SPLIT)
    assert len(server.checks) == 1
    assert not server.registrations
    assert log.count("Invalid-API-Key") == 1
    assert setup.stat("rejected") >= 3
    output_validator.validate_mp3(setup.output_dir, "local", DURATION_S, 0.1)


def test_unknown_slot_stops_after_one_call(setup: Setup) -> None:
    with FakeBroadcastifyServer(
        on_register=lambda n: "1 No-Freq-Table-Entry-For-Upload"
    ) as server:
        log = setup.run(server.endpoint, **SPLIT)
    assert len(server.registrations) == 1
    assert log.count("No-Freq-Table-Entry") == 1


def test_slow_audio_upload_does_not_delay_registration(setup: Setup) -> None:
    """The next call is registered in time while the audio of the first one is stuck."""

    def stuck(n: int) -> int:
        time.sleep(8.0 if n == 0 else 0.0)
        return 200

    with FakeBroadcastifyServer(on_upload=stuck) as server:
        setup.run(server.endpoint, **SPLIT)
    assert len(server.registrations) == 4
    for registration in server.registrations:
        fields = registration.fields
        end = int(fields["ts"]) + float(fields["callDuration"])
        assert registration.received_at - end < 3.0
    assert len(server.uploads) >= 2


def test_registration_is_retried_once(setup: Setup) -> None:
    """A registration without an answer is sent again, with the same fields."""

    with FakeBroadcastifyServer(
        on_register=lambda n: time.sleep(4.0 if n == 0 else 0.0)
    ) as server:
        setup.run(server.endpoint, post_timeout_ms=1000, **SPLIT)
    assert server.registrations[0].fields == server.registrations[1].fields
    assert server.registrations[2].fields != server.registrations[1].fields
    assert len(server.registrations) == 5
    assert len(server.uploads) == 4
    assert setup.stat("register_failure") == 0


def test_audio_is_retried_to_the_same_address(setup: Setup) -> None:
    with FakeBroadcastifyServer(on_upload=lambda n: 503 if n == 0 else 200) as server:
        setup.run(server.endpoint, **SPLIT)
    assert len(server.registrations) == 4
    first = server.uploads[0]
    again = [u for u in server.uploads[1:] if u.path == first.path]
    assert len(again) == 1
    assert again[0].body == first.body


def test_refused_audio_is_not_retried(setup: Setup) -> None:
    with FakeBroadcastifyServer(on_upload=lambda n: 403 if n == 0 else 200) as server:
        setup.run(server.endpoint, **SPLIT)
    paths = [u.path for u in server.uploads]
    assert len(paths) == len(set(paths)) == 4
    assert setup.stat("audio_failure") == 1


def test_first_upload_after_a_start_or_a_failure_is_logged(setup: Setup) -> None:
    """Four calls. The third one is refused, so the first and the last one are logged."""
    with FakeBroadcastifyServer(
        on_register=lambda n: "1 NO-FREQ-SENT" if n == 2 else None
    ) as server:
        log = setup.run(server.endpoint, **SPLIT)
    assert len(server.registrations) == 4
    assert setup.stat("uploaded") == 3
    assert log.count(f"uploads work on slot {SLOT} of system {SYSTEM_ID}") == 2


def test_server_down_does_not_disturb_other_outputs(setup: Setup) -> None:
    with socket.socket() as unused:
        unused.bind(("127.0.0.1", 0))  # bound but not listening: refuses connections
        port = unused.getsockname()[1]
        setup.run(f"http://127.0.0.1:{port}/call-upload", **SPLIT)
    assert setup.stat("register_failure") >= 2
    assert setup.stat("uploaded") == 0
    output_validator.validate_mp3(setup.output_dir, "local", DURATION_S, 0.1)


def test_call_in_progress_is_sent_at_shutdown(setup: Setup) -> None:
    with FakeBroadcastifyServer() as server:
        setup.write([setup.channel(calls_output(server.endpoint))])
        with run_rtl_airband_interactive(setup.binary, setup.config, TIMEOUT_S):
            time.sleep(6.0)
            assert not server.registrations
    assert len(server.registrations) == 1
    assert len(server.uploads) == 1
    assert 2.0 < float(server.registrations[0].fields["callDuration"]) < 7.0


def test_shutdown_does_not_wait_for_a_stuck_upload(setup: Setup) -> None:
    def stuck(_n: int) -> int:
        time.sleep(60.0)
        return 200

    with FakeBroadcastifyServer(on_upload=stuck) as server:
        setup.write([setup.channel(calls_output(server.endpoint, **SPLIT))])
        with subprocess.Popen(
            rtl_airband_cmd(setup.binary, setup.config),
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        ) as proc:
            deadline = time.monotonic() + 20.0
            while not server.uploads and time.monotonic() < deadline:
                time.sleep(0.1)
            assert server.uploads
            stop_at = time.monotonic()
            proc.send_signal(signal.SIGTERM)
            assert proc.wait(timeout=30) == 0
            assert time.monotonic() - stop_at < 10.0


def test_channel_added_live_uploads(setup: Setup) -> None:
    """The first broadcastify_calls output of the process arrives through reload_diff."""
    socket_dir = Path(tempfile.mkdtemp(prefix="rtla_"))  # AF_UNIX path length limit
    try:
        control = {
            "control_socket_path": socket_dir / "control.sock",
            "reserve_channels": 1,
        }
        other = {
            "freq_hz": CENTERFREQ_HZ - CHANNEL_OFFSET_HZ,
            "output_filename_template": "other",
        }
        with FakeBroadcastifyServer() as server:
            setup.write([other], **control)
            with run_rtl_airband_interactive(setup.binary, setup.config, TIMEOUT_S):
                wait_for_socket(control["control_socket_path"])
                time.sleep(2.0)
                assert not server.checks
                added = setup.channel(calls_output(server.endpoint, **SPLIT))
                setup.write([other, added], **control)
                answer = send_command(
                    control["control_socket_path"], {"cmd": "reload_diff"}
                )
                assert answer["ok"] is True, answer
                assert not answer["skipped_requires_restart"], answer
                deadline = time.monotonic() + 9.0
                while not server.uploads and time.monotonic() < deadline:
                    time.sleep(0.1)
                assert server.uploads
            assert len(server.checks) == 1
    finally:
        shutil.rmtree(socket_dir, ignore_errors=True)
