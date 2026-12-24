RTLSDR-Airband can optionally produce channel utilization statistics. The
following metrics are currently supported:

* activity counter (for each frequency) - indicate the amount of time the
  frequency has been busy. This is measured as the number of loops in the
  output thread during which the frequency was active.
* noise floor (for each frequency) - as displayed in the textual waterfalls.
* dropped short transmissions (for each frequency,
  `channel_split_tx_dropped_counter`) - the number of transmissions / split
  files deleted for being shorter than `split_tx_drop_shorter_than`. Always
  present, and 0 when that option is not used. See
  [Dropping short transmissions](Splitting-recordings-by-transmission#dropping-short-transmissions).
* sample buffer overflow counter (for each device) - incremented every time the
  sample buffer of a particular was not drained quickly enough. Non-zero values
  may indicate insufficient CPU power.

Use `stats_filepath` global option to enable this feature:

```text
stats_filepath = "/var/tmp/rtl_airband_stats.txt";
```

The file is written at startup, rewritten every 15 seconds, and written once
more on shutdown. To change the interval, set
[`stats_update_interval`](Configuring-Global-settings):

```text
stats_update_interval = 5;
```

The format is meant to be ingested by Prometheus and is described
[here](https://github.com/prometheus/docs/blob/main/docs/instrumenting/exposition_formats.md).

## Fork-only: extended metrics and HTTP endpoint

**Note:** everything in this section is not present in upstream
RTLSDR-Airband. It is carried on top of upstream in this fork.

### Serving stats over HTTP

Normally something else on the box (a Prometheus node exporter's textfile
collector, or a cron job) has to pick up `stats_filepath` off disk. This fork
can serve the current content of that file directly over HTTP instead:

```text
stats_http_address = "0.0.0.0";
stats_http_port = 9105;
```

`stats_http_address`/`stats_http_port` must be set together, and both
require `stats_filepath` to also be set - RTLSDR-Airband won't start
otherwise. Once enabled, any HTTP request to that address and port gets the
current contents of the stats file back, read fresh off disk every time.
Point a Prometheus scrape target at `http://your-host:9105/` and skip the
textfile-collector step entirely.

### Additional counters

On top of the three metrics above, this fork adds counters for diagnosing
*why* a device or output is falling behind, rather than just knowing that it
is.

**Per-device input buffer** (label: `device`):

| Metric | Meaning |
|---|---|
| `buffer_overflow_count` | Same as the "sample buffer overflow counter" above. |
| `buffer_underrun_count` | The demod thread found insufficient samples to process a batch and had to wait. This is expected to increment frequently even under healthy load - read it as a trend, not an absolute value. A device whose `buffer_underrun_count` goes flat while `buffer_overflow_count` climbs is the signature of a CPU-saturated demod thread, rather than the SDR/USB side being unable to keep up. |
| `device_peak_dbfs` / `device_clipped_sample_count` | How close the SDR's input is to clipping, and how many samples clipped. See [[Device health status]]. |
| `device_ppm_correction` / `device_auto_ppm_residual_ppm` / `device_auto_ppm_adjustment_count` | Only for devices with `auto_ppm` configured: the correction in use, the further correction still estimated to be needed, and how many adjustments were made. See [[Automatic PPM correction]]. |
| `centerfreq_retune_failure_count` | Number of times a live centerfreq retune (see [[Live reconfiguration via control socket]]) failed at the hardware level. A transient failure doesn't take the device down; this counter is how you'd notice a recurring hardware tuning fault without grepping logs. |

**Output handoff** (labels: `device` or `mixer`, plus `input` for mixer inputs):

| Metric | Meaning |
|---|---|
| `output_overrun_count` | The demod (or mixer) thread produced a new batch of audio before the output thread had drained the previous one. |
| `input_overrun_count` | A device fed a mixer input before the mixer thread had consumed what was already there. |

**Per-output** (labels: `device`+`channel`+`output`, or `mixer`+`output`):

| Metric | Meaning |
|---|---|
| `icecast_disconnect_count` | The Icecast output's connection was lost (network error, exceeded send backlog, or the owning device failing) and had to be reconnected. |
| `icecast_backlog_exceeded_count` | A subset of the above, specifically caused by the local encode rate outpacing what the Icecast server could drain. |
| `icecast_tx_tag_update_count` | Number of times a `send_tx_tags` or `send_scan_freq_tags` metadata update (see [[Icecast metadata updates for multichannel mode and mixers]]) was successfully applied. |
| `icecast_metadata_failure_count` | A metadata update the Icecast server didn't accept, or that never reached it. Audio is unaffected. |
| `icecast_metadata_superseded_count` | A metadata update replaced by a newer one before it was sent, e.g. a transmission that ended while its start tag was still waiting. |
| `lame_encode_failure_count` | The MP3 encoder returned an error, for any output that encodes MP3 (Icecast or file). |
| `file_write_failure_count` | A short or failed disk write on a file or rawfile output. The output is disabled immediately after this happens, so it should stay at `0` on a healthy instance. |
| `udp_stream_dropped_packet_count` | A UDP packet was dropped by a bounds check instead of overrunning a buffer - see [[Configuring UDP outputs]]. |
| `mixer_remote_dropped_packet_count` | A `mixer_remote` output couldn't send a packet, e.g. because the receiving instance isn't listening yet. See [[Cross-instance mixer input]]. |
| `pulse_underflow_count` / `pulse_overflow_count` / `pulse_disconnect_count` | PulseAudio stream underflow/overflow, and disconnects forced by the write path. Only present if built with the `PULSEAUDIO` option. |

**Per frequency** (labels: `freq`, `label`):

| Metric | Meaning |
|---|---|
| `channel_freq_offset_hz` | How far the received carrier sits from the configured frequency. See [[Device health status]]. |

**Cross-instance mixer input, receiving side**: `mixer_remote_last_packet_time_seconds`, `mixer_remote_route_failure_count` and `mixer_remote_listener_failure_count`. See [[Cross-instance mixer input|Cross-instance mixer input#metrics]].

**Process-wide**:

| Metric | Meaning |
|---|---|
| `process_cpu_seconds_total` | Cumulative user+system CPU time for the RTLSDR-Airband process itself (standard Prometheus convention - graph `rate()` of this to get CPU utilization, correlatable by timestamp against the buffer/output counters above). |
| `rdio_scanner_queue_drop_count` / `rdio_scanner_upload_failure_count` | Completed transmissions dropped because the shared rdio-scanner upload queue was full, and uploads that failed after exhausting their retries. See [[Configuring rdio-scanner uploads]]. Shared across every `rdio_scanner`-configured output on the instance. Only present if built with the `RDIO_SCANNER` option. |

### The stats file is written from its own thread

Since fork v7.4.1 the stats file is written by a separate thread. Before
that it was written by the thread that also sends audio, so a write that
blocked (a frozen or very slow filesystem, for example during a VM backup)
dropped audio on every output of the instance. The file is still rewritten
in place at the same path every `stats_update_interval` seconds.
