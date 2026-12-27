/*
 * output_timing.h
 *
 * Finds the output that holds the output thread, and the file operation that holds the file writer. A thread that is held for longer than one audio
 * batch (125 ms) loses audio, which only shows as an output overrun.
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

#ifndef _OUTPUT_TIMING_H
#define _OUTPUT_TIMING_H 1

#include <sys/time.h>  // struct timeval

#include <chrono>
#include <map>
#include <string>
#include <tuple>

// A shorter hold is not reported. Less than one audio batch, so that each overrun has a line.
#define SLOW_OUTPUT_SEC 0.1

enum file_step { STEP_DIRECTORY, STEP_RENAME, STEP_OPEN, STEP_WRITE, STEP_CLOSE, STEP_SCRIPT, FILE_STEP_COUNT };

enum slow_kind {
    SLOW_OUTPUT_THREAD,  // an output held the output thread
    SLOW_STORAGE,        // a file operation held the file writer, see file_writer.h
    SLOW_NO_ANSWER       // a file operation still holds the file writer
};

struct slow_output {
    slow_kind kind;
    struct timeval end;  // wall clock
    double held_sec;
    double cpu_sec;  // of the thread. Much less than held_sec: the thread waited.
    double step_sec[FILE_STEP_COUNT];

    // What held the thread. output is -1 if it was no single output but the full pass.
    const char* type;
    int device;  // -1 for a mixer
    int mixer;   // -1 for a device
    int channel;
    int output;
    int frequency;  // Hz, 0 if unknown
};

// Measures from its construction. Also starts new file step times for this thread.
class HoldTimer {
   public:
    HoldTimer();
    double held_sec() const;
    // Fills in the times, not what held the thread
    void read(slow_output* slow) const;

   private:
    std::chrono::steady_clock::time_point start_;
    double cpu_start_;
};

// Adds the time from its construction to its destruction to a file step of this thread
class FileStepTimer {
   public:
    explicit FileStepTimer(file_step step) : step_(step), start_(std::chrono::steady_clock::now()) {}
    ~FileStepTimer();
    FileStepTimer(const FileStepTimer&) = delete;
    FileStepTimer& operator=(const FileStepTimer&) = delete;

   private:
    file_step step_;
    std::chrono::steady_clock::time_point start_;
};

// The log line, without a newline. left_out: earlier holds by the same output that have no line.
std::string slow_output_text(const slow_output& slow, unsigned left_out);

// Allows one line for each output in 10 s
class SlowOutputLimit {
   public:
    // now: seconds on a clock that never goes back. If true, *left_out is the number of refused lines since the last one.
    bool allow(const slow_output& slow, double now, unsigned* left_out);

   private:
    struct state {
        double last;
        unsigned left_out;
    };
    std::map<std::tuple<int, int, int, int>, state> outputs_;
};

// Gives the event to a thread that writes the log, and returns at once: a slow log must not hold
// the output thread too. Drops the event if too many wait.
void slow_output_report(const slow_output& slow);
// The same for a line of text, without a newline. There is no limit for each output.
void slow_output_log_text(const std::string& text);

void slow_output_log_start();
// Writes what waits, then stops the thread
void slow_output_log_shutdown();

#endif /* _OUTPUT_TIMING_H */
