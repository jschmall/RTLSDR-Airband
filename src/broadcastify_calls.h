/*
 * broadcastify_calls.h
 *
 * Output type "broadcastify_calls": sends each transmission of a conventional channel to
 * Broadcastify Calls (https://github.com/blantonl/bcfy-calls-upload/blob/main/upload-api.md).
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

#ifndef _BROADCASTIFY_CALLS_H
#define _BROADCASTIFY_CALLS_H

#include <lame/lame.h>
#include <sys/time.h>  // struct timeval

#include <atomic>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "filters.h"

#define BROADCASTIFY_CALLS_DEFAULT_ENDPOINT "https://api.broadcastify.com/call-upload"

// Fixed by Broadcastify, not configurable
#define BROADCASTIFY_CALLS_MP3_RATE 22050

struct broadcastify_calls_config {
    std::string endpoint = BROADCASTIFY_CALLS_DEFAULT_ENDPOINT;
    int system_id = 0;
    std::string api_key;
    int slot = 0;
    int bitrate = 32;  // kb/s
    double min_call_seconds = 0.0;
    double max_call_seconds = 600.0;
    double max_idle_seconds = 0.5;
    int post_timeout_ms = 5000;
    int put_timeout_ms = 30000;
};

// Returns "" if the config can be used, else what is wrong with it.
std::string broadcastify_calls_config_error(const broadcastify_calls_config& config);

// One finished call. The config is copied, so the upload threads never touch an output that a
// live reconfiguration can free.
struct broadcastify_call {
    broadcastify_calls_config config;
    int frequency = 0;     // Hz
    long long ts = 0;      // start, Unix seconds
    double duration = 0;   // seconds of audio
    struct timeval end{};  // wall clock time of the last audio
    std::vector<unsigned char> audio;
};

// Data of one output (output_t::data). Only the output thread uses it while the program runs.
struct broadcastify_calls_data {
    broadcastify_calls_config config;

    bool active = false;                      // the last batch had a signal
    std::unique_ptr<broadcastify_call> call;  // the call in progress, if any
    lame_t lame = NULL;                       // exists only during a call
    HighpassFilter highpass;                  // new for each call
    size_t samples = 0;                       // encoded so far in this call
    double last_audio_mono = 0.0;
    long long last_ts = 0;  // of the previous call

    broadcastify_calls_data() = default;
    broadcastify_calls_data(const broadcastify_calls_data&) = delete;
    broadcastify_calls_data& operator=(const broadcastify_calls_data&) = delete;
    ~broadcastify_calls_data();
};

// One batch of channel audio
struct broadcastify_calls_batch {
    const float* samples;
    size_t len;
    bool has_signal;
    int frequency;  // Hz
    int highpass;   // Hz, as for the other MP3 outputs
    int lowpass;
};

// Adds a batch to the call in progress, and starts or ends calls. Returns a call if one ended.
// The clocks are arguments so that tests can control them: `mono` (seconds) decides when a call
// ends, `wall` dates it.
std::unique_ptr<broadcastify_call> broadcastify_calls_feed(broadcastify_calls_data* data, const broadcastify_calls_batch& batch, double mono, const struct timeval& wall);

// Ends the call in progress. Returns it, or null if there is none or it is too short to send.
std::unique_ptr<broadcastify_call> broadcastify_calls_finish(broadcastify_calls_data* data);

// Output thread entry points: feed / finish with the real clocks, then queue what ended
void broadcastify_calls_process(broadcastify_calls_data* data, const broadcastify_calls_batch& batch);
void broadcastify_calls_close(broadcastify_calls_data* data);

enum broadcastify_answer {
    BCFY_ACCEPTED,          // the audio must be sent now
    BCFY_TEST_OK,           // answer to a credential check
    BCFY_DUPLICATE,         // Broadcastify has this call already
    BCFY_SKIPPED,           // Broadcastify does not want this kind of call
    BCFY_LATE,              // outside the time window
    BCFY_BAD_NODE,          // the system ID, API key or node cannot be used
    BCFY_BAD_SLOT,          // the node does not have this slot
    BCFY_BAD_REQUEST,       // the request is wrong, a retry cannot help
    BCFY_SERVICE_DISABLED,  // uploads are off for everybody
    BCFY_UNKNOWN            // anything else: one retry is allowed
};

// Classifies the body of an answer. For BCFY_ACCEPTED, *url gets the address for the audio.
broadcastify_answer broadcastify_calls_classify(const std::string& body, std::string* url);

// The form fields that register a call
std::vector<std::pair<std::string, std::string>> broadcastify_calls_fields(const broadcastify_call& call);

// Seconds from the end of the call until `now`
double broadcastify_calls_age(const broadcastify_call& call, const struct timeval& now);

// An answer in a form that is safe to log: short, one line, printable, without the API key
std::string broadcastify_calls_printable(const std::string& body, const std::string& api_key);

// Call from main() before any other thread starts, if an output of this type can appear later
void broadcastify_calls_global_init();

// Makes the uploader ready for an output with this config: starts its threads the first time, also
// for a channel that is added while the program runs, and checks the credentials once.
bool broadcastify_calls_start(const broadcastify_calls_config& config);

// Queues a finished call. Never waits for the network.
void broadcastify_calls_enqueue(std::unique_ptr<broadcastify_call> call);

// Gives the calls in the queues a few seconds, then stops the threads.
void broadcastify_calls_shutdown();

// Process-wide: all outputs share the queues and the upload threads
struct broadcastify_calls_counters {
    std::atomic<size_t> uploaded{0};
    std::atomic<size_t> duplicate{0};
    std::atomic<size_t> rejected{0};
    std::atomic<size_t> late{0};
    std::atomic<size_t> queue_drop{0};
    std::atomic<size_t> register_failure{0};
    std::atomic<size_t> audio_failure{0};
};
extern broadcastify_calls_counters broadcastify_calls_stats;

#endif /* _BROADCASTIFY_CALLS_H */
