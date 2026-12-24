**Added by this project.** The original project does not have this feature.

`send_scan_freq_tags` (refer to [[Icecast metadata updates in scan mode]])
changes the Icecast metadata only when the scan goes to a new frequency. It has
no effect in multichannel mode, where the frequency of a channel does not
change.

For multichannel mode, use `send_tx_tags`. When a transmission starts,
RTLSDR-Airband sets the song title to the label of the channel. When the
transmission stops, it clears the song title.

## Enabling on a plain channel

```text
channels: (
{
   freq = 128225000;
   label = "Tower";
   outputs: (
     {
        type = "icecast";
        server = ...;
        port = ...;
        mountpoint = ...;
        send_tx_tags = true;
     }
   );
}
);
```

The audio player of the listener shows "Tower" during each transmission on this
channel, and nothing between transmissions. If you do not set `label`, it shows
the frequency (for example "128.225 MHz"). This is the same as for
`send_scan_freq_tags`.

## Text between transmissions

In v7.7.0 and later, you can show a text between transmissions. Set
`tx_tag_idle_text` in the same output:

```text
outputs: (
  {
    type = "icecast";
    (...)
    send_tx_tags = true;
    tx_tag_idle_text = "Scanning";
  }
);
```

The stream shows this text after the start of the program and after each
transmission. The delay of `shout_metadata_delay` also applies to it. You can
use this setting on a channel and on a mixer.

`tx_tag_idle_text` must be a string, and the output must have
`send_tx_tags = true`. If not, there is a configuration error.

If you do not set it, RTLSDR-Airband clears the song title after each
transmission.

## Enabling on a mixer

A mixer (refer to [[Configuring mixers]]) puts more than one channel into one
stream. Its song title shows the channel that transmits at that time:

```text
mixers:
{
  mix1:
  {
    outputs: (
      {
        type = "icecast";
        server = ...;
        port = ...;
        mountpoint = ...;
        send_tx_tags = true;
      }
    );
  };
};
```

If two or more channels transmit at the same time, the song title shows the
first one in the configuration (the lowest input number). It does not show the
other channels until this transmission stops.

## Metadata is sent in the background

In v7.4.1 and later, a separate thread sends the metadata updates to the Icecast
server. This applies to `send_tx_tags` and `send_scan_freq_tags`. In older
versions, the thread that makes the audio also sent the updates. A slow server
could then cause a short gap in the audio at the start and the end of each
transmission. A server that was not available had the same effect. Now the
updates have no effect on the audio.

Icecast 2.5 rejected all the metadata updates of versions before v7.7.0. The
audio was correct, but the song title did not change. In v7.7.0 and later, the
updates operate with Icecast 2.4 and 2.5. If the output uses `tls`, Icecast 2.5
continues to reject them.

If there are more updates than the server can accept, RTLSDR-Airband sends only
the newest one. Two metrics count the updates that did not get to the server
(refer to [[Channel usage statistics]]):

* `icecast_metadata_failure_count` - The updates that the server rejected or did
  not receive.
* `icecast_metadata_superseded_count` - The updates that a newer update
  replaced.

## Interaction with shout_metadata_delay

The global setting `shout_metadata_delay` also applies a delay to these updates.
The default is 3 seconds. The delay makes the song title agree with the audio in
the buffer of the audio player. It is in real time, and `speedup_factor` has no
effect on it when you do a test with recorded I/Q data. No value is correct for
all listeners. Refer to [[Icecast metadata updates in scan mode]].

***

**Note:** `send_tx_tags` and `send_scan_freq_tags` are for different modes. If
you set `send_tx_tags` on a channel in scan mode, RTLSDR-Airband rejects the
configuration when it starts. Use `send_scan_freq_tags` for this channel.
