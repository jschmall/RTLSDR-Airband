**Added by this project** (v5.5.0 and later). The original project does not have
this feature.

A [[mixer|Configuring mixers]] usually mixes channels from the devices in its
own configuration file. But you can have two or more RTLSDR-Airband instances on
one computer. Then a mixer in one instance can also receive the audio of a
channel in a *different* instance. For example, you can have one instance for
each device, each with its own configuration and service. You can then mix the
audio of these devices, and it is not necessary to put them all in one
configuration file.

The two instances must operate on the same computer. The audio goes through a
local Unix socket, not through the network.

## Sending side: the `mixer_remote` output

Add a `mixer_remote` output to the channel that sends the audio. You can use it
on the channel of a device or on the outputs of a mixer, as `udp_stream`:

```text
outputs: (
  {
    type = "mixer_remote";
    dest_path = "/run/rtl_airband/mix1_remote.sock";
    stream_id = 1;
  }
);
```

* `dest_path` (string, required) - The socket on which the receiving instance
  listens. It must be the same as a `listen_path` in the receiving instance.
* `stream_id` (integer, required) - A number, 0 or more, that identifies this
  stream. It must be different from the numbers of other streams that go to the
  same `dest_path`.

The output sends audio every 125 ms. When the squelch is closed, it sends
silence. From this, the receiving instance can know if a channel is quiet or if
the sending instance stopped.

## Receiving side: a mixer's `remote_inputs`

Add a `remote_inputs` list to the mixer that receives the audio:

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

* `listen_path` (string, required) - The socket on which this instance listens.
  It must be the same as the `dest_path` of the sending instance.
* `stream_id` (integer, required) - It must be the same as the `stream_id` of
  the sending instance. Two or more inputs can use the same `listen_path` if
  each one has a different `stream_id`.
* `ampfactor` (float, optional) - The volume of this input, as for the `mixer`
  output of a channel. The default is 1.0.
* `balance` (float, optional) - The stereo position from -1.0 to 1.0, as for the
  `mixer` output of a channel. The default is 0.0 (the center).
* `label` (string, optional) - The name that `send_tx_tags` shows when this
  input transmits. Refer to
  [[Icecast metadata updates for multichannel mode and mixers]]. A remote input
  has no local channel from which it can get a label.

## Things to know

* **The two instances must use the same user account.** The receiving instance
  examines the user ID of the sender for each packet. It discards packets from
  all other accounts, and counts them in
  `mixer_remote_listener_failure_count{reason="rejected_uid"}`.
* **Keep the paths of the sockets short.** The maximum length of a Unix socket
  path is 107 bytes. If a path is longer, the log shows a `too long` error and
  there is no audio. A path such as `/run/rtl_airband/mix1.sock` is safe. The
  directory must exist, and the account of the instances must have permission to
  write to it.
* **You can start the instances in any sequence.** The sending instance never
  waits for the receiving instance. If the receiving instance does not listen,
  the sending instance discards the packets and counts them in
  `mixer_remote_dropped_packet_count`. If the sending instance stops, this mixer
  input becomes quiet. In v7.6.0 and later, the mixer stops waiting for this
  input after approximately 0.75 seconds. In older versions, it continued to
  wait, and a part of the audio from the other inputs was lost.
* **The two instances must have the same audio rate.** The two builds must
  include NFM support, or the two builds must not include it. If the rates are
  different, the receiving instance discards the packets and counts them
  (`reason="rate_mismatch"`).
* **A change to `remote_inputs` requires a restart.** RTLSDR-Airband reads this
  setting only when it starts. `reload_diff` shows the change in
  `skipped_requires_restart` (refer to
  [[Live reconfiguration via control socket]]). The commands `mixer_enable` and
  `mixer_disable` apply to the full mixer, not to one remote input.

## Metrics

These metrics are available if you set `stats_filepath` (refer to
[[Channel usage statistics]]):

| Metric | Side | Meaning |
|---|---|---|
| `mixer_remote_dropped_packet_count` | Sender | The packets that the sender could not send, for example because the receiver does not listen. |
| `mixer_remote_last_packet_time_seconds{listen_path,stream_id}` | Receiver | The Unix time of the last packet for this input, or 0 if there was no packet. It shows if a sender is quiet or if it stopped. |
| `mixer_remote_route_failure_count{listen_path,stream_id,reason}` | Receiver | Incorrect packets for one input: `rate_mismatch`, `sample_count_mismatch`, `malformed_payload`, `seq_gap`, `seq_reorder_or_duplicate`, `seq_restart`. |
| `mixer_remote_listener_failure_count{listen_path,reason}` | Receiver | Incorrect packets that do not identify an input: `rejected_uid`, `malformed_header`, `unknown_stream`. |

The reasons that start with `seq_` come from the sequence number in each packet:

* `seq_gap` - One or more packets did not arrive.
* `seq_reorder_or_duplicate` - A packet arrived too late or more than one time.
* `seq_restart` (v7.6.0 and later) - The sending instance started again. The
  count increases by one for each restart, and this is not a problem. Older
  versions counted many packets as `seq_reorder_or_duplicate` after a restart.

If `seq_gap` and one of the other two counts continue to increase, look for two
senders that use the same `stream_id` and `dest_path`. Give each sender a
different `stream_id`.

You can now read:

* [[Configuring mixers]]
* [[Icecast metadata updates for multichannel mode and mixers]]
