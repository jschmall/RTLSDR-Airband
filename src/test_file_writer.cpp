/*
 * test_file_writer.cpp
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
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

#include "file_writer.h"
#include "helper_functions.h"

using namespace std;

namespace {

// Holds the writer, as storage that does not answer
class Gate {
   public:
    void wait() {
        unique_lock<mutex> lock(mutex_);
        cond_.wait(lock, [this] { return open_; });
    }
    void open() {
        lock_guard<mutex> lock(mutex_);
        open_ = true;
        cond_.notify_all();
    }

   private:
    mutex mutex_;
    condition_variable cond_;
    bool open_ = false;
};

string read_file(const string& path) {
    ifstream file(path, ios::binary);
    stringstream text;
    text << file.rdbuf();
    return text.str();
}

}  // namespace

class FileWriterTest : public TestBaseClass {
   protected:
    void SetUp(void) override {
        TestBaseClass::SetUp();
        file_queue_size = 1;
        file_writer_start();
    }

    void TearDown(void) override {
        gate->open();
        EXPECT_TRUE(file_writer_shutdown(10.0));
        EXPECT_EQ(file_writer_queue_bytes(), 0u);
        file_queue_size = 16;
        TestBaseClass::TearDown();
    }

    shared_ptr<file_recording> make_recording(const string& name) {
        auto recording = make_shared<file_recording>();
        recording->name.basedir = temp_dir;
        recording->name.name = name;
        recording->output = output;
        recording->place.type = "file";
        recording->place.mixer = -1;
        return recording;
    }

    void write(const shared_ptr<file_recording>& recording, const string& text) { file_writer_write(recording, text.data(), text.size()); }

    void close(const shared_ptr<file_recording>& recording) {
        file_close how;
        how.name = recording->name;
        file_writer_close(recording, move(how));
    }

    // The writer waits in this recording until the gate opens
    shared_ptr<file_recording> hold_writer() {
        ofstream(temp_dir + "/held") << "x";
        auto recording = make_recording("held");
        recording->append = true;
        auto const held = gate;
        recording->add_markers = [held](FILE*, time_t) {
            held->wait();
            return 0;
        };
        file_writer_open(recording);
        return recording;
    }

    void finish() {
        gate->open();
        ASSERT_TRUE(file_writer_shutdown(10.0));
    }

    string path(const string& name) { return temp_dir + "/" + name; }

    shared_ptr<Gate> gate = make_shared<Gate>();
    shared_ptr<file_output_state> output = make_shared<file_output_state>();
};

TEST_F(FileWriterTest, file_has_its_audio_and_its_tag) {
    auto recording = make_recording("a");
    recording->name.subdir = "2026/12/25";
    file_writer_open(recording);
    write(recording, "0123");
    write(recording, "4567");
    file_close how;
    how.name = recording->name;
    how.tag = {'T', 'A'};
    string done;
    how.done = [&done](const string& path) { done = path; };
    file_writer_close(recording, move(how));
    finish();
    EXPECT_EQ(read_file(path("2026/12/25/a")), "TA234567");
    EXPECT_EQ(done, path("2026/12/25/a"));
    EXPECT_FALSE(file_exists(path("2026/12/25/a.tmp")));
    EXPECT_EQ(output->error, FILE_OK);
}

TEST_F(FileWriterTest, dropped_file_is_deleted_and_not_reported) {
    auto recording = make_recording("a");
    file_writer_open(recording);
    write(recording, "0123");
    file_close how;
    how.name = recording->name;
    how.drop = true;
    bool done = false;
    how.done = [&done](const string&) { done = true; };
    file_writer_close(recording, move(how));
    finish();
    EXPECT_FALSE(done);
    EXPECT_FALSE(file_exists(path("a")));
    EXPECT_FALSE(file_exists(path("a.tmp")));
}

TEST_F(FileWriterTest, name_can_change_until_the_file_is_closed) {
    auto recording = make_recording("a");
    file_writer_open(recording);
    write(recording, "0123");
    file_close how;
    how.name = recording->name;
    how.name.subdir = "new";
    how.name.name = "b";
    file_writer_close(recording, move(how));
    finish();
    EXPECT_EQ(read_file(path("new/b")), "0123");
}

TEST_F(FileWriterTest, slow_storage_does_not_hold_the_caller_and_keeps_the_order) {
    auto held = hold_writer();
    vector<string> done;
    string expected;
    auto const start = chrono::steady_clock::now();
    for (int i = 0; i < 20; i++) {
        auto recording = make_recording("rec" + to_string(i));
        file_writer_open(recording);
        for (int batch = 0; batch < 50; batch++) {
            write(recording, string(200, 'a' + i));
        }
        file_close how;
        how.name = recording->name;
        how.done = [&done](const string& path) { done.push_back(path); };
        file_writer_close(recording, move(how));
    }
    EXPECT_LT(chrono::duration<double>(chrono::steady_clock::now() - start).count(), 1.0);
    EXPECT_GT(file_writer_queue_bytes(), 200000u);
    close(held);
    finish();
    ASSERT_EQ(done.size(), 20u);
    for (int i = 0; i < 20; i++) {
        EXPECT_EQ(done[i], path("rec" + to_string(i)));
        EXPECT_EQ(read_file(done[i]), string(10000, 'a' + i));
    }
}

TEST_F(FileWriterTest, full_queue_refuses_audio_but_accepts_the_close) {
    auto held = hold_writer();
    auto recording = make_recording("a");
    file_writer_open(recording);
    size_t written = 0;
    string const batch(16000, 'x');
    while (file_writer_accepts(0.125)) {
        write(recording, batch);
        written += batch.size();
        ASSERT_LT(written, 2u << 20);
    }
    EXPECT_GE(written, (1u << 20) - 20000);
    EXPECT_LT(file_writer_queue_bytes(), (1u << 20) + 20000);
    EXPECT_FALSE(file_writer_accepts(0.125));
    close(recording);
    close(held);
    gate->open();
    for (int i = 0; i < 500 && !file_writer_accepts(0.125); i++) {
        this_thread::sleep_for(chrono::milliseconds(10));
    }
    EXPECT_TRUE(file_writer_accepts(0.125));
    finish();
    EXPECT_EQ(read_file(path("a")).size(), written);
}

TEST_F(FileWriterTest, failed_open_is_reported_and_the_rest_is_ignored) {
    auto recording = make_recording("a");
    recording->name.basedir = path("file");
    ofstream(path("file")) << "not a directory";
    file_writer_open(recording);
    write(recording, "0123");
    file_close how;
    how.name = recording->name;
    bool done = false;
    how.done = [&done](const string&) { done = true; };
    file_writer_close(recording, move(how));
    finish();
    EXPECT_EQ(output->error, FILE_OPEN_FAILED);
    EXPECT_FALSE(done);
}

#ifdef __linux__
TEST_F(FileWriterTest, failed_write_is_reported) {
    ASSERT_EQ(symlink("/dev/full", path("a.tmp").c_str()), 0);
    auto recording = make_recording("a");
    file_writer_open(recording);
    write(recording, string(100000, 'x'));
    close(recording);
    finish();
    EXPECT_EQ(output->error, FILE_WRITE_FAILED);
}
#endif /* __linux__ */

