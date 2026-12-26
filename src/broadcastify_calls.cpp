/*
 * broadcastify_calls.cpp
 *
 * Records each transmission as a call in memory, registers it with Broadcastify Calls and sends
 * its audio. See broadcastify_calls.h.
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

#include "broadcastify_calls.h"

#include <curl/curl.h>
#include <syslog.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <system_error>
#include <thread>

#include "helper_functions.h"
#include "logging.h"
#include "rtl_airband.h"

broadcastify_calls_counters broadcastify_calls_stats;

namespace {

typedef std::chrono::steady_clock steady;

// Broadcastify refuses a call whose end is further than this from its own clock
const double MAX_CALL_AGE_SEC = 15.0;
// The address for the audio expires 180 s after it is issued
const double MAX_AUDIO_AGE_SEC = 175.0;
const size_t MAX_QUEUED_CALLS = 100;
const size_t MAX_QUEUED_BYTES = 32 * 1024 * 1024;
const size_t MAX_ANSWER_BYTES = 64 * 1024;
const std::chrono::seconds SHUTDOWN_GRACE(3);

double seconds_since(steady::time_point start) {
    return std::chrono::duration<double>(steady::now() - start).count();
}

// Allows a message once per interval
class LogLimit {
   public:
    bool allow() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (logged_ && seconds_since(last_) < 300.0) {
            return false;
        }
        logged_ = true;
        last_ = steady::now();
        return true;
    }

   private:
    std::mutex mutex_;
    bool logged_ = false;
    steady::time_point last_;
};

LogLimit late_log, service_log, encoder_log, queue_log;

bool starts_with_nocase(const std::string& text, const char* prefix) {
    return strncasecmp(text.c_str(), prefix, strlen(prefix)) == 0;
}

std::string trim(const std::string& text) {
    const char* const space = " \t\r\n";
    size_t const first = text.find_first_not_of(space);
    if (first == std::string::npos) {
        return "";
    }
    return text.substr(first, text.find_last_not_of(space) - first + 1);
}

lame_t open_encoder(int bitrate, int lowpass) {
    lame_t lame = lame_init();
    if (!lame) {
        return NULL;
    }
    lame_set_in_samplerate(lame, WAVE_RATE);
    lame_set_out_samplerate(lame, BROADCASTIFY_CALLS_MP3_RATE);
    lame_set_num_channels(lame, 1);
    lame_set_mode(lame, MONO);
    lame_set_VBR(lame, vbr_off);
    lame_set_brate(lame, bitrate);
    lame_set_quality(lame, 7);
    // LAME ignores a highpass below about 240 Hz at this sample rate. HighpassFilter does it instead.
    lame_set_highpassfreq(lame, -1);
    lame_set_lowpassfreq(lame, lowpass);
    // The info frame is for VBR seeking, and would have to be rewritten at the end
    lame_set_bWriteVbrTag(lame, 0);
    if (lame_init_params(lame) < 0) {
        lame_close(lame);
        return NULL;
    }
    return lame;
}

void close_encoder(broadcastify_calls_data* data) {
    if (data->lame) {
        lame_close(data->lame);
        data->lame = NULL;
    }
}

bool start_call(broadcastify_calls_data* data, const broadcastify_calls_batch& batch) {
    data->lame = open_encoder(data->config.bitrate, batch.lowpass);
    if (!data->lame) {
        if (encoder_log.allow()) {
            log(LOG_ERR, "broadcastify_calls: cannot start the MP3 encoder, calls are lost\n");
        }
        return false;
    }
    data->call.reset(new broadcastify_call());
    data->call->config = data->config;
    data->call->frequency = batch.frequency;
    data->highpass = HighpassFilter(batch.highpass, WAVE_RATE);
    data->samples = 0;
    return true;
}

// ---------------------------------------------------------------------------------------------
// Upload
// ---------------------------------------------------------------------------------------------

struct credential_check {
    broadcastify_calls_config config;
};

struct audio_job {
    std::unique_ptr<broadcastify_call> call;
    std::string url;
    steady::time_point accepted_at;
    steady::time_point not_before;
    int attempts;
};

std::mutex mutex;
std::condition_variable register_cond, audio_cond;
std::deque<credential_check> checks;
std::deque<std::unique_ptr<broadcastify_call>> register_queue;
std::deque<audio_job> audio_queue;
size_t register_bytes = 0, audio_bytes = 0;
std::thread register_thread, audio_thread;
bool started = false;
bool stopping = false;
bool register_done = false;
steady::time_point stop_deadline;
bool curl_ready = false;

typedef std::pair<int, std::string> node_key;  // system ID and API key: a corrected key works without a restart
std::set<node_key> checked_nodes, blocked_nodes;
std::set<std::pair<node_key, int>> blocked_slots;
std::set<std::pair<node_key, int>> working_slots;  // the last call was sent

node_key node_of(const broadcastify_calls_config& config) {
    return node_key(config.system_id, config.api_key);
}

bool out_of_time() {
    std::lock_guard<std::mutex> lock(mutex);
    return stopping && steady::now() >= stop_deadline;
}

size_t append_answer(char* data, size_t size, size_t count, void* userdata) {
    std::string* answer = (std::string*)userdata;
    size_t const len = size * count;
    if (answer->size() + len > MAX_ANSWER_BYTES) {
        return 0;
    }
    answer->append(data, len);
    return len;
}

// libcurl calls this about once a second. Not 0 ends the transfer.
int stop_transfer(void*, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return out_of_time() ? 1 : 0;
}

void set_common_options(CURL* curl, const std::string& url, long timeout_ms, std::string* answer) {
    curl_easy_reset(curl);  // keeps the open connections
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, timeout_ms);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeout_ms);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_answer);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, answer);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stop_transfer);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "RTLSDR-Airband");
}

// Returns true if an answer arrived. On false, *answer says what went wrong.
bool post_form(CURL* curl, const broadcastify_calls_config& config, const std::vector<std::pair<std::string, std::string>>& fields, std::string* answer) {
    answer->clear();
    set_common_options(curl, config.endpoint, config.post_timeout_ms, answer);
    curl_mime* mime = curl_mime_init(curl);
    for (const auto& field : fields) {
        curl_mimepart* part = curl_mime_addpart(mime);
        curl_mime_name(part, field.first.c_str());
        curl_mime_data(part, field.second.c_str(), CURL_ZERO_TERMINATED);
    }
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    CURLcode const res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        *answer = curl_easy_strerror(res);
    }
    curl_mime_free(mime);
    return res == CURLE_OK;
}

// Returns the HTTP status, or 0 if there was no answer
long put_audio(CURL* curl, const audio_job& job, std::string* answer) {
    answer->clear();
    const broadcastify_call& call = *job.call;
    set_common_options(curl, job.url, call.config.put_timeout_ms, answer);
    struct curl_slist* headers = curl_slist_append(NULL, "Content-Type: audio/mpeg");  // the address is signed for this type
    headers = curl_slist_append(headers, "Expect:");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)call.audio.size());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, (const char*)call.audio.data());
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
    CURLcode const res = curl_easy_perform(curl);
    long status = 0;
    if (res != CURLE_OK) {
        *answer = curl_easy_strerror(res);
    } else {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    }
    curl_slist_free_all(headers);
    return status;
}

// Returns true if the key is new. The caller logs after this, without the mutex: a slow log must
// not hold up the output thread in broadcastify_calls_enqueue().
template <typename Key>
bool insert_locked(std::set<Key>* keys, const Key& key) {
    std::lock_guard<std::mutex> lock(mutex);
    return keys->insert(key).second;
}

void block_node(const broadcastify_calls_config& config, const std::string& answer) {
    if (insert_locked(&blocked_nodes, node_of(config))) {
        log(LOG_ERR, "broadcastify_calls: system %d cannot upload: \"%s\". Its uploads stop until its settings change or the program restarts\n", config.system_id,
            broadcastify_calls_printable(answer, config.api_key).c_str());
    }
}

void block_slot(const broadcastify_calls_config& config, const std::string& answer) {
    if (insert_locked(&blocked_slots, std::make_pair(node_of(config), config.slot))) {
        log(LOG_ERR, "broadcastify_calls: system %d has no slot %d: \"%s\". Uploads for this slot stop until its settings change or the program restarts\n", config.system_id, config.slot,
            broadcastify_calls_printable(answer, config.api_key).c_str());
    }
}

bool is_blocked(const broadcastify_calls_config& config) {
    std::lock_guard<std::mutex> lock(mutex);
    node_key const node = node_of(config);
    return blocked_nodes.count(node) != 0 || blocked_slots.count(std::make_pair(node, config.slot)) != 0;
}

// Logs the first call that is sent after a start or a failure. The counters show the others.
void note_sent(const broadcastify_call& call) {
    if (insert_locked(&working_slots, std::make_pair(node_of(call.config), call.config.slot))) {
        log(LOG_INFO, "broadcastify_calls: uploads work on slot %d of system %d, sent a call of %.1f s\n", call.config.slot, call.config.system_id, call.duration);
    }
}

void note_failed(const broadcastify_calls_config& config) {
    std::lock_guard<std::mutex> lock(mutex);
    working_slots.erase(std::make_pair(node_of(config), config.slot));
}

void run_check(CURL* curl, const credential_check& check) {
    const broadcastify_calls_config& config = check.config;
    std::vector<std::pair<std::string, std::string>> fields;
    fields.push_back(std::make_pair("systemId", std::to_string(config.system_id)));
    fields.push_back(std::make_pair("apiKey", config.api_key));
    fields.push_back(std::make_pair("test", "1"));

    std::string answer, url;
    if (!post_form(curl, config, fields, &answer)) {
        log(LOG_WARNING, "broadcastify_calls: could not check the credentials of system %d: %s\n", config.system_id, answer.c_str());
        return;
    }
    switch (broadcastify_calls_classify(answer, &url)) {
        case BCFY_TEST_OK:
            log(LOG_INFO, "broadcastify_calls: the credentials of system %d are good\n", config.system_id);
            break;
        case BCFY_BAD_NODE:
            block_node(config, answer);
            break;
        default:
            log(LOG_WARNING, "broadcastify_calls: unexpected answer to the credential check of system %d: \"%s\"\n", config.system_id, broadcastify_calls_printable(answer, config.api_key).c_str());
            break;
    }
}

void count_late(const broadcastify_call& call, const std::string& reason) {
    broadcastify_calls_stats.late++;
    note_failed(call.config);
    if (late_log.allow()) {
        log(LOG_WARNING, "broadcastify_calls: call on slot %d of system %d is outside the %.0f s time window (%s). Check the clock (NTP) and the network\n", call.config.slot, call.config.system_id,
            MAX_CALL_AGE_SEC, reason.c_str());
    }
}

// Drops the oldest jobs until one with new_bytes fits. The caller holds the mutex.
template <typename Queue, typename SizeOf>
void make_room(Queue* queue, size_t* bytes, size_t new_bytes, SizeOf size_of) {
    while (!queue->empty() && (queue->size() >= MAX_QUEUED_CALLS || *bytes + new_bytes > MAX_QUEUED_BYTES)) {
        *bytes -= size_of(queue->front());
        queue->pop_front();
        broadcastify_calls_stats.queue_drop++;
        if (queue_log.allow()) {
            log(LOG_WARNING, "broadcastify_calls: upload queue full, dropping the oldest call\n");
        }
    }
}

size_t call_bytes(const std::unique_ptr<broadcastify_call>& call) {
    return call->audio.size();
}

size_t job_bytes(const audio_job& job) {
    return job.call->audio.size();
}

void queue_audio(std::unique_ptr<broadcastify_call> call, const std::string& url) {
    std::lock_guard<std::mutex> lock(mutex);
    size_t const bytes = call->audio.size();
    make_room(&audio_queue, &audio_bytes, bytes, job_bytes);
    audio_job job;
    job.call = std::move(call);
    job.url = url;
    job.accepted_at = steady::now();
    job.not_before = job.accepted_at;
    job.attempts = 0;
    audio_queue.push_back(std::move(job));
    audio_bytes += bytes;
    audio_cond.notify_one();
}

void register_call(CURL* curl, std::unique_ptr<broadcastify_call> call) {
    const broadcastify_calls_config& config = call->config;
    std::string answer, url;

    for (int attempt = 0; attempt < 2; attempt++) {
        if (attempt > 0) {
            std::unique_lock<std::mutex> lock(mutex);
            if (register_cond.wait_for(lock, std::chrono::seconds(1), [] { return stopping; })) {
                break;
            }
        }
        if (is_blocked(config)) {
            broadcastify_calls_stats.rejected++;
            return;
        }
        struct timeval now;
        gettimeofday(&now, NULL);
        double const age = broadcastify_calls_age(*call, now);
        if (age > MAX_CALL_AGE_SEC) {
            count_late(*call, attempt == 0 ? "it waited too long" : answer);
            return;
        }

        broadcastify_answer result = BCFY_UNKNOWN;
        if (post_form(curl, config, broadcastify_calls_fields(*call), &answer)) {
            result = broadcastify_calls_classify(answer, &url);
        }
        std::string const printable = broadcastify_calls_printable(answer, config.api_key);
        switch (result) {
            case BCFY_ACCEPTED:
                queue_audio(std::move(call), url);
                return;
            case BCFY_DUPLICATE:
                broadcastify_calls_stats.duplicate++;
                return;
            case BCFY_LATE:
                count_late(*call, printable);
                return;
            case BCFY_BAD_NODE:
                broadcastify_calls_stats.rejected++;
                block_node(config, answer);
                return;
            case BCFY_BAD_SLOT:
                broadcastify_calls_stats.rejected++;
                block_slot(config, answer);
                return;
            case BCFY_SKIPPED:
                broadcastify_calls_stats.rejected++;
                return;
            case BCFY_BAD_REQUEST:
                broadcastify_calls_stats.rejected++;
                note_failed(config);
                log(LOG_ERR, "broadcastify_calls: call on slot %d of system %d refused: \"%s\"\n", config.slot, config.system_id, printable.c_str());
                return;
            case BCFY_SERVICE_DISABLED:
                broadcastify_calls_stats.rejected++;
                note_failed(config);
                if (service_log.allow()) {
                    log(LOG_WARNING, "broadcastify_calls: Broadcastify does not take calls now: \"%s\"\n", printable.c_str());
                }
                return;
            case BCFY_TEST_OK:
            case BCFY_UNKNOWN:
                answer = printable;
                break;
        }
    }
    broadcastify_calls_stats.register_failure++;
    note_failed(config);
    log(LOG_WARNING, "broadcastify_calls: could not register a call on slot %d of system %d: %s\n", config.slot, config.system_id, answer.c_str());
}

void register_main() {
    CURL* curl = curl_easy_init();
    for (;;) {
        std::unique_lock<std::mutex> lock(mutex);
        register_cond.wait(lock, [] { return stopping || !checks.empty() || !register_queue.empty(); });
        if (stopping && (register_queue.empty() || steady::now() >= stop_deadline)) {
            break;
        }
        if (!checks.empty()) {
            credential_check const check = checks.front();
            checks.pop_front();
            lock.unlock();
            run_check(curl, check);
            continue;
        }
        std::unique_ptr<broadcastify_call> call = std::move(register_queue.front());
        register_queue.pop_front();
        register_bytes -= call->audio.size();
        lock.unlock();
        register_call(curl, std::move(call));
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        register_done = true;
    }
    audio_cond.notify_one();
    if (curl) {
        curl_easy_cleanup(curl);
    }
}

// Returns true when the job is finished, false to try it again at job->not_before
bool send_audio(CURL* curl, audio_job* job) {
    const broadcastify_calls_config& config = job->call->config;
    std::string answer;
    long const status = put_audio(curl, *job, &answer);
    if (status >= 200 && status < 300) {
        broadcastify_calls_stats.uploaded++;
        note_sent(*job->call);
        return true;
    }
    job->attempts++;
    job->not_before = steady::now() + std::chrono::seconds(std::min(2 << (job->attempts - 1), 60));
    bool const temporary = status == 0 || status == 408 || status == 429 || status >= 500;
    bool const in_time = std::chrono::duration<double>(job->not_before - job->accepted_at).count() < MAX_AUDIO_AGE_SEC;
    if (temporary && in_time) {
        return false;
    }
    broadcastify_calls_stats.audio_failure++;
    note_failed(config);
    log(LOG_WARNING, "broadcastify_calls: could not send the audio of a call on slot %d of system %d after %d attempt(s), http=%ld%s%s\n", config.slot, config.system_id, job->attempts, status,
        status == 0 ? ": " : "", status == 0 ? answer.c_str() : "");
    return true;
}

void audio_main() {
    CURL* curl = curl_easy_init();
    std::unique_lock<std::mutex> lock(mutex);
    for (;;) {
        auto next = std::min_element(audio_queue.begin(), audio_queue.end(), [](const audio_job& a, const audio_job& b) { return a.not_before < b.not_before; });
        if (stopping) {
            // Send what was never tried. There is no time to wait for a retry.
            if (steady::now() >= stop_deadline || (register_done && (next == audio_queue.end() || next->not_before > steady::now()))) {
                break;
            }
        }
        if (next == audio_queue.end()) {
            audio_cond.wait(lock);
            continue;
        }
        if (next->not_before > steady::now()) {
            steady::time_point const until = next->not_before;
            audio_cond.wait_until(lock, until);
            continue;
        }
        audio_job job = std::move(*next);
        audio_queue.erase(next);
        audio_bytes -= job.call->audio.size();
        lock.unlock();
        bool const done = send_audio(curl, &job);
        lock.lock();
        if (!done) {
            size_t const bytes = job.call->audio.size();
            make_room(&audio_queue, &audio_bytes, bytes, job_bytes);
            audio_queue.push_back(std::move(job));
            audio_bytes += bytes;
        }
    }
    lock.unlock();
    if (curl) {
        curl_easy_cleanup(curl);
    }
}

}  // namespace

broadcastify_calls_data::~broadcastify_calls_data() {
    close_encoder(this);
}

std::string broadcastify_calls_config_error(const broadcastify_calls_config& config) {
    if (config.system_id <= 0) {
        return "system_id must be greater than 0";
    }
    if (config.api_key.empty()) {
        return "api_key must not be empty";
    }
    if (config.slot <= 0) {
        return "slot must be greater than 0";
    }
    if (config.bitrate != 16 && config.bitrate != 32) {
        return "bitrate must be 16 or 32";
    }
    if (!(config.max_idle_seconds > 0.0 && config.max_idle_seconds <= 5.0)) {
        return "max_idle_seconds must be greater than 0 and not more than 5: Broadcastify refuses a call that arrives later than 15 s after its end";
    }
    if (!(config.max_call_seconds >= 1.0 && config.max_call_seconds <= 3600.0)) {
        return "max_call_seconds must be between 1 and 3600";
    }
    if (!(config.min_call_seconds >= 0.0 && config.min_call_seconds < config.max_call_seconds)) {
        return "min_call_seconds must not be negative and must be less than max_call_seconds";
    }
    if (config.post_timeout_ms <= 0 || config.post_timeout_ms > 15000) {
        return "post_timeout_ms must be between 1 and 15000";
    }
    if (config.put_timeout_ms <= 0 || config.put_timeout_ms > 180000) {
        return "put_timeout_ms must be between 1 and 180000";
    }
    if (config.endpoint.compare(0, 8, "https://") != 0 && config.endpoint.compare(0, 7, "http://") != 0) {
        return "endpoint must start with https:// or http://";
    }
    return "";
}

std::unique_ptr<broadcastify_call> broadcastify_calls_finish(broadcastify_calls_data* data) {
    data->active = false;
    if (!data->call) {
        return nullptr;
    }
    std::unique_ptr<broadcastify_call> call = std::move(data->call);

    unsigned char tail[LAMEBUF_SIZE];
    int const tail_len = lame_encode_flush(data->lame, tail, sizeof(tail));
    if (tail_len > 0) {
        call->audio.insert(call->audio.end(), tail, tail + tail_len);
    }
    close_encoder(data);

    call->duration = (double)data->samples / WAVE_RATE;
    if (call->audio.empty() || call->duration < data->config.min_call_seconds) {
        return nullptr;
    }
    call->ts = (long long)floor((double)call->end.tv_sec + call->end.tv_usec / 1e6 - call->duration);
    // Broadcastify knows a call by its slot and start second. Two short calls can start in the same second.
    if (call->ts == data->last_ts) {
        call->ts++;
    }
    data->last_ts = call->ts;
    return call;
}

std::unique_ptr<broadcastify_call> broadcastify_calls_feed(broadcastify_calls_data* data, const broadcastify_calls_batch& batch, double mono, const struct timeval& wall) {
    std::unique_ptr<broadcastify_call> finished;
    // The batch after the last one with a signal still has the end of the transmission
    bool const has_audio = batch.has_signal || data->active;

    if (data->call) {
        double const duration = (double)data->samples / WAVE_RATE;
        bool const idle = should_close_split_file_idle(duration, mono - data->last_audio_mono, 0.0, data->config.max_idle_seconds);
        bool const full = has_audio && should_close_split_file_max_time((double)(data->samples + batch.len) / WAVE_RATE, data->config.max_call_seconds);
        if (idle || full) {
            finished = broadcastify_calls_finish(data);
        }
    }
    if (!has_audio) {
        return finished;
    }
    if (!data->call && !start_call(data, batch)) {
        return finished;
    }

    unsigned char mp3[LAMEBUF_SIZE];
    std::vector<float> filtered(batch.samples, batch.samples + batch.len);  // other outputs use the same samples
    for (float& sample : filtered) {
        data->highpass.apply(sample);
    }
    int const mp3_len = lame_encode_buffer_ieee_float(data->lame, filtered.data(), NULL, (int)batch.len, mp3, sizeof(mp3));
    if (mp3_len < 0) {
        if (encoder_log.allow()) {
            log(LOG_WARNING, "broadcastify_calls: lame_encode_buffer_ieee_float: %d\n", mp3_len);
        }
    } else {
        data->call->audio.insert(data->call->audio.end(), mp3, mp3 + mp3_len);
        data->samples += batch.len;
    }
    data->active = batch.has_signal;
    data->last_audio_mono = mono;
    data->call->end = wall;
    return finished;
}

void broadcastify_calls_process(broadcastify_calls_data* data, const broadcastify_calls_batch& batch) {
    struct timeval wall;
    gettimeofday(&wall, NULL);
    double const mono = std::chrono::duration<double>(steady::now().time_since_epoch()).count();
    broadcastify_calls_enqueue(broadcastify_calls_feed(data, batch, mono, wall));
}

void broadcastify_calls_close(broadcastify_calls_data* data) {
    broadcastify_calls_enqueue(broadcastify_calls_finish(data));
}

broadcastify_answer broadcastify_calls_classify(const std::string& body, std::string* url) {
    static const struct {
        const char* prefix;
        broadcastify_answer answer;
    } answers[] = {
        {"SKIPPED---ALREADY-RECEIVED-THIS-CALL", BCFY_DUPLICATE},
        {"SKIPPED-CALL-TOO-SHORT", BCFY_SKIPPED},
        {"Skip-Unit-To-Unit", BCFY_SKIPPED},
        {"REJECTED-CALL-SKEW-TOO-LONG", BCFY_LATE},
        {"REJECTED-INVALID-CALL-TIMESTAMP", BCFY_BAD_REQUEST},
        {"No-Freq-Table-Entry-For-Upload", BCFY_BAD_SLOT},
        {"No-Tg-Table-Entry-For-Upload", BCFY_BAD_SLOT},
        {"NO-TG-SENT", BCFY_BAD_REQUEST},
        {"NO-FREQ-SENT", BCFY_BAD_REQUEST},
        {"NO-TIMESTAMP-SENT", BCFY_BAD_REQUEST},
        {"NO-CALL-DURATION-SENT", BCFY_BAD_REQUEST},
        {"SLOT_ENTRY_ERROR", BCFY_BAD_REQUEST},
        // The node expects the Trunk Recorder style: Broadcastify must set it to "Generic"
        {"NO-TRUNK-RECORDER-METADATA-FILE-SENT", BCFY_BAD_NODE},
        {"TRUNK-RECORDER-METADATA-ERROR", BCFY_BAD_NODE},
        {"ERROR: Call Duration", BCFY_BAD_REQUEST},
        {"INVALID-ENCODE-TYPE", BCFY_BAD_REQUEST},
        {"Nothing-Sent", BCFY_BAD_REQUEST},
        {"NO-SYSTEM-ID-SPECIFIED", BCFY_BAD_NODE},
        {"INVALID-SYSTEM-ID", BCFY_BAD_NODE},
        {"No API Key Specified", BCFY_BAD_NODE},
        {"Invalid-API-Key", BCFY_BAD_NODE},
        {"API-Key-Access-Denied", BCFY_BAD_NODE},
        {"API-Key-Not-Authorized-For-System", BCFY_BAD_NODE},
        {"Uploads-not-enabled-for-this-system", BCFY_BAD_NODE},
        {"Unsupported-Node-Type", BCFY_BAD_NODE},
        {"Uploads-disabled-systemwide", BCFY_SERVICE_DISABLED},
    };

    std::string const text = trim(body);
    if (text.compare(0, 2, "0 ") == 0) {
        std::string const address = trim(text.substr(2));
        bool const is_url = starts_with_nocase(address, "https://") || starts_with_nocase(address, "http://");
        if (!is_url || address.find_first_of(" \t\r\n") != std::string::npos) {
            return BCFY_UNKNOWN;
        }
        *url = address;
        return BCFY_ACCEPTED;
    }
    if (strcasecmp(text.c_str(), "OK") == 0) {
        return BCFY_TEST_OK;
    }
    if (text.compare(0, 2, "1 ") == 0) {
        std::string const reason = trim(text.substr(2));
        for (const auto& known : answers) {
            if (starts_with_nocase(reason, known.prefix)) {
                return known.answer;
            }
        }
    }
    return BCFY_UNKNOWN;
}

std::vector<std::pair<std::string, std::string>> broadcastify_calls_fields(const broadcastify_call& call) {
    char freq[32], duration[32];
    snprintf(freq, sizeof(freq), "%.6f", call.frequency / 1e6);
    snprintf(duration, sizeof(duration), "%.3f", call.duration);

    std::vector<std::pair<std::string, std::string>> fields;
    fields.push_back(std::make_pair("systemId", std::to_string(call.config.system_id)));
    fields.push_back(std::make_pair("apiKey", call.config.api_key));
    fields.push_back(std::make_pair("tg", std::to_string(call.config.slot)));
    fields.push_back(std::make_pair("freq", std::string(freq)));
    fields.push_back(std::make_pair("ts", std::to_string(call.ts)));
    fields.push_back(std::make_pair("callDuration", std::string(duration)));
    fields.push_back(std::make_pair("enc", "mp3"));
    return fields;
}

double broadcastify_calls_age(const broadcastify_call& call, const struct timeval& now) {
    return delta_sec(&call.end, &now);
}

std::string broadcastify_calls_printable(const std::string& body, const std::string& api_key) {
    std::string text = trim(body);
    if (!api_key.empty()) {
        for (size_t pos = text.find(api_key); pos != std::string::npos; pos = text.find(api_key, pos)) {
            text.replace(pos, api_key.size(), "<key>");
            pos += 5;
        }
    }
    text = text.substr(0, 200);
    for (char& c : text) {
        if (c < 0x20 || c > 0x7e) {
            c = ' ';
        }
    }
    return trim(text);
}

void broadcastify_calls_global_init() {
    std::lock_guard<std::mutex> lock(mutex);
    if (!curl_ready) {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        curl_ready = true;
    }
}

bool broadcastify_calls_start(const broadcastify_calls_config& config) {
    broadcastify_calls_global_init();
    std::unique_lock<std::mutex> lock(mutex);
    if (!started) {
        stopping = false;
        register_done = false;
        try {
            register_thread = std::thread(register_main);
            audio_thread = std::thread(audio_main);
        } catch (const std::system_error& e) {
            log(LOG_ERR, "broadcastify_calls: cannot start the upload threads: %s\n", e.what());
            stopping = true;
            stop_deadline = steady::now();
            lock.unlock();
            register_cond.notify_all();
            if (register_thread.joinable()) {
                register_thread.join();
            }
            return false;
        }
        started = true;
    }
    if (checked_nodes.insert(node_of(config)).second) {
        checks.push_back(credential_check{config});
        register_cond.notify_one();
    }
    return true;
}

void broadcastify_calls_enqueue(std::unique_ptr<broadcastify_call> call) {
    if (!call) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex);
    if (!started || stopping) {
        broadcastify_calls_stats.queue_drop++;
        return;
    }
    size_t const bytes = call->audio.size();
    make_room(&register_queue, &register_bytes, bytes, call_bytes);
    register_queue.push_back(std::move(call));
    register_bytes += bytes;
    register_cond.notify_one();
}

void broadcastify_calls_shutdown() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (started) {
            stopping = true;
            stop_deadline = steady::now() + SHUTDOWN_GRACE;
        }
    }
    register_cond.notify_all();
    audio_cond.notify_all();
    if (register_thread.joinable()) {
        register_thread.join();
    }
    if (audio_thread.joinable()) {
        audio_thread.join();
    }

    std::lock_guard<std::mutex> lock(mutex);
    size_t const lost = register_queue.size() + audio_queue.size();
    if (lost > 0) {
        log(LOG_WARNING, "broadcastify_calls: %zu call(s) were not sent before shutdown\n", lost);
    }
    checks.clear();
    register_queue.clear();
    audio_queue.clear();
    register_bytes = audio_bytes = 0;
    checked_nodes.clear();
    blocked_nodes.clear();
    blocked_slots.clear();
    working_slots.clear();
    started = false;
    if (curl_ready) {
        curl_global_cleanup();
        curl_ready = false;
    }
}
