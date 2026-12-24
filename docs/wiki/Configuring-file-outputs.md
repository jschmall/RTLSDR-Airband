RTLSDR-Airband can record MP3-compressed audio to local files for archiving
purposes.

## Syntax

`outputs` is a list of outputs where the audio stream of a particular channel
is to be routed. An output is a group of settings enclosed in braces `{ }`. The
number of outputs per channel is unlimited.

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

Want more outputs? Just repeat the braced section several times and separate
individual sections with a comma, like this:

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

Remember, do not put a comma after the closing brace of the last output. This
is a syntax error.

## Explanation of keywords

* `type` (string, required) - type of this output. Put "file" here.
* `directory` (string, required) - the directory path where audio files will be
  stored. It must be created beforehand.
* `filename_template` (string, required) - the file name prefix. RTLSDR-Airband
  appends the current date and UTC time to it and creates a new file on top of
  every hour. A .mp3 suffix is added automatically.
* `continuous` (boolean, optional) - whether RTLSDR-Airband shall record the
  audio continuously (true) or skip silence periods when squelch is closed
  (false). The default is false.
* `split_on_transmission` (boolean, optional) - if enabled, it causes a new
  file to be created for every transmission heard on the channel. The default
  is false. If enabled, then `continuous` option must be disabled. See
  [Splitting recordings by transmission](Splitting-recordings-by-transmission).
* `include_freq` (boolean, optional) - if enabled, it causes the current
  channel frequency to be appended to the filename. This is especially useful
  when operating in scan mode with `split_on_transmission` feature enabled, as
  it makes it easy to find out the frequency of each saved transmission. The
  default is false.
* `append` (boolean, optional) - if set to true (the default), RTLSDR-Airband
  will append the recording to the file, if it already exists. When false, the
  old file will be overwritten.
* `dated_subdirectories` (boolean, optional) - if set to true (default is false),
  output files will be placed in dated subdirectories with the format 
  `<directory>/YYYY/MM/DD`
* `split_min_file_time` (number, optional) - with `split_on_transmission` enabled, the minimum time in seconds a file stays open before it can be closed on idle. At least 1.0. Default 1.0. Overrides the global setting of the same name. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_file_time` (number, optional) - with `split_on_transmission` enabled, the maximum time in seconds a file stays open, even if the transmission is still going. Greater than `split_min_file_time`. Default 3600. Overrides the global setting of the same name. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_max_idle_time` (number, optional) - with `split_on_transmission` enabled, how long in seconds no audio may be written before the file is closed. Greater than 0. Default 0.5. Overrides the global setting of the same name. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#when-files-are-closed).
* `split_include_transmission_start` (boolean, optional) - with `split_on_transmission` enabled, every file of a transmission cut by `split_max_file_time` also carries the transmission start time in its name. Default false. Overrides the global setting of the same name. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#naming-the-parts-of-a-split-transmission).
* `split_tx_drop_shorter_than` (number, optional) - with `split_on_transmission` enabled, a transmission shorter than this many seconds is deleted instead of saved. At least 0 and less than `split_max_file_time`. Default 0 (disabled). Overrides the global setting of the same name. See [Splitting recordings by transmission](Splitting-recordings-by-transmission#dropping-short-transmissions).

## Fork-only options (require `split_on_transmission = true`)

**Note:** the options below are not present in upstream RTLSDR-Airband. They are
carried on top of upstream in this fork.

* `min_rx_seconds` (float, optional) - if set, a completed transmission shorter
  than this many seconds is discarded (the temp file is deleted, not renamed
  into place) instead of being kept. Neither `post_write_script` nor
  `rdio_scanner` (below) runs for a discarded transmission. The default is 0,
  which keeps every transmission regardless of length. It measures from when
  the file was opened to its last write, and applies to every closed file.
  `split_tx_drop_shorter_than` is a separate rule (see [Splitting recordings
  by transmission](Splitting-recordings-by-transmission#dropping-short-transmissions)):
  a file is deleted if either rule says so. Lowering `split_max_idle_time`
  below `min_rx_seconds` discards transmissions that used to be kept.
* `post_write_script` (string, optional) - path to a script to run after each
  completed transmission file is written. It is invoked as
  `sh <post_write_script> <file_path>`, forked off so it does not block the
  output thread.
* `rdio_scanner` (group, optional) - uploads each completed transmission file
  to a [rdio-scanner](https://github.com/chuot/rdio-scanner) instance over its
  HTTP API. See [[Configuring rdio-scanner uploads]] for the full option list.

## Marking of recording interruptions

When `append` option is set to true and RTLSDR-Airband is about to continue
writing to an existing file, a series of short beeps will be appended to the
file first to indicate the place where discontinuity of the recording has
occurred. When `continuous` option is also set to true, RTLSDR-Airband will
append a period of silence of appropriate length to preserve the time scale
continuity in the file.

## Local timestamps in file names

RTLSDR-Airband puts UTC timestamps in the names of recorded files by default.
This can be changed to local time, if desired:

```text
localtime = true;
```

This is a global option, so put it at the top level of your config (ie. outside
of the `devices` section.

Now you may want to read about configuring other output types for your
channels:

* [[Icecast|Configuring Icecast outputs]]
* [[PulseAudio|Configuring PulseAudio outputs]]
* [[UDP audio stream|Configuring UDP outputs]]
* [[Raw I/Q file|Configuring rawfile outputs]]
* [[rdio-scanner uploads (fork)|Configuring rdio-scanner uploads]]

or jump straight to:

* [[Running]]
