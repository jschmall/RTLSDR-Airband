**This is a fork-only feature** (jschmall/RTLSDR-Airband v6.4.0 and later,
not present in upstream RTLSDR-Airband).

To set up an SDR well you need to know two things: how close its input is to
clipping (is the gain too high?), and how far off-frequency its oscillator is
(is `correction` right?). This fork measures both while the program runs and
reports them through the [[control socket|Live reconfiguration via control socket]] and the [[stats file|Channel usage statistics]].

## The `status` command

With `control_socket_path` set, send `{"cmd":"status"}` to get a snapshot of
every device:

```text
$ echo '{"cmd":"status"}' | nc -U /run/rtl_airband/rtl_airband.sock
{"ok":true,"version":"7.4.1","devices":[{"index":0,"driver":"rtlsdr","state":"running",
 "mode":"multichannel","centerfreq":120000000,"sample_rate":2560000,"gain":25.4,
 "correction":2,"bandwidth":0,"peak_dbfs":-6.2,"clipped_samples":0,...,
 "channels":[{"index":0,"enabled":true,"freq_idx":0,"squelch_open":false,
 "freqs":[{"freq":118300000,"label":"Tower","modulation":"am","noise_dbfs":-38.1,
 "signal_dbfs":-37.9,"freq_offset_hz":-212.4,"freq_offset_updates":143,...}]}],
 "auto_ppm":null}]}
```

(Line breaks added; the reply is one line.) It's read-only and changes
nothing.

For each **device** it reports:

* its tuning as the driver reports it: `centerfreq`, `sample_rate`, `gain`
  (the gain the tuner actually took, which may differ from the config value
  by one step), `correction` and tuner `bandwidth`;
* `peak_dbfs` and `clipped_samples` (see below);
* health counters: `buffer_overflows`, `buffer_underruns`, `retune_failures`,
  `output_overruns`;
* `auto_ppm`: the [[Automatic PPM correction]] state, or `null` when it isn't
  configured.

For each **channel**: `enabled`, `squelch_open` and, in scan mode, `freq_idx`
(which frequency is being received). For each of its **frequencies**:
`noise_dbfs`, `signal_dbfs`, `freq_offset_hz` and `freq_offset_updates`.

A value that hasn't been measured yet is `null`. Channels are addressed by
device and channel position in the config file (both zero-based), like the
other control socket commands.

## Clipping: `peak_dbfs` and `clipped_samples`

* `peak_dbfs` is the strongest sample the SDR's analog-to-digital converter
  produced in the last second, relative to its full scale. 0 dBFS means it is
  clipping; the distance below 0 is your headroom.
* `clipped_samples` counts samples that hit full scale since the program
  started. If it keeps climbing, lower the gain.

Clipping distorts every channel on the device, not just the strong one, and
shows up as [[audio bleeding between channels|Troubleshooting#audio-bleeding-between-channels]].

## Frequency error: `freq_offset_hz`

`freq_offset_hz` is how far the received carrier sits from the frequency in
your config, in Hz, measured while that channel's squelch is open and
smoothed over many transmissions. `freq_offset_updates` counts how many
measurements went into it.

If every channel on a device is off by about the same number of parts per
million, the device's `correction` is off by that much. To turn Hz into ppm,
divide by the channel frequency in MHz: -212 Hz at 118.3 MHz is about
-1.8 ppm. If the carriers read low (negative), the dongle tunes high, so
raise `correction` by that many ppm (round to a whole number).
[[Automatic PPM correction]] does this for you on RTL-SDR devices.

Things to know when reading it:

* A transmitter can be off its own frequency. Land-mobile base stations are
  allowed a few ppm, and some airband sites deliberately transmit on an
  offset carrier (2.5 to 7.5 kHz). Trust what most channels agree on.
* Digital signals without a carrier (P25 control channels) can read about
  1 ppm high.
* A transmitter that never stops needs a [[manual squelch|Manual squelch setting]]
  setting, or squelch never opens and nothing is measured.
* It works whether `afc` is on or off.

## In the stats file

If `stats_filepath` is set, the same measurements are written for graphing
over time:

| Metric | Meaning |
|---|---|
| `device_peak_dbfs{device}` | `peak_dbfs` above. Omitted until the first one-second window completes. |
| `device_clipped_sample_count{device}` | `clipped_samples` above. |
| `channel_freq_offset_hz{freq,label}` | `freq_offset_hz` above. Omitted for a frequency with no transmission yet. |

Now you may want to read about:

* [[Automatic PPM correction]]
* [[Channel usage statistics]]
* [[Live reconfiguration via control socket]]
