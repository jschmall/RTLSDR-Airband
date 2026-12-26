RTLSDR-Airband can record the raw I/Q data of a narrowband channel. You can then
demodulate or analyze this data with other digital signal processing programs,
such as GNU Radio or csdr.

**Note:** You cannot use this type of output for a mixer.

## Syntax

`outputs` is a list of the outputs to which RTLSDR-Airband sends the audio of a
channel. An output is a section of settings in braces `{ }`. A channel can have
as many outputs as you want.

```text
outputs: (
  {
    type = "rawfile";
    directory = "/home/pi";
    filename_template = "TOWER";
#   split_on_transmission = false;
#   include_freq = false;
#   continuous = false;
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

* `type` (string, required) - The type of the output. Use `"rawfile"`.
* `directory` (string, required) - The path of the directory for the files.
  Create this directory before you start the program.
* `filename_template` (string, required) - The start of the file name.
  RTLSDR-Airband adds the date and the time in UTC, and the suffix `.cf32`. It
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

## Format of recorded data

The I/Q data is in the format complex float 32-bit, little endian. The suffix
`.cf32` is an abbreviation of this format.

The sample rate of the recording is:

* 8000 samples (I/Q pairs) each second, if the build does not include NFM
  support.
* 16000 samples (I/Q pairs) each second, if the build includes NFM support.

## Slow storage

If the storage is too slow, the I/Q samples wait in memory. Refer to
[Slow storage](Configuring-file-outputs#slow-storage).

## Postprocessing examples

### csdr

This command demodulates AM from an I/Q file with
[csdr](https://github.com/simonyiszk/csdr), and plays the audio with mplayer:

```text
cat filename.cf32 | csdr amdemod_cf | csdr fastdcblock_ff  | csdr agc_ff 200 0.2 0.05 0.000001 | csdr limit_ff | csdr convert_f_s16 | mplayer -cache 1024 -quiet -rawaudio samplesize=2:channels=1:rate=16000 -demuxer rawaudio -
```

**Note:** If the build does not include NFM support, replace `rate=16000` with
`rate=8000`.

This command demodulates NFM from an I/Q file:

```text
cat filename.cf32 | csdr fmdemod_quadri_cf | csdr limit_ff | csdr deemphasis_wfm_ff 16000 100e-6 | csdr convert_f_s16 | mplayer -cache 1024 -quiet -rawaudio samplesize=2:channels=1:rate=16000 -demuxer rawaudio -
```

### GNUradio

You can use the recorded file as the input of a GNU Radio flowgraph:

1. Add a File Source block.
2. Set the path of the file.
3. Set the "Output type" property to "Complex".
4. Set "Vec length" to 1.

You can now read about the other types of output:

* [[Icecast|Configuring Icecast outputs]]
* [[PulseAudio|Configuring PulseAudio outputs]]
* [[UDP audio stream|Configuring UDP outputs]]
* [[Audio file|Configuring file outputs]]

As an alternative, continue with:

* [[Running]]
