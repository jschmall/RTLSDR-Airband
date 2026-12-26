/*
 * output.cpp
 * Output related routines
 *
 * Copyright (c) 2015-2021 Tomasz Lemiech <szpajder@gmail.com>
 * Modified by Yegor S (yegors), 2025-06-29
 * Modified by Jared Schmall, 2026-07-23 to 2026-12-24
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
#include <math.h>
#include <ogg/ogg.h>
#include <shout/shout.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vorbis/vorbisenc.h>

// SHOUTERR_RETRY is available since libshout 2.4.0.
// Set it to an impossible value if it's not there.
#ifndef SHOUTERR_RETRY
#define SHOUTERR_RETRY (-255)
#endif /* SHOUTERR_RETRY */

#include <lame/lame.h>

#ifdef WITH_PULSEAUDIO
#include <pulse/pulseaudio.h>
#endif /* WITH_PULSEAUDIO */

#include <syslog.h>
#include <cassert>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include "auto_ppm.h"
#include "broadcastify_calls.h"
#include "config.h"
#include "file_writer.h"
#include "helper_functions.h"
#include "input-common.h"
#include "live_reconfig.h"
#include "mixer_remote.h"
#include "output_timing.h"
#include "rtl_airband.h"

// The length of one audio batch
static const double BATCH_SEC = (double)(WAVE_BATCH) / (WAVE_RATE);

static void file_time(const time_t* t, struct tm* time) {
    if (use_localtime) {
        localtime_r(t, time);
    } else {
        gmtime_r(t, time);
    }
}

