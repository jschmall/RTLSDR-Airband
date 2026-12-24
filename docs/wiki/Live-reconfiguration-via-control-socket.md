**Added by this project.** The original project does not have this feature.

Without this feature, you must stop RTLSDR-Airband, change the configuration
file and start the program again. This always causes a short gap in the audio.
With the control socket, you can make most changes to an instance during
operation. For example, you can tune a device to a different frequency, or add,
change and remove channels. The other channels continue without a gap.

The control socket is local. Only programs on the same computer can use it.

## Enabling the control socket

Add the global setting `control_socket_path` to the configuration file:

```text
control_socket_path = "/run/rtl_airband/rtl_airband.sock";
```

The directory must exist, and the user of RTLSDR-Airband must have permission to
write to it. When the program starts, it creates the socket file with the
permissions `0600`. Only the owner can read and write it.

### systemd: `User=`/`Group=` are required, not optional

The control socket accepts only connections from a process of the *same user* as
RTLSDR-Airband. It examines this with `SO_PEERCRED`, so the file permissions are
not sufficient. If the systemd unit does not set `User=` and `Group=`,
RTLSDR-Airband operates as root. Then only a client that operates as root can
use the socket. Add these lines to your unit file:

```text
[Service]
User=rtl-airband
Group=rtl-airband
```

Use the service account that you already use for RTLSDR-Airband. A new account
is not necessary.

## The easy way: `reload_diff`

It is not necessary to write a command for each change. Change the configuration
file as usual, and then send this command to the instance:

```text
echo '{"cmd":"reload_diff"}' | nc -U /run/rtl_airband/rtl_airband.sock
```

RTLSDR-Airband reads the file again and compares it with the settings that it
uses. It applies all the changes that it can safely make. Its reply shows which
changes it made and which it did not make:

```json
{"ok":true,"applied":["device 0: gain 25.00 -> 30.00","device 0: channel 2: bandwidth 5000 -> 8000"],"skipped_requires_restart":["device 0: sample_rate unchanged"]}
```

If a change requires a restart, the reply shows it in
`skipped_requires_restart`. RTLSDR-Airband does not make a part of such a
change, so the settings always agree with each other. It applies the other
changes from the same `reload_diff`.

## What can be changed live

You can change these items in the configuration file and apply them with
`reload_diff`:

* **The center frequency**, only for a device in
  [[multichannel mode|Configuring channels for multichannel mode]]. A device in
  scan mode continuously changes its frequency.
* **The gain.**
* **The bandwidth of the tuner**, only for RTL-SDR dongles. The drivers of other
  devices do not have this setting.
* **The frequency correction** in ppm, only for RTL-SDR dongles.
* **The sample rate.** This change has the largest effect. It stops the USB
  reception of that device for a short time and starts it again. The other
  devices continue. If the new rate is not successful, for example because of a
  bad USB connection, RTLSDR-Airband automatically goes back to the previous
  rate.
