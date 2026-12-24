## Syntax

Configuration of RTLSDR dongle looks as follows. Settings which are commented
out with `#` are optional and their default values are shown.

```text
devices:
({
  type = "rtlsdr";
  index = 0;
# serial = "00000384";
  gain = 25.0;
# correction = 0;
# mode = "multichannel";
# sample_rate = 2.56;
# buffers = 10;
# buffer_size = 320000;       # fork: chosen from sample_rate when not set
# bandwidth = 0;              # fork
# reserve_channels = 0;       # fork
# auto_ppm = false;           # fork
  centerfreq = 120.0;
# tau = 200;
  channels: ( ... );
});
```

## Explanation of keywords

* `type` (string, required) - indicates the receiver type
* `index` (integer) - indicates which RTL device this section applies to. This
  is important when you have more than one RTL device connected at the same
  time. Alternatively you may provide serial number of the device using
  `serial` option.
* `serial` (string) - another way to indicate which RTL device shall be used.
  The advantage over `index` is that this number does not change across reboots
  or when reconnecting dongles in different order. If both `serial` and `index`
  options are given, `serial` takes priority. To find out serial numbers of
  your dongles, launch `rtl_test` utility - it discovers all connected devices
  and prints their details.
* `gain` (floating point number, required) - the gain value to be set on the
  dongle. Typical gain range for RTLSDR is from 0.0 to 49.6 dB. Reasonable
  values are between 20.0 and 40.0, however this depends on your antenna (ie.
  if it's located inside or outside or whether it's an active antenna or not)
  and reception conditions. Don't be tempted to set this to the max - it almost
  never gives good results.
* `correction` (integer, optional) - use this if your dongle has a non-zero
  frequency tuning error, which requires correcting. Put correction value in
  ppm here. If the dongle tunes too high, this value shall be positive,
  negative otherwise. Default is 0. **Fork:** [[Device health status]] shows
  how far off the dongle is, and [[Automatic PPM correction]] can keep this
  value tuned while the program runs.
* `mode` (string, optional) - takes one of two values: "multichannel" or
  "scan". The default is "multichannel".
* `sample_rate` ([[frequency|General configuration file structure#specifying-frequency-values]],
  optional) - the sampling rate to be configured on the device. This is equal
  to the bandwidth which the device working in multichannel mode will cover.
  The default for RTLSDR is 2.56 Msps.  It gives about 2.56 MHz of bandwidth
  (ie.  plus and minus 1.28 MHz from the center frequency). This is the
  frequency range in which your channels of interest must fit in order to be
  received in multichannel mode.
* `buffers` (integer, optional) - number of memory buffers to allocate for USB
  transfers. The default is 10. If you use more than three dongles
  simultaneously or you get error messages like "Failed to submit transfer 12!"
  you may need to lower this value. **Fork (v7.2.0 and later):** when not set,
  the default keeps total USB buffering at 10 x 320000 bytes, so with the
  smaller transfers described under `buffer_size` it is more than 10 (25 at
  1.024 Msps).
* `buffer_size` (integer, optional, **fork-only**, v7.2.0 and later) - the size
  of each USB transfer in bytes: a positive multiple of 512, at most 16777216.
  When not set, each transfer holds half an audio batch (62.5 ms of samples),
  between 16384 and 320000 bytes: 128000 at 1.024 Msps, 320000 at 2.56 Msps
  and above. Upstream always uses 320000 bytes, which at low sample rates is
  longer than one audio batch and causes `output_overrun_count` to climb (see
  [[Channel usage statistics]]). `buffer_size = 320000; buffers = 10;`
  restores upstream's behavior. Only read when the device starts.
* `bandwidth` (integer, optional, **fork-only**) - the tuner's filter bandwidth
  in Hz. 0 (the default) lets the tuner choose. Can be changed live, see
  [[Live reconfiguration via control socket]].
* `reserve_channels` (integer, optional, **fork-only**) - room for this many
  extra channels to be added later without a restart. See
  [[Live reconfiguration via control socket]]. Not allowed in scan mode.
* `auto_ppm` and the other `auto_ppm_*` keys (**fork-only**) - see
  [[Automatic PPM correction]].
* `centerfreq` ([[frequency|General configuration file structure#specifying-frequency-values]],
  required in multichannel mode) - the center frequency which the dongle shall
  be tuned to. Required in multichannel mode, ignored in scan mode.
* `tau` (int, optional) - Device value, overrides global value if set, can be
  overridden at per-channel level, see [NFM deemphasis](NFM-deemphasis)
