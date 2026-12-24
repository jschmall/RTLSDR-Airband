When you listen to a channel in scan mode, you possibly want to know the
frequency of a transmission. An analog scanner shows the frequency on its
display. In the foreground, RTLSDR-Airband shows it adjacent to the waterfall.

The waterfall is satisfactory if you listen through a PulseAudio output, because
the delay is short. But the delay of an Icecast stream can be some seconds. When
you look at the waterfall, it is possible that the transmission stopped and the
scan continued. Also, other listeners cannot see your waterfall.

To help with this, an Icecast stream can include metadata with the audio, for
example the stream title, the genre or the song title. The source can change the
metadata during the stream, and the audio player shows the change.
RTLSDR-Airband uses this to send the frequency. Each time the scan stops at a
frequency, RTLSDR-Airband sets the song title to this frequency or to its label.

## Enabling metadata updates

To enable the metadata updates of an output, set `send_scan_freq_tags`:

```text
outputs: (
{
   type = "icecast";
   server = ...;
   port = ...;
   mountpoint = ...;
   send_scan_freq_tags = true;
}
...
);
```

This setting has no effect in multichannel mode.

## Assigning textual labels to frequencies

This example has a list of frequencies without labels:

```text
channels: (
{
   freqs = ( 126300000, 121500000, 128225000, 131375000 );
   ...
}
);
```

If the scan stops at the third frequency, the song title is "128.225 MHz". To
show a name as an alternative, add labels:

```text
channels: (
{
   freqs = ( 126300000, 121500000, 128225000, 131375000 );
   labels = ( "Radar", "Emergency", "Tower", "Ground" );
   ...
}
);
```

`labels` is a list of strings. It must have as many elements as the `freqs`
list, or more. If you set it, the song title is the label and not the frequency.

## Tuning metadata delay

If the song title always changes too late or too early by the same time, adjust
the global setting `shout_metadata_delay`. The default is 3 seconds. The value
must be an integer from 0 to 32:

```text
shout_metadata_delay = 5;
```

***

**Note:** The Icecast protocol cannot accurately synchronize the audio and the
metadata. The delay between the audio and the song title can change. You can
adjust it with `shout_metadata_delay`, but it also changes with the size of the
stream buffer in the audio player. For this reason, no value is correct for all
listeners and all audio players.

***

**Note:** An Icecast server writes all metadata updates to its log, which can
quickly become very large. Before you enable this feature on a server that is
not yours, get permission from the server administrator.

***
