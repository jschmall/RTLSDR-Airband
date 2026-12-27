**Added by this project** (v6.6.0 and later). The original project does not have
this feature.

The frequency of a low-cost RTL-SDR dongle drifts when its temperature changes.
As a result, a `correction` that you measured one time does not stay correct.

If you enable `auto_ppm`, RTLSDR-Airband continuously measures the difference
between each received carrier and the frequency in the configuration. This is
the value `freq_offset_hz` in [[Device health status]]. From this, it calculates
the error of the dongle in ppm, and adjusts `correction` during operation. There
is no restart and no gap in the audio.

## Syntax

A `#` at the start of a line identifies an optional setting, and the line shows
its default value.

```text
devices:
({
  type = "rtlsdr";
  index = 0;
  gain = 25.0;
  correction = 2;              # starting point; auto_ppm adjusts from here
  auto_ppm = true;
# auto_ppm_interval = 30;
# auto_ppm_max_ppm = 100;
# auto_ppm_max_step = 5;
# auto_ppm_min_voters = 1;
# auto_ppm_deadband_hz = 100;
  centerfreq = 120.0;
  channels: ( ... );
});
```

## Explanation of settings

* `auto_ppm` (boolean, optional) - Enables or disables the automatic correction.
  If a device has this setting (also with the value `false`), you can enable and
  disable it live with `reload_diff`. Refer to [Live changes](#live-changes).
* `auto_ppm_interval` (integer, optional) - The number of seconds between
  evaluations, from 5 to 86400. The default is 30.
* `auto_ppm_max_ppm` (integer, optional) - The limit for the correction in ppm,
  positive or negative, from 1 to 100. The default is 100. The initial
  `correction` must be in this limit.
* `auto_ppm_max_step` (integer, optional) - The largest change in ppm that one
  adjustment can make, from 1 to 100. The default is 5.
* `auto_ppm_min_voters` (integer, optional, v7.3.0 and later) - The number of
  channels that must agree before there is an adjustment, from 1 to 32. The
  default is 1.
  * The value cannot be more than the number of channels of the device plus
    `reserve_channels`. In scan mode, it must be 1.
  * Set it to 2 if the channels of the device receive many different mobile
    radios. Then one transmitter cannot change the correction.
* `auto_ppm_deadband_hz` (integer, optional, v7.3.0 and later) - RTLSDR-Airband
  ignores errors that are less than this number of Hz, from 0 to 1000. The
  default is 100. Refer to "Small errors have no effect" in
  [How it decides](#how-it-decides).

One setting is in the channel section, not in the device section:

* `ppm_reference` (boolean, optional, v7.8.0 and later) - With `false`,
  RTLSDR-Airband does not use the frequency error of this channel. The default
  is `true`. Refer to
  [Channels that do not vote](#channels-that-do-not-vote).

You can use `auto_ppm` only with RTL-SDR dongles. If a device of a different
type has this setting, RTLSDR-Airband rejects the configuration when it starts.

## How it decides

* **Each channel has a vote,** and the median is the result. After each change
  of the frequency, a channel can vote when it has 20 measurements.
  RTLSDR-Airband ignores a channel if its error is more than 1.5 ppm from the
  median, for example a station with an offset carrier. If the difference
  between the remaining channels is more than 2 ppm, there is no adjustment.
* **There are fixed limits.** RTLSDR-Airband never sets a correction that is out
  of the `auto_ppm_max_ppm` limit. If the calculated error of the dongle is more
  than 100 ppm, it ignores the measurement. One adjustment is never more than
  `auto_ppm_max_step` ppm.
* **Small errors have no effect.** RTLSDR-Airband ignores an error of less than
  1 ppm, or of less than `auto_ppm_deadband_hz`, whichever is larger.
  * The correction is an integer. If the program adjusted it for errors of less
    than 1 ppm, it would only change between two adjacent values.
  * The limit in Hz is important only below 100 MHz. At 42 MHz, the default of
    100 Hz is 2.4 ppm. At this frequency, a usual transmitter can have an error
    of some ppm.
  * Set `auto_ppm_deadband_hz` to 0 to use only the limit of 1 ppm.
* **There is hysteresis.** After an error is in this range, it must become 25%
  larger than the limit before the next adjustment. For the 1 ppm limit, this is
  1.25 ppm. As a result, a dongle with an error between two integers does not
  change continuously between them. But RTLSDR-Airband does not correct a
  constant error between 1 and 1.25 ppm.
* **An error must occur two times.** Before there is an adjustment, two
  sequential evaluations must show an error with the same sign. The second
  evaluation must use newer transmissions. For this reason, each adjustment
  takes a minimum of two times `auto_ppm_interval`.
* **One channel alone cannot make a large change after the correction is
  stable.** The correction is stable when two or more channels agreed that the
  error is small. After that, one channel can try to change the correction by
  more than 5 ppm. RTLSDR-Airband ignores it until a second channel agrees,
  because the cause is usually a transmitter with an incorrect frequency. Before
  the correction is stable, one channel is sufficient. As a result, one good
  channel can correct a dongle that has a large error at the start.
* **It stops if the error increases.** If the error increases after two
  sequential adjustments in the same direction, RTLSDR-Airband disables
  `auto_ppm`. It sets `correction` back to the value in the configuration, and
  writes an error to the log. The `status` command of the control socket then
  shows the reason (`disabled_reason`). To enable it again, use `reload_diff` or
  a restart.
* **RTLSDR-Airband does not save the result.** Each start uses the `correction`
  in the configuration. The log shows each adjustment, for example
  `Device #0: auto_ppm correction 2 -> 4 ppm (...)`. When the value is stable,
  write it in the configuration file.

## Channels that do not vote

In v7.8.0 and later, you can keep a channel out of the vote. Set
`ppm_reference = false` in the channel section. Use this for a digital channel
without a carrier, such as a P25 control channel:

```text
  channels: (
    {
      freq = 154.0;
      modulation = "nfm";
      ppm_reference = false;
      outputs: ( ... );
    }
  );
```

* The channel continues to operate. Its audio and its outputs do not change.
* The channel does not count for `auto_ppm_min_voters`. If the device does not
  have sufficient channels that vote, RTLSDR-Airband rejects the configuration
  when it starts. After a live change, it keeps the correction that it has, and
  `reason` in the `status` reply shows the cause.
* You cannot use this setting in scan mode. Set `auto_ppm = false` for the
  device.

## What it can measure

* For AM and analog FM voice channels, the measurement is accurate
  (approximately 0.1 ppm on a NOAA weather carrier).
* For digital channels without a carrier, such as P25 control channels, the
  value can be approximately 1 ppm too high. This has an effect on the result.
  To prevent this, refer to
  [Channels that do not vote](#channels-that-do-not-vote).
* RTLSDR-Airband measures only when the squelch is open. Some transmitters never
  stop, for example NOAA weather or a control channel. The automatic squelch
  uses such a constant carrier as the noise floor and never opens. For these
  channels, set `squelch_threshold` manually. Refer to
  [[Manual squelch setting]].
* The regulations permit an error of some ppm for land-mobile base stations.
  This is why RTLSDR-Airband uses the median of more than one channel. If a
  device has only one channel and that channel receives different transmitters,
  the correction can change continuously. An example is the tower and the
  aircraft on one airband frequency. Do not use `auto_ppm` on such a device.
* In scan mode, only the frequency that the device receives at that time has a
  vote.

## Live changes

If the [[control socket|Live reconfiguration via control socket]] is enabled:

* `reload_diff` can enable or disable `auto_ppm`, if the device had an
  `auto_ppm` setting (`true` or `false`) at the start. A restart is necessary to
  add this setting to a device, or to change the other `auto_ppm_*` settings.
* If `auto_ppm` is enabled and you did not change `correction` in the file,
  `reload_diff` keeps the automatic value. It then reports
  `correction unchanged in config, left to auto_ppm`. If you changed
  `correction`, `reload_diff` applies the new value, and `auto_ppm` continues
  from there.
* `reload_diff` can change `ppm_reference`. It removes and adds again the
  channel that you changed and all the channels after it on the device. This
  causes a short gap in their audio.
* You can use `set_correction`, but it rejects values out of the
  `auto_ppm_max_ppm` limit.

## Watching it work

If a device has an `auto_ppm` setting, RTLSDR-Airband writes one of these lines
to the log at the start:

* `auto_ppm: on for 1 of 2 devices` - The number of devices that have
  `auto_ppm = true`, and the number of all devices.
* `auto_ppm: off (reload_diff can turn it on)` - Each `auto_ppm` setting is
  `false`. RTLSDR-Airband does not change the correction.

Version 7.10.0 and earlier versions write `auto_ppm: started` in the two cases.

The `status` command of the control socket shows an `auto_ppm` object for each
device (`null` if you did not configure it). Its fields include `residual_ppm`,
`contributing`, `rejected`, `adjustments`, `clamped`, `converged`, `settled`,
`pending_count`, `deadband_ppm` and `disabled_reason`. Refer to
[[Device health status]].

The statistics file (refer to [[Channel usage statistics]]) has three more
metrics for these devices:

* `device_ppm_correction` - The correction that the device uses.
* `device_auto_ppm_residual_ppm` - The remaining error that RTLSDR-Airband
  calculates.
* `device_auto_ppm_adjustment_count` - The number of adjustments.

You can now read:

* [[Device health status]]
* [[Configuring RTLSDR devices]]
* [[Live reconfiguration via control socket]]
