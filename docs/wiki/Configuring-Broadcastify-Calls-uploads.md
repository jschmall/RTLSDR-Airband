**Added by this project** in v7.9.0. The original project does not have this
feature.

RTLSDR-Airband can send each transmission of a channel to
[Broadcastify Calls](https://www.broadcastify.com/calls/). Broadcastify names
each of these transmissions a "call". An external script and a local recording
are not necessary. The other outputs of the channel do not change.

## Requirements

* You must have a Broadcastify Calls node with the upload style "Generic".
* The clock of the computer must be correct. Broadcastify refuses a call if its
  end is more than 15 seconds from the correct time. Use NTP to synchronize the
  clock.
* The channel must be in `mode = "multichannel"`. Refer to
  [[Configuring channels for multichannel mode]]. You cannot use this output for
  a channel in scan mode or for a mixer, because each slot of the node must be
  one frequency.
* The build must have the option `-DBROADCASTIFY_CALLS=ON` (the default). This
  option uses the `libcurl` library. Refer to [[Installation]].

## Prepare the node

1. Apply for a node at <https://www.broadcastify.com/apply/calls>.
2. Tell Broadcastify support to set the upload style of the node to "Generic".
   A node with a different style refuses the calls.
3. Open the [page of the node](https://www.broadcastify.com/calls/manage/).
4. Find the system ID, the API key and the slot number of each channel.

## Syntax

```text
outputs: (
  {
    type = "broadcastify_calls";
    system_id = 1234;
    api_key = "your-api-key";
    slot = 1;
#   bitrate = 32;
#   min_call_seconds = 0.0;
#   max_call_seconds = 600.0;
#   max_idle_seconds = 0.5;
#   post_timeout_ms = 5000;
#   put_timeout_ms = 30000;
#   endpoint = "https://api.broadcastify.com/call-upload";
  }
);
```

The file
[config/broadcastify_calls.conf](https://github.com/jschmall/RTLSDR-Airband/blob/main/config/broadcastify_calls.conf)
is a full example.

## Explanation of settings

* `type` (string, required) - The type of the output. Use
  `"broadcastify_calls"`.
* `system_id` (integer, required) - The system ID of the node.
* `api_key` (string, required) - The API key of the node. RTLSDR-Airband does
  not write it to the log. Do not show your configuration file to other persons,
  because it contains this key.
* `slot` (integer, required) - The slot number of this channel on the node. It
  is not a frequency.
* `bitrate` (integer, optional) - The bit rate of the audio in kbit/s. Use 16 or
  32. The default is 32.
* `min_call_seconds` (integer or float, optional) - RTLSDR-Airband does not send
  a call that has less audio than this number of seconds. The default is 0,
  which sends all calls.
* `max_call_seconds` (integer or float, optional) - The maximum length of a
  call, from 1 to 3600 seconds. RTLSDR-Airband divides a longer transmission
  into two or more calls. The default is 600.
* `max_idle_seconds` (integer or float, optional) - The length of the silence
  that ends a call. The value must be more than 0 and not more than 5 seconds.
  The default is 0.5.
* `post_timeout_ms` (integer, optional) - The maximum time in milliseconds for
  each request that registers a call, from 1 to 15000. The default is 5000.
* `put_timeout_ms` (integer, optional) - The maximum time in milliseconds for
  each request that sends audio, from 1 to 180000. The default is 30000.
* `endpoint` (string, optional) - The address of the service. Change it only for
  tests.

If you do not set `system_id`, `api_key` or `slot`, or if a value is not
permitted, RTLSDR-Airband shows an error and does not start.

## Audio format

The audio is always mono MP3 at 22,050 Hz with a constant bit rate, because
Broadcastify specifies this format. The output has its own MP3 encoder. As a
result, the format of the other outputs does not change.

The `highpass` and `lowpass` settings of the channel also apply to this audio.
Refer to [[Audio filters in MP3 outputs]].

If a call has two or more transmissions, the silence between them is not in the
audio.

## How calls are sent

1. When RTLSDR-Airband starts, it sends the system ID and the API key to
   Broadcastify. It writes the result to the log. If Broadcastify refuses them,
   RTLSDR-Airband continues to operate with its other outputs.
2. When a call ends, RTLSDR-Airband registers it. If there is no answer, or an
   unknown answer, it tries one more time.
3. Broadcastify answers with an address for the audio, and RTLSDR-Airband sends
   the audio to it. If a temporary error occurs, RTLSDR-Airband tries again for
   a maximum of 3 minutes.
4. When RTLSDR-Airband stops, it also sends the call in progress. It waits
   approximately 3 seconds at most for the uploads.

One background thread registers the calls, and a second thread sends the audio.
As a result, a slow upload does not cause a delay in the other outputs or in the
registration of the next call. If there is no `broadcastify_calls` output, the
threads do not start.

RTLSDR-Airband keeps the calls in memory, in two queues. Each queue can hold 100
calls or 32 MB. If a queue is full, RTLSDR-Airband discards the oldest call.

**Note:** If RTLSDR-Airband cannot send a call in time, Broadcastify does not
get it. To also keep a local recording, add a `file` output. Refer to
[[Configuring file outputs]].

You can add, change and remove this output without a restart. Refer to
[[Live reconfiguration via control socket]].

## Make sure that the uploads are successful

Find the text `uploads work on slot` in the log. RTLSDR-Airband writes this line
for the first call that it sends on each slot. If a call is not successful,
RTLSDR-Airband writes the line again when it sends the next one. There is no
line for each call. To count the calls, use the metrics.

These counters are in the statistics file (refer to
[[Channel usage statistics]]). They are totals for all `broadcastify_calls`
outputs of the instance.

| Metric | Meaning |
|---|---|
| `broadcastify_calls_uploaded_count` | The calls that RTLSDR-Airband sent with their audio. |
| `broadcastify_calls_duplicate_count` | The calls that Broadcastify had before. This is not an error. |
| `broadcastify_calls_rejected_count` | The calls that Broadcastify refused, and the calls for a system or slot that it refused before. |
| `broadcastify_calls_late_count` | The calls that were outside the time limit of 15 seconds. |
| `broadcastify_calls_queue_drop_count` | The calls that RTLSDR-Airband discarded because a queue was full. |
| `broadcastify_calls_register_failure_count` | The calls that RTLSDR-Airband could not register. |
| `broadcastify_calls_audio_failure_count` | The calls that RTLSDR-Airband registered, but whose audio it could not send. |

## Problems

| Text in the log | Cause and solution |
|---|---|
| `system N cannot upload` | Broadcastify refused the system ID, the API key or the upload style of the node. The uploads for this system stop. Correct the settings, then use `reload_diff` or restart the instance. If Broadcastify support corrected the node, restart the instance. |
| `system N has no slot M` | The node does not have this slot. The uploads for this slot stop. Correct `slot`, then use `reload_diff` or restart the instance. If you added the slot to the node, restart the instance. |
| `outside the 15 s time window` | The clock is incorrect or the network is slow. Make sure that NTP operates correctly. |
| `could not register a call` | There was no answer, or an unknown answer, after two tries. Examine the network connection. |
| `could not send the audio` | Broadcastify accepted the call, but RTLSDR-Airband could not send the audio. Examine the network connection. |
| `Broadcastify does not take calls now` | Broadcastify stopped the uploads for all its users. Wait until it accepts calls again. |

You can now read:

* [[Audio file|Configuring file outputs]]
* [[rdio-scanner uploads|Configuring rdio-scanner uploads]]
* [[Channel usage statistics]]

As an alternative, continue with:

* [[Running]]
