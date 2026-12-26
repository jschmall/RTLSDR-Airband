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
# fm_demod = "fast_atan2";      # added by this project
# control_socket_path = "";     # added by this project
# stats_http_address = "";      # added by this project
# stats_http_port = 0;          # added by this project
# file_queue_size = 16;         # added by this project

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
  is 15 seconds. If you do not set `stats_filepath`, RTLSDR-Airband ignores this
  setting and shows a warning. Refer to [[Channel usage statistics]].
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

* `fm_demod` (string, optional, v7.5.0 and later) - The FM demodulator for all
  NFM channels: `"fast_atan2"` (the default), `"atan2"` or `"quadri"`. Refer to
  [FM demodulator](#fm-demodulator).
* `control_socket_path` (string, optional) - The path of the local control
  socket. You use this socket for live changes and for the `status` command.
  Refer to [[Live reconfiguration via control socket]] and
  [[Device health status]].
* `stats_http_address`, `stats_http_port` (string and integer, optional) - With
  these settings, RTLSDR-Airband supplies the statistics file through HTTP. Set
  the two settings together, and also set `stats_filepath`. Refer to
  [Serving stats over HTTP](Channel-usage-statistics#serving-stats-over-http).

* `file_queue_size` (integer, optional, v7.10.0 and later) - The maximum size in
  MiB of the audio that waits in memory for slow storage, from 1 to 1024. The
  default is 16. Refer to
  [Slow storage](Configuring-file-outputs#slow-storage).

RTLSDR-Airband reads the global settings only one time, when it starts. The
`reload_diff` command (refer to [[Live reconfiguration via control socket]])
does not read them again, and does not tell you that it ignored them. If you
change a global setting, restart the instance.

## FM demodulator

**Added by this project** (v7.5.0 and later). The original project does not have
this setting.

The default NFM demodulator is fast, but it is not exact. It adds a weak third
harmonic to low-frequency tones, for example to a CTCSS tone. A CTCSS tone of
136.5 Hz gives a harmonic at 409.5 Hz. This is very near a paging tone of 410.8
Hz, and a tone decoder can show a false alert.

To use a different demodulator, set `fm_demod` at the top level of the
configuration file:

```text
fm_demod = "atan2";

devices: ( ... );
```

| Value | Demodulator | Third harmonic of a 136.5 Hz tone |
|---|---|---|
| `"fast_atan2"` (default) | A fast approximation of the arctangent | -34.8 dB |
| `"atan2"` | The exact arctangent | -83.4 dB |
| `"quadri"` | The quadri correlator, as with the option `-Q` | -62.6 dB |

The last column is relative to the tone. The measurements used a strong test
signal with a deviation of 350 Hz.

To remove the harmonic, use `"atan2"`. The level of the audio from `"quadri"`
changes with the strength of the signal. With a weak signal, the audio was
approximately 15 dB quieter than with the default.

`"atan2"` also changes the level of the audio. Quiet audio becomes quieter, by a
maximum of 3.9 dB. The level of loud audio stays almost the same:

| Peak deviation of a tone | Level change with `"atan2"` |
|---|---|
| 50 Hz | -3.8 dB |
| 350 Hz | -3.0 dB |
| 1 kHz | -1.7 dB |
| 2 kHz | -0.4 dB |
| 3 kHz | +0.3 dB |

One value of `ampfactor` cannot correct this for all levels. If a tone decoder
or a voice-operated switch (VOX) uses the audio, do a test of it after the
change. The level change has no effect on the CTCSS squelch.

When you use this setting, remember:

* It applies to all NFM channels of the instance.
* It has priority over the command-line option `-Q`.
* An unknown value is an error, and the program does not start.
* A build without NFM support ignores it.

For the `devices` list, refer to:

* [[Configuring RTLSDR devices]]
* [[Configuring MiriSDR devices]]
* [[Configuring SoapySDR devices]]

For the `mixers` section, refer to [[Configuring mixers]].
