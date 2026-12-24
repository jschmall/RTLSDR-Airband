**This is a fork-only feature** (jschmall/RTLSDR-Airband v6.6.0 and later,
not present in upstream RTLSDR-Airband).

Cheap RTL-SDR dongles drift with temperature, so a `correction` value you
measured once goes stale. With `auto_ppm` on, RTLSDR-Airband keeps measuring
how far each channel's received carrier sits from its configured frequency
(the `freq_offset_hz` reading described in [[Device health status]]), turns
that into a ppm error for the dongle, and adjusts `correction` on the running
device. There's no restart and no gap in the audio.

## Syntax

Settings commented out with `#` are optional, and their default values are
shown:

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

## Explanation of keywords

* `auto_ppm` (boolean, optional) - turns automatic correction on or off. A
  device that has this key (even as `false`) can have it turned on and off
  live with `reload_diff`; see "Live changes", below.
* `auto_ppm_interval` (integer, optional) - seconds between evaluations, 5 to
  86400. Default 30.
* `auto_ppm_max_ppm` (integer, optional) - auto_ppm never sets a correction
  beyond plus or minus this many ppm, 1 to 100. Default 100. The starting
  `correction` must be inside this limit.
* `auto_ppm_max_step` (integer, optional) - the largest change, in ppm, one
  adjustment can make, 1 to 100. Default 5.
* `auto_ppm_min_voters` (integer, optional, v7.3.0 and later) - how many channels must agree
  before anything changes, 1 to 32. Default 1. It can't be more than the
  device's channels plus `reserve_channels`, and it must be 1 in scan mode.
  Set it to 2 on a device whose channels carry many different mobile radios,
  so no single transmitter can move the correction.
* `auto_ppm_deadband_hz` (integer, optional, v7.3.0 and later) - errors smaller than this many Hz
  at the channels' frequency are ignored, 0 to 1000. Default 100. See "Small
  errors are left alone", below.

auto_ppm is supported on RTL-SDR devices only. A config that sets it on any
other device type is rejected at startup.

## How it decides

* **Every channel votes**, and the median wins. A channel votes once it has
  measured at least 20 updates since the last tuning change. A channel whose
  estimate is more than 1.5 ppm from the median, such as an offset-carrier
  ATC site, is ignored. If the remaining channels spread over more than
  2 ppm, nothing changes.
* **Hard limits.** No correction outside `auto_ppm_max_ppm` is ever set.
  Estimates that would put the dongle more than 100 ppm off are treated as
  bad measurements. One adjustment moves at most `auto_ppm_max_step` ppm.
* **Small errors are left alone.** auto_ppm ignores an error under 1 ppm, or
  under `auto_ppm_deadband_hz` at the channels' frequency, whichever is
  larger. The correction is a whole number of ppm, so chasing less than 1 ppm
  only flips it between neighbours. The Hz term only matters below 100 MHz: at
  42 MHz the default 100 Hz is 2.4 ppm, where ordinary transmitter tolerance
  is several ppm. Set it to 0 to use only the 1 ppm floor.
* **Hysteresis.** Once an error has been inside that band, it has to grow 25%
  past it (1.25 ppm at the floor) before auto_ppm acts again. A dongle sitting
  halfway between two whole-ppm values therefore doesn't flip between them.
  The cost is that a steady error between 1 and 1.25 ppm is left alone.
* **It waits for confirmation.** An error has to show up with the same sign
  in two evaluations in a row, the second from newer transmissions, before
  anything changes. Each step takes at least two `auto_ppm_interval`s.
* **A lone channel far off is doubted once settled.** After two or more
  channels have agreed the error is small, one channel voting on its own that
  wants a change of more than 5 ppm is ignored until another channel agrees.
  That's usually a transmitter off its assigned frequency. Before that point a
  single channel is trusted, so one good reference can still correct a dongle
  that starts well off.
* **It turns itself off if things get worse.** If the error grows after two
  adjustments in a row in the same direction, auto_ppm puts the configured
  `correction` back, stops, and logs an error. The control socket's `status`
  command then shows the reason (`disabled_reason`). A `reload_diff` or a
  restart turns it back on.
* **Nothing is saved.** Each start begins from the config's `correction`.
  Every adjustment is logged, e.g. `Device #0: auto_ppm correction 2 -> 4 ppm
  (...)`. Copy the value into the config once it settles.

## What it can measure

* AM and analog FM voice channels measure accurately (about 0.1 ppm on a NOAA
  weather carrier).
* Digital channels with no carrier, such as P25 control channels, can read
  about 1 ppm high and pull the result.
* Offsets are only measured while squelch is open. A transmitter that never
  stops (NOAA weather, a control channel) needs a manual `squelch_threshold`
  (see [[Manual squelch setting]]), because automatic squelch learns a
  constant carrier as the noise floor and never opens.
* Land-mobile base stations are allowed a few ppm of error themselves, which
  is why the median of several channels is used. A device with a single
  channel that hears several different transmitters (for example tower and
  aircraft on one airband frequency) can hunt; leave auto_ppm off there.
* In scan mode only the frequency currently being received votes.

## Live changes

With the [[control socket|Live reconfiguration via control socket]] enabled:

* `reload_diff` can turn auto_ppm on or off for a device that started with an
  `auto_ppm` key (`true` or `false`). Adding the key to a device that didn't
  have it, or changing any of the other `auto_ppm_*` keys, needs a restart.
* While auto_ppm is on, `reload_diff` leaves an unchanged `correction` alone
  instead of resetting the learned value (it reports `correction unchanged in
  config, left to auto_ppm`). A changed `correction` is applied and becomes
  the new starting point.
* `set_correction` still works, but refuses values outside
  `auto_ppm_max_ppm`.

## Watching it work

The control socket's `status` command reports an `auto_ppm` object for each
device (`null` when it isn't configured), with fields including
`residual_ppm`, `contributing`, `rejected`, `adjustments`, `clamped`,
`converged`, `settled`, `pending_count`, `deadband_ppm` and
`disabled_reason`. See [[Device health status]].

The stats file (see [[Channel usage statistics]]) adds, for auto_ppm devices
only, `device_ppm_correction` (the correction in use),
`device_auto_ppm_residual_ppm` (the further correction auto_ppm estimates is
still needed) and `device_auto_ppm_adjustment_count`.

Now you may want to read about:

* [[Device health status]]
* [[Configuring RTLSDR devices]]
* [[Live reconfiguration via control socket]]