void shout_setup(icecast_data* icecast, mix_modes mixmode) {
    int ret;
    shout_t* shouttemp = shout_new();
    if (shouttemp == NULL) {
        printf("cannot allocate\n");
    }
    if (shout_set_host(shouttemp, icecast->hostname) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    if (shout_set_protocol(shouttemp, SHOUT_PROTOCOL_HTTP) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    if (shout_set_port(shouttemp, icecast->port) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
#ifdef LIBSHOUT_HAS_TLS
    if (shout_set_tls(shouttemp, icecast->tls_mode) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
#endif /* LIBSHOUT_HAS_TLS */
    std::string mp = make_icecast_mountpoint(icecast->mountpoint);
    if (shout_set_mount(shouttemp, mp.c_str()) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    if (shout_set_user(shouttemp, icecast->username) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    if (shout_set_password(shouttemp, icecast->password) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
#ifdef LIBSHOUT_HAS_CONTENT_FORMAT
    if (shout_set_content_format(shouttemp, SHOUT_FORMAT_MP3, SHOUT_USAGE_AUDIO, NULL) != SHOUTERR_SUCCESS) {
#else
    if (shout_set_format(shouttemp, SHOUT_FORMAT_MP3) != SHOUTERR_SUCCESS) {
#endif /* LIBSHOUT_HAS_CONTENT_FORMAT */
        shout_free(shouttemp);
        return;
    }
    if (icecast->name && shout_set_meta(shouttemp, SHOUT_META_NAME, icecast->name) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    if (icecast->genre && shout_set_meta(shouttemp, SHOUT_META_GENRE, icecast->genre) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    if (icecast->description && shout_set_meta(shouttemp, SHOUT_META_DESCRIPTION, icecast->description) != SHOUTERR_SUCCESS) {
        shout_free(shouttemp);
        return;
    }
    char samplerates[20];
    sprintf(samplerates, "%d", MP3_RATE);
    shout_set_audio_info(shouttemp, SHOUT_AI_SAMPLERATE, samplerates);
    shout_set_audio_info(shouttemp, SHOUT_AI_CHANNELS, (mixmode == MM_STEREO ? "2" : "1"));

    if (shout_set_nonblocking(shouttemp, 1) != SHOUTERR_SUCCESS) {
        log(LOG_ERR, "Error setting non-blocking mode: %s\n", shout_get_error(shouttemp));
        return;
    }
    ret = shout_open(shouttemp);
    if (ret == SHOUTERR_SUCCESS)
        ret = SHOUTERR_CONNECTED;

    if (ret == SHOUTERR_BUSY || ret == SHOUTERR_RETRY)
        log(LOG_NOTICE, "Connecting to %s:%d/%s...\n", icecast->hostname, icecast->port, icecast->mountpoint);

    int shout_timeout = 30 * 5;  // 30 * 5 * 200ms = 30s
    while ((ret == SHOUTERR_BUSY || ret == SHOUTERR_RETRY) && shout_timeout-- > 0) {
        SLEEP(200);
        ret = shout_get_connected(shouttemp);
    }

    if (ret == SHOUTERR_CONNECTED) {
        log(LOG_NOTICE, "Connected to %s:%d/%s\n", icecast->hostname, icecast->port, icecast->mountpoint);
        SLEEP(100);
        icecast->shout = shouttemp;
    } else {
        log(LOG_WARNING, "Could not connect to %s:%d/%s: %s\n", icecast->hostname, icecast->port, icecast->mountpoint, shout_get_error(shouttemp));
        shout_close(shouttemp);
        shout_free(shouttemp);
        return;
    }
}

lame_t airlame_init(mix_modes mixmode, int highpass, int lowpass) {
    lame_t lame = lame_init();
    if (!lame) {
        log(LOG_WARNING, "lame_init failed\n");
        return NULL;
    }

    lame_set_in_samplerate(lame, WAVE_RATE);
    lame_set_VBR(lame, vbr_mtrh);
    lame_set_brate(lame, 16);
    lame_set_quality(lame, 7);
    lame_set_lowpassfreq(lame, lowpass);
    lame_set_highpassfreq(lame, highpass);
    lame_set_out_samplerate(lame, MP3_RATE);
    if (mixmode == MM_STEREO) {
        lame_set_num_channels(lame, 2);
        lame_set_mode(lame, JOINT_STEREO);
    } else {
        lame_set_num_channels(lame, 1);
        lame_set_mode(lame, MONO);
    }
    debug_print("lame init with mixmode=%s\n", mixmode == MM_STEREO ? "MM_STEREO" : "MM_MONO");
    lame_init_params(lame);
    return lame;
}

class LameTone {
    unsigned char* _data;
    int _bytes;

   public:
    LameTone(mix_modes mixmode, int msec, unsigned int hz = 0) : _data(NULL), _bytes(0) {
        _data = (unsigned char*)XCALLOC(1, LAMEBUF_SIZE);

        int samples = (msec * WAVE_RATE) / 1000;
        float* buf = (float*)XCALLOC(samples, sizeof(float));

        debug_print("LameTone with mixmode=%s msec=%d hz=%u\n", mixmode == MM_STEREO ? "MM_STEREO" : "MM_MONO", msec, hz);
        if (hz > 0) {
            const float period = 1.0 / (float)hz;
            const float sample_time = 1.0 / (float)WAVE_RATE;
            float t = 0;
            for (int i = 0; i < samples; ++i, t += sample_time) {
                buf[i] = 0.9 * sinf(t * 2.0 * M_PI / period);
            }
        } else
            memset(buf, 0, samples * sizeof(float));
        lame_t lame = airlame_init(mixmode, 0, 0);
        if (lame) {
            _bytes = lame_encode_buffer_ieee_float(lame, buf, (mixmode == MM_STEREO ? buf : NULL), samples, _data, LAMEBUF_SIZE);
            if (_bytes > 0) {
                int flush_ofs = _bytes;
                if (flush_ofs & 0x1f)
                    flush_ofs += 0x20 - (flush_ofs & 0x1f);
                if (flush_ofs < LAMEBUF_SIZE) {
                    int flush_bytes = lame_encode_flush(lame, _data + flush_ofs, LAMEBUF_SIZE - flush_ofs);
                    if (flush_bytes > 0) {
                        memmove(_data + _bytes, _data + flush_ofs, flush_bytes);
                        _bytes += flush_bytes;
                    }
                }
            } else
                log(LOG_WARNING, "lame_encode_buffer_ieee_float: %d\n", _bytes);
            lame_close(lame);
        }
        free(buf);
    }

    ~LameTone() {
        if (_data)
            free(_data);
    }

    int write(FILE* f) {
        if (!_data || _bytes <= 0)
            return 1;

        if (fwrite(_data, 1, _bytes, f) != (unsigned int)_bytes) {
            log(LOG_WARNING, "LameTone: failed to write %d bytes\n", _bytes);
            return -1;
        }

        return 0;
    }
};

static const char* output_type_name(output_type type) {
    switch (type) {
        case O_ICECAST:
            return "icecast";
        case O_FILE:
            return "file";
        case O_RAWFILE:
            return "rawfile";
        case O_MIXER:
            return "mixer";
        case O_UDP_STREAM:
            return "udp_stream";
        case O_MIXER_REMOTE:
            return "mixer_remote";
#ifdef WITH_PULSEAUDIO
        case O_PULSE:
            return "pulse";
#endif /* WITH_PULSEAUDIO */
#ifdef WITH_BROADCASTIFY_CALLS
        case O_BROADCASTIFY_CALLS:
            return "broadcastify_calls";
#endif /* WITH_BROADCASTIFY_CALLS */
    }
    return "unknown";
}

// Which output this is, for the log
static slow_output output_place(const channel_t* channel, int output) {
    slow_output place = {};
    place.device = place.mixer = -1;
    for (int i = 0; i < device_count; i++) {
        if (channel >= devices[i].channels && channel < devices[i].channels + devices[i].channel_count) {
            place.device = i;
            place.channel = channel - devices[i].channels;
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        if (channel == &mixers[i].channel) {
            place.mixer = i;
        }
    }
    place.output = output;
    place.type = output_type_name(channel->outputs[output].type);
    place.frequency = channel->freqlist != NULL ? channel->freqlist[channel->freq_idx].frequency : 0;
    return place;
}

// Returns an empty name on failure
static file_name build_output_filename(const file_data* fdata, bool include_tx_time) {
    // timestamp format includes minutes and seconds if splitting on transmission
    const char* timestamp_format = fdata->split_on_transmission ? "_%Y%m%d_%H%M%S" : "_%Y%m%d_%H";

    struct tm open_time;
    file_time(&fdata->file_open_time.tv_sec, &open_time);
    struct tm transmission_time;
    file_time(&fdata->transmission_start_time.tv_sec, &transmission_time);

    // build timestamp strings for open time
    char open_timestamp[32];
    if (strftime(open_timestamp, sizeof(open_timestamp), timestamp_format, &open_time) == 0) {
        log(LOG_NOTICE, "strftime returned 0\n");
        return file_name();
    }

    // if using tx time then directory is named for transmission_time, otherwise open_time
    file_name name;
    name.basedir = fdata->basedir;
    if (fdata->dated_subdirectories) {
        char subdir[11];
        strftime(subdir, sizeof(subdir), "%Y/%m/%d", include_tx_time ? &transmission_time : &open_time);
        name.subdir = subdir;
    }

    std::stringstream ss;
    ss << fdata->basename;

    // add transmission start first (if asked)
    if (include_tx_time) {
        char transmission_timestamp[32];
        if (strftime(transmission_timestamp, sizeof(transmission_timestamp), timestamp_format, &transmission_time) == 0) {
            log(LOG_NOTICE, "strftime returned 0\n");
            return file_name();
        }

        ss << transmission_timestamp;
    }

    // then open time (always)
    ss << open_timestamp;

    // then frequency (if valid)
    if (fdata->frequency > 0) {
        ss << '_' << fdata->frequency;
    }

    // finally suffix and return
    ss << fdata->suffix;
    name.name = ss.str();
    return name;
}

// Writes the tones that mark a gap, and in continuous mode also silence of the same length
static int write_gap_markers(FILE* f, mix_modes mixmode, bool continuous, time_t gap_sec) {
    LameTone lt_a(mixmode, 120, 2222);
    LameTone lt_b(mixmode, 120, 1111);
    LameTone lt_c(mixmode, 120, 555);

    int r = lt_a.write(f);
    if (r == 0)
        r = lt_b.write(f);
    if (r == 0)
        r = lt_c.write(f);

    // fill in time delta with silence if continuous output mode
    if (continuous && gap_sec > 0) {
        if (gap_sec > 3600) {
            log(LOG_WARNING, "Too big time difference: %llu sec, limiting to one hour\n", (unsigned long long)gap_sec);
            gap_sec = 3600;
        }
        LameTone lt_silence(mixmode, 1000);
        for (; (r == 0 && gap_sec > 1); --gap_sec)
            r = lt_silence.write(f);
    }

    if (r == 0)
        r = lt_c.write(f);
    if (r == 0)
        r = lt_b.write(f);
    if (r == 0)
        r = lt_a.write(f);
    return r;
}

static void start_post_write_script(const std::string& script, const std::string& path) {
    FileStepTimer script_timer(STEP_SCRIPT);
    pid_t pid = fork();
    if (pid < 0) {
        log(LOG_ERR, "Cannot fork for post_write_script: %s\n", strerror(errno));
    } else if (pid == 0) {
        pid_t pid2 = fork();
        if (pid2 == 0) {
            execl("/bin/sh", "sh", script.c_str(), path.c_str(), (char*)NULL);
            _exit(1);
        }
        _exit(0);
    } else {
        waitpid(pid, NULL, 0);
    }
}

// Closes the file that is open, if there is one. Only the encoder works here: the file writer does the rest.
static void close_file(output_t* output, bool drop = false) {
    file_data* fdata = (file_data*)(output->data);
    if (!fdata || !fdata->recording) {
        return;
    }

    file_close how;
    how.name = fdata->final_name;
    how.last_audio = fdata->last_write_time.tv_sec;

    if (fdata->type == O_FILE && output->lame) {
        int encoded = lame_encode_flush_nogap(output->lame, output->lamebuf, LAMEBUF_SIZE);
        debug_print("closing file %s flushed %d\n", how.name.path().c_str(), encoded);
        if (encoded > 0) {
            file_writer_write(fdata->recording, output->lamebuf, (size_t)encoded);
        }

        // the lametag goes to the beginning of the file
        const size_t lametag_size = lame_get_lametag_frame(output->lame, output->lamebuf, LAMEBUF_SIZE);
        if (lametag_size <= (size_t)LAMEBUF_SIZE) {
            how.tag.assign(output->lamebuf, output->lamebuf + lametag_size);
        }

        // Reset the encoder bitstream so the frame count is correct for the next file
        lame_init_bitstream(output->lame);
    }

    const double duration_sec = delta_sec(&fdata->file_open_time, &fdata->last_write_time);
    how.drop = drop || (fdata->split_on_transmission && fdata->min_rx_seconds > 0.0 && duration_sec < fdata->min_rx_seconds);

    if (!how.drop && fdata->split_on_transmission) {
        // Copies: the output can be gone when the file writer gets here
        const std::string script = fdata->post_write_script;
#ifdef WITH_RDIO_SCANNER
        std::shared_ptr<rdio_scanner_data> rdio_scanner;
        if (fdata->rdio_scanner) {
            rdio_scanner = std::make_shared<rdio_scanner_data>(*fdata->rdio_scanner);
        }
        const timeval open_time = fdata->file_open_time;
        const int frequency = fdata->open_frequency;
#endif /* WITH_RDIO_SCANNER */
        how.done = [=](const std::string& path) {
            if (!script.empty()) {
                start_post_write_script(script, path);
            }
#ifdef WITH_RDIO_SCANNER
            if (rdio_scanner) {
                rdio_scanner_enqueue(rdio_scanner.get(), path, open_time, frequency);
            }
#endif /* WITH_RDIO_SCANNER */
        };
    }

    file_writer_close(fdata->recording, std::move(how));
    fdata->recording.reset();
}

/*
 * Close current output file based on certain conditions:
 * If "split_on_transmission" mode is true check:
 *   If current duration too long, or we've been idle too long
 * else (append or continuous) check:
 *   if hour is different.
 * reopening: the caller will open a new file right away if this one is closed
 *   (ie there is a signal present).
 * Returns true if the file closed due to should_close_split_file_max_time,
 *   so the next file may continue the same transmission.
 */
static bool close_if_necessary(output_t* output, bool reopening) {
    file_data* fdata = (file_data*)(output->data);

    if (!fdata || !fdata->recording) {
        return false;
    }

    timeval current_time;
    gettimeofday(&current_time, NULL);

    if (fdata->split_on_transmission) {
        bool closed_due_to_max_time = false;
        double duration_sec = delta_sec(&fdata->file_open_time, &current_time);
        double idle_sec = delta_sec(&fdata->last_write_time, &current_time);

        // check if the split should be closed
        if (should_close_split_file(duration_sec, idle_sec, fdata->split_min_file_time, fdata->split_max_file_time, fdata->split_max_idle_time)) {
            const bool first_file = timercmp(&fdata->file_open_time, &fdata->transmission_start_time, ==);

            // check if the reason to close is max time and only max time
            if (should_close_split_file_max_time(duration_sec, fdata->split_max_file_time) &&
                !should_close_split_file_idle(duration_sec, idle_sec, fdata->split_min_file_time, fdata->split_max_idle_time)) {
                closed_due_to_max_time = true;

                // if is the first split (file open time and transmission start time are the same),
                // AND filenames include transmission start times, AND the caller intends to open a
                // new file if this one is closed, then perform a first split rename
                if (first_file && fdata->split_include_transmission_start && reopening) {
                    const file_name new_name = build_output_filename(fdata, true);
                    if (new_name.name.empty()) {
                        log(LOG_NOTICE, "failed to generate an output filename for a first split rename\n");
                    } else {
                        debug_print("changing output file name from %s to %s\n", fdata->final_name.path().c_str(), new_name.path().c_str());
                        fdata->final_name = new_name;
                    }
                }
            }

            const bool continues = closed_due_to_max_time && reopening;
            const double tx_span_sec = duration_sec - idle_sec;  // first to last write
            const bool drop = should_drop_split_tx(first_file, continues, tx_span_sec, fdata->split_tx_drop_shorter_than);
            if (drop && fdata->freq != NULL) {
                fdata->freq->split_tx_dropped_count++;
            }

            debug_print("closing file %s, duration %f sec, idle %f sec, span %f sec, drop %d\n", fdata->final_name.path().c_str(), duration_sec, idle_sec, tx_span_sec, drop);
            close_file(output, drop);
        }
        return closed_due_to_max_time;
    }

    // Check if the hour boundary was just crossed.  NOTE: Actual hour number doesn't matter but still
    // need to use localtime if enabled (some timezones have partial hour offsets)
    struct tm tmp_tm;
    file_time(&(fdata->file_open_time.tv_sec), &tmp_tm);
    const int start_hour = tmp_tm.tm_hour;
    file_time(&(current_time.tv_sec), &tmp_tm);
    const int current_hour = tmp_tm.tm_hour;

    if (start_hour != current_hour) {
        debug_print("closing file %s after crossing hour boundary\n", fdata->final_name.path().c_str());
        close_file(output);
    }
    return false;
}

/*
 * For a particular channel file output, check if there is a file currently open.
 * If so, that file may need to be flushed and closed.
 *
 * If the existing open file is good for continued use, return true.
 * Otherwise, create a file name based on the current timestamp and
 * give that new file to the file writer to open.  Return true unless there is
 * no name: a failure to open the file shows later, see take_file_error().
 */
static bool output_file_ready(channel_t* channel, output_t* output) {
    file_data* fdata = (file_data*)(output->data);
    if (!fdata) {
        return false;
    }

    // check if an open file needs to be closed, and if it is, if it was a split transmission closed due to max time
    const bool closed_due_to_max_time = close_if_necessary(output, true);

    // if the output file is still open, nothing else to do
    if (fdata->recording) {
        return true;
    }

    // otherwise, opening a new output file . . .

    // start by getting current time
    timeval current_time;
    gettimeofday(&current_time, NULL);

    // set the transmission_start_time ONLY if not continuing a transmission
    if (!closed_due_to_max_time) {
        fdata->transmission_start_time = current_time;
    }

    // always set open time and last write time to now
    fdata->file_open_time = current_time;
    fdata->last_write_time = current_time;

    // A mixer's own channel_t has no freqlist (parse_mixers() never sets one - a mixed stream
    // has no single source frequency), so channel->freqlist is NULL there; guard it rather
    // than dereferencing it unconditionally.
    int const channel_frequency = (channel->freqlist != NULL) ? channel->freqlist[channel->freq_idx].frequency : 0;

    // if including frequency then set, otherwise use 0 so it's not included
    // in the output filename
    fdata->frequency = fdata->include_freq ? channel_frequency : 0;
#ifdef WITH_RDIO_SCANNER
    fdata->open_frequency = channel_frequency;
#endif /* WITH_RDIO_SCANNER */
    // NULL for a mixer's own channel; split_tx_drop_shorter_than is rejected on mixers, so the
    // drop counter that uses it is never reached there.
    fdata->freq = (channel->freqlist != NULL) ? &channel->freqlist[channel->freq_idx] : NULL;

    // build the output filename and temp name.  at this point (opening a new file)
    // we can know if this is a 2nd or later split of a transmission but can't know if
    // this is the 1st file of a transmission that will later be split (eg part 1 will be
    // renamed in close_if_necessary when its transmission continues)
    const bool include_tx_time = fdata->split_include_transmission_start && closed_due_to_max_time;

    fdata->final_name = build_output_filename(fdata, include_tx_time);
    if (fdata->final_name.name.empty()) {
        log(LOG_NOTICE, "failed to generate an output filename\n");
        return false;
    }

    if (!fdata->state) {
        fdata->state = std::make_shared<file_output_state>();
    }
    auto recording = std::make_shared<file_recording>();
    recording->name = fdata->final_name;
    recording->append = fdata->append;
    recording->log_name = !fdata->split_on_transmission;
    recording->open_time = current_time;
    recording->output = fdata->state;
    recording->place = output_place(channel, output - channel->outputs);
    if (output->type == O_FILE) {
        const mix_modes mixmode = channel->mode;
        const bool continuous = fdata->continuous;
        recording->add_markers = [mixmode, continuous](FILE* f, time_t gap_sec) { return write_gap_markers(f, mixmode, continuous, gap_sec); };
    }
    file_writer_open(recording);
    fdata->recording = recording;
    return true;
}

// True if the file writer could not open or write a file of this output. Closes what is open.
static bool take_file_error(output_t* output) {
    file_data* fdata = (file_data*)(output->data);
    const int error = fdata->state ? fdata->state->error.exchange(FILE_OK) : FILE_OK;
    if (error == FILE_OK) {
        return false;
    }
    if (error == FILE_WRITE_FAILED) {
        fdata->write_failure_count++;
    }
    close_file(output);
    return true;
}

namespace {

thread_local bool pass_has_slow_output;

// Reports an output that holds the output thread for too long
class OutputTimer {
   public:
    OutputTimer(channel_t* channel, int output) : channel_(channel), output_(output) {}

    ~OutputTimer() {
        if (timer_.held_sec() < SLOW_OUTPUT_SEC) {
            return;
        }
        slow_output slow = output_place(channel_, output_);
        timer_.read(&slow);
        channel_->outputs[output_].slow_count++;
        pass_has_slow_output = true;
        slow_output_report(slow);
    }

   private:
    channel_t* channel_;
    int output_;
    HoldTimer timer_;
};

// Reports a pass over all outputs that takes too long although no single output does
class PassTimer {
   public:
    PassTimer() { pass_has_slow_output = false; }

    ~PassTimer() {
        if (pass_has_slow_output || timer_.held_sec() < SLOW_OUTPUT_SEC) {
            return;
        }
        slow_output slow = {};
        timer_.read(&slow);
        slow.device = slow.mixer = slow.channel = slow.output = -1;
        slow_output_report(slow);
    }

   private:
    HoldTimer timer_;
};

}  // namespace

// Create all the output for a particular channel. tx_tag is the desired send_tx_tags content
// for this tick (the caller has context process_outputs() itself doesn't - device channel vs.
// mixer channel - needed to compute it; see compute_tx_tag_content()/mixer_select_active_tag_input()
// at the call sites in output_thread()).
void process_outputs(channel_t* channel, int cur_scan_freq, const std::string& tx_tag) {
    if (!channel->enabled) {
        return;
    }
    for (int k = 0; k < channel->output_count; k++) {
        if (channel->outputs[k].enabled == false)
            continue;
        OutputTimer output_timer(channel, k);
        if (channel->outputs[k].type == O_ICECAST) {
            icecast_data* icecast = (icecast_data*)(channel->outputs[k].data);
            if (icecast->shout == NULL)
                continue;

            // encode and send mp3 to shoutcast output
            const auto& lame = channel->outputs[k].lame;
            const auto& lamebuf = channel->outputs[k].lamebuf;
            int mp3_bytes = lame_encode_buffer_ieee_float(lame, channel->waveout, (channel->mode == MM_STEREO ? channel->waveout_r : NULL), WAVE_BATCH, lamebuf, LAMEBUF_SIZE);
            if (mp3_bytes < 0) {
                log(LOG_WARNING, "lame_encode_buffer_ieee_float: %d\n", mp3_bytes);
                channel->outputs[k].lame_encode_failure_count++;
            }

            if (mp3_bytes == 0) {
                continue;
            }

            int ret = shout_send(icecast->shout, channel->outputs[k].lamebuf, mp3_bytes);

            if (ret != SHOUTERR_SUCCESS || shout_queuelen(icecast->shout) > MAX_SHOUT_QUEUELEN) {
                if (shout_queuelen(icecast->shout) > MAX_SHOUT_QUEUELEN) {
                    log(LOG_WARNING, "Exceeded max backlog for %s:%d/%s, disconnecting\n", icecast->hostname, icecast->port, icecast->mountpoint);
                    icecast->backlog_exceeded_count++;
                }
                // reset connection
                log(LOG_WARNING, "Lost connection to %s:%d/%s\n", icecast->hostname, icecast->port, icecast->mountpoint);
                icecast->disconnect_count++;
                shout_close(icecast->shout);
                shout_free(icecast->shout);
                icecast->shout = NULL;
            } else if (icecast->send_scan_freq_tags && cur_scan_freq >= 0) {
                if (channel->freqlist[channel->freq_idx].label != NULL) {
                    icecast_metadata_submit(icecast->meta, channel->freqlist[channel->freq_idx].label);
                } else {
                    char description[32];
                    snprintf(description, sizeof(description), "%.3f MHz", channel->freqlist[channel->freq_idx].frequency / 1000000.0);
                    icecast_metadata_submit(icecast->meta, description);
                }
            } else if (icecast->send_tx_tags) {
                struct timeval now;
                gettimeofday(&now, NULL);
                std::string out_value;
                if (icecast_tx_tag_step(&icecast->tx_tag_state, tx_tag_or_idle(tx_tag, icecast->tx_tag_idle_text), now, shout_metadata_delay, &out_value)) {
                    icecast_metadata_submit(icecast->meta, out_value);
                }
            }
        } else if (channel->outputs[k].type == O_FILE || channel->outputs[k].type == O_RAWFILE) {
            file_data* fdata = (file_data*)(channel->outputs[k].data);

            if (take_file_error(&channel->outputs[k])) {
                log(LOG_WARNING, "Output disabled\n");
                channel->outputs[k].enabled = false;
                continue;
            }

            if (fdata->continuous == false && channel->axcindicate == NO_SIGNAL && channel->outputs[k].active == false) {
                close_if_necessary(&channel->outputs[k], false);
                continue;
            }

            // Before the encoder, so that a file with a gap is still valid
            if (!file_writer_accepts(BATCH_SEC)) {
                fdata->lost_batches++;
                if (fdata->split_on_transmission) {
                    // A gap in a transmission would not be visible. The audio after it goes to a new file.
                    close_file(&channel->outputs[k]);
                } else {
                    close_if_necessary(&channel->outputs[k], false);
                }
                channel->outputs[k].active = (channel->axcindicate != NO_SIGNAL);
                continue;
            }

            if (!output_file_ready(channel, &channel->outputs[k])) {
                log(LOG_WARNING, "Output disabled\n");
                channel->outputs[k].enabled = false;
                continue;
            };

            // encode mp3 bytes if O_FILE
            const auto& lame = channel->outputs[k].lame;
            const auto& lamebuf = channel->outputs[k].lamebuf;
            int mp3_bytes = 0;
            if (channel->outputs[k].type == O_FILE) {
                mp3_bytes = lame_encode_buffer_ieee_float(lame, channel->waveout, (channel->mode == MM_STEREO ? channel->waveout_r : NULL), WAVE_BATCH, lamebuf, LAMEBUF_SIZE);
                if (mp3_bytes < 0) {
                    log(LOG_WARNING, "lame_encode_buffer_ieee_float: %d\n", mp3_bytes);
                    channel->outputs[k].lame_encode_failure_count++;
                }

                if (mp3_bytes <= 0) {
                    continue;
                }
            }

            if (channel->outputs[k].type == O_FILE) {
                file_writer_write(fdata->recording, lamebuf, (size_t)mp3_bytes);
            } else {
                file_writer_write(fdata->recording, channel->iq_out, 2 * sizeof(float) * WAVE_BATCH);
            }
            channel->outputs[k].active = (channel->axcindicate != NO_SIGNAL);
            gettimeofday(&fdata->last_write_time, NULL);
        } else if (channel->outputs[k].type == O_MIXER) {
            mixer_data* mdata = (mixer_data*)(channel->outputs[k].data);
            mixer_put_samples(mdata->mixer, mdata->input, channel->waveout, channel->axcindicate != NO_SIGNAL, WAVE_BATCH);
        } else if (channel->outputs[k].type == O_MIXER_REMOTE) {
            // Called unconditionally every tick, not gated on squelch like O_UDP_STREAM's
            // `continuous` check - mirrors O_MIXER's own unconditional mixer_put_samples() call
            // above. This is load-bearing: the receiver's mixer_thread() silence-fills a slot
            // that misses its ~1/16s window, but only correctly distinguishes "sender alive,
            // channel quiet" from "sender/process gone" if packets keep arriving every tick.
            mixer_remote_send_data* rdata = (mixer_remote_send_data*)(channel->outputs[k].data);
            mixer_remote_send(rdata, channel->waveout, (size_t)WAVE_BATCH, channel->axcindicate != NO_SIGNAL);
#ifdef WITH_BROADCASTIFY_CALLS
        } else if (channel->outputs[k].type == O_BROADCASTIFY_CALLS) {
            broadcastify_calls_batch batch;
            batch.samples = channel->waveout;
            batch.len = WAVE_BATCH;
            batch.has_signal = channel->axcindicate != NO_SIGNAL;
            batch.frequency = channel->freqlist[channel->freq_idx].frequency;
            batch.highpass = channel->highpass;
            batch.lowpass = channel->lowpass;
            broadcastify_calls_process((broadcastify_calls_data*)channel->outputs[k].data, batch);
#endif /* WITH_BROADCASTIFY_CALLS */
        } else if (channel->outputs[k].type == O_UDP_STREAM) {
            udp_stream_data* sdata = (udp_stream_data*)channel->outputs[k].data;

            if (sdata->continuous == false && channel->axcindicate == NO_SIGNAL) {
                continue;
            }

            if (channel->mode == MM_MONO) {
                udp_stream_write(sdata, channel->waveout, (size_t)WAVE_BATCH);
            } else {
                udp_stream_write(sdata, channel->waveout, channel->waveout_r, (size_t)WAVE_BATCH);
            }

#ifdef WITH_PULSEAUDIO
        } else if (channel->outputs[k].type == O_PULSE) {
            pulse_data* pdata = (pulse_data*)(channel->outputs[k].data);
            if (pdata->continuous == false && channel->axcindicate == NO_SIGNAL)
                continue;

            pulse_write_stream(pdata, channel->mode, channel->waveout, channel->waveout_r, (size_t)WAVE_BATCH * sizeof(float));
#endif /* WITH_PULSEAUDIO */
        }
    }
}

void disable_channel_outputs(channel_t* channel, bool permanent) {
    for (int k = 0; k < channel->output_count; k++) {
        output_t* output = channel->outputs + k;
        output->enabled = false;
        if (output->type == O_ICECAST) {
            icecast_data* icecast = (icecast_data*)(channel->outputs[k].data);
            if (icecast->shout == NULL)
                continue;
            log(LOG_WARNING, "Closing connection to %s:%d/%s\n", icecast->hostname, icecast->port, icecast->mountpoint);
            shout_close(icecast->shout);
            shout_free(icecast->shout);
            icecast->shout = NULL;
        } else if (output->type == O_FILE || output->type == O_RAWFILE) {
            close_file(&channel->outputs[k]);
        } else if (output->type == O_MIXER) {
            mixer_data* mdata = (mixer_data*)(output->data);
            mixer_disable_input(mdata->mixer, mdata->input, permanent);
        } else if (output->type == O_MIXER_REMOTE) {
            mixer_remote_send_data* rdata = (mixer_remote_send_data*)(output->data);
            mixer_remote_send_shutdown(rdata);
#ifdef WITH_BROADCASTIFY_CALLS
        } else if (output->type == O_BROADCASTIFY_CALLS) {
            broadcastify_calls_close((broadcastify_calls_data*)output->data);
#endif /* WITH_BROADCASTIFY_CALLS */
        } else if (output->type == O_UDP_STREAM) {
            udp_stream_data* sdata = (udp_stream_data*)output->data;
            udp_stream_shutdown(sdata);
#ifdef WITH_PULSEAUDIO
        } else if (output->type == O_PULSE) {
            pulse_data* pdata = (pulse_data*)(output->data);
            pulse_shutdown(pdata);
#endif /* WITH_PULSEAUDIO */
        }
    }
}

void disable_device_outputs(device_t* dev) {
    log(LOG_INFO, "Disabling device outputs\n");
    for (int j = 0; j < dev->channel_count; j++) {
        disable_channel_outputs(dev->channels + j);
    }
}

static void print_channel_metric(FILE* f, char const* name, float freq, char* label) {
    fprintf(f, "%s{freq=\"%.3f\"", name, freq / 1000000.0);
    if (label != NULL) {
        fprintf(f, ",label=\"%s\"", label);
    }
    fprintf(f, "}");
}

static void output_channel_noise_levels(FILE* f) {
    fprintf(f,
            "# HELP channel_noise_level Raw squelch noise_level.\n"
            "# TYPE channel_noise_level gauge\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_noise_level", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%.3f\n", channel->freqlist[k].squelch.noise_level());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_dbfs_noise_levels(FILE* f) {
    fprintf(f,
            "# HELP channel_dbfs_noise_level Squelch noise_level as dBFS.\n"
            "# TYPE channel_dbfs_noise_level gauge\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_dbfs_noise_level", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%.3f\n", level_to_dBFS(channel->freqlist[k].squelch.noise_level()));
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_signal_levels(FILE* f) {
    fprintf(f,
            "# HELP channel_signal_level Raw squelch signal_level.\n"
            "# TYPE channel_signal_level gauge\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_signal_level", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%.3f\n", channel->freqlist[k].squelch.signal_level());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_dbfs_signal_levels(FILE* f) {
    fprintf(f,
            "# HELP channel_dbfs_signal_level Squelch signal_level as dBFS.\n"
            "# TYPE channel_dbfs_signal_level gauge\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_dbfs_signal_level", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%.3f\n", level_to_dBFS(channel->freqlist[k].squelch.signal_level()));
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_squelch_levels(FILE* f) {
    fprintf(f,
            "# HELP channel_squelch_level Squelch squelch_level.\n"
            "# TYPE channel_squelch_level gauge\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_squelch_level", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%.3f\n", channel->freqlist[k].squelch.squelch_level());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_squelch_counter(FILE* f) {
    fprintf(f,
            "# HELP channel_squelch_counter Squelch open_count.\n"
            "# TYPE channel_squelch_counter counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_squelch_counter", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%zu\n", channel->freqlist[k].squelch.open_count());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_flappy_counter(FILE* f) {
    fprintf(f,
            "# HELP channel_flappy_counter Squelch flappy_count.\n"
            "# TYPE channel_flappy_counter counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_flappy_counter", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%zu\n", channel->freqlist[k].squelch.flappy_count());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_ctcss_counter(FILE* f) {
    fprintf(f,
            "# HELP channel_ctcss_counter count of windows with CTCSS detected.\n"
            "# TYPE channel_ctcss_counter counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_ctcss_counter", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%zu\n", channel->freqlist[k].squelch.ctcss_count());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_no_ctcss_counter(FILE* f) {
    fprintf(f,
            "# HELP channel_no_ctcss_counter count of windows without CTCSS detected.\n"
            "# TYPE channel_no_ctcss_counter counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_no_ctcss_counter", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%zu\n", channel->freqlist[k].squelch.no_ctcss_count());
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_activity_counters(FILE* f) {
    fprintf(f,
            "# HELP channel_activity_counter Loops of output_thread with frequency active.\n"
            "# TYPE channel_activity_counter counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_activity_counter", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%zu\n", channel->freqlist[k].active_counter);
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_freq_offsets(FILE* f) {
    fprintf(f,
            "# HELP channel_freq_offset_hz Smoothed carrier offset from the configured frequency, measured while "
            "squelch is open. Absent for a frequency that hasn't had a transmission yet.\n"
            "# TYPE channel_freq_offset_hz gauge\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                freq_t& fparms = channel->freqlist[k];
                if (fparms.freq_offset_updates.load(std::memory_order_acquire) == 0) {
                    continue;
                }
                print_channel_metric(f, "channel_freq_offset_hz", fparms.frequency, fparms.label);
                fprintf(f, "\t%.1f\n", fparms.freq_offset_hz.load(std::memory_order_relaxed));
            }
        }
    }
    fprintf(f, "\n");
}

static void output_channel_split_tx_dropped_counters(FILE* f) {
    fprintf(f,
            "# HELP channel_split_tx_dropped_counter Transmissions dropped for being shorter than split_tx_drop_shorter_than.\n"
            "# TYPE channel_split_tx_dropped_counter counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->freq_count; k++) {
                print_channel_metric(f, "channel_split_tx_dropped_counter", channel->freqlist[k].frequency, channel->freqlist[k].label);
                fprintf(f, "\t%zu\n", channel->freqlist[k].split_tx_dropped_count);
            }
        }
    }
    fprintf(f, "\n");
}

static void output_device_peak_levels(FILE* f) {
    fprintf(f,
            "# HELP device_peak_dbfs Largest I/Q sample magnitude over the last ~1 s, relative to the ADC's full "
            "scale. 0 means the ADC is clipping; its negation is the headroom left before it does.\n"
            "# TYPE device_peak_dbfs gauge\n");

    for (int i = 0; i < device_count; i++) {
        input_t* input = devices[i].input;
        if (!input->peak_valid.load(std::memory_order_acquire)) {
            continue;
        }
        float const peak = input->peak_level.load(std::memory_order_relaxed);
        fprintf(f, "device_peak_dbfs{device=\"%d\"}\t%.2f\n", i, peak > 0.0f ? 20.0f * log10f(peak) : -200.0f);
    }
    fprintf(f, "\n");
}

static void output_device_clipped_samples(FILE* f) {
    fprintf(f,
            "# HELP device_clipped_sample_count Number of I/Q samples where either component hit the ADC's full-scale "
            "limit. A climbing count means the gain is too high for the strongest signal in the passband.\n"
            "# TYPE device_clipped_sample_count counter\n");

    for (int i = 0; i < device_count; i++) {
        fprintf(f, "device_clipped_sample_count{device=\"%d\"}\t%zu\n", i, devices[i].input->clipped_count.load(std::memory_order_relaxed));
    }
    fprintf(f, "\n");
}

static void output_device_buffer_overflows(FILE* f) {
    fprintf(f,
            "# HELP buffer_overflow_count Number of times a device's buffer has overflowed.\n"
            "# TYPE buffer_overflow_count counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        fprintf(f, "buffer_overflow_count{device=\"%d\"}\t%zu\n", i, dev->input->overflow_count);
    }
    fprintf(f, "\n");
}

static void output_device_buffer_underruns(FILE* f) {
    fprintf(f,
            "# HELP buffer_underrun_count Number of times a device's demod loop found insufficient input "
            "data to process a batch. Expected to increment frequently under healthy load, since the demod "
            "thread normally waits on new samples between batches; a low/flat value alongside a climbing "
            "buffer_overflow_count for the same device indicates the demod thread is CPU-saturated rather "
            "than waiting on input.\n"
            "# TYPE buffer_underrun_count counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        fprintf(f, "buffer_underrun_count{device=\"%d\"}\t%zu\n", i, dev->input->underrun_count);
    }
    fprintf(f, "\n");
}

static void output_device_centerfreq_retune_failures(FILE* f) {
    fprintf(f,
            "# HELP centerfreq_retune_failure_count Number of times a live centerfreq retune (dynamic_reload "
            "control socket, or R_SCAN's automatic frequency-hopping) failed at the hardware level. Does not "
            "indicate the device stopped running - only that this specific retune attempt did not take effect.\n"
            "# TYPE centerfreq_retune_failure_count counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        fprintf(f, "centerfreq_retune_failure_count{device=\"%d\"}\t%zu\n", i, dev->input->centerfreq_retune_failure_count);
    }
    fprintf(f, "\n");
}

static void output_device_auto_ppm(FILE* f) {
    bool any = false;
    for (int i = 0; i < device_count; i++) {
        any = any || devices[i].auto_ppm != NULL;
    }
    if (!any) {
        return;
    }
    std::string correction, residual, adjustments;
    char line[128];
    for (int i = 0; i < device_count; i++) {
        AutoPpmMetrics m;
        if (!auto_ppm_metrics(devices + i, &m)) {
            continue;
        }
        input_t* input = devices[i].input;
        input_settings_t settings;
        bool have_settings = false;
        {
            std::lock_guard<std::recursive_mutex> control(input_control_mutex());
            have_settings = input->get_settings(input, &settings) == 0;
        }
        if (have_settings) {
            snprintf(line, sizeof(line), "device_ppm_correction{device=\"%d\"}\t%g\n", i, settings.correction);
            correction += line;
        }
        if (m.residual_valid) {
            snprintf(line, sizeof(line), "device_auto_ppm_residual_ppm{device=\"%d\"}\t%.2f\n", i, m.residual_ppm);
            residual += line;
        }
        snprintf(line, sizeof(line), "device_auto_ppm_adjustment_count{device=\"%d\"}\t%llu\n", i, (unsigned long long)m.adjustments);
        adjustments += line;
    }
    fprintf(f,
            "# HELP device_ppm_correction Frequency correction currently applied to the tuner, in ppm. Only reported for "
            "devices with auto_ppm configured.\n"
            "# TYPE device_ppm_correction gauge\n%s\n",
            correction.c_str());
    fprintf(f,
            "# HELP device_auto_ppm_residual_ppm Correction auto_ppm still estimates is needed on top of the current one, "
            "from the median of the channels' carrier offsets. Absent until enough transmissions have been measured.\n"
            "# TYPE device_auto_ppm_residual_ppm gauge\n%s\n",
            residual.c_str());
    fprintf(f,
            "# HELP device_auto_ppm_adjustment_count Number of times auto_ppm has changed the device's correction.\n"
            "# TYPE device_auto_ppm_adjustment_count counter\n%s\n",
            adjustments.c_str());
}

static void output_process_cpu_seconds(FILE* f) {
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) {
        return;
    }

    fprintf(f,
            "# HELP process_cpu_seconds_total Total user and system CPU time spent by this process, in seconds.\n"
            "# TYPE process_cpu_seconds_total counter\n"
            "process_cpu_seconds_total\t%.6f\n\n",
            rusage_cpu_seconds(ru));
}

static void output_output_overruns(FILE* f) {
    fprintf(f,
            "# HELP output_overrun_count Number of times a device or mixer output has overrun.\n"
            "# TYPE output_overrun_count counter\n");

    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        fprintf(f, "output_overrun_count{device=\"%d\"}\t%zu\n", i, dev->output_overrun_count);
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        fprintf(f, "output_overrun_count{mixer=\"%d\"}\t%zu\n", i, mixer->output_overrun_count);
    }
    fprintf(f, "\n");
}

static void output_input_overruns(FILE* f) {
    if (mixer_count == 0) {
        return;
    }

    fprintf(f,
            "# HELP input_overrun_count Number of times mixer input has overrun.\n"
            "# TYPE input_overrun_count counter\n");

    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int j = 0; j < mixer->input_count; j++) {
            mixinput_t* input = mixer->inputs + j;
            fprintf(f, "input_overrun_count{mixer=\"%d\",input=\"%d\"}\t%zu\n", i, j, input->input_overrun_count);
        }
    }
    fprintf(f, "\n");
}

static void output_icecast_health(FILE* f) {
    fprintf(f,
            "# HELP icecast_disconnect_count Number of times an icecast output lost its connection "
            "(network error, exceeded send backlog, or the owning device failing) and had to be "
            "reconnected by output_check_thread.\n"
            "# TYPE icecast_disconnect_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_ICECAST)
                    continue;
                icecast_data* icecast = (icecast_data*)channel->outputs[k].data;
                fprintf(f, "icecast_disconnect_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, icecast->disconnect_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_ICECAST)
                continue;
            icecast_data* icecast = (icecast_data*)mixer->channel.outputs[k].data;
            fprintf(f, "icecast_disconnect_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, icecast->disconnect_count);
        }
    }
    fprintf(f, "\n");

    fprintf(f,
            "# HELP icecast_backlog_exceeded_count Number of times an icecast output's send queue exceeded "
            "MAX_SHOUT_QUEUELEN, forcing a disconnect. A subset of icecast_disconnect_count - specifically "
            "the case where the local encode rate outpaced what Icecast could drain, rather than a network-level error.\n"
            "# TYPE icecast_backlog_exceeded_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_ICECAST)
                    continue;
                icecast_data* icecast = (icecast_data*)channel->outputs[k].data;
                fprintf(f, "icecast_backlog_exceeded_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, icecast->backlog_exceeded_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_ICECAST)
                continue;
            icecast_data* icecast = (icecast_data*)mixer->channel.outputs[k].data;
            fprintf(f, "icecast_backlog_exceeded_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, icecast->backlog_exceeded_count);
        }
    }
    fprintf(f, "\n");

    // Counted by the metadata worker. Outputs without send_tx_tags/send_scan_freq_tags report 0.
    struct MetaCounter {
        const char* name;
        const char* help;
        std::atomic<size_t> IcecastMetaTarget::* field;
    };
    const MetaCounter meta_counters[] = {
        {"icecast_tx_tag_update_count",
         "Number of times a send_tx_tags or send_scan_freq_tags metadata update (on-air label set on transmission start, cleared on transmission end) was successfully applied.",
         &IcecastMetaTarget::update_count},
        {"icecast_metadata_failure_count", "Number of metadata updates the Icecast server didn't accept, or that failed to reach it.", &IcecastMetaTarget::failure_count},
        {"icecast_metadata_superseded_count", "Number of metadata updates replaced by a newer one before they were sent.", &IcecastMetaTarget::superseded_count},
    };
    for (const MetaCounter& c : meta_counters) {
        fprintf(f, "# HELP %s %s\n# TYPE %s counter\n", c.name, c.help, c.name);
        for (int i = 0; i < device_count; i++) {
            device_t* dev = devices + i;
            for (int j = 0; j < dev->channel_count; j++) {
                channel_t* channel = dev->channels + j;
                for (int k = 0; k < channel->output_count; k++) {
                    if (channel->outputs[k].type != O_ICECAST)
                        continue;
                    icecast_data* icecast = (icecast_data*)channel->outputs[k].data;
                    fprintf(f, "%s{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", c.name, i, j, k, icecast->meta ? ((*icecast->meta).*c.field).load() : (size_t)0);
                }
            }
        }
        for (int i = 0; i < mixer_count; i++) {
            mixer_t* mixer = mixers + i;
            for (int k = 0; k < mixer->channel.output_count; k++) {
                if (mixer->channel.outputs[k].type != O_ICECAST)
                    continue;
                icecast_data* icecast = (icecast_data*)mixer->channel.outputs[k].data;
                fprintf(f, "%s{mixer=\"%d\",output=\"%d\"}\t%zu\n", c.name, i, k, icecast->meta ? ((*icecast->meta).*c.field).load() : (size_t)0);
            }
        }
        fprintf(f, "\n");
    }
}

static void output_lame_encode_failures(FILE* f) {
    fprintf(f,
            "# HELP lame_encode_failure_count Number of times lame_encode_buffer_ieee_float() returned an "
            "error for this output. Only emitted for outputs that actually encode mp3 (icecast, file).\n"
            "# TYPE lame_encode_failure_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (!channel->outputs[k].has_mp3_output)
                    continue;
                fprintf(f, "lame_encode_failure_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, channel->outputs[k].lame_encode_failure_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (!mixer->channel.outputs[k].has_mp3_output)
                continue;
            fprintf(f, "lame_encode_failure_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, mixer->channel.outputs[k].lame_encode_failure_count);
        }
    }
    fprintf(f, "\n");
}

static void output_slow_counts(FILE* f) {
    fprintf(f,
            "# HELP output_slow_count Number of times an output held the output thread for 100 ms or longer. "
            "The log says what it waited for. Audio is lost if the output thread is held for 125 ms.\n"
            "# TYPE output_slow_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                fprintf(f, "output_slow_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, channel->outputs[k].slow_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        channel_t* channel = &mixers[i].channel;
        for (int k = 0; k < channel->output_count; k++) {
            fprintf(f, "output_slow_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, channel->outputs[k].slow_count);
        }
    }
    fprintf(f, "\n");
}

static void output_file_write_failures(FILE* f) {
    fprintf(f,
            "# HELP file_write_failure_count Number of times fwrite() on a file/rawfile output came up "
            "short (disk full, I/O error). The output is disabled when this happens, so a healthy instance "
            "should see this stay at 0.\n"
            "# TYPE file_write_failure_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_FILE && channel->outputs[k].type != O_RAWFILE)
                    continue;
                file_data* fdata = (file_data*)channel->outputs[k].data;
                fprintf(f, "file_write_failure_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, fdata->write_failure_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_FILE && mixer->channel.outputs[k].type != O_RAWFILE)
                continue;
            file_data* fdata = (file_data*)mixer->channel.outputs[k].data;
            fprintf(f, "file_write_failure_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, fdata->write_failure_count);
        }
    }
    fprintf(f, "\n");
}

static void output_file_queue(FILE* f) {
    fprintf(f,
            "# HELP file_queue_bytes Audio and jobs that wait for the storage, for all file and rawfile outputs.\n"
            "# TYPE file_queue_bytes gauge\n"
            "file_queue_bytes\t%zu\n\n",
            file_writer_queue_bytes());
    fprintf(f,
            "# HELP file_storage_slow_count Number of file operations that took 100 ms or longer. The log says which. "
            "No audio is lost unless file_lost_audio_seconds increases.\n"
            "# TYPE file_storage_slow_count counter\n"
            "file_storage_slow_count\t%zu\n\n",
            file_storage_slow_count.load());
    fprintf(f,
            "# HELP file_lost_audio_seconds Audio that this output did not record because the file queue was full.\n"
            "# TYPE file_lost_audio_seconds counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_FILE && channel->outputs[k].type != O_RAWFILE)
                    continue;
                fprintf(f, "file_lost_audio_seconds{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%.3f\n", i, j, k, ((file_data*)channel->outputs[k].data)->lost_batches * BATCH_SEC);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        channel_t* channel = &mixers[i].channel;
        for (int k = 0; k < channel->output_count; k++) {
            if (channel->outputs[k].type != O_FILE && channel->outputs[k].type != O_RAWFILE)
                continue;
            fprintf(f, "file_lost_audio_seconds{mixer=\"%d\",output=\"%d\"}\t%.3f\n", i, k, ((file_data*)channel->outputs[k].data)->lost_batches * BATCH_SEC);
        }
    }
    fprintf(f, "\n");
}

static void output_udp_stream_drops(FILE* f) {
    fprintf(f,
            "# HELP udp_stream_dropped_packet_count Number of packets dropped by udp_stream's bounds "
            "checks (a mismatch between the computed length and the pre-sized send buffer).\n"
            "# TYPE udp_stream_dropped_packet_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_UDP_STREAM)
                    continue;
                udp_stream_data* sdata = (udp_stream_data*)channel->outputs[k].data;
                fprintf(f, "udp_stream_dropped_packet_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, sdata->dropped_packet_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_UDP_STREAM)
                continue;
            udp_stream_data* sdata = (udp_stream_data*)mixer->channel.outputs[k].data;
            fprintf(f, "udp_stream_dropped_packet_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, sdata->dropped_packet_count);
        }
    }
    fprintf(f, "\n");
}

static void output_mixer_remote_send_drops(FILE* f) {
    fprintf(f,
            "# HELP mixer_remote_dropped_packet_count Number of packets dropped by a mixer_remote "
            "output's bounds check or the underlying sendto() call (e.g. because the receiving "
            "instance isn't listening yet).\n"
            "# TYPE mixer_remote_dropped_packet_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_MIXER_REMOTE)
                    continue;
                mixer_remote_send_data* rdata = (mixer_remote_send_data*)channel->outputs[k].data;
                fprintf(f, "mixer_remote_dropped_packet_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, rdata->dropped_packet_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_MIXER_REMOTE)
                continue;
            mixer_remote_send_data* rdata = (mixer_remote_send_data*)mixer->channel.outputs[k].data;
            fprintf(f, "mixer_remote_dropped_packet_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, rdata->dropped_packet_count);
        }
    }
    fprintf(f, "\n");
}

static void output_mixer_remote_recv_health(FILE* f) {
    fprintf(f,
            "# HELP mixer_remote_last_packet_time_seconds Unix timestamp of the last packet "
            "received for a remote_inputs route (0 = never). Lets an operator tell a quiet-but-"
            "alive sender apart from one whose process is gone entirely.\n"
            "# TYPE mixer_remote_last_packet_time_seconds gauge\n");
    for (mixer_remote_listener_t* listener : mixer_remote_listeners) {
        for (const mixer_remote_route_t& route : listener->routes) {
            fprintf(f, "mixer_remote_last_packet_time_seconds{listen_path=\"%s\",stream_id=\"%u\"}\t%ld\n", listener->listen_path.c_str(), route.stream_id, (long)route.last_packet_time);
        }
    }
    fprintf(f, "\n");

    fprintf(f,
            "# HELP mixer_remote_route_failure_count Per-remote_inputs-route packet failures: "
            "rate/sample_count mismatches, malformed payloads, out-of-order/duplicate "
            "sequence numbers, and sender restarts.\n"
            "# TYPE mixer_remote_route_failure_count counter\n");
    for (mixer_remote_listener_t* listener : mixer_remote_listeners) {
        for (const mixer_remote_route_t& route : listener->routes) {
            fprintf(f, "mixer_remote_route_failure_count{listen_path=\"%s\",stream_id=\"%u\",reason=\"rate_mismatch\"}\t%zu\n", listener->listen_path.c_str(), route.stream_id,
                    route.rate_mismatch_count);
            fprintf(f, "mixer_remote_route_failure_count{listen_path=\"%s\",stream_id=\"%u\",reason=\"sample_count_mismatch\"}\t%zu\n", listener->listen_path.c_str(), route.stream_id,
                    route.sample_count_mismatch_count);
            fprintf(f, "mixer_remote_route_failure_count{listen_path=\"%s\",stream_id=\"%u\",reason=\"malformed_payload\"}\t%zu\n", listener->listen_path.c_str(), route.stream_id,
                    route.malformed_payload_count);
            fprintf(f, "mixer_remote_route_failure_count{listen_path=\"%s\",stream_id=\"%u\",reason=\"seq_gap\"}\t%zu\n", listener->listen_path.c_str(), route.stream_id, route.seq_gap_count);
            fprintf(f, "mixer_remote_route_failure_count{listen_path=\"%s\",stream_id=\"%u\",reason=\"seq_reorder_or_duplicate\"}\t%zu\n", listener->listen_path.c_str(), route.stream_id,
                    route.seq_reorder_or_duplicate_count);
            fprintf(f, "mixer_remote_route_failure_count{listen_path=\"%s\",stream_id=\"%u\",reason=\"seq_restart\"}\t%zu\n", listener->listen_path.c_str(), route.stream_id, route.seq_restart_count);
        }
    }
    fprintf(f, "\n");

    fprintf(f,
            "# HELP mixer_remote_listener_failure_count Per-listener packet failures that "
            "couldn't be attributed to a specific route: rejected sender UID, or a header that "
            "couldn't be trusted enough to even identify a stream_id.\n"
            "# TYPE mixer_remote_listener_failure_count counter\n");
    for (mixer_remote_listener_t* listener : mixer_remote_listeners) {
        fprintf(f, "mixer_remote_listener_failure_count{listen_path=\"%s\",reason=\"rejected_uid\"}\t%zu\n", listener->listen_path.c_str(), listener->rejected_uid_count);
        fprintf(f, "mixer_remote_listener_failure_count{listen_path=\"%s\",reason=\"malformed_header\"}\t%zu\n", listener->listen_path.c_str(), listener->malformed_header_count);
        fprintf(f, "mixer_remote_listener_failure_count{listen_path=\"%s\",reason=\"unknown_stream\"}\t%zu\n", listener->listen_path.c_str(), listener->unknown_stream_count);
    }
    fprintf(f, "\n");
}

#ifdef WITH_PULSEAUDIO
static void output_pulse_health(FILE* f) {
    fprintf(f,
            "# HELP pulse_underflow_count Number of times a PulseAudio output stream underflowed "
            "(server drained the buffer faster than we fed it - normal on squelch closing).\n"
            "# TYPE pulse_underflow_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_PULSE)
                    continue;
                pulse_data* pdata = (pulse_data*)channel->outputs[k].data;
                fprintf(f, "pulse_underflow_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, pdata->underflow_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_PULSE)
                continue;
            pulse_data* pdata = (pulse_data*)mixer->channel.outputs[k].data;
            fprintf(f, "pulse_underflow_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, pdata->underflow_count);
        }
    }
    fprintf(f, "\n");

    fprintf(f,
            "# HELP pulse_overflow_count Number of times a PulseAudio output stream overflowed "
            "(we fed data faster than the server drained it).\n"
            "# TYPE pulse_overflow_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_PULSE)
                    continue;
                pulse_data* pdata = (pulse_data*)channel->outputs[k].data;
                fprintf(f, "pulse_overflow_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, pdata->overflow_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_PULSE)
                continue;
            pulse_data* pdata = (pulse_data*)mixer->channel.outputs[k].data;
            fprintf(f, "pulse_overflow_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, pdata->overflow_count);
        }
    }
    fprintf(f, "\n");

    fprintf(f,
            "# HELP pulse_disconnect_count Number of times a PulseAudio output stream's write path "
            "(latency check or pa_stream_write()) forced a disconnect.\n"
            "# TYPE pulse_disconnect_count counter\n");
    for (int i = 0; i < device_count; i++) {
        device_t* dev = devices + i;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = dev->channels + j;
            for (int k = 0; k < channel->output_count; k++) {
                if (channel->outputs[k].type != O_PULSE)
                    continue;
                pulse_data* pdata = (pulse_data*)channel->outputs[k].data;
                fprintf(f, "pulse_disconnect_count{device=\"%d\",channel=\"%d\",output=\"%d\"}\t%zu\n", i, j, k, pdata->disconnect_count);
            }
        }
    }
    for (int i = 0; i < mixer_count; i++) {
        mixer_t* mixer = mixers + i;
        for (int k = 0; k < mixer->channel.output_count; k++) {
            if (mixer->channel.outputs[k].type != O_PULSE)
                continue;
            pulse_data* pdata = (pulse_data*)mixer->channel.outputs[k].data;
            fprintf(f, "pulse_disconnect_count{mixer=\"%d\",output=\"%d\"}\t%zu\n", i, k, pdata->disconnect_count);
        }
    }
    fprintf(f, "\n");
}
#endif /* WITH_PULSEAUDIO */

#ifdef WITH_RDIO_SCANNER
static void output_rdio_scanner_health(FILE* f) {
    fprintf(f,
            "# HELP rdio_scanner_queue_drop_count Number of completed transmissions dropped because the "
            "shared upload queue (rdio_scanner_queue_depth) was full. Process-wide: every rdio_scanner-"
            "configured output shares one upload queue and worker thread.\n"
            "# TYPE rdio_scanner_queue_drop_count counter\n"
            "rdio_scanner_queue_drop_count\t%zu\n\n",
            rdio_scanner_queue_drop_count.load());

    fprintf(f,
            "# HELP rdio_scanner_upload_failure_count Number of uploads that failed after exhausting "
            "max_retries. Process-wide, same reason as rdio_scanner_queue_drop_count.\n"
            "# TYPE rdio_scanner_upload_failure_count counter\n"
            "rdio_scanner_upload_failure_count\t%zu\n\n",
            rdio_scanner_upload_failure_count.load());
}
#endif /* WITH_RDIO_SCANNER */

#ifdef WITH_BROADCASTIFY_CALLS
static void output_broadcastify_calls_health(FILE* f) {
    const broadcastify_calls_counters& stats = broadcastify_calls_stats;
    const struct {
        const char* name;
        const char* help;
        const std::atomic<size_t>& value;
    } counters[] = {
        {"broadcastify_calls_uploaded_count", "Calls registered with Broadcastify Calls whose audio was sent.", stats.uploaded},
        {"broadcastify_calls_duplicate_count", "Calls that Broadcastify already had. Not an error.", stats.duplicate},
        {"broadcastify_calls_rejected_count", "Calls that Broadcastify refused, or that were not sent because it refused the system or slot before.", stats.rejected},
        {"broadcastify_calls_late_count", "Calls outside the 15 s time window. Check the clock (NTP) and the network.", stats.late},
        {"broadcastify_calls_queue_drop_count", "Calls dropped because an upload queue was full.", stats.queue_drop},
        {"broadcastify_calls_register_failure_count", "Calls that could not be registered: no answer or an unknown answer.", stats.register_failure},
        {"broadcastify_calls_audio_failure_count", "Registered calls whose audio could not be sent.", stats.audio_failure},
    };
    for (const auto& counter : counters) {
        fprintf(f, "# HELP %s %s\n# TYPE %s counter\n%s\t%zu\n\n", counter.name, counter.help, counter.name, counter.name, counter.value.load());
    }
}
#endif /* WITH_BROADCASTIFY_CALLS */

// The text is built in memory first. Reading channel and device state then takes a bounded
// time, which the grace period of reclaim_pending_channel_frees() (live_reconfig.cpp) relies on.
// Only the file write afterwards can block, e.g. for the ~12 s a nightly VM backup freezes the
// filesystem.
static void write_stats_file() {
    char* text = NULL;
    size_t text_len = 0;
    FILE* file = open_memstream(&text, &text_len);
    if (!file) {
        log(LOG_WARNING, "Cannot build stats (%s)\n", strerror(errno));
        return;
    }

    output_channel_activity_counters(file);
    output_channel_freq_offsets(file);
    output_channel_noise_levels(file);
    output_channel_dbfs_noise_levels(file);
    output_channel_signal_levels(file);
    output_channel_dbfs_signal_levels(file);
    output_channel_squelch_counter(file);
    output_channel_squelch_levels(file);
    output_channel_flappy_counter(file);
    output_channel_ctcss_counter(file);
    output_channel_no_ctcss_counter(file);
    output_channel_split_tx_dropped_counters(file);
    output_device_buffer_overflows(file);
    output_device_buffer_underruns(file);
    output_device_centerfreq_retune_failures(file);
    output_device_auto_ppm(file);
    output_device_peak_levels(file);
    output_device_clipped_samples(file);
    output_output_overruns(file);
    output_input_overruns(file);
    output_process_cpu_seconds(file);
    output_icecast_health(file);
    output_lame_encode_failures(file);
    output_slow_counts(file);
    output_file_write_failures(file);
    output_file_queue(file);
    output_udp_stream_drops(file);
    output_mixer_remote_send_drops(file);
    output_mixer_remote_recv_health(file);
#ifdef WITH_PULSEAUDIO
    output_pulse_health(file);
#endif /* WITH_PULSEAUDIO */
#ifdef WITH_RDIO_SCANNER
    output_rdio_scanner_health(file);
#endif /* WITH_RDIO_SCANNER */
#ifdef WITH_BROADCASTIFY_CALLS
    output_broadcastify_calls_health(file);
#endif /* WITH_BROADCASTIFY_CALLS */

    if (fclose(file) != 0) {
        free(text);
        return;
    }
    FILE* out = fopen(stats_filepath, "w");
    if (!out) {
        log(LOG_WARNING, "Cannot open output file %s (%s)\n", stats_filepath, strerror(errno));
    } else {
        fwrite(text, 1, text_len, out);
        fclose(out);
    }
    free(text);
}

// The stats file used to be written from the output thread, so a slow write stalled every
// output on the instance (prod, 2026-11-05: ~12 s of audio lost on all 12 instances during the
// backup's filesystem freeze). It now has a thread of its own.
namespace {
std::mutex stats_mutex;
std::condition_variable stats_cv;
bool stats_stop = false;
std::thread stats_worker;

void stats_thread_main() {
    using clock = std::chrono::steady_clock;
    auto const interval = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(stats_update_interval));
    std::unique_lock<std::mutex> lock(stats_mutex);
    while (!stats_stop) {
        auto const next = clock::now() + interval;
        lock.unlock();
        write_stats_file();
        lock.lock();
        stats_cv.wait_until(lock, next, [] { return stats_stop; });
    }
}
}  // namespace

void stats_writer_start() {
    if (stats_filepath) {
        stats_worker = std::thread(stats_thread_main);
    }
}

void stats_writer_shutdown() {
    if (!stats_worker.joinable()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(stats_mutex);
        stats_stop = true;
    }
    stats_cv.notify_all();
    stats_worker.join();
    // Final write, after the output threads have flushed, so the counters cover all output.
    write_stats_file();
}

// send_tx_tags content for a device channel: on-air label (or frequency fallback) while
// squelch is open, "" otherwise.
static std::string channel_tx_tag(channel_t* channel) {
    freq_t& fparms = channel->freqlist[channel->freq_idx];
    return compute_tx_tag_content(channel->axcindicate != NO_SIGNAL, fparms.label, fparms.frequency);
}

// send_tx_tags content for a mixer channel: the label of whichever configured input is
// currently talking (mixer_select_active_tag_input()'s lowest-index-wins tie-break), or ""
// if none are.
static std::string mixer_tx_tag(mixer_t* mixer) {
    int idx = mixer_select_active_tag_input(mixer->inputs, mixer->input_count);
    if (idx < 0) {
        return compute_tx_tag_content(false, NULL, 0);
    }
    mixinput_t& input = mixer->inputs[idx];
    if (input.source_device_idx < 0 || input.source_channel_idx < 0) {
        // Always true for a remote_inputs-connected slot (there is no local channel to look
        // up) - fall back to its configured remote_label, if any. compute_tx_tag_content()
        // ignores frequency_hz whenever label is non-NULL, so passing 0 here is harmless; a
        // remote source's frequency isn't known on this side anyway.
        if (input.remote_label != NULL) {
            return compute_tx_tag_content(true, input.remote_label, 0);
        }
        return compute_tx_tag_content(false, NULL, 0);
    }
    channel_t& src = devices[input.source_device_idx].channels[input.source_channel_idx];
    freq_t& fparms = src.freqlist[src.freq_idx];
    return compute_tx_tag_content(true, fparms.label, fparms.frequency);
}

void* output_thread(void* param) {
    assert(param != NULL);
    output_params_t* output_param = (output_params_t*)param;
    struct freq_tag tag;
    struct timeval tv;
    int new_freq = -1;

    debug_print("Starting output thread, devices %d:%d, mixers %d:%d, signal %p\n", output_param->device_start, output_param->device_end, output_param->mixer_start, output_param->mixer_end,
                output_param->mp3_signal);

#ifdef DEBUG
    timeval ts, te;
    gettimeofday(&ts, NULL);
#endif /* DEBUG */
    while (!do_exit) {
        output_param->mp3_signal->wait();
        PassTimer pass_timer;
        for (int i = output_param->mixer_start; i < output_param->mixer_end; i++) {
            // Consume any pending dynamic_reload enable/disable request before the enabled
            // check below - this thread owns mixers[i]'s outputs, so applying the change here
            // (rather than directly on the control socket thread) is what keeps it from racing
            // this same thread's concurrent process_outputs() calls on the same output_t structs.
            int pending = mixers[i].pending_enable_request.exchange(-1, std::memory_order_acq_rel);
            if (pending == 1) {
                mixer_enable(&mixers[i]);
            } else if (pending == 0) {
                mixer_disable(&mixers[i]);
            }
            if (mixers[i].enabled == false)
                continue;
            channel_t* channel = &mixers[i].channel;
            if (channel->state == CH_READY) {
                process_outputs(channel, -1, mixer_tx_tag(&mixers[i]));
                channel->state = CH_DIRTY;
            }
        }
#ifdef DEBUG
        gettimeofday(&te, NULL);
        debug_bulk_print("mixeroutput: %lu.%lu %lu\n", te.tv_sec, (unsigned long)te.tv_usec, (te.tv_sec - ts.tv_sec) * 1000000UL + te.tv_usec - ts.tv_usec);
        ts.tv_sec = te.tv_sec;
        ts.tv_usec = te.tv_usec;
#endif /* DEBUG */
        for (int i = output_param->device_start; i < output_param->device_end; i++) {
            device_t* dev = devices + i;
            if (dev->waveavail) {
                if (dev->mode == R_SCAN) {
                    tag_queue_get(dev, &tag);
                    if (tag.freq >= 0) {
                        tag.tv.tv_sec += shout_metadata_delay;
                        gettimeofday(&tv, NULL);
                        if (tag.tv.tv_sec < tv.tv_sec || (tag.tv.tv_sec == tv.tv_sec && tag.tv.tv_usec <= tv.tv_usec)) {
                            new_freq = tag.freq;
                            tag_queue_advance(dev);
                        }
                    }
                }
                for (int j = 0; j < dev->channel_count; j++) {
                    channel_t* channel = devices[i].channels + j;
                    // Checked before the enable/disable request below, and - unlike that one -
                    // not consumed via exchange(): channel_teardown_for_removal() frees this
                    // channel's LAME encoder, and the caller waiting on this request
                    // (try_remove_channels(), live_reconfig.cpp) decrements dev->channel_count as
                    // soon as it observes completion, so the field must not signal "done" until
                    // the teardown genuinely is - see channel_t::pending_remove_request's comment
                    // (rtl_airband.h). Skips straight to the next channel: this one's outputs are
                    // being torn down, not processed, for the rest of this pass.
                    if (channel->pending_remove_request.load(std::memory_order_acquire) == 1) {
                        channel_teardown_for_removal(channel);
                        channel->pending_remove_request.store(-1, std::memory_order_release);
                        continue;
                    }
                    // Consume any pending dynamic_reload enable/disable request before
                    // process_outputs() - this thread owns this channel's outputs, so applying
                    // the change here (rather than on the control socket thread) is what keeps
                    // it from racing this same thread's concurrent process_outputs() calls.
                    int pending = channel->pending_enable_request.exchange(-1, std::memory_order_acq_rel);
                    if (pending == 1) {
                        channel_apply_enable(channel);
                    } else if (pending == 0) {
                        channel_apply_disable(channel);
                    }
                    process_outputs(channel, new_freq, channel_tx_tag(channel));
                    memcpy(channel->waveout, channel->waveout + WAVE_BATCH, AGC_EXTRA * sizeof(float));
                }
                dev->waveavail = 0;
            }
            // make sure we don't carry new_freq value to the next receiver which might be working
            // in multichannel mode
            new_freq = -1;
        }
        // Frees whatever channel_teardown_for_removal() (live_reconfig.cpp) queued at least
        // RECLAIM_GRACE_PERIOD_SEC ago - see that function's comment for why the actual free is
        // deferred this long instead of running inline during teardown. Cheap no-op on every pass
        // where nothing is queued, which is the common case.
        reclaim_pending_channel_frees();
    }

    // waveavail=1 set by the demod just before do_exit may have been missed if
    // the final pthread_cond_signal fired while the output thread was busy (signal
    // lost) or if do_exit was checked before the signal was consumed.
    for (int i = output_param->device_start; i < output_param->device_end; i++) {
        device_t* dev = devices + i;
        if (!dev->waveavail)
            continue;
        for (int j = 0; j < dev->channel_count; j++) {
            channel_t* channel = devices[i].channels + j;
            process_outputs(channel, -1, channel_tx_tag(channel));
            memcpy(channel->waveout, channel->waveout + WAVE_BATCH, AGC_EXTRA * sizeof(float));
        }
        dev->waveavail = 0;
    }

    return 0;
}

// reconnect as required
void* output_check_thread(void*) {
    while (!do_exit) {
        SLEEP(10000);
        for (int i = 0; i < device_count; i++) {
            device_t* dev = devices + i;
            for (int j = 0; j < dev->channel_count; j++) {
                if (!dev->channels[j].enabled) {
                    // Live-disabled via the control socket - disable_channel_outputs() already
                    // tore down its connections; don't reconnect them behind that command's back.
                    continue;
                }
                for (int k = 0; k < dev->channels[j].output_count; k++) {
                    if (dev->channels[j].outputs[k].type == O_ICECAST) {
                        icecast_data* icecast = (icecast_data*)(dev->channels[j].outputs[k].data);
                        if (dev->input->state == INPUT_FAILED) {
                            if (icecast->shout) {
                                log(LOG_WARNING, "Device #%d failed, disconnecting stream %s:%d/%s\n", i, icecast->hostname, icecast->port, icecast->mountpoint);
                                icecast->disconnect_count++;
                                shout_close(icecast->shout);
                                shout_free(icecast->shout);
                                icecast->shout = NULL;
                            }
                        } else if (dev->input->state == INPUT_RUNNING) {
                            if (icecast->shout == NULL) {
                                log(LOG_NOTICE, "Trying to reconnect to %s:%d/%s...\n", icecast->hostname, icecast->port, icecast->mountpoint);
                                shout_setup(icecast, dev->channels[j].mode);
                            }
                        }
                    } else if (dev->channels[j].outputs[k].type == O_UDP_STREAM) {
                        udp_stream_data* sdata = (udp_stream_data*)dev->channels[j].outputs[k].data;

                        if (dev->input->state == INPUT_FAILED) {
                            udp_stream_shutdown(sdata);
                        }
#ifdef WITH_PULSEAUDIO
                    } else if (dev->channels[j].outputs[k].type == O_PULSE) {
                        pulse_data* pdata = (pulse_data*)(dev->channels[j].outputs[k].data);
                        if (dev->input->state == INPUT_FAILED) {
                            if (pdata->context) {
                                pulse_shutdown(pdata);
                            }
                        } else if (dev->input->state == INPUT_RUNNING) {
                            if (pdata->context == NULL) {
                                pulse_setup(pdata, dev->channels[j].mode);
                            }
                        }
#endif /* WITH_PULSEAUDIO */
                    }
                }
            }
        }
        for (int i = 0; i < mixer_count; i++) {
            if (mixers[i].enabled == false)
                continue;
            for (int k = 0; k < mixers[i].channel.output_count; k++) {
                if (mixers[i].channel.outputs[k].enabled == false)
                    continue;
                if (mixers[i].channel.outputs[k].type == O_ICECAST) {
                    icecast_data* icecast = (icecast_data*)(mixers[i].channel.outputs[k].data);
                    if (icecast->shout == NULL) {
                        log(LOG_NOTICE, "Trying to reconnect to %s:%d/%s...\n", icecast->hostname, icecast->port, icecast->mountpoint);
                        shout_setup(icecast, mixers[i].channel.mode);
                    }
#ifdef WITH_PULSEAUDIO
                } else if (mixers[i].channel.outputs[k].type == O_PULSE) {
                    pulse_data* pdata = (pulse_data*)(mixers[i].channel.outputs[k].data);
                    if (pdata->context == NULL) {
                        pulse_setup(pdata, mixers[i].channel.mode);
                    }
#endif /* WITH_PULSEAUDIO */
                }
            }
        }
    }
    return 0;
}
