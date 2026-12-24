***

**Note:** The original project removed the MiriSDR driver in its v7.0.0. For
this reason, this project does not have the driver in v7.1.0 and later. To use a
Mirics device, use an older version, or use SoapySDR with an applicable plugin.
If a build includes the driver, `rtl_airband -v` shows `mirisdr` on the
`Features:` line.

***

libmirisdr-4 is an open-source alternative to the binary driver from SDRPlay.
(The SDRPlay RSP devices use a chipset with the brand name Mirics.) In December
2017, libmirisdr-4 operated correctly only with the RSP1:

* For the RSP1, and for Mirics-based DVB-T dongles that identify themselves as
  an RSP1, libmirisdr-4 is satisfactory.
* For other RSP types (RSP2, RSP1A), the gain control does not operate well. For
  these devices, use SoapySDR with the SoapySDRPlay plugin and the closed-source
  driver from SDRPlay.

## Syntax

This is the configuration of a MiriSDR device. A `#` at the start of a line
identifies an optional setting, and the line shows its default value.

```text
devices:
({
  type = "mirisdr";
  index = 0;
# serial = "00000384";
  gain = 6;
# correction = 0;
# mode = "multichannel";
# sample_rate = 2.56;
# num_buffers = 10;
  centerfreq = 120.0;
# tau = 200;
  channels: ( ... );
});
```

## Explanation of settings

* `type` (string, required) - The type of the device.
* One of these two settings is necessary. If you set the two of them,
  RTLSDR-Airband uses `serial`:
  * `serial` (string) - The serial number of the MiriSDR device. This number
    does not change after a reboot, or if you connect the devices in a different
    sequence. For this reason, `serial` is better than `index`.
  * `index` (integer) - The index number of the MiriSDR device.
* `gain` (integer, required) - The gain of the device. To find the range for
  your device, use the `miri_sdr` program, which is part of libmirisdr-4.
* `correction` (integer, optional) - The correction for the frequency error of
  the device. The libmirisdr-4 library cannot set a correction in ppm, so use a
  value in hertz. If the device tunes too high, use a positive value. If it
  tunes too low, use a negative value. The default is 0.
* `mode` (string, optional) - The mode of the device, `"multichannel"` or
  `"scan"`. The default is `"multichannel"`.
* `sample_rate`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  optional) - The sample rate of the device. In multichannel mode, this is also
  the bandwidth that the device receives, and all your channels must be in it.
  * The default is 2.56 Msps.
  * Values up to approximately 8.96 Msps usually operate well. This gives a
    bandwidth of approximately 9 MHz (4.5 MHz on each side of the center
    frequency).
  * The sensitivity of the device decreases at the edges of the band. For this
    reason, the largest bandwidth that you can use is approximately 7 MHz.
* `num_buffers` (integer, optional) - The number of memory buffers for USB
  transfers. The default is 10. If you use more than three devices at the same
  time, it can be necessary to decrease this value. This also applies if you get
  errors such as "Failed to submit transfer 12!".
* `centerfreq`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  required in multichannel mode) - The center frequency of the device. In scan
  mode, RTLSDR-Airband ignores this setting.
* `tau` (integer, optional) - The value for this device. It overrides the global
  value, and a value in a channel section overrides it. Refer to
  [[NFM deemphasis]].
