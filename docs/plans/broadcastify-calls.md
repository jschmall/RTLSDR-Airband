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
| MP3 format | Mono, 22,050 Hz, **constant** bit rate, 16 or 32 kb/s | 8,000 Hz, **variable** bit rate (`airlame_init()`, `MP3_RATE`) | Encoder profile per output, see below |
| Deadline | The call's end must be within **15 s** of Broadcastify's clock when the `POST` arrives | The rdio-scanner queue has no age limit, and one worker does everything in order | Separate queues for `POST` and `PUT`, and a local age check |
| Length | `ts + callDuration` is the call's end | Silence between transmissions merged into one file is not written, so the audio is shorter than open-to-close time | Count the encoded samples; `ts` = last write minus audio length |
| Answers | Errors arrive with HTTP `200`; the body decides | `rdio_scanner` checks only the HTTP status | Parse the body and classify it |

## Design

### Configuration

A nested group on a `file` output, like `rdio_scanner`:

```
{
  type = "file";
  directory = "/recordings";
  filename_template = "fire_dispatch";
  split_on_transmission = true;
  broadcastify_calls: {
    system_id = 1234;
    api_key = "...";
    slot = 2;
    # bitrate = 32;                # 16 or 32
    # post_timeout_ms = 5000;      # registering the call
    # put_timeout_ms = 30000;      # sending the audio
    # endpoint = "https://api.broadcastify.com/call-upload";   # for tests
  };
}
```

The parser rejects:

- a missing or non-positive `system_id` or `slot`, or an empty `api_key`
- an output without `split_on_transmission`, and mixers (they cannot split)
- `R_SCAN` channels: one slot cannot stand for several frequencies (see "Later")
- `split_max_idle_time` above 5 s: the file would close too late for the 15 s limit
- `rdio_scanner.delete_after_upload = true` on the same output: it could delete the file before Broadcastify has it

`min_rx_seconds` and `split_tx_drop_shorter_than` keep working: a dropped file is never uploaded. The wiki will
recommend a `split_max_file_time` well below the 3,600 s default, so that a stuck carrier does not become an
hour-long call.

### Audio

Each `file` output already has its own LAME encoder. An output with `broadcastify_calls` gets the 22,050 Hz constant
bit rate profile; every other output keeps the current one. The saved file is then the uploaded file: no second
encoder, no transcoding, no quality loss.

The side effect is that the local file, and an rdio-scanner upload of the same output, also use the new format.
At 32 kb/s that is 4 kB per second of audio. Someone who wants the old local format adds a second `file` output.

These outputs also ignore `append`: appending inserts marker tones made with the other profile.

### Upload path

New file `src/broadcastify_calls.cpp`, with the queue pattern of `src/rdio_scanner.cpp`:

- The output thread only enqueues a copy of the job, in `close_file()`. It never waits for the network.
- One worker registers calls (`POST`). A second worker sends audio (`PUT`). A slow audio upload therefore cannot
  make the next call miss its 15 s window.
- Before each `POST`, a job whose end is more than 15 s old is dropped and counted.
- `POST`: one retry at most, only on a network error, `5xx` or an unknown answer, and only inside the window.
- `PUT`: retried to the same URL while it is valid, never with a new `POST`. Broadcastify's
  [Trunk Recorder plugin](https://github.com/TrunkRecorder/trunk-plugin-broadcastify) does the same.
- Shutdown interrupts transfers and backoff, as `rdio_scanner` does.
- Local files are never deleted by this feature.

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
`main()`. `free_output_data()` frees the new config struct.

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
| 2. Config and audio | Config group, validation, encoder profile, CMake option, `Features:` | A test file is mono, 22,050 Hz, constant bit rate; other outputs are unchanged |
| 3. Upload | Two workers, retries, shutdown, credential check, metrics, live-added channels | System tests pass against a fake server |
| 4. Documentation | README, `FORK-DELTA.md` item 62, wiki text; remove this file | A reader can configure it from the wiki alone |
| 5. Trial | One low-priority SDR instance with the real node, then the others one at a time | Calls play on Broadcastify, with no skew rejections for several days |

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
- **Production:** the new code runs in processes that carry live feeds. With no `broadcastify_calls` group in the
  config, no worker starts and no encoder changes.

## Decisions for the owner

1. **Local file format.** Recommended: one file in Broadcastify's format. Alternative: a second encoder for uploads
   only, which keeps today's local format but costs CPU and code.
2. **Node.** Is there already a Calls node for these channels? If not, apply at
   <https://www.broadcastify.com/apply/calls>, and ask <support@broadcastify.com> to set it to "Generic".
   This is needed only for the trial in phase 5.
