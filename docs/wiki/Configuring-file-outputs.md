RTLSDR-Airband can record audio to local files in the MP3 format.

## Syntax

`outputs` is a list of the outputs to which RTLSDR-Airband sends the audio of a
channel. An output is a section of settings in braces `{ }`. A channel can have
as many outputs as you want.

```text
outputs: (
  {
    type = "file";
    directory = "/home/pi";
    filename_template = "TOWER";
#   continuous = false;
#   split_on_transmission = false;
#   include_freq = false;
#   append = true;
#   dated_subdirectories = true;
#   split_min_file_time = 1.0;
#   split_max_file_time = 3600;
#   split_max_idle_time = 0.5;
#   split_include_transmission_start = false;
#   split_tx_drop_shorter_than = 0;
  }
);
```

To add more outputs, add more sections. Put a comma between the sections:

```text
outputs: (
  {
    # ... settings for output 1
  },
  {
    # ... settings for output 2
  }
# , ... more outputs here
);
```

Do not put a comma after the closing brace of the last output. This is a syntax
error.

## Explanation of settings

* `type` (string, required) - The type of the output. Use `"file"`.
* `directory` (string, required) - The path of the directory for the audio
  files. Create this directory before you start the program.
* `filename_template` (string, required) - The start of the file name.
  RTLSDR-Airband adds the date and the time in UTC, and the suffix `.mp3`. It
  starts a new file at the start of each hour.
* `continuous` (boolean, optional) - With `true`, RTLSDR-Airband records
  continuously. With `false` (the default), it does not record when the squelch
  is closed.
* `split_on_transmission` (boolean, optional) - With `true`, RTLSDR-Airband
  starts a new file for each transmission. The default is `false`. If you use
  this setting, `continuous` must be `false`. Refer to
  [[Splitting recordings by transmission]].
* `include_freq` (boolean, optional) - With `true`, RTLSDR-Airband adds the
  frequency of the channel to the file name. The default is `false`. Use this
  setting in scan mode with `split_on_transmission`, to see the frequency of
  each transmission.
* `append` (boolean, optional) - If the file exists, RTLSDR-Airband adds the
  recording to it with `true` (the default). With `false`, it replaces the file.
* `dated_subdirectories` (boolean, optional) - With `true`, RTLSDR-Airband puts
  the files in directories with the format `<directory>/YYYY/MM/DD`. The default
  is `false`.

You can use these settings only with `split_on_transmission`. Each one overrides
the global setting with the same name:

* `split_min_file_time` (number, optional) - The minimum time in seconds that a
  file stays open, before RTLSDR-Airband can close it because the channel is
  idle. The minimum value is 1.0, which is also the default. Refer to
  [When files are closed](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_file_time` (number, optional) - The maximum time in seconds that a
  file stays open, also if the transmission continues. The value must be greater
  than `split_min_file_time`. The default is 3600. Refer to
  [When files are closed](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_idle_time` (number, optional) - The time in seconds without audio
  after which RTLSDR-Airband closes the file. The value must be greater than 0.
  The default is 0.5. Refer to
  [When files are closed](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_include_transmission_start` (boolean, optional) - This applies if
  `split_max_file_time` divides a transmission into more than one file. With
  `true`, the name of each file also includes the start time of the
  transmission. The default is `false`. Refer to
  [Naming the parts of a split transmission](Splitting-recordings-by-transmission#naming-the-parts-of-a-split-transmission).
* `split_tx_drop_shorter_than` (number, optional) - RTLSDR-Airband deletes a
  transmission that is shorter than this number of seconds. The minimum value is
  0, and the value must be less than `split_max_file_time`. The default is 0
  (disabled). Refer to
  [Dropping short transmissions](Splitting-recordings-by-transmission#dropping-short-transmissions).

## Settings added by this project

**Added by this project.** The original project does not have these settings.
You can use them only with `split_on_transmission = true`.

* `min_rx_seconds` (float, optional) - If the recording is shorter than this
  number of seconds, RTLSDR-Airband deletes it. It does not give the file its
  final name, and does not start `post_write_script` or `rdio_scanner` for it.
  The default is 0, which keeps all transmissions.
  * The program measures the time from when it opens the file to the last time
    it writes to it. This applies to each file that it closes.
  * `split_tx_drop_shorter_than` is a different rule (refer to
    [Dropping short transmissions](Splitting-recordings-by-transmission#dropping-short-transmissions)).
    RTLSDR-Airband deletes a file if one of the two rules applies.
  * If you decrease `split_max_idle_time` to less than `min_rx_seconds`,
    RTLSDR-Airband deletes transmissions that it kept before.
* `post_write_script` (string, optional) - The path of a script that
  RTLSDR-Airband starts after it writes each file. The command is
  `sh <post_write_script> <file_path>`. The script operates in a different
  process, so the output thread does not wait for it.
* `rdio_scanner` (section, optional) - Uploads each file to an
  [rdio-scanner](https://github.com/chuot/rdio-scanner) server through its HTTP
  API. Refer to [[Configuring rdio-scanner uploads]] for all the settings.

## Marking of recording interruptions

If `append` is `true` and the file exists, RTLSDR-Airband first adds some short
tones to the file. The tones show the location of the gap in the recording. If
`continuous` is also `true`, RTLSDR-Airband then adds silence with the same
length as the gap. This keeps the time scale of the file correct.

## Local timestamps in file names

By default, the times in the file names are in UTC. To use the local time, set
the global setting `localtime`:

```text
localtime = true;
```

Put this setting at the top level of the configuration file, not in the
`devices` list.

You can now read about the other types of output:

* [[Icecast|Configuring Icecast outputs]]
* [[PulseAudio|Configuring PulseAudio outputs]]
* [[UDP audio stream|Configuring UDP outputs]]
* [[Raw I/Q file|Configuring rawfile outputs]]
* [[rdio-scanner uploads|Configuring rdio-scanner uploads]]
* [[Broadcastify Calls uploads|Configuring Broadcastify Calls uploads]]

As an alternative, continue with:

* [[Running]]
