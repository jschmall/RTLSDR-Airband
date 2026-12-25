**Added by this project.** The original project does not have this feature.

RTLSDR-Airband can automatically upload each recording to an
[rdio-scanner](https://github.com/chuot/rdio-scanner) server, through its
`/api/call-upload` HTTP endpoint. No external script is necessary. You write the
system and talkgroup metadata in the channel section of the configuration file.

This feature replaces an older one in this project. The older feature used
`post_write_script` (refer to [[Configuring file outputs]]) and a CSV file that
converted `(agency, channel)` directory names to system and talkgroup fields.

## Requirements

* The output must be a `file` output with `split_on_transmission = true`, as for
  `min_rx_seconds` and `post_write_script`. Refer to
  [[Configuring file outputs]].
* The build must have the option `-DRDIO_SCANNER=ON` (the default). This option
  uses the `libcurl` library, and the package `libcurl4-openssl-dev` must be
  installed when you compile the program. Refer to [[Installation]].
* The channel must be in `mode = "multichannel"`. Refer to
  [[Configuring channels for multichannel mode]]. A channel with `mode = "scan"`
  has many frequencies, but `talkgroup_id` applies to the full channel. For this
  reason, RTLSDR-Airband does not support uploads in scan mode at this time.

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

## Explanation of settings

Put all these settings in the `rdio_scanner` section, which is in a `file`
output section.

* `server` (string, required) - The host name or IP address of the rdio-scanner
  server.
* `port` (integer, required) - The TCP port of the rdio-scanner server.
* `api_key` (string, required) - The API key for this system in rdio-scanner.
* `talkgroup_id` (integer, required) - The talkgroup ID of the recording.
* `use_tls` (boolean, optional) - With `true`, the upload uses HTTPS. With
  `false` (the default), it uses HTTP.
* `system_id` (integer, optional) - The system ID in rdio-scanner. If you do not
  set it, the upload does not include it. It does not become 0, because 0 is a
  valid system ID in rdio-scanner.
* `system_label`, `talkgroup_label`, `talkgroup_tag`, `talkgroup_group` (string,
  optional) - The metadata that the rdio-scanner user interface shows. The
  upload does not include the ones that are empty.
* `source_id` (integer, optional) - The ID of the radio that made the
  transmission. The default is 0.
* `delete_after_upload` (boolean, optional) - With `true`, RTLSDR-Airband
  deletes the local MP3 file after a successful upload. The default is `false`.
  **If the upload is not successful, RTLSDR-Airband never deletes the file.**
  You can then upload it manually.
* `timeout_ms` (integer, optional) - The maximum time in milliseconds for each
  try, for the connection and the transfer. The default is
  5000. The value must be greater than 0. For libcurl, 0 means that there is no
        limit, and an upload could wait continuously. For this reason,
        RTLSDR-Airband rejects 0 when it reads the configuration.
* `max_retries` (integer, optional) - The number of times that RTLSDR-Airband
  tries again after the first failure. It waits 1 second before the first of
  these tries, 2 seconds before the second, and so on. The default is 2 (3 tries
  in total). The value must not be negative.

If you do not set `server`, `port`, `api_key` or `talkgroup_id`, RTLSDR-Airband
shows an error and does not start.

## How uploads are sent

One background thread sends the uploads of all channels that have an
`rdio_scanner` section. If no channel has this section, the thread does not
start. The uploads wait in a queue with a maximum length. As a result, the
output thread that writes the MP3 files does not wait for a slow rdio-scanner
server. If the queue is full, RTLSDR-Airband discards the oldest upload and
writes a message to the log.

By default, the queue can hold 64 uploads. If this is not sufficient, change the
global setting `rdio_scanner_queue_depth`. For example, this can be necessary if
many channels upload to a server that is sometimes slow:

```text
rdio_scanner_queue_depth = 128;
```

Two metrics count the uploads that were not successful (refer to
[[Channel usage statistics]]):

* `rdio_scanner_queue_drop_count` - The uploads that RTLSDR-Airband discarded
  because the queue was full.
* `rdio_scanner_upload_failure_count` - The uploads that were not successful
  after all the tries.

RTLSDR-Airband applies `min_rx_seconds` (refer to [[Configuring file outputs]])
before it starts `post_write_script` or `rdio_scanner`. If a transmission is
shorter than this value, RTLSDR-Airband deletes it and does not upload it. Use
this to remove short recordings of noise before they go to rdio-scanner.

## Status and known gaps

* The automated system test `system_tests/tests/test_rdio_scanner_output.py`
  does a full test of this feature with a simulated `/api/call-upload` server.
  There were also manual tests with a real rdio-scanner server.
* The unit tests in `src/test_rdio_scanner.cpp` do a test of the function that
  sets the upload fields (`rdio_scanner_build_fields()` in
  `src/rdio_scanner.cpp`).
* There is no support for channels with `mode = "scan"` (refer to
  [Requirements](#requirements)).

You can now read:

* [[Audio file|Configuring file outputs]]
* [[Multichannel mode|Configuring channels for multichannel mode]]
* [[Live reconfiguration via control socket]]

As an alternative, continue with:

* [[Running]]
