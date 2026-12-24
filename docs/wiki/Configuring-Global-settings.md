# Global Settings

## Syntax

The following shows all global parameters with optional ones commented out and
their default values shown:

```
# fft_size = 512;
# multiple_demod_threads = false;
# multiple_output_threads = false;
# pidfile = "/run/rtl_airband.pid";
# stats_filepath = "";
# stats_update_interval = 15;
# localtime = false;
# log_scan_activity = false;
# shout_metadata_delay = 3;
# tau = 200;
# split_min_file_time = 1.0;
# split_max_file_time = 3600;
# split_max_idle_time = 0.5;
# split_include_transmission_start = false;
# split_tx_drop_shorter_than = 0;
# control_socket_path = "";     # fork-only
# stats_http_address = "";      # fork-only
# stats_http_port = 0;          # fork-only

devices: ( ... );
mixers: { ... };    # optional
```

## Explanation of keywords

* `fft_size` (integer, optional) - See [Tweaking sampling rate and FFT size](Tweaking-sampling-rate-and-FFT-size).
* `multiple_demod_threads` (boolean, optional) - See [Multithreaded operation](Multithreaded-operation).
* `multiple_output_threads` (boolean, optional) - See [Multithreaded operation](Multithreaded-operation).
* `pidfile` (string, optional) - See [Changing PID file location](Changing-PID-file-location)
* `stats_filepath` (string, optional) - See [Channel usage statistics](Channel-usage-statistics)
* `stats_update_interval` (number, optional) - How often, in seconds, the `stats_filepath` file is updated. Must be greater than 0. The default is 15. Ignored, with a warning, if `stats_filepath` is not set. See [Channel usage statistics](Channel-usage-statistics).
* `localtime` (boolean, optional) - If output filename timestamps should be in UTC (default) or local timezone (set to `true`)
* `log_scan_activity` (boolean, optional) - See [Logging activity of scanned frequencies](Logging-activity-of-scanned-frequencies).
* `shout_metadata_delay` (int, optional) - Number of seconds before first metadata tag, valid range 0-32 inclusive.
* `tau` (int, optional) - Global value, can be overridden at a per-device and per-channel level, see [NFM deemphasis](NFM-deemphasis)
* `split_min_file_time` (number, optional) - Global default for `file` and `rawfile` outputs using `split_on_transmission`; can be overridden per output. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_file_time` (number, optional) - Global default for `file` and `rawfile` outputs using `split_on_transmission`; can be overridden per output. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_idle_time` (number, optional) - Global default for `file` and `rawfile` outputs using `split_on_transmission`; can be overridden per output. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_include_transmission_start` (boolean, optional) - Global default for `file` and `rawfile` outputs using `split_on_transmission`; can be overridden per output. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#naming-the-parts-of-a-split-transmission).
* `split_tx_drop_shorter_than` (number, optional) - Global default for `file` and `rawfile` outputs using `split_on_transmission`; can be overridden per output. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#dropping-short-transmissions).

The following global settings are **fork-only** (not present in upstream
RTLSDR-Airband):

* `control_socket_path` (string, optional) - path of the local control socket
  used for live changes and the `status` command. See
  [[Live reconfiguration via control socket]] and [[Device health status]].
* `stats_http_address`, `stats_http_port` (string and integer, optional) -
  serve the stats file over HTTP. Must be set together, and need
  `stats_filepath`. See [Channel usage statistics](Channel-usage-statistics#serving-stats-over-http).

Global settings are read once, at startup. `reload_diff` (see
[[Live reconfiguration via control socket]]) never re-reads them, and doesn't
report that it skipped them either: restart the instance after changing one.

For configuring `devices` see:
* [Configuring RTLSDR devices](Configuring-RTLSDR-devices)
* [Configuring MiriSDR devices](Configuring-MiriSDR-devices)
* [Configuring SoapySDR devices](Configuring-SoapySDR-devices)

For configuring `mixers` see [Configuring mixers](Configuring-mixers).
