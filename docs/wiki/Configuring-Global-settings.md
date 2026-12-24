# Global Settings

## Syntax

This example shows all the global settings. A `#` at the start of a line
identifies an optional setting, and the line shows its default value:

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
# control_socket_path = "";     # added by this project
# stats_http_address = "";      # added by this project
# stats_http_port = 0;          # added by this project

devices: ( ... );
mixers: { ... };    # optional
```

## Explanation of settings

* `fft_size` (integer, optional) - Refer to
  [[Tweaking sampling rate and FFT size]].
* `multiple_demod_threads` (boolean, optional) - Refer to
  [[Multithreaded operation]].
* `multiple_output_threads` (boolean, optional) - Refer to
  [[Multithreaded operation]].
* `pidfile` (string, optional) - Refer to [[Changing PID file location]].
* `stats_filepath` (string, optional) - Refer to [[Channel usage statistics]].
* `stats_update_interval` (number, optional) - The interval in seconds between
  updates of the `stats_filepath` file. It must be greater than 0. The default
  is
  15. If you do not set `stats_filepath`, RTLSDR-Airband ignores this setting
      and shows a warning. Refer to [[Channel usage statistics]].
* `localtime` (boolean, optional) - The time zone for the times in the names of
  output files. With `false` (the default), the times are in UTC. With `true`,
  they are in the local time zone.
* `log_scan_activity` (boolean, optional) - Refer to
  [[Logging activity of scanned frequencies]].
* `shout_metadata_delay` (integer, optional) - The number of seconds before the
  first metadata tag, from 0 to 32. The default is 3.
* `tau` (integer, optional) - The global value. A value in a device section or a
  channel section overrides it. Refer to [[NFM deemphasis]].

These settings are the global defaults for `file` and `rawfile` outputs that use
`split_on_transmission`. A value in an output section overrides them:

* `split_min_file_time` (number, optional) - Refer to
  [When files are closed](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_file_time` (number, optional) - Refer to
  [When files are closed](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_idle_time` (number, optional) - Refer to
  [When files are closed](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_include_transmission_start` (boolean, optional) - Refer to
  [Naming the parts of a split transmission](Splitting-recordings-by-transmission#naming-the-parts-of-a-split-transmission).
* `split_tx_drop_shorter_than` (number, optional) - Refer to
  [Dropping short transmissions](Splitting-recordings-by-transmission#dropping-short-transmissions).

**Added by this project.** The original project does not have these settings:

* `control_socket_path` (string, optional) - The path of the local control
  socket. You use this socket for live changes and for the `status` command.
  Refer to [[Live reconfiguration via control socket]] and
  [[Device health status]].
* `stats_http_address`, `stats_http_port` (string and integer, optional) - With
  these settings, RTLSDR-Airband supplies the statistics file through HTTP. Set
  the two settings together, and also set `stats_filepath`. Refer to
  [Serving stats over HTTP](Channel-usage-statistics#serving-stats-over-http).

RTLSDR-Airband reads the global settings only one time, when it starts. The
`reload_diff` command (refer to [[Live reconfiguration via control socket]])
does not read them again, and does not tell you that it ignored them. If you
change a global setting, restart the instance.

For the `devices` list, refer to:

* [[Configuring RTLSDR devices]]
* [[Configuring MiriSDR devices]]
* [[Configuring SoapySDR devices]]

For the `mixers` section, refer to [[Configuring mixers]].
