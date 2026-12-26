/*
 * output_timing.cpp
 *
 * Finds the output that holds the output thread. See output_timing.h.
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

#include "output_timing.h"

#include <syslog.h>
#include <time.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>

#include "logging.h"

namespace {

typedef std::chrono::steady_clock steady;

const size_t MAX_WAITING = 100;
const double LINE_INTERVAL_SEC = 10.0;

thread_local double step_sec[FILE_STEP_COUNT];

std::mutex mutex;
std::condition_variable cond;
std::deque<slow_output> waiting;
bool stop = false;
std::thread worker;

double thread_cpu_sec() {
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) {
        return 0.0;
    }
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

double sec_since(steady::time_point start) {
    return std::chrono::duration<double>(steady::now() - start).count();
}

void worker_main() {
    SlowOutputLimit limit;
    std::unique_lock<std::mutex> lock(mutex);
    for (;;) {
        cond.wait(lock, [] { return stop || !waiting.empty(); });
        if (waiting.empty()) {
            return;
        }
        slow_output const slow = waiting.front();
        waiting.pop_front();
        lock.unlock();
        unsigned left_out = 0;
        if (limit.allow(slow, std::chrono::duration<double>(steady::now().time_since_epoch()).count(), &left_out)) {
            log(LOG_WARNING, "%s\n", slow_output_text(slow, left_out).c_str());
        }
        lock.lock();
    }
}

}  // namespace

HoldTimer::HoldTimer() : start_(steady::now()), cpu_start_(thread_cpu_sec()) {
    std::fill(step_sec, step_sec + FILE_STEP_COUNT, 0.0);
}

double HoldTimer::held_sec() const {
    return sec_since(start_);
}

void HoldTimer::read(slow_output* slow) const {
    slow->held_sec = held_sec();
    slow->cpu_sec = thread_cpu_sec() - cpu_start_;
    gettimeofday(&slow->end, NULL);
    std::copy(step_sec, step_sec + FILE_STEP_COUNT, slow->step_sec);
}

FileStepTimer::~FileStepTimer() {
    step_sec[step_] += sec_since(start_);
}

std::string slow_output_text(const slow_output& slow, unsigned left_out) {
    static const char* const step_names[FILE_STEP_COUNT] = {"directory", "rename", "open", "write", "close", "script"};
    char text[200];

    double const start = slow.end.tv_sec + slow.end.tv_usec / 1e6 - slow.held_sec;
    time_t const start_sec = (time_t)floor(start);
    struct tm tm;
    localtime_r(&start_sec, &tm);
    char clock[32], zone[16];
    strftime(clock, sizeof(clock), "%H:%M:%S", &tm);
    strftime(zone, sizeof(zone), "%Z", &tm);
    snprintf(text, sizeof(text), "Output thread held for %.0f ms (CPU %.0f ms) from %s.%03d %s by ", slow.held_sec * 1000, slow.cpu_sec * 1000, clock, (int)((start - start_sec) * 1000), zone);
    std::string line = text;

    if (slow.output < 0) {
        return line + "all outputs together, no single one was slow";
    }
    line += std::string(slow.type) + " output " + std::to_string(slow.output) + " of ";
    if (slow.mixer >= 0) {
        line += "mixer " + std::to_string(slow.mixer);
    } else {
        line += "device " + std::to_string(slow.device) + " channel " + std::to_string(slow.channel);
    }
    if (slow.frequency > 0) {
        snprintf(text, sizeof(text), " (%.3f MHz)", slow.frequency / 1e6);
        line += text;
    }

    const char* separator = ": ";
    for (int i = 0; i < FILE_STEP_COUNT; i++) {
        if (slow.step_sec[i] >= 0.001) {
            snprintf(text, sizeof(text), "%s%s %.0f ms", separator, step_names[i], slow.step_sec[i] * 1000);
            line += text;
            separator = ", ";
        }
    }
    if (left_out > 0) {
        line += ". Not logged since the last line: " + std::to_string(left_out);
    }
    return line;
}

bool SlowOutputLimit::allow(const slow_output& slow, double now, unsigned* left_out) {
    auto const key = std::make_tuple(slow.device, slow.mixer, slow.channel, slow.output);
    auto const found = outputs_.find(key);
    if (found == outputs_.end()) {
        outputs_[key] = state{now, 0};
        *left_out = 0;
        return true;
    }
    state& output = found->second;
    if (now - output.last < LINE_INTERVAL_SEC) {
        output.left_out++;
        return false;
    }
    *left_out = output.left_out;
    output = state{now, 0};
    return true;
}

void slow_output_report(const slow_output& slow) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (waiting.size() >= MAX_WAITING) {
            return;
        }
        waiting.push_back(slow);
    }
    cond.notify_one();
}

void slow_output_log_start() {
    worker = std::thread(worker_main);
}

void slow_output_log_shutdown() {
    if (!worker.joinable()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        stop = true;
    }
    cond.notify_one();
    worker.join();
}
