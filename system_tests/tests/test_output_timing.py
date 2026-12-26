"""
test_output_timing.py — a slow file operation is named in the log, and holds nothing else.

The file output opens a FIFO that has no reader for the first STALL_S seconds. The open waits, as
it does on a network file system that does not answer.
"""

import datetime
import os
import re
import threading
import time
from pathlib import Path

from conftest import BinaryUnderTest, run_rtl_airband
from helpers import config_writer, iq_generator

CENTERFREQ_HZ = 120_000_000
FREQ_HZ = CENTERFREQ_HZ + 25_000
DURATION_S = 6.0
STALL_S = 2.5
TIMEOUT_S = 60


def pytest_generate_tests(metafunc):
    """Run on one binary only: the measurement does not depend on the modulation."""
    if "binary_under_test" in metafunc.fixturenames:
        bins: list[BinaryUnderTest] = metafunc.config._rtlsdr_am_binaries[:1]
        metafunc.parametrize("binary_under_test", bins, ids=[b.label for b in bins])


def _run(
    binary: BinaryUnderTest, output_dir: Path, cache_dir: Path, template: str
) -> tuple[str, str]:
    """Run a channel with one file output. Returns the log and the stats file."""
    config = output_dir / "rtl_airband.conf"
    stats = output_dir / "stats.txt"
    block = (
        f'        {{ type = "file"; directory = "{output_dir}"; '
        f'filename_template = "{template}"; append = false; }}'
    )
    config_writer.write_config(
        config_path=config,
        iq_filepath=iq_generator.get_or_generate_am(
            offset_hz=FREQ_HZ - CENTERFREQ_HZ,
            audio_hz=1_000,
            duration_s=DURATION_S,
            cache_dir=cache_dir,
        ),
        sample_rate=iq_generator.SAMPLE_RATE,
        centerfreq_hz=CENTERFREQ_HZ,
        channels=[{"freq_hz": FREQ_HZ, "extra_output_blocks": [block]}],
        output_dir=output_dir,
        stats_filepath=stats,
    )
    result = run_rtl_airband(binary.path, config, timeout_s=TIMEOUT_S)
    return result.stdout + result.stderr, stats.read_text()


def test_slow_file_open_is_logged(
    binary_under_test: BinaryUnderTest, test_output_dir: Path, cache_dir: Path
) -> None:
    now = datetime.datetime.now(datetime.timezone.utc)
    fifos = []
    for hour in (now, now + datetime.timedelta(hours=1)):  # the hour can change
        fifo = test_output_dir / f"slow_{hour:%Y%m%d_%H}.mp3.tmp"
        os.mkfifo(fifo)
        os.chmod(fifo, 0o666)
        fifos.append(fifo)

    def read_late(fifo: Path) -> None:
        # Opens for reading and writing, which does not wait. The output can open the FIFO then.
        time.sleep(STALL_S + 1.0)
        fd = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
        end = time.monotonic() + TIMEOUT_S
        while time.monotonic() < end:
            try:
                os.read(fd, 65536)
            except BlockingIOError:
                time.sleep(0.02)

    for fifo in fifos:
        threading.Thread(target=read_late, args=(fifo,), daemon=True).start()
    log, stats = _run(binary_under_test, test_output_dir, cache_dir, "slow")

    lines = re.findall(r"Storage slow .*", log)
    assert len(lines) == 1, log
    match = re.search(
        r"slow for (\d+) ms \(CPU (\d+) ms\) from \d\d:\d\d:\d\d\.\d{3} \S+, "
        r"file output 0 of device 0 channel 0 \(120\.025 MHz\): .*open (\d+) ms",
        lines[0],
    )
    assert match, lines[0]
    held, cpu, opened = (int(value) for value in match.groups())
    assert held >= 500
    assert opened >= held - 100
    assert cpu < 100
    assert "file_storage_slow_count\t1\n" in stats
    assert "Output thread held" not in log
    assert 'output_slow_count{device="0",channel="0",output="0"}\t0\n' in stats
    assert 'output_overrun_count{device="0"}\t0\n' in stats


def test_fast_output_is_not_logged(
    binary_under_test: BinaryUnderTest, test_output_dir: Path, cache_dir: Path
) -> None:
    log, stats = _run(binary_under_test, test_output_dir, cache_dir, "fast")
    assert "Output thread held" not in log
    assert "Storage slow" not in log
    assert "file_storage_slow_count\t0\n" in stats
