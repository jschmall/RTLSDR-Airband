"""
test_slow_storage.py — slow storage must not make any output lose audio.

A small library (helpers/slow_storage.c) delays the file operations below one directory. Without
the file writer thread, each delay of more than 125 ms holds the output thread, and every channel
of the device loses audio.
"""

import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

import pytest
from conftest import BinaryUnderTest, rtl_airband_cmd
from helpers import config_writer, iq_generator, output_validator
from helpers.control_socket_client import send_command, wait_for_socket

pytestmark = pytest.mark.skipif(
    not sys.platform.startswith("linux") or shutil.which("cc") is None,
    reason="needs LD_PRELOAD and a C compiler",
)

CENTERFREQ_HZ = 120_000_000
SLOW_OFFSET_HZ = 25_000
FAST_OFFSET_HZ = 200_000
BURST_S = 2
BURSTS = 3
SIGNAL_S = 2 * BURST_S * BURSTS
TIMEOUT_S = 90
STOP_LIMIT_S = 30  # FILE_WRITER_STOP_SEC in rtl_airband.cpp


def pytest_generate_tests(metafunc):
    """Run on one binary only: the storage does not depend on the modulation."""
    if "binary_under_test" in metafunc.fixturenames:
        bins: list[BinaryUnderTest] = metafunc.config._rtlsdr_am_binaries[:1]
        metafunc.parametrize("binary_under_test", bins, ids=[b.label for b in bins])


@pytest.fixture(name="library", scope="module")
def library_fixture(tmp_path_factory: pytest.TempPathFactory) -> Path:
    source = Path(__file__).parent.parent / "helpers" / "slow_storage.c"
    library = tmp_path_factory.mktemp("slow_storage") / "slow_storage.so"
    subprocess.run(
        ["cc", "-shared", "-fPIC", "-O1", "-w", "-o", library, source, "-ldl"],
        check=True,
    )
    return library


class Run:
    """One run of the program with two channels: one on slow storage, one on fast storage."""

    def __init__(
        self,
        binary: BinaryUnderTest,
        library: Path,
        output_dir: Path,
        cache_dir: Path,
        slow_outputs: list[str],
        delay: dict[str, object],
        global_lines: str = "",
        control_socket: Path | None = None,
    ) -> None:
        self.slow = output_dir / "slow"
        self.fast = output_dir / "fast"
        self.stats_path = output_dir / "stats.txt"
        self.log_path = output_dir / "rtl_airband.log"
        self.config = output_dir / "rtl_airband.conf"
        self.slow.mkdir(exist_ok=True)
        self.fast.mkdir(exist_ok=True)
        self.global_lines = global_lines
        self.control_socket = control_socket
        self.iq = iq_generator.get_or_generate_bursts(
            burst_offset_hz=SLOW_OFFSET_HZ,
            steady_offset_hz=FAST_OFFSET_HZ,
            burst_s=BURST_S,
            bursts=BURSTS,
            cache_dir=cache_dir,
        )
        self.output_dir = output_dir
        self.channels = [
            {
                "freq_hz": CENTERFREQ_HZ + FAST_OFFSET_HZ,
                "extra_output_blocks": [
                    f'{{ type = "file"; directory = "{self.fast}"; '
                    'filename_template = "fast"; append = false; }'
                ],
            },
            {
                "freq_hz": CENTERFREQ_HZ + SLOW_OFFSET_HZ,
                "extra_output_blocks": [
                    block.replace("SLOW", str(self.slow)) for block in slow_outputs
                ],
            },
        ]
        self.write_config(self.channels)
        cmd = rtl_airband_cmd(binary.path, self.config)
        settings = {"LD_PRELOAD": library, "SLOW_DIR": self.slow, **delay}
        at = cmd.index(str(binary.path))
        cmd[at:at] = ["env", *(f"{key}={value}" for key, value in settings.items())]
        with open(self.log_path, "w", encoding="utf-8") as log:
            # pylint: disable-next=consider-using-with
            self.proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT)

    def write_config(self, channels: list[dict]) -> None:
        config_writer.write_config(
            config_path=self.config,
            iq_filepath=self.iq,
            sample_rate=iq_generator.SAMPLE_RATE,
            centerfreq_hz=CENTERFREQ_HZ,
            channels=channels,
            output_dir=self.output_dir,
            stats_filepath=self.stats_path,
            stats_update_interval=1,
            control_socket_path=self.control_socket,
        )
        with open(self.config, "a", encoding="utf-8") as config:
            config.write(self.global_lines)

    def wait(self) -> None:
        try:
            self.proc.wait(timeout=TIMEOUT_S)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
            pytest.fail(f"rtl_airband did not exit within {TIMEOUT_S} s:\n{self.log}")
        assert self.proc.returncode == 0, self.log

    @property
    def log(self) -> str:
        return self.log_path.read_text(encoding="utf-8", errors="replace")

    def metric(self, name: str) -> list[float]:
        text = self.stats_path.read_text(encoding="utf-8")
        values = re.findall(rf"^{name}(?:{{[^}}]*}})?\t(\S+)$", text, re.MULTILINE)
        assert values, f"{name} is not in the statistics"
        return [float(value) for value in values]

    def assert_no_audio_lost(self) -> None:
        """The slow storage held nothing, and the other channel has all its audio."""
        assert self.metric("output_overrun_count") == [0], self.log
        assert "Output thread held" not in self.log
        recorded = output_validator.total_mp3_duration_s(self.fast, "fast")
        assert recorded >= SIGNAL_S - 1.0, self.log


