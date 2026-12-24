With `split_on_transmission = true`, the `file` and `rawfile` outputs make a new
file for each transmission on the channel. This page describes the settings that
control when RTLSDR-Airband closes these files, which names it gives them, and
which files it deletes.

| Setting | Type | Default | Limits |
|---------|------|---------|------------|
| `split_on_transmission` | boolean | false | `continuous` must be disabled |
| `split_min_file_time` | number (seconds) | 1.0 | 1.0 or more |
| `split_max_file_time` | number (seconds) | 3600 | more than `split_min_file_time` |
| `split_max_idle_time` | number (seconds) | 0.5 | more than 0 |
| `split_include_transmission_start` | boolean | false | |
| `split_tx_drop_shorter_than` | number (seconds) | 0 (disabled) | 0 or more, and less than `split_max_file_time` |

If there is no note, the data on this page applies to
[[audio files|Configuring file outputs]] and to
[[raw I/Q files|Configuring rawfile outputs]].

## Where to set them

Set `split_on_transmission` in each output section. You can set the other five
settings in these locations:

* In a `file` or `rawfile` output section. The value applies only to that
  output.
* At the top level of the configuration file. The value is the default for all
  outputs. Refer to [[Global settings|Configuring Global settings]].

If you do not set them, the defaults in the table apply. A value in an output
section overrides the global value, and the global value overrides the default.

Notes:

* The five settings have an effect only with `split_on_transmission = true`. If
  you set them on an output without it, RTLSDR-Airband writes a warning to the
  log and ignores them. But it examines the values, so it can find incorrect
  ones. There is no warning for a global `split_include_transmission_start`,
  also if no output uses `split_on_transmission`.
* You cannot use these settings on the outputs of a mixer, because they do not
  support `split_on_transmission`. If you do, the program shows a configuration
  error.
* RTLSDR-Airband compares the values with the limits in the table when it reads
  the configuration. It always does this for the global values, also if no
  output uses `split_on_transmission`.

## When files are closed

Three settings control when RTLSDR-Airband closes a file. The next transmission
then starts a new file. RTLSDR-Airband closes a file in these two conditions:

* The file was open for longer than `split_max_file_time`.
* The file was open for longer than `split_min_file_time`, **and** the channel
  was idle (no transmission) for longer than `split_max_idle_time`.

These are the settings:

* `split_min_file_time` - The minimum time that a file stays open, before
  RTLSDR-Airband can close it because the channel is idle. The minimum value is
  1.0, because the times in the file names have a resolution of 1 second.
* `split_max_file_time` - The maximum time that a file stays open.
  RTLSDR-Airband closes the file at this length, also if the transmission
  continues.
* `split_max_idle_time` - The time between the end of the audio and the moment
  when RTLSDR-Airband closes the file.

All three values are in seconds. They can be integers or decimal numbers.

## Dropping short transmissions

Very short transmissions make files with almost no audio. For example, noise can
open the squelch for a short time. To delete these files, set
`split_tx_drop_shorter_than` to the length in seconds of the shortest
transmission that you want to keep:

```text
split_tx_drop_shorter_than = 0.5;
```

* The length is the time from the first audio to the last audio of the
  transmission.
* RTLSDR-Airband can delete only a transmission that is in one file. If
  `split_max_file_time` divides a transmission, RTLSDR-Airband keeps all its
  files, also a short last file.
* If a transmission continues when RTLSDR-Airband stops, RTLSDR-Airband always
  keeps the file.
* The metric `channel_split_tx_dropped_counter` in the
  [[statistics file|Channel usage statistics]] shows the number of deleted
  transmissions for each channel.

## Naming the parts of a split transmission

If a transmission is longer than `split_max_file_time`, RTLSDR-Airband divides
it into more than one file. By default, the file names do not show if two files
are parts of one transmission or two different transmissions.

With `split_include_transmission_start = true`, the name of each part contains
two times. The first is the start of the transmission, and the second is the
start of that file:

```text
TOWER_20260922_101400.mp3                        transmission in one file
TOWER_20260922_101500_20260922_101500.mp3        transmission across multiple files, part 1
TOWER_20260922_101500_20260922_101601.mp3        transmission across multiple files, part 2
TOWER_20260922_101500_20260922_101702.mp3        transmission across multiple files, part 3
```

* If a transmission is in one file, the file keeps its usual name with one time.
* All parts of a transmission have the same first time (the start of the
  transmission). If you sort the file names alphabetically, the parts are in the
  correct sequence.
* The start time of a part can be approximately one second later than an exact
  multiple of `split_max_file_time`. The reason is that RTLSDR-Airband closes a
  file at the first block of audio after the limit.
* With `include_freq`, the frequency comes after the two times.
* With `dated_subdirectories`, all parts go to the directory for the date on
  which the transmission started, also if it continues after midnight.
* When a file is open, its name has the suffix `.tmp`. The first file of a
  transmission has a name with one time. It gets the second time only when
  RTLSDR-Airband closes it as part 1.

This setting changes only the file names, and never the moment when
RTLSDR-Airband closes a file. If a file gets to `split_max_file_time` when the
squelch is closed, RTLSDR-Airband closes the file as usual, and the transmission
ends there. The next transmission then starts a new set of files.

### Joining raw I/Q files

The names of raw I/Q files (`.cf32`) have the same format. These files have no
header, so you can join the parts of a transmission into one file:

```text
cat TOWER_20260922_101500_*.cf32 > joined.cf32
```

Without `include_freq`, this pattern includes only the parts of that
transmission.