* **A channel or a mixer that you enable or disable.** Refer to
  [The `enabled` setting](#the-enabled-setting).
* **A new channel on a device**, if you reserved space for it. Refer to
  [Reserving room](#reserving-room-for-new-channels-and-mixer-connections). If
  you did not, a restart is necessary.
* **A channel that you remove.**
* **A change to a channel**: its frequency, modulation, filters, squelch,
  outputs and all other settings. RTLSDR-Airband removes the channel and adds it
  again. This causes a short gap on *that channel* only.
* **A new connection from a channel to a mixer**, if you reserved space for it
  in the mixer.
* **[[Automatic PPM correction]]**, which you can enable or disable on a device
  that had an `auto_ppm` setting at the start. If it is enabled and you did not
  change `correction` in the file, RTLSDR-Airband keeps the automatic value.

## What still needs a restart

* A new device or mixer, or one that you remove. The number of devices and
  mixers cannot change during operation.
* The type of a device (`type`).
* A change between multichannel mode and scan mode.
* All changes to a device in scan mode. These devices do not support live
  changes.
* The outputs of a mixer. But you can change live which channels go to the
  mixer.
* The number of USB buffers of a device, or the dongle that it uses (`serial` or
  `index`).
* All settings that are not in the `devices` list or the `mixers` section, for
  example `control_socket_path` and the other global settings. RTLSDR-Airband
  reads them only when it starts. `reload_diff` does not tell you about them, so
  restart the instance after you change one.
* The `buffer_size` of a device.
* The `auto_ppm` setting, if the device did not have it at the start, and the
  other `auto_ppm_*` settings.
* The `remote_inputs` of a mixer (refer to [[Cross-instance mixer input]]). The
  reply shows them in `skipped_requires_restart`.

Some items in `skipped_requires_restart` end with "no restart needed, retry
reload_diff". For these items, the hardware rejected a change of the center
frequency, sample rate, gain, bandwidth or correction. A restart is not
necessary. Send `reload_diff` again.

## The `enabled` setting

The `disable` setting tells RTLSDR-Airband to ignore a section of the
configuration. Refer to [[Disabling configuration sections]]. The `enabled`
setting is different, and it is useful only with the control socket:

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

* With `disable = true`, RTLSDR-Airband ignores the channel and does not reserve
  memory for it. A restart is necessary to use the channel again.
* With `enabled = false`, RTLSDR-Airband prepares the channel with its filters,
  squelch and outputs, but does not demodulate it. You can enable it live,
  without a restart:

```text
echo '{"cmd":"channel_enable","device":0,"channel":2}' | nc -U /run/rtl_airband/rtl_airband.sock
```

`device` and `channel` are the positions of the device and the channel in the
configuration file. The first position is 0. For example, device 0 is the first
element of the `devices` list. Channel 0 is the first element of the `channels`
list of that device. To disable the channel again, use the command
`channel_disable`.

The commands for mixers are almost the same, but they use the name of the mixer:

```text
echo '{"cmd":"mixer_enable","mixer":"mixer1"}' | nc -U /run/rtl_airband/rtl_airband.sock
```

`reload_diff` also applies changes to `enabled` and `disable` in the
configuration file. It is not necessary to send these commands manually, but you
can use them in scripts.

## Reserving room for new channels and mixer connections

RTLSDR-Airband reserves the memory for all channels and all mixer inputs when it
starts. It cannot increase this memory during operation. If you want to add a
*new* channel later, reserve space for it before the start:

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

If you want to connect new channels to a mixer later, also reserve space in the
mixer:

```text
mixers: {
  mixer1: {
    reserve_inputs = 2;   # room for 2 more mixer inputs than are connected now
    outputs: ( ... );
  }
};
```

Restart the instance one time after you set `reserve_channels` or
`reserve_inputs`. You can then add channels and connect them to a mixer with
`reload_diff`, up to the number that you reserved. If there is no more space,
the reply tells you that a restart is necessary. Then increase the number and
restart the instance.

**Note:** If you change the `balance` or the `ampfactor` of a connection between
a channel and a mixer, RTLSDR-Airband uses the same mixer input again. Only a
*new* connection uses more of the reserved space.

## Individual commands

For usual changes, `reload_diff` is sufficient. But there is also a command for
each change. You can use these commands in scripts, or to make a quick change
without the configuration file:

| Command | Fields | Effect |
|---|---|---|
| `retune` | `device`, `freq` (Hz) | Changes the center frequency of a device in multichannel mode |
| `set_gain` | `device`, `gain` (dB) | Changes the gain of a device |
| `set_bandwidth` | `device`, `bandwidth` (Hz) | Changes the bandwidth of the tuner of an RTL-SDR dongle |
| `set_correction` | `device`, `correction` (ppm) | Changes the frequency correction of an RTL-SDR dongle. If `auto_ppm` is enabled, it rejects values out of the `auto_ppm_max_ppm` limit |
| `set_sample_rate` | `device`, `sample_rate` (Hz) | Changes the sample rate of a device |
| `channel_enable` | `device`, `channel` | Enables a channel that has `enabled = false` |
| `channel_disable` | `device`, `channel` | Disables a channel |
| `mixer_enable` | `mixer` (name) | Enables a mixer |
| `mixer_disable` | `mixer` (name) | Disables a mixer |
| `reload_diff` | (none) | Reads the configuration file again and applies the changes that it can safely make |
| `status` | (none) | Shows the frequency, the health and the channel levels of all devices, and changes nothing. Refer to [[Device health status]] |

`device` is the position of the device in the `devices` list, and `channel` is
the position in the `channels` list of that device. The first position is 0.

Each command is one line of JSON, and so is the reply. The reply is
`{"ok":true}`, or `{"ok":false,"error":"..."}` with the cause of the problem.
The replies to `status` and `reload_diff` have more fields. If a client does not
operate correctly, RTLSDR-Airband disconnects it after a short time, so that it
does not block other commands.

This example tunes device 0 to 121.5 MHz:

```text
$ echo '{"cmd":"retune","device":0,"freq":121500000}' | nc -U /run/rtl_airband/rtl_airband.sock
{"ok":true}
```

***

**Note:** A temporary hardware error in one of these commands does *not* stop
the instance. For example, a bad USB connection can cause one command to fail.
The device continues to operate, and you can send the command again.
RTLSDR-Airband reports a device failure only if the reception stops.

***

**Note:** The control socket is for local clients that you trust, such as a
script or [rtl-airband-panel](https://github.com/jschmall/rtl-airband-panel). It
has no authentication other than the user ID. Do not make it available through
the network.

***

You can now read:

* [[Disabling configuration sections]]
* [[Device health status]]
* [[Automatic PPM correction]]
* [[Configuring rdio-scanner uploads]]
* [[Configuring Broadcastify Calls uploads]]

As an alternative, continue with:

* [[Running]]