SPLIT = (
    '{ type = "file"; directory = "SLOW"; filename_template = "slow"; '
    "split_on_transmission = true; %s }"
)


@pytest.mark.parametrize("step", ["directory", "rename", "open", "write", "close"])
def test_slow_step_loses_no_audio(
    step: str,
    binary_under_test: BinaryUnderTest,
    library: Path,
    test_output_dir: Path,
    cache_dir: Path,
) -> None:
    finished = test_output_dir / "finished.txt"
    script = test_output_dir / "script.sh"
    script.write_text(f'test -s "$1" && echo "$1" >> {finished}\n', encoding="utf-8")
    run = Run(
        binary_under_test,
        library,
        test_output_dir,
        cache_dir,
        [SPLIT % f'dated_subdirectories = true; post_write_script = "{script}";'],
        # Each batch is a write, so only the first ones are slow
        {"SLOW_STEP": step, "SLOW_MS": 600, "SLOW_COUNT": 6},
    )
    run.wait()

    run.assert_no_audio_lost()
    assert run.metric("file_storage_slow_count")[0] >= 1
    assert run.metric("file_lost_audio_seconds") == [0, 0]
    assert re.search(
        rf"Storage slow for \d+ ms .*file output 0 of device 0 channel 1 .*{step} \d+ ms",
        run.log,
    ), run.log

    files = sorted(run.slow.rglob("*.mp3"))
    assert len(files) == BURSTS, run.log
    assert not list(run.slow.rglob("*.tmp"))
    for file in files:
        assert re.fullmatch(r"\d{4}/\d\d/\d\d", str(file.parent.relative_to(run.slow)))
        length = output_validator.total_mp3_duration_s(file.parent, file.stem[:4])
        assert length >= BURSTS * (BURST_S - 0.3)
    time.sleep(0.5)  # the last script can still run
    assert finished.read_text(encoding="utf-8").split() == [str(f) for f in files]


def test_slow_storage_with_parts_of_a_transmission(
    binary_under_test: BinaryUnderTest,
    library: Path,
    test_output_dir: Path,
    cache_dir: Path,
) -> None:
    """The first part gets its final name only when the second one starts."""
    block = (
        '{ type = "file"; directory = "SLOW"; filename_template = "part"; '
        "split_on_transmission = true; split_max_file_time = 1.2; "
        "split_include_transmission_start = true; }"
    )
    run = Run(
        binary_under_test,
        library,
        test_output_dir,
        cache_dir,
        [block],
        {"SLOW_STEP": "open", "SLOW_MS": 900},
    )
    run.wait()
    run.assert_no_audio_lost()
    standalone, parts = output_validator.split_file_names(run.slow, "part")
    assert not standalone, run.log
    assert [len(names) for names in parts.values()] == [2] * BURSTS
    assert all(names[0] == start for start, names in parts.items())


