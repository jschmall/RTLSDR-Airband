**This is a fork-only feature** (merged to this fork's `main`, not present in
upstream RTLSDR-Airband). It automatically uploads each completed transmission
recording to a [rdio-scanner](https://github.com/chuot/rdio-scanner) instance
via its `/api/call-upload` HTTP endpoint — no external script or CSV lookup
required. System and talkgroup metadata are declared directly in the channel
config.

It replaces an earlier version of this fork that used [[post_write_script|Configuring file outputs]]
plus an external CSV mapping `(agency, channel)` directory names to rdio-scanner
system/talkgroup fields.

## Requirements

* The output must be a `file` output (see [[Configuring file outputs]]) with
  `split_on_transmission = true`. Same precedent as `min_rx_seconds` and
  `post_write_script`.
* Built with `-DRDIO_SCANNER=ON` (the default). This links `libcurl` and
  requires `libcurl4-openssl-dev` at build time — see [[Installation]].
* Currently only supported for channels in `mode = "multichannel"`
  ([[Configuring channels for multichannel mode]]). `mode = "scan"` channels
  are not supported yet, since the per-channel `talkgroup_id` model doesn't
  map cleanly onto a channel that cycles through many frequencies.

## Syntax

```text
outputs: (
  {
    type = "file";
    directory = "/home/pi/recordings";
    filename_template = "TG12345";
    split_on_transmission = true;
#   min_rx_seconds = 0.5;
    rdio_scanner:
    {
      server = "rdio.example.com";
      port = 443;
      use_tls = true;
      api_key = "your-rdio-scanner-api-key";
      talkgroup_id = 12345;
#     system_id = 1;
#     system_label = "My System";
#     talkgroup_label = "Dispatch";
#     talkgroup_tag = "Law Dispatch";
#     talkgroup_group = "Police";
#     source_id = 0;
#     delete_after_upload = false;
#     timeout_ms = 5000;
#     max_retries = 2;
    };
  }
);
```

## Explanation of keywords

All of these live inside the `rdio_scanner` group, nested inside a `file` output.

* `server` (string, required) - hostname or IP address of the rdio-scanner instance.
* `port` (integer, required) - TCP port rdio-scanner is listening on.
* `api_key` (string, required) - the API key configured for this system in rdio-scanner.
* `talkgroup_id` (integer, required) - the talkgroup ID to attach the recording to.
* `use_tls` (boolean, optional) - upload over HTTPS instead of HTTP. Default false.
* `system_id` (integer, optional) - the rdio-scanner system ID. If unset, it is
  left out of the upload entirely (rather than defaulting to 0), since 0 is a
  valid system ID in rdio-scanner.
* `system_label`, `talkgroup_label`, `talkgroup_tag`, `talkgroup_group` (string,
  optional) - display metadata shown in the rdio-scanner UI. Each is left out
  of the upload when empty.
* `source_id` (integer, optional) - the radio/source ID to attribute the
  transmission to. Default 0.
* `delete_after_upload` (boolean, optional) - delete the local MP3 once it has
  been uploaded successfully. Default false. **A failed upload never deletes
  the file**, even with this set to true — it stays on disk for a manual retry.
* `timeout_ms` (integer, optional) - per-attempt connect + transfer timeout in
  milliseconds. Default 5000. Must be greater than 0 - libcurl treats 0 as "no
  timeout", which risks an upload hanging indefinitely, so this is rejected at
  config parse time.
* `max_retries` (integer, optional) - number of retries after the first failed
  attempt, with linear backoff between attempts (1s, 2s, ...). Default 2 (3
  attempts total). Must not be negative.

If `server`, `port`, `api_key`, or `talkgroup_id` is missing, RTLSDR-Airband
refuses to start and reports the error at startup, the same as other required
output fields.

## How uploads are sent

Every channel with an `rdio_scanner` block shares a single background worker
thread and a bounded upload queue, started once for the whole process. This
keeps a slow or unreachable rdio-scanner instance from blocking the output
thread that's writing MP3s: if the queue fills up, the oldest queued upload
is dropped (and logged) rather than the pipeline stalling. If no channel in
the whole config uses `rdio_scanner`, the worker thread is never started.

The queue holds 64 entries by default. Override it with the global
`rdio_scanner_queue_depth` option if your deployment needs more headroom (a
large fleet uploading to a temporarily slow rdio-scanner instance, for
example):

```text
rdio_scanner_queue_depth = 128;
```

Dropped uploads and uploads that exhausted their retries are counted by the
`rdio_scanner_queue_drop_count` / `rdio_scanner_upload_failure_count`
metrics - see [[Channel usage statistics]].

`min_rx_seconds` ([[Configuring file outputs]]) is evaluated before either
`post_write_script` or `rdio_scanner` — a transmission shorter than that
threshold is discarded and neither mechanism runs. The two can be combined to
filter out short noise/false-trigger recordings before they ever reach
rdio-scanner.

## Status and known gaps

* Covered end-to-end by an automated system test
  (`system_tests/tests/test_rdio_scanner_output.py`) against a fake
  `/api/call-upload` HTTP fixture, in addition to manual validation against a
  real rdio-scanner instance.
* `mode = "scan"` channels are not supported (see Requirements above).
* Field-mapping logic (`rdio_scanner_build_fields()` in `src/rdio_scanner.cpp`)
  is covered by unit tests in `src/test_rdio_scanner.cpp`.

Now you may want to read about:

* [[Audio file|Configuring file outputs]]
* [[Multichannel mode|Configuring channels for multichannel mode]]
* [[Live reconfiguration via control socket]]

or jump straight to:

* [[Running]]
