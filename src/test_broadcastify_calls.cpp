/*
 * test_broadcastify_calls.cpp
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

#include "config.h"

#ifdef WITH_BROADCASTIFY_CALLS

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <iostream>
#include <libconfig.h++>
#include <map>
#include <set>
#include <sstream>

#include "broadcastify_calls.h"
#include "input-common.h"
#include "logging.h"
#include "rtl_airband.h"

using namespace std;

namespace {

broadcastify_calls_config make_config() {
    broadcastify_calls_config config;
    config.system_id = 1234;
    config.api_key = "secret-key";
    config.slot = 2;
    return config;
}

broadcastify_answer classify(const string& body) {
    string url;
    return broadcastify_calls_classify(body, &url);
}

struct mp3_info {
    int frames = 0;
    bool valid = true;
    set<int> bitrates, sample_rates, channel_modes;
};

// Walks the frame headers. Handles MPEG-2 layer III only, the format for 22,050 Hz.
mp3_info read_mp3(const vector<unsigned char>& data) {
    static const int kbps[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
    static const int rates[] = {22050, 24000, 16000, 0};
    mp3_info info;
    size_t pos = 0;
    while (pos + 4 <= data.size()) {
        const unsigned char* h = &data[pos];
        int const bitrate = kbps[h[2] >> 4];
        int const rate = rates[(h[2] >> 2) & 3];
        if (h[0] != 0xff || (h[1] & 0xfe) != 0xf2 || bitrate == 0 || rate == 0) {
            info.valid = false;
            return info;
        }
        info.frames++;
        info.bitrates.insert(bitrate);
        info.sample_rates.insert(rate);
        info.channel_modes.insert(h[3] >> 6);
        pos += 72 * bitrate * 1000 / rate + ((h[2] >> 1) & 1);
    }
    info.valid = pos == data.size();
    return info;
}

// Amplitude of a tone in the decoded audio, after the first second
double tone_level(vector<unsigned char> mp3, double tone) {
    vector<short> audio, left(50000), right(50000);
    hip_t hip = hip_decode_init();
    for (size_t pos = 0; pos < mp3.size(); pos += 256) {  // the decoder accepts only small parts
        int const count = hip_decode(hip, &mp3[pos], min<size_t>(256, mp3.size() - pos), left.data(), right.data());
        audio.insert(audio.end(), left.begin(), left.begin() + max(count, 0));
    }
    hip_decode_exit(hip);
    double re = 0.0, im = 0.0;
    int const first = BROADCASTIFY_CALLS_MP3_RATE;
    for (int i = first; i < (int)audio.size(); i++) {
        double const phase = 2.0 * M_PI * tone * i / BROADCASTIFY_CALLS_MP3_RATE;
        re += audio[i] / 32768.0 * cos(phase);
        im += audio[i] / 32768.0 * sin(phase);
    }
    return 2.0 * hypot(re, im) / ((int)audio.size() - first);
}

}  // namespace

class BroadcastifyCallsTest : public TestBaseClass {};

TEST_F(BroadcastifyCallsTest, accepted_answer_gives_the_address) {
    string url;
    EXPECT_EQ(broadcastify_calls_classify("0 https://upload.example/a?sig=1%2F2\n", &url), BCFY_ACCEPTED);
    EXPECT_EQ(url, "https://upload.example/a?sig=1%2F2");
}

TEST_F(BroadcastifyCallsTest, accepted_answer_without_a_usable_address_is_unknown) {
    EXPECT_EQ(classify("0 "), BCFY_UNKNOWN);
    EXPECT_EQ(classify("0 file:///etc/passwd"), BCFY_UNKNOWN);
    EXPECT_EQ(classify("0 https://a.example/ b"), BCFY_UNKNOWN);
    EXPECT_EQ(classify("0https://a.example/"), BCFY_UNKNOWN);
}

TEST_F(BroadcastifyCallsTest, classifies_every_answer_in_the_spec) {
    const map<string, broadcastify_answer> answers = {
        {"1 SKIPPED---ALREADY-RECEIVED-THIS-CALL", BCFY_DUPLICATE},
        {"1 Skip-Unit-To-Unit-CT3", BCFY_SKIPPED},
        {"1 Skip-Unit-To-Unit-CT4", BCFY_SKIPPED},
        {"1 SKIPPED-CALL-TOO-SHORT", BCFY_SKIPPED},
        {"1 REJECTED-CALL-SKEW-TOO-LONG-42-See:https://www.broadcastify.com/skew", BCFY_LATE},
        {"1 REJECTED-INVALID-CALL-TIMESTAMP", BCFY_BAD_REQUEST},
        {"1 No-Freq-Table-Entry-For-Upload", BCFY_BAD_SLOT},
        {"1 No-Tg-Table-Entry-For-Upload", BCFY_BAD_SLOT},
        {"1 NO-TG-SENT", BCFY_BAD_REQUEST},
        {"1 NO-FREQ-SENT", BCFY_BAD_REQUEST},
        {"1 NO-TIMESTAMP-SENT", BCFY_BAD_REQUEST},
        {"1 NO-CALL-DURATION-SENT", BCFY_BAD_REQUEST},
        {"1 SLOT_ENTRY_ERROR", BCFY_BAD_REQUEST},
        {"1 NO-TRUNK-RECORDER-METADATA-FILE-SENT", BCFY_BAD_NODE},
        {"1 TRUNK-RECORDER-METADATA-ERROR", BCFY_BAD_NODE},
        {"1 ERROR: Call Duration Must be Specified for Conventional Calls", BCFY_BAD_REQUEST},
        {"1 INVALID-ENCODE-TYPE", BCFY_BAD_REQUEST},
        {"1 NO-SYSTEM-ID-SPECIFIED", BCFY_BAD_NODE},
        {"1 INVALID-SYSTEM-ID", BCFY_BAD_NODE},
        {"1 No API Key Specified", BCFY_BAD_NODE},
        {"1 Invalid-API-Key", BCFY_BAD_NODE},
        {"1 API-Key-Access-Denied", BCFY_BAD_NODE},
        {"1 API-Key-Not-Authorized-For-System", BCFY_BAD_NODE},
        {"1 Uploads-not-enabled-for-this-system", BCFY_BAD_NODE},
        {"1 Unsupported-Node-Type-Encoder-3-CallType-1", BCFY_BAD_NODE},
        {"1 Uploads-disabled-systemwide", BCFY_SERVICE_DISABLED},
        {"1 Nothing-Sent", BCFY_BAD_REQUEST},
        {"OK", BCFY_TEST_OK},
        {"1 something-new", BCFY_UNKNOWN},
        {"<html>502 Bad Gateway</html>", BCFY_UNKNOWN},
        {"", BCFY_UNKNOWN},
    };
    for (const auto& answer : answers) {
        EXPECT_EQ(classify(answer.first), answer.second) << answer.first;
        EXPECT_EQ(classify(answer.first + "\r\n"), answer.second) << answer.first;
    }
}

TEST_F(BroadcastifyCallsTest, form_fields) {
    broadcastify_call call;
    call.config = make_config();
    call.frequency = 154265000;
    call.ts = 1784894400LL;
    call.duration = 3.125;

    map<string, string> fields;
    for (const auto& field : broadcastify_calls_fields(call)) {
        fields[field.first] = field.second;
    }
    const map<string, string> expected = {
        {"systemId", "1234"}, {"apiKey", "secret-key"}, {"tg", "2"}, {"freq", "154.265000"}, {"ts", "1784894400"}, {"callDuration", "3.125"}, {"enc", "mp3"},
    };
    EXPECT_EQ(fields, expected);
}

TEST_F(BroadcastifyCallsTest, log_text_hides_the_key_and_stays_on_one_line) {
    EXPECT_EQ(broadcastify_calls_printable(" bad secret-key,\nsecret-key \x01", "secret-key"), "bad <key>, <key>");
    EXPECT_EQ(broadcastify_calls_printable(string(1000, 'x'), "secret-key").size(), 200u);
    EXPECT_EQ(broadcastify_calls_printable("text", ""), "text");
}

TEST_F(BroadcastifyCallsTest, config_limits) {
    EXPECT_EQ(broadcastify_calls_config_error(make_config()), "");

    auto error_with = [](void (*change)(broadcastify_calls_config*)) {
        broadcastify_calls_config config = make_config();
        change(&config);
        return broadcastify_calls_config_error(config);
    };
    typedef broadcastify_calls_config cfg;
    EXPECT_NE(error_with([](cfg* c) { c->system_id = 0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->slot = -1; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->api_key = ""; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->bitrate = 24; }), "");
    EXPECT_EQ(error_with([](cfg* c) { c->bitrate = 16; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->max_idle_seconds = 5.1; }), "");
    EXPECT_EQ(error_with([](cfg* c) { c->max_idle_seconds = 5.0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->max_idle_seconds = 0.0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->min_call_seconds = -1.0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->min_call_seconds = 600.0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->max_call_seconds = 0.5; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->post_timeout_ms = 0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->put_timeout_ms = 0; }), "");
    EXPECT_NE(error_with([](cfg* c) { c->endpoint = "ftp://example.com"; }), "");
}

// ---------------------------------------------------------------------------------------------
// Calls from audio batches, with a simulated clock
// ---------------------------------------------------------------------------------------------

class BroadcastifyCallsFeedTest : public TestBaseClass {
   protected:
    void SetUp(void) override {
        TestBaseClass::SetUp();
        data.config = make_config();
        for (int i = 0; i < WAVE_BATCH; i++) {
            samples[i] = 0.5f * sinf(2.0 * M_PI * 1000.0 * i / WAVE_RATE);
        }
    }

    // Feeds `seconds` of audio in real time and keeps the calls that end
    void feed(double seconds, bool has_signal) {
        for (int i = 0; i < (int)lround(seconds * WAVE_RATE / (WAVE_BATCH)); i++) {
            elapsed += (double)(WAVE_BATCH) / WAVE_RATE;
            keep(broadcastify_calls_feed(&data, {samples, WAVE_BATCH, has_signal, 154265000, highpass, 2500}, 1000.0 + elapsed, wall()));
        }
    }

    void keep(unique_ptr<broadcastify_call> call) {
        if (call) {
            calls.push_back(move(call));
        }
    }

    struct timeval wall() {
        double const now = 1784894400.0 + elapsed;
        struct timeval tv;
        tv.tv_sec = (time_t)floor(now);
        tv.tv_usec = (suseconds_t)lround((now - floor(now)) * 1e6);
        return tv;
    }

    broadcastify_calls_data data;
    float samples[WAVE_BATCH];
    double elapsed = 0.0;
    int highpass = 100;
    vector<unique_ptr<broadcastify_call>> calls;
};

TEST_F(BroadcastifyCallsFeedTest, silence_makes_no_call_and_no_encoder) {
    feed(5.0, false);
    EXPECT_TRUE(calls.empty());
    EXPECT_EQ(data.lame, nullptr);
    EXPECT_EQ(broadcastify_calls_finish(&data), nullptr);
}

TEST_F(BroadcastifyCallsFeedTest, transmission_becomes_one_call_in_the_required_format) {
    for (int bitrate : {16, 32}) {
        data.config.bitrate = bitrate;
        calls.clear();
        feed(4.0, true);
        EXPECT_TRUE(calls.empty());
        feed(1.0, false);
        ASSERT_EQ(calls.size(), 1u);
        const broadcastify_call& call = *calls[0];
        EXPECT_DOUBLE_EQ(call.duration, 4.125);  // with the batch that has the end of the transmission
        EXPECT_EQ(call.frequency, 154265000);
        EXPECT_EQ(call.config.slot, 2);

        mp3_info const info = read_mp3(call.audio);
        EXPECT_TRUE(info.valid);
        EXPECT_EQ(info.bitrates, set<int>{bitrate});
        EXPECT_EQ(info.sample_rates, set<int>{22050});
        EXPECT_EQ(info.channel_modes, set<int>{3});  // mono
        EXPECT_NEAR(info.frames * 576.0 / 22050, call.duration, 0.15);
        EXPECT_EQ(data.lame, nullptr);
    }
}

TEST_F(BroadcastifyCallsFeedTest, highpass_applies_to_the_audio) {
    // Both tones have full periods in a batch
    for (int i = 0; i < WAVE_BATCH; i++) {
        samples[i] = 0.25f * sinf(2.0 * M_PI * 64.0 * i / WAVE_RATE) + 0.25f * sinf(2.0 * M_PI * 1000.0 * i / WAVE_RATE);
    }
    for (int cutoff : {0, 100}) {
        highpass = cutoff;
        calls.clear();
        feed(4.0, true);
        feed(1.0, false);
        ASSERT_EQ(calls.size(), 1u);
        EXPECT_NEAR(tone_level(calls[0]->audio, 1000.0), 0.25, 0.03) << cutoff;
        if (cutoff == 0) {
            EXPECT_NEAR(tone_level(calls[0]->audio, 64.0), 0.25, 0.03);
        } else {
            EXPECT_LT(tone_level(calls[0]->audio, 64.0), 0.02);
        }
    }
}

TEST_F(BroadcastifyCallsFeedTest, start_time_is_the_end_minus_the_audio) {
    feed(10.0, false);
    feed(4.0, true);
    feed(1.0, false);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0]->ts, 1784894410LL);
    // The last audio ended at +14.125 s
    struct timeval now;
    now.tv_sec = 1784894400 + 20;
    now.tv_usec = 125000;
    EXPECT_NEAR(broadcastify_calls_age(*calls[0], now), 6.0, 1e-3);
}

TEST_F(BroadcastifyCallsFeedTest, short_gap_is_merged_and_not_counted_as_audio) {
    data.config.max_idle_seconds = 2.0;
    feed(2.0, true);
    feed(1.5, false);
    feed(2.0, true);
    feed(3.0, false);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_DOUBLE_EQ(calls[0]->duration, 4.25);
    // Ends at +5.625 s with 4.25 s of audio
    EXPECT_EQ(calls[0]->ts, 1784894401LL);
}

TEST_F(BroadcastifyCallsFeedTest, long_gap_splits_calls_even_without_a_batch_in_the_gap) {
    feed(2.0, true);
    elapsed += 5.0;
    feed(2.0, true);
    feed(1.0, false);
    ASSERT_EQ(calls.size(), 2u);
    EXPECT_DOUBLE_EQ(calls[0]->duration, 2.0);
    EXPECT_DOUBLE_EQ(calls[1]->duration, 2.125);
}

TEST_F(BroadcastifyCallsFeedTest, long_transmission_is_split_without_losing_audio) {
    data.config.max_call_seconds = 3.0;
    feed(7.0, true);
    feed(1.0, false);
    ASSERT_EQ(calls.size(), 3u);
    EXPECT_DOUBLE_EQ(calls[0]->duration, 3.0);
    EXPECT_DOUBLE_EQ(calls[1]->duration, 3.0);
    EXPECT_DOUBLE_EQ(calls[2]->duration, 1.125);
    EXPECT_EQ(calls[1]->ts, calls[0]->ts + 3);
    EXPECT_EQ(calls[2]->ts, calls[1]->ts + 3);
}

TEST_F(BroadcastifyCallsFeedTest, short_calls_are_dropped) {
    data.config.min_call_seconds = 1.0;
    feed(0.5, true);
    feed(1.0, false);
    EXPECT_TRUE(calls.empty());
    feed(1.0, true);
    feed(1.0, false);
    EXPECT_EQ(calls.size(), 1u);
}

TEST_F(BroadcastifyCallsFeedTest, calls_that_start_in_the_same_second_get_different_start_times) {
    data.config.max_idle_seconds = 0.2;
    feed(0.125, true);
    feed(0.5, false);
    feed(0.125, true);
    feed(0.5, false);
    ASSERT_EQ(calls.size(), 2u);
    EXPECT_NE(calls[0]->ts, calls[1]->ts);
}

TEST_F(BroadcastifyCallsFeedTest, clock_step_does_not_hold_or_split_a_call) {
    feed(2.0, true);
    // The wall clock jumps, the monotonic clock does not
    struct timeval stepped = wall();
    stepped.tv_sec -= 3600;
    elapsed += 0.125;
    keep(broadcastify_calls_feed(&data, {samples, WAVE_BATCH, true, 154265000, 100, 2500}, 1000.0 + elapsed, stepped));
    EXPECT_TRUE(calls.empty());
    feed(1.0, false);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_DOUBLE_EQ(calls[0]->duration, 2.25);
}

TEST_F(BroadcastifyCallsFeedTest, finish_returns_the_call_in_progress) {
    feed(2.0, true);
    unique_ptr<broadcastify_call> call = broadcastify_calls_finish(&data);
    ASSERT_NE(call, nullptr);
    EXPECT_DOUBLE_EQ(call->duration, 2.0);
    EXPECT_EQ(broadcastify_calls_finish(&data), nullptr);
}

// ---------------------------------------------------------------------------------------------
// Upload threads. The conversation with a server is in system_tests/tests/test_broadcastify_calls.py
// ---------------------------------------------------------------------------------------------

class BroadcastifyCallsUploadTest : public TestBaseClass {
   protected:
    void SetUp(void) override {
        TestBaseClass::SetUp();
        listen_fd = socket(AF_INET, SOCK_STREAM, 0);
        ASSERT_NE(listen_fd, -1);
        struct sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        ASSERT_EQ(::bind(listen_fd, (struct sockaddr*)&addr, sizeof(addr)), 0);
        ASSERT_EQ(listen(listen_fd, 8), 0);
        socklen_t len = sizeof(addr);
        ASSERT_EQ(getsockname(listen_fd, (struct sockaddr*)&addr, &len), 0);
        config = make_config();
        // Accepts connections and never answers
        config.endpoint = "http://127.0.0.1:" + to_string(ntohs(addr.sin_port)) + "/call-upload";
        config.post_timeout_ms = 15000;
    }

    void TearDown(void) override {
        broadcastify_calls_shutdown();
        close(listen_fd);
        TestBaseClass::TearDown();
    }

    unique_ptr<broadcastify_call> make_call(int age_sec = 0) {
        unique_ptr<broadcastify_call> call(new broadcastify_call());
        call->config = config;
        call->audio.assign(1000, 0);
        call->duration = 1.0;
        gettimeofday(&call->end, NULL);
        call->end.tv_sec -= age_sec;
        call->ts = call->end.tv_sec - 1;
        return call;
    }

    broadcastify_calls_config config;
    int listen_fd = -1;
};

TEST_F(BroadcastifyCallsUploadTest, shutdown_and_enqueue_do_not_wait_for_a_stalled_server) {
    ASSERT_TRUE(broadcastify_calls_start(config));
    usleep(200000);  // the credential check is now stuck

    auto start = chrono::steady_clock::now();
    broadcastify_calls_enqueue(make_call());
    EXPECT_LT(chrono::duration<double>(chrono::steady_clock::now() - start).count(), 0.1);

    start = chrono::steady_clock::now();
    broadcastify_calls_shutdown();
    EXPECT_LT(chrono::duration<double>(chrono::steady_clock::now() - start).count(), 8.0);
}

TEST_F(BroadcastifyCallsUploadTest, old_call_is_dropped_without_a_request) {
    config.post_timeout_ms = 200;
    size_t const late = broadcastify_calls_stats.late;
    ASSERT_TRUE(broadcastify_calls_start(config));
    broadcastify_calls_enqueue(make_call(16));
    for (int i = 0; i < 100 && broadcastify_calls_stats.late == late; i++) {
        usleep(50000);
    }
    EXPECT_EQ(broadcastify_calls_stats.late, late + 1);
}

TEST_F(BroadcastifyCallsUploadTest, queue_is_bounded_and_drops_the_oldest) {
    size_t const dropped = broadcastify_calls_stats.queue_drop;
    ASSERT_TRUE(broadcastify_calls_start(config));
    usleep(200000);  // the credential check keeps the thread busy
    for (int i = 0; i < 110; i++) {
        broadcastify_calls_enqueue(make_call());
    }
    EXPECT_EQ(broadcastify_calls_stats.queue_drop, dropped + 10);

    unique_ptr<broadcastify_call> big = make_call();
    big->audio.assign(40 * 1024 * 1024, 0);
    broadcastify_calls_enqueue(move(big));
    EXPECT_EQ(broadcastify_calls_stats.queue_drop, dropped + 110);
}

// ---------------------------------------------------------------------------------------------
// Config parser
// ---------------------------------------------------------------------------------------------

class BroadcastifyCallsParseTest : public TestBaseClass {
   protected:
    // Returns the config error, or "" if the channel was accepted
    string parse(const string& output, rec_modes mode = R_MULTICHANNEL) {
        input.sample_rate = 2000000;
        input.centerfreq = 120000000;
        dev.input = &input;
        dev.mode = mode;
        dev.channels = &channel;
        dev.bins = &bin;
        dev.base_bins = &base_bin;
        device_t* const old_devices = devices;
        devices = &dev;

        string const freq = mode == R_SCAN ? "freqs = (120000000, 120050000);" : "freq = 120000000;";
        libconfig::Config config;
        config.readString("channel: { " + freq + " outputs: ( { type = \"broadcastify_calls\"; " + output + " } ); };");

        ostringstream captured;
        streambuf* const old_cerr = cerr.rdbuf(captured.rdbuf());
        config_error_is_recoverable = true;
        string result;
        try {
            parse_channel(config.lookup("channel"), &dev, 0, 0, &channel);
        } catch (const ConfigApplyError&) {
            result = captured.str();
        }
        config_error_is_recoverable = false;
        cerr.rdbuf(old_cerr);
        devices = old_devices;
        return result;
    }

    input_t input = {};
    channel_t channel = {};
    device_t dev = {};
    size_t bin = 0, base_bin = 0;
};

TEST_F(BroadcastifyCallsParseTest, reads_all_keys) {
    ASSERT_EQ(parse("system_id = 7; api_key = \"k\"; slot = 3; bitrate = 16; min_call_seconds = 1; max_call_seconds = 120; max_idle_seconds = 1.5; "
                    "post_timeout_ms = 1000; put_timeout_ms = 2000; endpoint = \"http://127.0.0.1/x\";"),
              "");
    ASSERT_EQ(channel.output_count, 1);
    ASSERT_EQ(channel.outputs[0].type, O_BROADCASTIFY_CALLS);
    EXPECT_FALSE(channel.outputs[0].has_mp3_output);
    const broadcastify_calls_config& config = ((broadcastify_calls_data*)channel.outputs[0].data)->config;
    EXPECT_EQ(config.system_id, 7);
    EXPECT_EQ(config.api_key, "k");
    EXPECT_EQ(config.slot, 3);
    EXPECT_EQ(config.bitrate, 16);
    EXPECT_DOUBLE_EQ(config.min_call_seconds, 1.0);
    EXPECT_DOUBLE_EQ(config.max_call_seconds, 120.0);
    EXPECT_DOUBLE_EQ(config.max_idle_seconds, 1.5);
    EXPECT_EQ(config.post_timeout_ms, 1000);
    EXPECT_EQ(config.put_timeout_ms, 2000);
    EXPECT_EQ(config.endpoint, "http://127.0.0.1/x");
}

TEST_F(BroadcastifyCallsParseTest, defaults) {
    ASSERT_EQ(parse("system_id = 7; api_key = \"k\"; slot = 3;"), "");
    const broadcastify_calls_config& config = ((broadcastify_calls_data*)channel.outputs[0].data)->config;
    EXPECT_EQ(config.bitrate, 32);
    EXPECT_DOUBLE_EQ(config.max_idle_seconds, 0.5);
    EXPECT_EQ(config.endpoint, BROADCASTIFY_CALLS_DEFAULT_ENDPOINT);
}

TEST_F(BroadcastifyCallsParseTest, rejects_bad_configs) {
    EXPECT_NE(parse("api_key = \"k\"; slot = 3;").find("requires system_id"), string::npos);
    EXPECT_NE(parse("system_id = 7; slot = 3;").find("requires system_id"), string::npos);
    EXPECT_NE(parse("system_id = 7; api_key = \"k\";").find("requires system_id"), string::npos);
    EXPECT_NE(parse("system_id = 7; api_key = \"k\"; slot = 0;").find("slot"), string::npos);
    EXPECT_NE(parse("system_id = 7; api_key = \"k\"; slot = 3; max_idle_seconds = 6;").find("max_idle_seconds"), string::npos);
    EXPECT_NE(parse("system_id = 7; api_key = \"k\"; slot = 3; max_call_seconds = \"x\";").find("must be numbers"), string::npos);
}

TEST_F(BroadcastifyCallsParseTest, rejects_scan_mode) {
    EXPECT_NE(parse("system_id = 7; api_key = \"k\"; slot = 3;", R_SCAN).find("scan mode"), string::npos);
}

#endif /* WITH_BROADCASTIFY_CALLS */
