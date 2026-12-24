With `split_on_transmission = true`, `file` and `rawfile` outputs create a new
file for every transmission heard on the channel. This page describes all
settings that control how those files are split, named and dropped.

| Setting | Type | Default | Constraint |
|---------|------|---------|------------|
| `split_on_transmission` | boolean | false | `continuous` must be disabled |
| `split_min_file_time` | number (seconds) | 1.0 | at least 1.0 |
| `split_max_file_time` | number (seconds) | 3600 | greater than `split_min_file_time` |
| `split_max_idle_time` | number (seconds) | 0.5 | greater than 0 |
| `split_include_transmission_start` | boolean | false | |
| `split_tx_drop_shorter_than` | number (seconds) | 0 (disabled) | at least 0, less than `split_max_file_time` |

Everything below applies to both [[audio file|Configuring file outputs]] and
[[raw I/Q file|Configuring rawfile outputs]] outputs, except where noted.

## Where to set them

`split_on_transmission` is set on each output. The other five settings can be
set:

* on an individual `file` or `rawfile` output, which affects only that output,
* at the top level of the config, which sets the default for all outputs (see
  [[Global settings|Configuring Global settings]]),
* or not at all, in which case the default above applies.

A per-output value takes precedence over the global value, which takes
precedence over the default.

Notes:

* The five settings only take effect together with `split_on_transmission = true`.
  If they are set on an output without it, RTLSDR-Airband logs a warning and
  ignores them. The values are still checked, so typos are caught. Setting
  `split_include_transmission_start` globally never logs a warning, even if no
  output uses `split_on_transmission`.
* They are not allowed on outputs of mixers, which do not support
  `split_on_transmission`. Setting them there is a configuration error.
* The constraints in the table are checked when the config is loaded. The
  global values of all five settings are checked even if no output uses
  `split_on_transmission`.

## When files are closed

Three settings control when the current file is closed. The next transmission
then starts a new file. A file is closed when either of these is true:

* it has been open longer than `split_max_file_time`, or
* it has been open longer than `split_min_file_time` **and** the channel has
  been idle (no transmission) for longer than `split_max_idle_time`.

The settings:

* `split_min_file_time` - the minimum time a file stays open before it can be
  closed on idle. It must be at least 1.0, since file names carry a timestamp
  with 1-second resolution.
* `split_max_file_time` - the maximum time a file stays open. A file is closed
  when it reaches this length, even if the transmission is still going.
* `split_max_idle_time` - how long to wait after audio stops before the file is closed.

All three values are in seconds and may be integers or decimals.

## Dropping short transmissions

Very short transmissions, such as brief squelch openings on noise, produce
files with almost no audio. Set `split_tx_drop_shorter_than` to the shortest
transmission worth keeping, in seconds, and shorter ones are deleted instead of
saved:

```text
split_tx_drop_shorter_than = 0.5;
```

* The length is the time from the first to the last audio written for the
  transmission.
* Only a transmission that fits in one file can be dropped. Every file of a
  transmission split by `split_max_file_time` is kept, even a short last one.
* A transmission still in progress when RTLSDR-Airband stops is always kept.
* The number of dropped transmissions is reported per channel in the
  [[statistics file|Channel usage statistics]] as
  `channel_split_tx_dropped_counter`.

## Naming the parts of a split transmission

A transmission longer than `split_max_file_time` is broken across multiple
files. By default nothing in the file names differentiates between a single
transmission split across two or more files and two or more separate
transmissions. With `split_include_transmission_start = true`, every file of a
split transmission gets two timestamps: the start of the transmission, then the
start of that file.

```text
TOWER_20260922_101400.mp3                        transmission in one file
TOWER_20260922_101500_20260922_101500.mp3        transmission across multiple files, part 1
TOWER_20260922_101500_20260922_101601.mp3        transmission across multiple files, part 2
TOWER_20260922_101500_20260922_101702.mp3        transmission across multiple files, part 3
```

* A transmission that fits in one file keeps its usual name, with one
  timestamp.
* All parts of a transmission share the first timestamp (the transmission start
  time), and sorting the file names alphabetically puts the parts in order.
* Part start times can be about a second later than exact multiples of
  `split_max_file_time`, because a file is closed on the first block of audio
  after the limit.
* With `include_freq`, the frequency comes after both timestamps.
* With `dated_subdirectories`, all parts go in the folder of the date the
  transmission started, even if it runs past midnight.
* Files are written with a `.tmp` suffix while they are open. The first file
  of a transmission is written under the one-timestamp name, and only gets its
  second timestamp when it is closed as part 1.

The option only changes file names, never when files are closed. If
`split_max_file_time` runs out while the squelch is closed, the file is closed
as usual and the transmission ends there; the next transmission starts a new
group.

### Joining raw I/Q files

Raw I/Q files (`.cf32`) are named the same way. They have no header, so the
parts of one transmission can be joined back into one file, in order, with a
glob on the transmission start:

```text
cat TOWER_20260922_101500_*.cf32 > joined.cf32
```

Without `include_freq`, this matches only the parts of that transmission.
