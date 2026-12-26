/*
 * file_writer.cpp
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

#include "file_writer.h"

#include <sys/stat.h>
#include <syslog.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

#include "helper_functions.h"
#include "logging.h"

int file_queue_size = 16;
std::atomic<size_t> file_storage_slow_count{0};

namespace {

typedef std::chrono::steady_clock steady;

const size_t CHUNK_SIZE = 4096;
// What a recording uses in the queue apart from its audio, approximately
const size_t RECORDING_SIZE = 1024;
const double NO_ANSWER_SEC = 10.0;

enum job_type { JOB_OPEN, JOB_WRITE, JOB_CLOSE };

struct file_job {
    job_type type;
    std::shared_ptr<file_recording> recording;
    std::shared_ptr<file_close> how;
};

struct writer_state {
    std::mutex mutex;
    std::condition_variable cond;
    std::condition_variable finished_cond;
    std::deque<file_job> jobs;
    size_t bytes = 0;
    bool running = false;
    bool stop = false;
    bool finished = false;

    bool refusing = false;
    double refused_sec = 0.0;

    std::shared_ptr<file_recording> current;  // NULL if the writer has nothing to do
    steady::time_point current_start;
    bool no_answer_logged = false;
};

// Never freed: after a shutdown that timed out, the thread can still use it
writer_state& state = *new writer_state;
std::thread worker;

void set_error(file_recording* recording, file_error error) {
    int expected = FILE_OK;
    recording->output->error.compare_exchange_strong(expected, error);
}

bool make_directory(const file_name& name) {
    FileStepTimer timer(STEP_DIRECTORY);
    if (!name.subdir.empty()) {
        return make_subdirs(name.basedir, name.subdir);
    }
    make_dir(name.basedir);  // if this fails, so does the next step
    return true;
}

void continue_file(file_recording* recording, const std::string& path, const struct stat& st) {
    log(LOG_INFO, "Appending from pos %llu to %s\n", (unsigned long long)st.st_size, path.c_str());
    if (!recording->add_markers) {
        return;
    }
    // If the storage was slow, the file has a later time than its last audio
    const file_output_state& output = *recording->output;
    time_t const last_audio = output.last_path == path ? output.last_audio : st.st_mtime;
    time_t const gap = std::max<time_t>(recording->open_time.tv_sec - last_audio, 0);
    if (recording->add_markers(recording->f, gap) < 0) {
        fseek(recording->f, st.st_size, SEEK_SET);
    }
}

void do_open(file_recording* recording) {
    std::string const path = recording->name.path();
    recording->path_tmp = path + ".tmp";
    if (!make_directory(recording->name)) {
        log(LOG_ERR, "Failed to create dated subdirectory\n");
        set_error(recording, FILE_OPEN_FAILED);
        return;
    }
    rename_if_exists(path.c_str(), recording->path_tmp.c_str());

    FileStepTimer timer(STEP_OPEN);
    if (recording->append) {
        // Open without O_APPEND so fseek+fwrite works correctly (e.g. for the lametag).
        // Try r+ (existing file) first; fall back to w (new file) if it doesn't exist yet.
        recording->f = fopen(recording->path_tmp.c_str(), "r+");
        if (recording->f != NULL) {
            fseek(recording->f, 0, SEEK_END);
        }
    }
    if (recording->f == NULL) {
        recording->f = fopen(recording->path_tmp.c_str(), "w");
    }
    if (recording->f == NULL) {
        log(LOG_WARNING, "Cannot open output file %s (%s)\n", recording->path_tmp.c_str(), strerror(errno));
        set_error(recording, FILE_OPEN_FAILED);
        return;
    }

    struct stat st = {};
    if (recording->append && fstat(fileno(recording->f), &st) == 0 && st.st_size > 0) {
        continue_file(recording, path, st);
    } else if (recording->log_name) {
        log(LOG_INFO, "Writing to %s\n", path.c_str());
    } else {
        debug_print("Writing to %s\n", recording->path_tmp.c_str());
    }
}

void do_write(file_recording* recording, const std::deque<std::vector<unsigned char>>& chunks) {
    FileStepTimer timer(STEP_WRITE);
    for (const auto& chunk : chunks) {
        if (recording->f == NULL || recording->write_failed) {
            return;
        }
        if (fwrite(chunk.data(), 1, chunk.size(), recording->f) < chunk.size()) {
            log(LOG_WARNING, "Cannot write to %s (%s)\n", recording->path_tmp.c_str(), ferror(recording->f) ? strerror(errno) : "short write");
            recording->write_failed = true;
            set_error(recording, FILE_WRITE_FAILED);
        }
    }
}

void do_close(file_recording* recording, const file_close& how) {
    if (recording->f == NULL) {
        return;
    }
    {
        FileStepTimer timer(STEP_CLOSE);
        if (!how.tag.empty()) {
            fseek(recording->f, 0, SEEK_SET);
            fwrite(how.tag.data(), 1, how.tag.size(), recording->f);
        }
        if (fclose(recording->f) != 0) {
            log(LOG_WARNING, "Problem closing %s (%s)\n", recording->path_tmp.c_str(), strerror(errno));
        }
        recording->f = NULL;
    }
    if (how.drop) {
        FileStepTimer timer(STEP_RENAME);
        if (unlink(recording->path_tmp.c_str()) < 0 && errno != ENOENT) {
            log(LOG_ERR, "Could not delete %s: %s\n", recording->path_tmp.c_str(), strerror(errno));
        }
        return;
    }
    std::string const path = how.name.path();
    if (path != recording->name.path()) {
        make_directory(how.name);
    }
    rename_if_exists(recording->path_tmp.c_str(), path.c_str());
    recording->output->last_path = path;
    recording->output->last_audio = how.last_audio;
    if (how.done) {
        how.done(path);
    }
}

// The lock must be held
void check_refusing_end() {
    size_t const limit = (size_t)file_queue_size << 20;
    if (state.refusing && state.bytes <= limit / 2) {
        state.refusing = false;
        slow_output_log_text("Storage answers again: recording continues. Lost audio, for all file outputs together: " + std::to_string((long)(state.refused_sec + 0.5)) + " s");
    }
}

void worker_main() {
    std::unique_lock<std::mutex> lock(state.mutex);
    for (;;) {
        state.cond.wait(lock, [] { return state.stop || !state.jobs.empty(); });
        if (state.jobs.empty()) {
            break;
        }
        file_job job = std::move(state.jobs.front());
        state.jobs.pop_front();
        file_recording* const recording = job.recording.get();
        std::deque<std::vector<unsigned char>> chunks;
        chunks.swap(recording->waiting);
        if (job.type == JOB_WRITE) {
            recording->write_queued = false;
        }
        state.current = job.recording;
        state.current_start = steady::now();
        state.no_answer_logged = false;
        lock.unlock();

        HoldTimer timer;
        if (job.type == JOB_OPEN) {
            do_open(recording);
        }
        do_write(recording, chunks);
        if (job.type == JOB_CLOSE) {
            do_close(recording, *job.how);
        }
        if (timer.held_sec() >= SLOW_OUTPUT_SEC) {
            slow_output slow = recording->place;
            slow.kind = SLOW_STORAGE;
            timer.read(&slow);
            file_storage_slow_count++;
            slow_output_report(slow);
        }

        size_t done = job.type == JOB_CLOSE ? RECORDING_SIZE : 0;
        for (const auto& chunk : chunks) {
            done += chunk.size();
        }
        lock.lock();
        state.current.reset();
        state.bytes -= done;
        check_refusing_end();
    }
    state.finished = true;
    state.finished_cond.notify_all();
}

// The lock must be held
void add_job(job_type type, const std::shared_ptr<file_recording>& recording, std::shared_ptr<file_close> how) {
    state.jobs.push_back(file_job{type, recording, std::move(how)});
    state.cond.notify_one();
}

// The writer can only log a slow operation when it ends. If the storage does not answer at all, an
// output thread sees it here. The lock must be held.
void check_no_answer() {
    if (!state.current || state.no_answer_logged) {
        return;
    }
    double const waited = std::chrono::duration<double>(steady::now() - state.current_start).count();
    if (waited < NO_ANSWER_SEC) {
        return;
    }
    state.no_answer_logged = true;
    slow_output slow = state.current->place;
    slow.kind = SLOW_NO_ANSWER;
    slow.held_sec = waited;
    slow_output_report(slow);
}

// The lock must be held
void add_audio(file_recording* recording, const unsigned char* data, size_t len) {
    state.bytes += len;
    auto& waiting = recording->waiting;
    if (waiting.empty() || waiting.back().size() + len > waiting.back().capacity()) {
        waiting.emplace_back();
        waiting.back().reserve(std::max(len, CHUNK_SIZE));
    }
    waiting.back().insert(waiting.back().end(), data, data + len);
}

}  // namespace

int rename_if_exists(char const* oldpath, char const* newpath) {
    FileStepTimer timer(STEP_RENAME);
    int ret = rename(oldpath, newpath);
    if (ret < 0) {
        if (errno == ENOENT) {
            return 0;
        } else {
            log(LOG_ERR, "Could not rename %s to %s: %s\n", oldpath, newpath, strerror(errno));
        }
    }
    return ret;
}

void file_writer_start() {
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.running) {
        return;
    }
    state.running = true;
    state.stop = state.finished = false;
    worker = std::thread(worker_main);
}

bool file_writer_shutdown(double timeout_sec) {
    std::unique_lock<std::mutex> lock(state.mutex);
    if (!state.running) {
        return true;
    }
    state.stop = true;
    state.cond.notify_one();
    if (!state.finished_cond.wait_for(lock, std::chrono::duration<double>(timeout_sec), [] { return state.finished; })) {
        size_t unfinished = state.current ? 1 : 0;
        for (const file_job& job : state.jobs) {
            unfinished += job.type == JOB_CLOSE && job.recording != state.current;
        }
        log(LOG_ERR, "The storage does not answer. Unfinished recordings: %zu\n", unfinished);
        worker.detach();
        return false;
    }
    lock.unlock();
    worker.join();
    state.running = false;
    return true;
}

bool file_writer_accepts(double audio_sec) {
    std::lock_guard<std::mutex> lock(state.mutex);
    check_no_answer();
    if (!state.refusing) {
        if (state.bytes < (size_t)file_queue_size << 20) {
            return true;
        }
        state.refusing = true;
        state.refused_sec = 0.0;
        slow_output_log_text("Storage too slow: the file queue is full (" + std::to_string(file_queue_size) + " MiB). File outputs lose audio");
    }
    state.refused_sec += audio_sec;
    return false;
}

void file_writer_open(const std::shared_ptr<file_recording>& recording) {
    std::lock_guard<std::mutex> lock(state.mutex);
    state.bytes += RECORDING_SIZE;
    add_job(JOB_OPEN, recording, NULL);
}

void file_writer_write(const std::shared_ptr<file_recording>& recording, const void* data, size_t len) {
    std::lock_guard<std::mutex> lock(state.mutex);
    add_audio(recording.get(), (const unsigned char*)data, len);
    if (!recording->write_queued) {
        recording->write_queued = true;
        add_job(JOB_WRITE, recording, NULL);
    }
}

void file_writer_close(const std::shared_ptr<file_recording>& recording, file_close&& how) {
    std::lock_guard<std::mutex> lock(state.mutex);
    add_job(JOB_CLOSE, recording, std::make_shared<file_close>(std::move(how)));
}

size_t file_writer_queue_bytes() {
    std::lock_guard<std::mutex> lock(state.mutex);
    return state.bytes;
}
