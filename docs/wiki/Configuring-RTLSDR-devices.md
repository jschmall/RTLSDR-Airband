## Syntax

This is the configuration of an RTL-SDR dongle. A `#` at the start of a line
identifies an optional setting, and the line shows its default value.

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
# buffer_size = 320000;       # added by this project: comes from sample_rate if not set
# bandwidth = 0;              # added by this project
# reserve_channels = 0;       # added by this project
# auto_ppm = false;           # added by this project
  centerfreq = 120.0;
# tau = 200;
  channels: ( ... );
});
```

## Explanation of settings

* `type` (string, required) - The type of the device.
* `index` (integer) - The number of the dongle for this section. This is
  important if you connect more than one dongle at the same time. As an
  alternative, use the `serial` setting to give the serial number of the dongle.
* `serial` (string) - The serial number of the dongle for this section. This
  number does not change after a reboot, or if you connect the dongles in a
  different sequence. For this reason, `serial` is better than `index`. If you
  set `serial` and `index`, RTLSDR-Airband uses `serial`. To find the serial
  numbers, use the `rtl_test` program. It shows the details of all the connected
  dongles.
* `gain` (floating point number, required) - The gain of the dongle. The usual
  range for RTL-SDR dongles is from 0.0 to 49.6 dB. Values between 20.0 and 40.0
  are usually satisfactory. The best value is different for each antenna
  (indoor, outdoor or active) and for different reception conditions. Do not set
  the gain to the maximum, because the results are almost always bad.
* `correction` (integer, optional) - The correction for the frequency error of
  the dongle, in ppm. If the dongle tunes too high, use a positive value. If it
  tunes too low, use a negative value. The default is 0. **Added by this
  project:** [[Device health status]] shows the frequency error of the dongle,
  and [[Automatic PPM correction]] can adjust this value while the program
  operates.
* `mode` (string, optional) - The mode of the device, `"multichannel"` or
  `"scan"`. The default is `"multichannel"`.
* `sample_rate`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  optional) - The sample rate of the dongle. In multichannel mode, this is also
  the bandwidth that the dongle receives. The default for RTL-SDR dongles is
  2.56 Msps. This gives a bandwidth of approximately 2.56 MHz (1.28 MHz on each
  side of the center frequency). In multichannel mode, all your channels must be
  in this bandwidth.
* `buffers` (integer, optional) - The number of memory buffers for USB
  transfers. The default is 10. If you use more than three dongles at the same
  time, it can be necessary to decrease this value. This also applies if you get
  errors such as "Failed to submit transfer 12!". **Added by this project**
  (v7.2.0 and later): if you do not set `buffers`, the total size of the USB
  buffers stays at 10 x 320000 bytes. With the smaller transfers that
  `buffer_size` describes, the number of buffers is then more than 10 (25 at
  1.024 Msps).
* `buffer_size` (integer, optional, **added by this project** in v7.2.0) - The
  size of each USB transfer in bytes. It must be a positive multiple of 512, and
  the maximum is 16777216.
  * If you do not set it, each transfer contains one half of an audio batch
    (62.5 ms of samples). The minimum is 16384 bytes, and the maximum is 320000
    bytes. This is 128000 bytes at 1.024 Msps, and 320000 bytes at 2.56 Msps or
    more.
  * The original project always uses 320000 bytes. At low sample rates, this is
    longer than one audio batch, and `output_overrun_count` increases (refer to
    [[Channel usage statistics]]).
  * To get the behavior of the original project, set
    `buffer_size = 320000; buffers = 10;`.
  * RTLSDR-Airband reads this setting only when the device starts.
* `bandwidth` (integer, optional, **added by this project**) - The bandwidth of
  the filter in the tuner, in Hz. With 0 (the default), the tuner selects the
  bandwidth. You can change this setting live. Refer to
  [[Live reconfiguration via control socket]].
* `reserve_channels` (integer, optional, **added by this project**) - The number
  of channels that you can add later without a restart. You cannot use this
  setting in scan mode. Refer to [[Live reconfiguration via control socket]].
* `auto_ppm` and the other `auto_ppm_*` settings (**added by this project**) -
  Refer to [[Automatic PPM correction]].
* `centerfreq`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  required in multichannel mode) - The center frequency of the dongle. In scan
  mode, RTLSDR-Airband ignores this setting.
* `tau` (integer, optional) - The value for this device. It overrides the global
  value, and a value in a channel section overrides it. Refer to
  [[NFM deemphasis]].
