**This is a fork-only feature** (merged to this fork's `main`, not present in upstream
RTLSDR-Airband). `send_scan_freq_tags` (see [[Icecast metadata updates in scan mode]])
only updates Icecast metadata when a scan-mode channel hops to a new frequency — it
has no effect in multichannel mode, where a channel's frequency never changes.
`send_tx_tags` covers that case instead: it turns the Icecast "song" tag into a live
on-air indicator, set to the channel's label when a transmission starts and cleared
back to blank when it ends.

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

Listeners will see "Tower" appear in their player whenever this channel is
transmitting, and nothing in between. If no `label` is set, the frequency is used
instead (eg. "128.225 MHz"), same fallback as `send_scan_freq_tags`.

## Enabling on a mixer

A mixer (see [[Configuring mixers]]) combines several channels into one stream, so
its tag reflects whichever source channel is currently talking:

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

If more than one source channel transmits into the mixer at the same time, the tag
shows whichever one was configured first (lowest input index) until it stops; the
others aren't reflected while it's still active.

## Metadata is sent in the background

Since fork v7.4.1, tag updates (from `send_tx_tags` and `send_scan_freq_tags`)
are sent to the Icecast server from a separate thread. Before that, each
update was sent from the thread producing the audio, and a slow or
unreachable server could make the stream drop audio for a moment at the
start and end of every transmission. If updates arrive faster than the
server accepts them, only the newest one is sent. Updates the server refused
or never received are counted in `icecast_metadata_failure_count`, and
replaced ones in `icecast_metadata_superseded_count` (see
[[Channel usage statistics]]). Audio is never affected.

## Interaction with shout_metadata_delay

Like `send_scan_freq_tags`, tag changes are delayed by the global
`shout_metadata_delay` (default 3 seconds, real wall-clock time — it does not scale
with `speedup_factor` when testing against recorded IQ) so the tag lines up with the
buffered audio at the listener's end. See [[Icecast metadata updates in scan mode]]
for the same caveat about there being no one-size-fits-all delay value.

***

**Note:** `send_tx_tags` and `send_scan_freq_tags` are independent options that
target different device modes. `send_tx_tags` is rejected at startup on a scan-mode
channel — use `send_scan_freq_tags` there instead.
