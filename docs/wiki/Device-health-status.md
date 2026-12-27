**Added by this project** (v6.4.0 and later). The original project does not have
this feature.

To adjust a device correctly, you must know two things:

* How near the input is to clipping. This shows if the gain is too high.
* The frequency error of the oscillator. This shows if the `correction` is
  right.

RTLSDR-Airband measures these values during operation. You can read them through
the [[control socket|Live reconfiguration via control socket]] and in the
[[statistics file|Channel usage statistics]].

## The `status` command

Set `control_socket_path`, and send `{"cmd":"status"}` to get the data of all
devices at that time:

```text
$ echo '{"cmd":"status"}' | nc -U /run/rtl_airband/rtl_airband.sock
{"ok":true,"version":"7.10.0","devices":[{"index":0,"driver":"rtlsdr","state":"running",
 "mode":"multichannel","centerfreq":120000000,"sample_rate":2560000,"gain":25.4,
 "correction":2,"bandwidth":0,"peak_dbfs":-6.2,"clipped_samples":0,...,
 "channels":[{"index":0,"enabled":true,"ppm_reference":true,"freq_idx":0,"squelch_open":false,
 "freqs":[{"freq":118300000,"label":"Tower","modulation":"am","noise_dbfs":-38.1,
 "signal_dbfs":-37.9,"freq_offset_hz":-212.4,"freq_offset_updates":143,...}]}],
 "auto_ppm":null}]}
```

(The reply is one line. The example has line breaks to make it easier to read.)
This command only reads data. It does not change the instance.

For each **device**, the reply contains:

* `centerfreq`, `sample_rate`, `gain`, `correction` and `bandwidth` (of the
  tuner), as the driver gives them. The gain can be different from the
  configuration by one step, because the tuner supports only some values.
* `peak_dbfs` and `clipped_samples`. Refer to
  [Clipping](#clipping-peak_dbfs-and-clipped_samples).
* The health counters: `buffer_overflows`, `buffer_underruns`, `retune_failures`
  and `output_overruns`.
* `auto_ppm`: the status of [[Automatic PPM correction]], or `null` if you did
  not configure it.

For each **channel**, the reply contains `enabled`, `squelch_open` and
`ppm_reference` (v7.8.0 and later, refer to [[Automatic PPM correction]]). In scan
mode, it also contains `freq_idx`, which shows the frequency that the device
receives at that time. For each **frequency** of the channel, it contains
`noise_dbfs`, `signal_dbfs`, `freq_offset_hz` and `freq_offset_updates`.

Do not compare `noise_dbfs` and `signal_dbfs` with `peak_dbfs`, because their
scale is different. It is correct for noise, but not for a carrier. With
`fft_size = 512`, a steady carrier shows approximately 18 dB more than its
correct level. This increases by 3 dB each time you multiply `fft_size` by two.
The maximum value is 0. The setting `squelch_threshold` and the `channel_dbfs`
metrics in the statistics file use the same scale.

If there is no measurement of a value, the value is `null`. The position of the
device and of the channel in the configuration file identifies the channel, as
for the other commands of the control socket. The first position is 0.

## Clipping: `peak_dbfs` and `clipped_samples`

* `peak_dbfs` is the strongest sample from the analog-to-digital converter in
  the last second, relative to its full scale. At 0 dBFS, there is clipping. The
  difference between the value and 0 is the margin that you have.
* `clipped_samples` is the number of samples at full scale from the start of the
  program. If this number continues to increase, decrease the gain.

Clipping causes distortion on all channels of the device, not only on the strong
one. You can hear it as
[audio from other channels](Troubleshooting#audio-bleeding-between-channels).

## Frequency error: `freq_offset_hz`

`freq_offset_hz` is the difference in Hz between the received carrier and the
frequency in the configuration. RTLSDR-Airband measures it when the squelch of
the channel is open, and calculates an average from many transmissions.
`freq_offset_updates` is the number of measurements.

If the `correction` of a device is incorrect, all its channels have
approximately the same error in parts per million (ppm). To adjust it:

1. Divide the error in Hz by the frequency of the channel in MHz. The result is
   the error in ppm. For example, -212 Hz at 118.3 MHz is approximately -1.8
   ppm.
2. If the error is negative, the dongle tunes too high. Increase `correction` by
   this number of ppm.
3. If the error is positive, decrease `correction`.
4. Use the nearest integer.

[[Automatic PPM correction]] does this automatically for RTL-SDR dongles.

When you read this value, remember:

* A transmitter can also have a frequency error. The regulations permit an error
  of some ppm for land-mobile base stations. Some airband stations transmit on a
  different carrier frequency on purpose (an offset of 2.5 to 7.5 kHz). Use the
  value on which most channels agree.
* Digital signals without a carrier (P25 control channels) can show
  approximately 1 ppm too much.
* If a transmitter never stops, set the
  [[squelch manually|Manual squelch setting]]. If you do not, the squelch never
  opens and there is no measurement.
* The `afc` setting has no effect on this measurement.

## In the stats file

If you set `stats_filepath`, RTLSDR-Airband also writes these measurements to
the statistics file. You can then make graphs of them:

| Metric | Meaning |
|---|---|
| `device_peak_dbfs{device}` | The same as `peak_dbfs`. It is in the file after the first second of operation. |
| `device_clipped_sample_count{device}` | The same as `clipped_samples`. |
| `channel_freq_offset_hz{freq,label}` | The same as `freq_offset_hz`. It is not in the file if there was no transmission on this frequency. |

You can now read:

* [[Automatic PPM correction]]
* [[Channel usage statistics]]
* [[Live reconfiguration via control socket]]
