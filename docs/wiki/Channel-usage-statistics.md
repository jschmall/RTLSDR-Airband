RTLSDR-Airband can write statistics about the use of the channels to a file.
These metrics are available:

* The activity counter, for each frequency. It shows the time during which the
  frequency was in use. Its unit is the number of loops of the output thread
  during which the frequency was active.
* The noise floor, for each frequency. This is the same value as in the
  waterfalls.
* The dropped short transmissions, for each frequency
  (`channel_split_tx_dropped_counter`). This is the number of files that
  RTLSDR-Airband deleted because they were shorter than
  `split_tx_drop_shorter_than`. The metric is always in the file, and it is 0 if
  you do not use this setting. Refer to
  [Dropping short transmissions](Splitting-recordings-by-transmission#dropping-short-transmissions).
* The overflow counter of the sample buffer, for each device. It increases each
  time that RTLSDR-Airband does not read the sample buffer of a device quickly
  enough. If it is not zero, the CPU is possibly too slow.

To enable this feature, use the global setting `stats_filepath`:

```text
stats_filepath = "/var/tmp/rtl_airband_stats.txt";
```

RTLSDR-Airband writes the file when it starts, every 15 seconds during
operation, and when it stops. To change the interval, set
[`stats_update_interval`](Configuring-Global-settings):

```text
stats_update_interval = 5;
```

The file has the
[text format](https://github.com/prometheus/docs/blob/main/docs/instrumenting/exposition_formats.md)
of Prometheus.

## More metrics and the HTTP endpoint

**Added by this project.** The original project does not have the features in
this section.

### Serving stats over HTTP

Without this feature, a different program on the computer must read the file at
`stats_filepath`. Examples are the textfile collector of the Prometheus node
exporter, or a cron job. RTLSDR-Airband can also supply the content of the file
directly through HTTP:

```text
stats_http_address = "0.0.0.0";
stats_http_port = 9105;
```

Set `stats_http_address` and `stats_http_port` together, and also set
`stats_filepath`. If you do not, RTLSDR-Airband does not start. Each HTTP
request to this address and port gets the content of the statistics file, which
RTLSDR-Airband reads again for each request. In Prometheus, use
`http://your-host:9105/` as the scrape target. The textfile collector is then
not necessary.

### Additional counters

These counters help you to find *why* a device or an output is too slow.

**For the input buffer of each device** (label: `device`):

| Metric | Meaning |
|---|---|
| `buffer_overflow_count` | The same as the overflow counter of the sample buffer. |
| `buffer_underrun_count` | The number of times that the demodulation thread did not have sufficient samples and had to wait. This number increases frequently, also in correct operation, so monitor how it changes. If it stays constant and `buffer_overflow_count` increases, the CPU is too slow for the demodulation thread. The device and the USB connection are then not the cause. |
| `device_peak_dbfs` / `device_clipped_sample_count` | The first shows how near the input of the device is to clipping. The second is the number of clipped samples. Refer to [[Device health status]]. |
| `device_ppm_correction` / `device_auto_ppm_residual_ppm` / `device_auto_ppm_adjustment_count` | Only for devices with `auto_ppm`: the correction that the device uses, the remaining error, and the number of adjustments. Refer to [[Automatic PPM correction]]. |
| `centerfreq_retune_failure_count` | The number of times that the hardware rejected a live change of the center frequency (refer to [[Live reconfiguration via control socket]]). One failure does not stop the device. This counter shows if the problem occurs again and again. |

**For the transfer to the output thread** (labels: `device` or `mixer`, and
`input` for mixer inputs):

| Metric | Meaning |
|---|---|
| `output_overrun_count` | The number of times that the demodulation thread (or the mixer thread) made new audio before the output thread used the previous audio. |
| `input_overrun_count` | The number of times that a device sent audio to a mixer input before the mixer thread used the previous audio. |

**For each output** (labels: `device`+`channel`+`output`, or `mixer`+`output`):

| Metric | Meaning |
|---|---|
| `icecast_disconnect_count` | The number of times that the Icecast output lost its connection and had to connect again. The cause can be a network error, too much audio that waits, or a failure of the device. |
| `icecast_backlog_exceeded_count` | The part of `icecast_disconnect_count` that occurred because the Icecast server received the audio too slowly. |
| `icecast_tx_tag_update_count` | The number of successful metadata updates of `send_tx_tags` or `send_scan_freq_tags`. Refer to [[Icecast metadata updates for multichannel mode and mixers]]. |
| `icecast_metadata_failure_count` | The number of metadata updates that the Icecast server rejected or did not receive. This has no effect on the audio. |
| `icecast_metadata_superseded_count` | The number of metadata updates that a newer update replaced before RTLSDR-Airband sent them. For example, a transmission stopped before RTLSDR-Airband sent its start tag. |
| `lame_encode_failure_count` | The number of errors from the MP3 encoder, for all outputs that use MP3 (Icecast or file). |
| `output_slow_count` | The number of times that this output stopped the output thread for 100 ms or longer (v7.9.0 and later). The log shows the cause. Refer to [Output overruns](Troubleshooting#output-overruns-output_overrun_count-keeps-climbing). |
| `file_write_failure_count` | The number of failures when RTLSDR-Airband writes to a file, for `file` and `rawfile` outputs. RTLSDR-Airband disables the output immediately after a failure. In correct operation, the value stays `0`. |
| `file_lost_audio_seconds` | The number of seconds of audio that this `file` or `rawfile` output did not record because the file queue was full (v7.10.0 and later). In correct operation, the value stays `0`. Refer to [Slow storage](Configuring-file-outputs#slow-storage). |
| `udp_stream_dropped_packet_count` | The number of UDP packets that RTLSDR-Airband discarded because they were too large for the buffer. Refer to [[Configuring UDP outputs]]. |
| `mixer_remote_dropped_packet_count` | The number of packets that a `mixer_remote` output could not send, for example because the receiving instance does not listen. Refer to [[Cross-instance mixer input]]. |
| `pulse_underflow_count` / `pulse_overflow_count` / `pulse_disconnect_count` | The underflows and overflows of the PulseAudio stream, and the disconnections that a write failure caused. Only in builds with the option `PULSEAUDIO`. |

**For each frequency** (labels: `freq`, `label`):

| Metric | Meaning |
|---|---|
| `channel_freq_offset_hz` | The difference between the received carrier and the frequency in the configuration. Refer to [[Device health status]]. |

**For the receiving side of a cross-instance mixer input**:
`mixer_remote_last_packet_time_seconds`, `mixer_remote_route_failure_count` and
`mixer_remote_listener_failure_count`. Refer to
[Cross-instance mixer input](Cross-instance-mixer-input#metrics).

**For the full process**:

| Metric | Meaning |
|---|---|
| `process_cpu_seconds_total` | The total CPU time (user and system) of the RTLSDR-Airband process, as is usual for Prometheus. Use `rate()` of this metric to get the CPU load. You can then compare it with the other counters at the same time. |
| `file_queue_bytes` | The quantity of data that waits for the storage, for all `file` and `rawfile` outputs (v7.10.0 and later). It is near `0` if the storage is fast. The limit is `file_queue_size`. |
| `file_storage_slow_count` | The number of file operations that took 100 ms or longer (v7.10.0 and later). The log shows the causes. This does not cause a loss of audio, unless `file_lost_audio_seconds` also increases. |
| `rdio_scanner_queue_drop_count` / `rdio_scanner_upload_failure_count` | The first is the number of recordings that RTLSDR-Airband discarded because the upload queue was full. The second is the number of uploads that were not successful after all the tries. The two metrics apply to all `rdio_scanner` outputs of the instance. Refer to [[Configuring rdio-scanner uploads]]. Only in builds with the option `RDIO_SCANNER`. |
| `broadcastify_calls_*_count` | The results of the uploads to Broadcastify Calls (v7.9.0 and later). Refer to [the list of these metrics](Configuring-Broadcastify-Calls-uploads#make-sure-that-the-uploads-are-successful). Only in builds with the option `BROADCASTIFY_CALLS`. |

### The stats file is written from its own thread

In v7.4.1 and later, a separate thread writes the statistics file. In older
versions, the thread that sends the audio also wrote this file. If the file
system stopped or was very slow, there was a gap in the audio of all outputs.
This can occur during the backup of a virtual machine. RTLSDR-Airband continues
to write the file at the same path every `stats_update_interval` seconds.
