RTLSDR-Airband can stream uncompressed audio to another application over
the network via UDP/IP.  The server may run on the same machine where
RTLSDR-Airband is running, or on another one, reachable over your local
network.

The sample format is 32-bit float. Sampling rate depends on whether the
program has been built with NFM support enabled or not:

* NFM disabled - 8000 samples per second
* NFM enabled - 16000 samples per second

**Note:** These rates apply regardless of whether the received channel
is AM or NFM-modulated.

## Syntax

`outputs` is a list of outputs where the audio stream of a particular channel
is to be routed. An output is a group of settings enclosed in braces `{ }`. The
number of outputs per channel is unlimited.

```text
outputs: (
  {
    type = "udp_stream";
    dest_address = "udp-server.example.com";
    dest_port = 1234;
#   continuous = false;
#   bit_depth = 32;
#   sample_rate = 16000;
  }
);
```

## Explanation of keywords

* `type` (string, required) - type of this output. Put "udp_stream" here.
* `dest_address` (string, required) - the host name or IP address of the
  destination where RTLSDR-Airband should send the stream.
* `dest_port` (string or integer, required) - the UDP destination port.
* `continuous` (boolean, optional) - whether RTLSDR-Airband shall stream the
  audio to the server continuously (true) or pause when the squelch is closed
  (false). The default is false, to make things in line with the defaults for
  other output types. However the receiving application might not like the fact
  that the stream stops and restarts frequently (for example, audio players
  might get stuck at buffering state pretty often). In most cases it is
  therefore desirable to flip this setting to `true`.
* `bit_depth` (integer, optional, **fork-only**) - overrides the sample
  format described above. `32` (the default) is unchanged 32-bit float;
  `16` sends signed 16-bit little-endian PCM; `8` sends signed 8-bit PCM.
  Each sample is clamped to `[-1.0, 1.0]` before conversion, so an AGC
  overshoot clips cleanly instead of wrapping to a wrong value. Useful for
  matching what a downstream consumer like
  [trunk-recorder](https://github.com/robotastic/trunk-recorder)'s UDP
  audio plugin expects.
* `sample_rate` (integer, optional, **fork-only**) - resamples the stream
  to this rate (in Hz) before sending, instead of the build's internal
  rate described above. Plain linear interpolation - correct and adequate
  for narrowband voice, not broadcast-quality resampling. For a stereo
  stream, left and right are resampled independently before interleaving.
  Leaving this unset (or setting it equal to the build's own rate) sends
  the stream unresampled, same as without this option.

## How to receive

Here is an example of how to receive the UDP stream with Netcat on port 2000,
convert the samples from 32-bit floats to 16-bit signed integers and play the
stream with mplayer:

```text
nc -ulp 2000 | \
csdr convert_f_s16 | \
mplayer -cache 1024 -quiet -rawaudio samplesize=2:channels=1:rate=16000 -demuxer rawaudio -
```

If you have built RTLSDR-Airband with NFM support disabled, change `rate=16000`
to `rate=8000`.

If the UDP output has been applied to a stereo mixer (ie. when `balance` option
is in use), change `channels=1` to `channels=2`.

If you've set `bit_depth`/`sample_rate` (fork-only, see above), adjust the
receiving pipeline to match - eg. drop `csdr convert_f_s16` entirely and set
`samplesize=2` if `bit_depth = 16;`, since the stream is already 16-bit
integers by the time it arrives; set `rate=` to whatever `sample_rate` you
configured instead of 8000/16000.

Now you may want to read about configuring other output types for your
channels:

* [[Icecast|Configuring Icecast outputs]]
* [[PulseAudio|Configuring PulseAudio outputs]]
* [[Audio file|Configuring file outputs]]
* [[Raw I/Q file|Configuring rawfile outputs]]

or jump straight to:

* [[Running]]