def test_full_queue_loses_only_audio_of_the_file_outputs(
    binary_under_test: BinaryUnderTest,
    library: Path,
    test_output_dir: Path,
    cache_dir: Path,
) -> None:
    """The storage stops for longer than the queue can hold, then answers again."""
    outputs = 4
    run = Run(
        binary_under_test,
        library,
        test_output_dir,
        cache_dir,
        [
            f'{{ type = "rawfile"; directory = "SLOW"; filename_template = "raw{i}"; '
            "continuous = true; append = false; }"
            for i in range(outputs)
        ],
        {"SLOW_STEP": "open", "SLOW_MS": 8000, "SLOW_COUNT": 1},
        global_lines="file_queue_size = 1;\n",
    )
    queue_max = 0.0
    while run.proc.poll() is None:
        if run.stats_path.exists():
            text = run.stats_path.read_text(encoding="utf-8")
            sizes = re.findall(r"^file_queue_bytes\t(\d+)$", text, re.MULTILINE)
            queue_max = max([queue_max, *map(float, sizes)])
        time.sleep(0.2)
    run.wait()

    assert run.metric("output_overrun_count") == [0], run.log
    assert 0.9 * 2**20 < queue_max < 1.1 * 2**20
    assert "the file queue is full (1 MiB)" in run.log
    assert "Storage answers again" in run.log
    assert run.metric("file_queue_bytes") == [0]

    fast_lost, *lost = run.metric("file_lost_audio_seconds")
    total_s = SIGNAL_S + iq_generator.NOISE_PAD_S
    for i in range(outputs):
        assert 2.0 < lost[i] < 8.0
        size = sum(file.stat().st_size for file in run.slow.glob(f"raw{i}_*.cf32"))
        recorded_s = size / (8 * binary_under_test.wave_rate)
        assert recorded_s + lost[i] == pytest.approx(total_s, abs=0.5)
    # One queue serves all files, so the files on fast storage have the same gap
    recorded_s = output_validator.total_mp3_duration_s(run.fast, "fast")
    assert recorded_s + fast_lost == pytest.approx(SIGNAL_S, abs=0.8)


def test_stop_does_not_wait_forever(
    binary_under_test: BinaryUnderTest,
    library: Path,
    test_output_dir: Path,
    cache_dir: Path,
) -> None:
    run = Run(
        binary_under_test,
        library,
        test_output_dir,
        cache_dir,
        [SPLIT % ""],
        {"SLOW_STEP": "close", "SLOW_MS": 1_000_000},
    )
    time.sleep(SIGNAL_S / 2)
    run.proc.send_signal(signal.SIGTERM)
    start = time.monotonic()
    run.wait()
    took = time.monotonic() - start
    assert STOP_LIMIT_S - 1 < took < STOP_LIMIT_S + 5
    assert "The storage does not answer. Unfinished recordings:" in run.log


def test_channel_removed_during_a_stall(
    binary_under_test: BinaryUnderTest,
    library: Path,
    test_output_dir: Path,
    cache_dir: Path,
    tmp_path: Path,
) -> None:
    """The output is freed while its recording still waits for the storage."""
    run = Run(
        binary_under_test,
        library,
        test_output_dir,
        cache_dir,
        [SPLIT % ""],
        {"SLOW_STEP": "open", "SLOW_MS": 9000, "SLOW_COUNT": 1},
        control_socket=tmp_path / "s",
    )
    wait_for_socket(tmp_path / "s")
    time.sleep(2.0)
    run.write_config(run.channels[:1])
    answer = send_command(tmp_path / "s", {"cmd": "reload_diff"})
    assert answer["ok"] is True, answer
    run.wait()
    assert run.metric("output_overrun_count") == [0], run.log
    assert output_validator.count_mp3_files(run.slow, "slow") == 1, run.log