// The silence in a continued file must be as long as the gap in the audio. The time of the file is
// later than its last audio if the storage was slow.
TEST_F(FileWriterTest, gap_is_measured_from_the_last_audio) {
    vector<time_t> gaps;
    auto const add_markers = [&gaps](FILE*, time_t gap) {
        gaps.push_back(gap);
        return 0;
    };
    auto first = make_recording("a");
    first->append = true;
    first->open_time.tv_sec = time(NULL) - 100;
    first->add_markers = add_markers;
    file_writer_open(first);
    write(first, "0123");
    file_close how;
    how.name = first->name;
    how.last_audio = first->open_time.tv_sec + 10;
    file_writer_close(first, move(how));

    auto second = make_recording("a");
    second->append = true;
    second->open_time.tv_sec = first->open_time.tv_sec + 40;
    second->add_markers = add_markers;
    file_writer_open(second);
    write(second, "4567");
    close(second);
    finish();
    EXPECT_EQ(gaps, vector<time_t>{30});
    EXPECT_EQ(read_file(path("a")), "01234567");
}

TEST_F(FileWriterTest, shutdown_finishes_the_queue) {
    auto held = hold_writer();
    auto recording = make_recording("a");
    file_writer_open(recording);
    write(recording, "0123");
    close(recording);
    close(held);
    auto const opener = gate;
    thread later([opener] {
        this_thread::sleep_for(chrono::milliseconds(200));
        opener->open();
    });
    EXPECT_TRUE(file_writer_shutdown(10.0));
    later.join();
    EXPECT_EQ(read_file(path("a")), "0123");
}
