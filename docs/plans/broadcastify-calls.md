# Plan: native Broadcastify Calls uploads

Status: proposal. No code is written and nothing is built yet.

This file is the working plan for the branch. The last step of the roadmap removes it: the lasting record goes to
`FORK-DELTA.md` (item 62), the README and the wiki.

## Goal

Send each completed transmission of a conventional channel to
[Broadcastify Calls](https://www.broadcastify.com/calls/) directly from `rtl_airband`, with no external script.
It works beside the existing outputs: Icecast feeds and rdio-scanner uploads do not change.

Not in scope: trunked systems, patches, source radio IDs, mixers, and AAC encoding.

## What Broadcastify needs

Source: Broadcastify's [upload API, version 1](https://github.com/blantonl/bcfy-calls-upload/blob/main/upload-api.md),
read at commit `ff268cd` (2026-12-11).

1. When a call ends, `POST` it to `https://api.broadcastify.com/call-upload` as `multipart/form-data`.
2. The answer is plain text. `0 <url>` means accepted.
3. `PUT` the audio to that URL within 180 s. `Content-Type` must match the declared format exactly.

| Form field | Value from this fork |
|---|---|
| `systemId`, `apiKey` | Config |
| `tg` | The channel's **slot** number on the node, from config. Not a frequency or a talkgroup |
| `freq` | Channel frequency in **MHz** (the fork stores Hz) |
| `ts` | Call start, whole Unix seconds |
| `callDuration` | Length of the audio, seconds |
| `enc` | `mp3` (the API default is `m4a`, so it must be sent) |

The spec tells new recorders to use this form-field style, and to ask support to set the node to it ("Generic").

## Where the fork does not fit yet

| Topic | Broadcastify | Fork today | Plan |
|---|---|---|---|
| MP3 format | Mono, 22,050 Hz, **constant** bit rate, 16 or 32 kb/s | 8,000 Hz, **variable** bit rate (`airlame_init()`, `MP3_RATE`) | A separate output with its own encoder, see below |
| Deadline | The call's end must be within **15 s** of Broadcastify's clock when the `POST` arrives | The rdio-scanner queue has no age limit, and one worker does everything in order | Separate queues for `POST` and `PUT`, and a local age check |
| Length | `ts + callDuration` is the call's end | `split_on_transmission` does not write the silence between transmissions merged into one file, so the audio is shorter than open-to-close time | Same behavior; count the encoded samples; `ts` = last audio minus audio length |
| Answers | Errors arrive with HTTP `200`; the body decides | `rdio_scanner` checks only the HTTP status | Parse the body and classify it |

## Design

### Configuration

A new output type, separate from `file`:

```
{
  type = "broadcastify_calls";
  system_id = 1234;
  api_key = "...";
  slot = 2;
  # bitrate = 32;                # 16 or 32
  # min_call_seconds = 0;        # drop shorter calls
  # max_call_seconds = 600;      # split longer calls
  # max_idle_seconds = 0.5;      # silence that ends a call
  # post_timeout_ms = 5000;      # registering the call
  # put_timeout_ms = 30000;      # sending the audio
  # endpoint = "https://api.broadcastify.com/call-upload";   # for tests
}
```

A channel can have this output beside any `file`, `icecast` or other output. Those keep the settings that the user
gave them.

The parser rejects:

- a missing or non-positive `system_id` or `slot`, or an empty `api_key`
- mixers: a mixed stream has no single frequency or slot
- `R_SCAN` channels: one slot cannot stand for several frequencies (see "Later")
- `max_idle_seconds` above 5: the call would end too late for the 15 s limit

### Audio

The format is fixed to what Broadcastify asks for: mono, 22,050 Hz, constant bit rate. Only the bit rate (16 or 32)
can be set. The output has its own LAME encoder, as every `file` and `icecast` output already does, so no other
output changes.

The call is encoded into memory while it is received, then handed to the upload queue. Nothing is written to disk.
A user who also wants a local recording adds a `file` output, in any format that the fork supports.

The rules for when a call ends are the same as for `split_on_transmission`, and use the same helper functions.

#### Cost of the extra encoder

Measured with the installed LAME 3.100 library and the encoder settings above (16 kHz input, quality 7), on one core
of a Xeon E3-1275 v3, with 60 s of synthetic speech-like audio. `rtl_airband` itself was not built or run.

| | Extra per Calls output | Source |
|---|---|---|
| CPU while the channel transmits | 0.28 % of one core at 32 kb/s, 0.26 % at 16 kb/s | Measured |
| CPU while the channel is quiet | About 0: silence is not encoded | From the code |
| Memory, encoder | About 0.4 MB | Measured |
| Memory, audio | 4 kB per second of call at 32 kb/s; 2.4 MB for a 10-minute call | Calculated |
| Disk | None | Design |
| Upload traffic | 32 kb/s of audio, only for transmissions, plus small request overhead | Calculated |

For comparison, today's encoder settings take 0.09 % of a core in the same test. Examples, calculated from these figures:

| Calls outputs | All transmitting at once | Transmitting 10 % of the time | Encoder memory |
|---|---|---|---|
| 10 | 2.8 % of one core | 0.3 % | 4 MB |
| 50 | 14 % of one core | 1.4 % | 19 MB |

The upload workers add two mostly idle threads and libcurl's TLS buffers per process. That was not measured. Step 5
checks the real totals.

### Upload path

New file `src/broadcastify_calls.cpp`, with the queue pattern of `src/rdio_scanner.cpp`:

- The output thread only hands over the finished call. It never waits for the network.
- The queues are bounded by number of calls and by bytes, because the audio is in memory.
- One worker registers calls (`POST`). A second worker sends audio (`PUT`). A slow audio upload therefore cannot
  make the next call miss its 15 s window.
- Before each `POST`, a job whose end is more than 15 s old is dropped and counted.
- `POST`: one retry at most, only on a network error, `5xx` or an unknown answer, and only inside the window.
- `PUT`: retried to the same URL while it is valid, never with a new `POST`. Broadcastify's
  [Trunk Recorder plugin](https://github.com/TrunkRecorder/trunk-plugin-broadcastify) does the same.
- Shutdown interrupts transfers and backoff, as `rdio_scanner` does.
- A call that is not delivered is lost to Broadcastify: after 15 s it would be refused anyway.

| Answer | Action |
|---|---|
| `0 <url>` | Send the audio |
| `1 SKIPPED---ALREADY-RECEIVED-THIS-CALL` | Count as duplicate. Not an error |
| `1 REJECTED-CALL-SKEW-TOO-LONG-…` | Count, log a hint to check the clock, no retry |
| Bad key, unknown or disabled node | Log an error once and stop uploads for that `system_id` until restart |
| Unknown slot, missing field | Log an error, no retry. An unknown slot stops only that slot |
| `1 Uploads-disabled-systemwide` | Drop the call, log at most once every few minutes |

At startup, a `test=1` request per `system_id` checks the credentials and logs the result. A failure does not stop
`rtl_airband`. The API key is never logged.

### Live reconfiguration

A channel added through the control socket must upload, too. The workers therefore start on demand, not only in
`main()`. `free_output_data()` frees the new output data, including a call in progress.

### Metrics

Process-wide counters in the stats file: accepted, duplicates, rejected, skew drops, queue drops, and failed audio
uploads. They have no key or system ID in their labels.

### Build

CMake option `BROADCASTIFY_CALLS`, default `ON`, detected like `RDIO_SCANNER`. It uses the libcurl dependency that the
fork already has, so there is no new dependency. `rtl_airband -v` lists `broadcastify_calls` in `Features:`.

## Roadmap

Each phase is one or more small commits on this branch.

| Phase | Work | Done when |
|---|---|---|
| 0. Plan | This document | Owner agrees with the plan |
| 1. Pure logic | Form fields, answer classifier, timing and age checks, with unit tests written first | Unit tests cover every answer in the spec |
| 2. Config and audio | Output type, validation, encoder, CMake option, `Features:` | A captured call is mono, 22,050 Hz, constant bit rate; other outputs are unchanged |
| 3. Upload | Two workers, retries, shutdown, credential check, metrics, live-added channels | System tests pass against a fake server |
| 4. Documentation | README, `FORK-DELTA.md` item 62, wiki text; remove this file | A reader can configure it from the wiki alone |
| 5. Trial | One low-priority SDR instance with the real node, then the others one at a time | Calls play on Broadcastify, with no skew rejections for several days, and CPU and memory match the estimate |

Phases 1 to 3 need a working build machine to verify. Writing can start before that, but nothing is marked done
until it is built and tested.

### Tests

- **Unit:** field values (Hz to MHz, `ts`, duration with merged transmissions), every answer, age limits, each config
  rejection, encoder profile.
- **System:** a fake Broadcastify server beside `fake_rdio_scanner_server.py`: accept, duplicate, bad key, slow `PUT`,
  slow `POST`, server down, and shutdown during an upload.
- **Regression:** existing file, Icecast and rdio-scanner tests pass without changes.
- **Builds:** Debug and Release, each with and without `NFM`, and with `BROADCASTIFY_CALLS=OFF`.

CI has not run on this fork, so local builds and tests are the real check.

### Later, in separate PRs

- **[Node health reports](https://github.com/blantonl/bcfy-calls-node-health/blob/main/node-health.md)** (draft spec):
  one report per node every five minutes. The fork already measures much of what they need.
- **Scan mode:** a list of slots parallel to `freqs`.

## Risks

- **Clock:** more than 15 s of error rejects every call. The SDR host needs working NTP.
- **Approval:** `RTLSDR-Airband` is not on Broadcastify's list of supported recorders. The node needs the "Generic"
  style; a node set up for another recorder expects other fields.
- **Production:** the new code runs in processes that carry live feeds. With no `broadcastify_calls` output in the
  config, no worker and no extra encoder starts.

## Decisions made

1. **Audio format** (owner, 2026-12-23): calls always use Broadcastify's format. Other outputs keep the user's
   settings. This is why Calls is a separate output type with its own encoder.
2. **Node** (owner, 2026-12-23): the owner has a node and requests one with the "Generic" upload style. The trial in
   phase 5 needs it.
