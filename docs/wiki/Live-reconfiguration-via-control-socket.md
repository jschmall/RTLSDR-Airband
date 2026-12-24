**This is a fork-only feature** (merged to this fork's `main`, not present in
upstream RTLSDR-Airband). Normally, changing anything in your config file
means stopping RTLSDR-Airband, editing the file, and starting it again - a
short but real gap in your audio feed every time. This fork adds a small,
same-host-only control socket that a running instance listens on, so most
config changes can be pushed to the live process - retuning hardware,
opening or closing connections, adding/editing/removing channels - while
every other channel keeps running without interruption.

## Enabling the control socket

Add a `control_socket_path` global option to your config:

```text
control_socket_path = "/run/rtl_airband/rtl_airband.sock";
```

The directory must already exist and be writable by the user RTLSDR-Airband
runs as. The socket file itself is created with `0600` permissions (owner
read/write only) when the program starts.

### systemd: `User=`/`Group=` are required, not optional

The control socket only accepts connections from a process running as the
*exact same user* as RTLSDR-Airband itself (checked via `SO_PEERCRED`, not
just file permissions). If your systemd unit doesn't set `User=`/`Group=`,
RTLSDR-Airband runs as root - and then only a root-run client can talk to
the socket, since nothing else will ever match its UID. Add this to your
unit file, or nothing on the socket will ever answer you:

```text
[Service]
User=rtl-airband
Group=rtl-airband
```

Use whatever service account you already run RTLSDR-Airband as - it doesn't
need to be a new one, it just can't be left unset (which defaults to root).

## The easy way: `reload_diff`

You don't need to hand-craft commands for each change. Just edit your
config file as you normally would, then tell the running instance to pick
it up:

```text
echo '{"cmd":"reload_diff"}' | nc -U /run/rtl_airband/rtl_airband.sock
```

RTLSDR-Airband re-reads the file from disk, compares it against what's
currently running, applies whatever it safely can, and reports back exactly
what changed and what didn't:

```json
{"ok":true,"applied":["device 0: gain 25.00 -> 30.00","device 0: channel 2: bandwidth 5000 -> 8000"],"skipped_requires_restart":["device 0: sample_rate unchanged"]}
```

If something in the file needs a restart to take effect (see the list
below), it's reported under `skipped_requires_restart` rather than
silently ignored or half-applied. The running process is never left in an
inconsistent state - a change that can't be applied live just doesn't
happen, and everything else in the same `reload_diff` call still goes
through.

## What can be changed live

Editing the config file and running `reload_diff` picks up:

* **Center frequency** - only for a device tuned to a fixed frequency with
  several channels riding on it (see [[Multichannel mode|Configuring channels for multichannel mode]]). Scan-mode devices retune themselves
  constantly as part of normal operation and don't participate in this.
* **Gain**
* **Tuner bandwidth** (RTL-SDR devices only - the driver has no such
  setting for other SDR hardware)
* **Frequency correction** (PPM, RTL-SDR devices only)
* **Sample rate** - the heaviest of these: applying it briefly stops and
  restarts that device's USB reception while everything else keeps
  running. If the new rate fails for some reason (a flaky USB connection,
  for example) RTLSDR-Airband automatically falls back to the previous
  rate rather than leaving the device down.
* **Turning a channel or mixer on or off** - see "The `enabled` keyword",
  below.
* **Adding a channel to a device**, if you set aside room for it ahead of
  time - see "Reserving room for new channels", below. Without that,
  adding a channel still needs a restart.
* **Removing a channel.**
* **Editing an existing channel** - frequency, modulation, filters,
  squelch, its outputs, anything about it. Under the hood this is done as
  a remove-then-re-add, so there's a brief gap on *that one channel* while
  it happens - every other channel keeps running the whole time.
* **Connecting a channel's output into a mixer** - again, only if the
  mixer has room reserved for it.
* **Turning [[Automatic PPM correction]] on or off**, on a device that
  started with an `auto_ppm` key. While it's on, an unchanged `correction`
  in the file is left to auto_ppm instead of being reset.

## What still needs a restart

* Adding or removing an entire device (SDR) or mixer. How many radios and
  mixers you have is fixed for the life of the process.
* Changing what kind of SDR hardware a device uses (`type`).
* Switching a device between multichannel and scan mode.
* Anything on a scan-mode device - scan devices retune themselves on their
  own schedule and don't support live config changes at all.
* A mixer's own outputs (where its mixed audio goes) - fixed at startup.
  Which channels feed *into* the mixer can still change live.
* A device's USB buffer count, or which physical dongle it's bound to
  (`serial` or `index`).
* Anything outside `devices`/`channels`/`mixers` - the control socket path
  itself, and other top-level/global settings, are only read once at
  startup. `reload_diff` doesn't mention them at all, so restart after
  changing one.
* A device's `buffer_size`, and adding `auto_ppm` to a device that didn't
  have the key or changing the other `auto_ppm_*` settings.
* A mixer's `remote_inputs` (see [[Cross-instance mixer input]]). These are
  reported under `skipped_requires_restart`.

Some entries under `skipped_requires_restart` end in "no restart needed,
retry reload_diff". Those are a tuning command (center frequency, sample
rate, gain, bandwidth or correction) that the hardware rejected this time.
Nothing needs a restart; run `reload_diff` again.

