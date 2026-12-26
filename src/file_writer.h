/*
 * file_writer.h
 *
 * Does all file operations of the file and rawfile outputs in a thread of its own. The output
 * threads only add jobs to a queue, so storage that does not answer cannot make them lose audio.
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

#ifndef _FILE_WRITER_H
#define _FILE_WRITER_H 1

#include <sys/time.h>  // struct timeval

#include <atomic>
#include <cstdio>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "output_timing.h"

enum file_error { FILE_OK, FILE_OPEN_FAILED, FILE_WRITE_FAILED };

// What one output shares with the writer. Outlives the output: jobs in the queue hold it too.
struct file_output_state {
    // Set by the writer. The output thread takes it and disables the output.
    std::atomic<int> error{FILE_OK};

    // Used by the writer only: the file that this output closed last, and the time of its last audio
    std::string last_path;
    time_t last_audio = 0;
};

struct file_name {
    std::string basedir;
    std::string subdir;  // e.g. "2026/12/25", or empty. Made if it does not exist.
    std::string name;

    std::string path() const { return basedir + '/' + (subdir.empty() ? "" : subdir + '/') + name; }
};

// One file, from its opening to its closing
struct file_recording {
    // Set before file_writer_open(), and not changed after
    file_name name;
    bool append = false;
    bool log_name = false;  // log the name when the file is opened
    struct timeval open_time = {};
    // Marks the gap in a file that is continued. silence_sec is the length of the gap. May be empty.
    std::function<int(FILE* f, time_t silence_sec)> add_markers;
    slow_output place = {};  // which output this is, for the log
    std::shared_ptr<file_output_state> output;

    // Protected by the lock of the queue
    std::deque<std::vector<unsigned char>> waiting;
    bool write_queued = false;

    // Used by the writer only
    FILE* f = NULL;
    std::string path_tmp;
    bool write_failed = false;
};

struct file_close {
    bool drop = false;               // delete the file
    file_name name;                  // the final name, which can differ from the name at the opening
    std::vector<unsigned char> tag;  // replaces the start of the file
    time_t last_audio = 0;
    std::function<void(const std::string& path)> done;  // called when the file has its final name
};

extern int file_queue_size;                          // MiB
extern std::atomic<size_t> file_storage_slow_count;  // operations of 100 ms or longer

void file_writer_start();

// Finishes the queue, then stops the thread. Returns false if that takes longer than timeout_sec.
// The thread then still waits for the storage, and only _exit() or exec() can end the process:
// exit() would wait for the same storage.
bool file_writer_shutdown(double timeout_sec);

// False if the queue is full. The caller must then not write the next audio_sec of audio. After
// that, it stays false until half of the queue is free, so that the audio has one gap and not many.
bool file_writer_accepts(double audio_sec);

// These never wait for the storage
void file_writer_open(const std::shared_ptr<file_recording>& recording);
void file_writer_write(const std::shared_ptr<file_recording>& recording, const void* data, size_t len);
void file_writer_close(const std::shared_ptr<file_recording>& recording, file_close&& how);

size_t file_writer_queue_bytes();

int rename_if_exists(char const* oldpath, char const* newpath);

#endif /* _FILE_WRITER_H */
