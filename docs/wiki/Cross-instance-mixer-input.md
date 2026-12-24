**This is a fork-only feature** (jschmall/RTLSDR-Airband v5.5.0 and later,
not present in upstream RTLSDR-Airband).

A [[mixer|Configuring mixers]] normally combines channels from devices in its
own config file. If you run several RTLSDR-Airband instances on one machine
(for example one per SDR, each with its own config and service), this lets a
mixer in one instance take a channel's audio from a *different* instance.
You can combine feeds from separate SDRs without merging their configs into
one process.

It works on the same machine only. The audio goes over a local Unix socket,
not the network.

## Sending side: the `mixer_remote` output

Add a `mixer_remote` output to the channel whose audio you want to share. It
works on a device channel or on a mixer's own outputs, like `udp_stream`:

```text
outputs: (
  {
    type = "mixer_remote";
    dest_path = "/run/rtl_airband/mix1_remote.sock";
    stream_id = 1;
  }
);
```

* `dest_path` (string, required) - the socket the receiving instance listens
  on. It must match a `listen_path` on the receiving side.
* `stream_id` (integer, required) - a number, 0 or more, that tells this
  stream apart from others sent to the same `dest_path`.

The output sends audio every 125 ms whether or not squelch is open (silence
when it's closed). That lets the receiver tell a quiet channel apart from an
instance that has stopped.

## Receiving side: a mixer's `remote_inputs`

Add a `remote_inputs` list to the mixer that should take the audio:

```text
mixers: {
  mix1: {
    remote_inputs: (
      {
        listen_path = "/run/rtl_airband/mix1_remote.sock";
        stream_id = 1;
#       ampfactor = 1.0;
#       balance = 0.0;
#       label = "Unit 12";
      }
    );
    outputs: ( ... );
  };
};
```

* `listen_path` (string, required) - the socket to listen on. It must match
  the sender's `dest_path`.
* `stream_id` (integer, required) - must match the sender's `stream_id`.
  Several entries can share one `listen_path` as long as each has a different
  `stream_id`.
* `ampfactor` (float, optional) - volume for this input, as on a channel's
  `mixer` output. Default 1.0.
* `balance` (float, optional) - stereo position, -1.0 to 1.0, as on a
  channel's `mixer` output. Default 0.0 (centered).
* `label` (string, optional) - the name shown by
  [[send_tx_tags|Icecast metadata updates for multichannel mode and mixers]]
  when this input is the one talking. A remote input has no local channel to
  take a label from.

## Things to know

* **Both instances must run as the same user account.** The receiver checks
  the sender's user ID on every packet and drops packets from any other
  account (counted in `mixer_remote_listener_failure_count{reason="rejected_uid"}`).
* **Keep the socket paths short.** Unix socket paths are limited to 107
  bytes. A longer path is rejected with a `too long` error in the log, and no
  audio gets through.
  Something like `/run/rtl_airband/mix1.sock` is safe. The directory must exist
  and be writable by the instances' account.
* **Start order doesn't matter.** The sender never waits for the receiver. If
  nobody is listening yet, packets are dropped (counted in
  `mixer_remote_dropped_packet_count`) until the receiver starts. If the
  sending instance stops, that mixer input just goes quiet.
* Both sides must use the same audio rate: either both built with NFM
  support or both without it. Mismatched packets are dropped and counted
  (`reason="rate_mismatch"`).
* `remote_inputs` are read at startup only. Changing them needs a restart;
  `reload_diff` reports the change under `skipped_requires_restart` (see
  [[Live reconfiguration via control socket]]). The `mixer_enable` and
  `mixer_disable` commands turn the whole mixer on and off, not a single
  remote input.

## Metrics

With `stats_filepath` set (see [[Channel usage statistics]]):

| Metric | Side | Meaning |
|---|---|---|
| `mixer_remote_dropped_packet_count` | sender | A packet the sender couldn't send, e.g. because the receiver isn't listening yet. |
| `mixer_remote_last_packet_time_seconds{listen_path,stream_id}` | receiver | Unix time of the last packet for this input, 0 if none yet. Tells a quiet sender apart from one that's gone. |
| `mixer_remote_route_failure_count{listen_path,stream_id,reason}` | receiver | Bad packets for one input: `rate_mismatch`, `sample_count_mismatch`, `malformed_payload`, `seq_gap`, `seq_reorder_or_duplicate`. |
| `mixer_remote_listener_failure_count{listen_path,reason}` | receiver | Bad packets that can't be tied to one input: `rejected_uid`, `malformed_header`, `unknown_stream`. |

Now you may want to read about:

* [[Configuring mixers]]
* [[Icecast metadata updates for multichannel mode and mixers]]
