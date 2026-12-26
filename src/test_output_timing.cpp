/*
 * test_output_timing.cpp
 *
 * Tests for the report about an output that holds the output thread.
 *
 * Copyright (C) 2026 Jared Schmall
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <https://www.gnu.org/licenses/>.
 */

#include "test_base_class.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <thread>

#include "output_timing.h"

using namespace std;

class OutputTimingTest : public TestBaseClass {
   protected:
    void SetUp(void) override {
        TestBaseClass::SetUp();
        setenv("TZ", "UTC", 1);
        tzset();
        slow.end.tv_sec = 1798167791;  // 2026-12-25 03:03:11 UTC
        slow.end.tv_usec = 40000;
        slow.held_sec = 1.912;
        slow.cpu_sec = 0.003;
        slow.type = "file";
        slow.device = 0;
        slow.mixer = -1;
        slow.channel = 2;
        slow.output = 1;
        slow.frequency = 154265000;
        slow.step_sec[STEP_DIRECTORY] = 0.002;
        slow.step_sec[STEP_OPEN] = 1.902;
        slow.step_sec[STEP_WRITE] = 0.0001;
    }

    void TearDown(void) override {
        unsetenv("TZ");
        tzset();
        TestBaseClass::TearDown();
    }

    slow_output slow = {};
};

TEST_F(OutputTimingTest, text_names_the_output_and_the_slow_steps) {
    EXPECT_EQ(slow_output_text(slow, 0),
              "Output thread held for 1912 ms (CPU 3 ms) from 03:03:09.128 UTC by file output 1 of device 0 channel 2 (154.265 MHz): "
              "directory 2 ms, open 1902 ms");
}

TEST_F(OutputTimingTest, text_for_a_mixer_and_for_lines_left_out) {
    slow_output icecast = slow;
    icecast.type = "icecast";
    icecast.device = -1;
    icecast.mixer = 3;
    icecast.frequency = 0;
    fill(icecast.step_sec, icecast.step_sec + FILE_STEP_COUNT, 0.0);
    EXPECT_EQ(slow_output_text(icecast, 4), "Output thread held for 1912 ms (CPU 3 ms) from 03:03:09.128 UTC by icecast output 1 of mixer 3. Not logged since the last line: 4");
}

TEST_F(OutputTimingTest, text_for_a_full_pass) {
    slow.output = -1;
    EXPECT_EQ(slow_output_text(slow, 0), "Output thread held for 1912 ms (CPU 3 ms) from 03:03:09.128 UTC by all outputs together, no single one was slow");
}

TEST_F(OutputTimingTest, text_for_slow_storage) {
    slow.kind = SLOW_STORAGE;
    EXPECT_EQ(slow_output_text(slow, 0),
              "Storage slow for 1912 ms (CPU 3 ms) from 03:03:09.128 UTC, file output 1 of device 0 channel 2 (154.265 MHz): "
              "directory 2 ms, open 1902 ms");
}

TEST_F(OutputTimingTest, text_for_storage_that_does_not_answer) {
    slow.kind = SLOW_NO_ANSWER;
    slow.held_sec = 10.04;
    EXPECT_EQ(slow_output_text(slow, 0), "Storage does not answer: 10 s without a result for file output 1 of device 0 channel 2 (154.265 MHz)");
}

TEST_F(OutputTimingTest, one_line_for_each_output_in_ten_seconds) {
    SlowOutputLimit limit;
    slow_output other = slow;
    other.output = 0;
    unsigned left_out = 99;
    EXPECT_TRUE(limit.allow(slow, 100.0, &left_out));
    EXPECT_EQ(left_out, 0u);
    EXPECT_FALSE(limit.allow(slow, 101.0, &left_out));
    EXPECT_TRUE(limit.allow(other, 101.0, &left_out));
    EXPECT_FALSE(limit.allow(slow, 109.9, &left_out));
    EXPECT_TRUE(limit.allow(slow, 110.0, &left_out));
    EXPECT_EQ(left_out, 2u);
    EXPECT_TRUE(limit.allow(slow, 130.0, &left_out));
    EXPECT_EQ(left_out, 0u);
}

TEST_F(OutputTimingTest, a_wait_shows_as_time_without_cpu) {
    HoldTimer timer;
    {
        FileStepTimer step(STEP_OPEN);
        this_thread::sleep_for(chrono::milliseconds(60));
    }
    slow_output measured = {};
    timer.read(&measured);
    EXPECT_GE(measured.held_sec, 0.06);
    EXPECT_GE(measured.step_sec[STEP_OPEN], 0.06);
    EXPECT_EQ(measured.step_sec[STEP_CLOSE], 0.0);
    EXPECT_LT(measured.cpu_sec, 0.03);

    HoldTimer next;
    next.read(&measured);
    EXPECT_EQ(measured.step_sec[STEP_OPEN], 0.0);
}

TEST_F(OutputTimingTest, report_does_not_wait_for_the_log) {
    // The log thread does not run here, as if the log was blocked. The queue is bounded.
    auto const start = chrono::steady_clock::now();
    for (int i = 0; i < 10000; i++) {
        slow_output_report(slow);
    }
    EXPECT_LT(chrono::duration<double>(chrono::steady_clock::now() - start).count(), 1.0);
}