## The `enabled` keyword

There's already a `disable` keyword for skipping a section of your config
entirely - see [[Disabling configuration sections]]. `enabled` is
different, and only relevant if you're using the control socket:

```text
channels:
(
  {
    freq = 118.3;
    enabled = false;
    outputs: ( ... );
  }
);
```

A `disable = true` channel doesn't exist as far as RTLSDR-Airband is
concerned at all - no memory is set aside for it, and turning it back on
needs a restart. An `enabled = false` channel is fully set up (its
filters, squelch, and outputs all exist) but starts out skipped by the
demodulator, and can be flipped on live with no restart at all:

```text
echo '{"cmd":"channel_enable","device":0,"channel":2}' | nc -U /run/rtl_airband/rtl_airband.sock
```

`device`/`channel` are the zero-based position of the device and channel
in your config file (device 0 is the first entry in `devices`, channel 0
is the first entry in that device's `channels`, and so on). The equivalent
`channel_disable` command turns it back off. Mixers work the same way,
keyed by name instead of position:

```text
echo '{"cmd":"mixer_enable","mixer":"mixer1"}' | nc -U /run/rtl_airband/rtl_airband.sock
```

`reload_diff` picks up `enabled`/`disable` changes in the config file too,
same as everything else on this page - you don't need to issue these
commands by hand unless you're scripting something.

## Reserving room for new channels and mixer connections

RTLSDR-Airband doesn't grow its internal data structures while running -
the memory for every channel and every mixer input is set aside once, at
startup. So adding a *new* channel (one that wasn't in the config file at
all when the process started) needs you to have reserved room for it in
advance:

```text
devices:
({
  type = "rtlsdr";
  index = 0;
  centerfreq = 120.0;
  reserve_channels = 2;   # room for 2 more channels than you're defining now
  channels:
  (
    ... # your channels go here
  )
});
```

The same idea applies to a mixer, if you expect to connect a new channel
into it later without a restart:

```text
mixers: {
  mixer1: {
    reserve_inputs = 2;   # room for 2 more mixer inputs than are connected now
    outputs: ( ... );
  }
};
```

Once you've restarted with `reserve_channels`/`reserve_inputs` set, you can
add channels (and connect them to a mixer with that headroom) any number of
times via `reload_diff`, with no further restarts, up to however much room
you reserved. Running out of reserved room is reported back as "still needs
a restart," not a silent failure or a crash - just add more headroom and
restart once when convenient.

**Note:** editing an already-live channel's mixer connection (its
`balance` or `ampfactor`) reuses the same reserved input slot it already
had, so it doesn't consume extra `reserve_inputs` headroom - only
genuinely *new* connections do.

## Individual commands

`reload_diff` is enough for day-to-day config editing, but each underlying
change is also available as a standalone command, useful for scripting or
quick one-off tweaks without touching the config file at all:

| Command | Fields | Effect |
|---|---|---|
| `retune` | `device`, `freq` (Hz) | Change a multichannel device's center frequency |
| `set_gain` | `device`, `gain` (dB) | Change a device's gain |
| `set_bandwidth` | `device`, `bandwidth` (Hz) | Change an RTL-SDR device's tuner bandwidth |
| `set_correction` | `device`, `correction` (PPM) | Change an RTL-SDR device's frequency correction (refused outside `auto_ppm_max_ppm` while auto_ppm is on) |
| `set_sample_rate` | `device`, `sample_rate` (Hz) | Change a device's sample rate |
| `channel_enable` | `device`, `channel` | Turn on an `enabled = false` channel |
| `channel_disable` | `device`, `channel` | Turn off a channel |
| `mixer_enable` | `mixer` (name) | Turn on a mixer |
| `mixer_disable` | `mixer` (name) | Turn off a mixer |
| `reload_diff` | (none) | Re-read the config file and apply whatever's safe |
| `status` | (none) | Report every device's tuning, health and channel levels, changing nothing. See [[Device health status]] |

`device` is the zero-based position of the device in the config file's
`devices` list; `channel` is likewise the position within that device's
`channels` list. Every command is sent as a single line of JSON and
answered with a single line of JSON back - either `{"ok":true}` or
`{"ok":false,"error":"..."}` explaining what went wrong (`status` and
`reload_diff` return more fields). A stalled or
misbehaving client is automatically disconnected after a short timeout, so
it can't block other commands from being processed.

Full worked example, retuning device 0 to 121.5 MHz:

```text
$ echo '{"cmd":"retune","device":0,"freq":121500000}' | nc -U /run/rtl_airband/rtl_airband.sock
{"ok":true}
```

***

**Note:** A transient hardware error (a flaky USB connection dropping one
tuning command, for example) reported by any of these commands does *not*
take the whole instance down - the underlying radio keeps running normally
and you can simply retry the command. Only the RX stream itself failing
outright is treated as a real device failure.

***

**Note:** This control socket is designed for same-host use by a trusted
local client (a script, or a management tool like
[rtl-airband-panel](https://github.com/jschmall/rtl-airband-panel)) - it
has no authentication beyond matching the daemon's own UID, and is not
meant to be exposed over the network.

***

Now you may want to read about:

* [[Disabling configuration sections]]
* [[Device health status]]
* [[Automatic PPM correction]]
* [[Configuring rdio-scanner uploads]]

or jump straight to:

* [[Running]]
