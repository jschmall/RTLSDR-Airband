# Broadcastify Calls uploads

The output type `broadcastify_calls` sends each transmission of a channel to
[Broadcastify Calls](https://www.broadcastify.com/calls/). It does not need an external script or a local recording.
Other outputs of the channel do not change.

## Before you start

1. Apply for a node at <https://www.broadcastify.com/apply/calls>.
2. Ask Broadcastify support to set the upload style of the node to "Generic". A node with a different style refuses the calls.
3. Read the system ID, the API key and the slot numbers on the [page of the node](https://www.broadcastify.com/calls/manage/).
4. Make sure that the clock of the computer is synchronized (NTP). Broadcastify refuses a call if its end is more than 15 s
   from the correct time.

## Syntax

```
outputs: (
  {
    type = "broadcastify_calls";
    system_id = 1234;
    api_key = "your-api-key";
    slot = 1;
    # bitrate = 32;
    # min_call_seconds = 0.0;
    # max_call_seconds = 600.0;
    # max_idle_seconds = 0.5;
    # post_timeout_ms = 5000;
    # put_timeout_ms = 30000;
    # endpoint = "https://api.broadcastify.com/call-upload";
  }
);
```

[`config/broadcastify_calls.conf`](../config/broadcastify_calls.conf) is a full example.

| Keyword | Type | Meaning |
|---|---|---|
| `system_id` | integer, required | The system ID of the node |
| `api_key` | string, required | The API key of the node. The program does not write it to the log |
| `slot` | integer, required | The slot number of this channel on the node. It is not a frequency |
| `bitrate` | integer | The bit rate of the audio in kb/s: 16 or 32. The default is 32 |
| `min_call_seconds` | number | The program does not send calls that have less audio than this. The default is 0: send all calls |
| `max_call_seconds` | number, 1 to 3600 | The program divides a longer transmission into two or more calls. The default is 600 |
| `max_idle_seconds` | number, more than 0, maximum 5 | The silence that ends a call. The default is 0.5 |
| `post_timeout_ms` | integer, 1 to 15000 | The time limit for each request that registers a call. The default is 5000 |
| `put_timeout_ms` | integer, 1 to 180000 | The time limit for each request that sends audio. The default is 30000 |
| `endpoint` | string | The address of the service. Change it only for tests |

## Limits

- The channel must be in multichannel mode. The program refuses this output on a scan mode channel or a mixer,
  because one slot must be one frequency.
- The format of the audio is always mono MP3 at 22,050 Hz with a constant bit rate. Broadcastify specifies this format.
  The `highpass` and `lowpass` settings of the channel apply to it, as they do to other MP3 outputs.
- If one call has two or more transmissions, the silence between them is not in the audio.
- The program keeps the calls in memory. If it cannot send a call in time, the call is lost to Broadcastify.
  Add a `file` output if you also want a local recording.

## How it operates

1. At the start, the program sends the system ID and the API key to Broadcastify and writes the result to the log.
   The program continues if Broadcastify refuses them.
2. When a call ends, the program registers it. Broadcastify answers with an address for the audio.
3. The program sends the audio to that address. If a temporary error occurs, it tries again for a maximum of 3 minutes.
4. When the program stops, it sends the call in progress. It waits a few seconds at most for the uploads.

An upload does not delay the audio of other outputs. A slow audio upload does not delay the registration of the next call.

A channel that you add with `reload_diff` also uploads its calls.

## Do a check of the uploads

The log shows `uploads work on slot M of system N` for the first call that the program sends on a slot. It shows this text
again after a failure, when the next call is sent. The program does not write a line for each call. To count the calls, use
the [metrics](#metrics).

## Problems

| Text in the log | Cause and solution |
|---|---|
| `system N cannot upload` | Broadcastify refused the system ID, the API key or the style of the node. Uploads for this system stop. Correct the settings, or ask Broadcastify support, then restart the program |
| `system N has no slot M` | The node does not have this slot. Uploads for this slot stop. Correct `slot`, then restart the program |
| `outside the 15 s time window` | The clock is incorrect or the network is slow. Do a check of NTP |
| `could not register a call` | There was no answer, or an unknown answer. The program tried two times |
| `could not send the audio` | Broadcastify accepted the call, but the audio did not arrive |

## Metrics

The stats file has these counters. They are totals for the process, for all `broadcastify_calls` outputs.

| Metric | Meaning |
|---|---|
| `broadcastify_calls_uploaded_count` | Calls that were sent fully |
| `broadcastify_calls_duplicate_count` | Calls that Broadcastify had before. This is not an error |
| `broadcastify_calls_rejected_count` | Calls that Broadcastify refused, and calls for a system or slot that it refused before |
| `broadcastify_calls_late_count` | Calls outside the 15 s time window |
| `broadcastify_calls_queue_drop_count` | Calls that the program removed because a queue was full |
| `broadcastify_calls_register_failure_count` | Calls that the program could not register |
| `broadcastify_calls_audio_failure_count` | Registered calls without audio |

## Build option

The CMake option `BROADCASTIFY_CALLS` is on by default and needs libcurl. If CMake does not find libcurl, it makes a program
without this output. `rtl_airband -v` shows `broadcastify_calls` in the `Features:` line if the program has it.
