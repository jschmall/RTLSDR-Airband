RTLSDR-Airband can send uncompressed audio through the network to a different
program, with UDP/IP. This program can be on the same computer as
RTLSDR-Airband, or on a different computer in your local network.

The sample format is 32-bit float. The sample rate is different for each type of
build:

* Without NFM support: 8000 samples each second.
* With NFM support: 16000 samples each second.

**Note:** The modulation of the channel (AM or NFM) has no effect on these
rates.

## Syntax

`outputs` is a list of the outputs to which RTLSDR-Airband sends the audio of a
channel. An output is a section of settings in braces `{ }`. A channel can have
as many outputs as you want.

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

## Explanation of settings

* `type` (string, required) - The type of the output. Use `"udp_stream"`.
* `dest_address` (string, required) - The host name or IP address to which
  RTLSDR-Airband sends the stream.
* `dest_port` (string or integer, required) - The UDP port at that address.
* `continuous` (boolean, optional) - With `true`, RTLSDR-Airband sends the audio
  continuously. With `false` (the default), it stops when the squelch is closed.
  The default is the same as for other types of output. But some programs do not
  operate well if the stream frequently stops and starts. For example, an audio
  player can stay in the buffering state. For this reason, `true` is usually
  better.
* `bit_depth` (integer, optional, **added by this project**) - The sample
  format:
  * `32` (the default) sends 32-bit float samples.
  * `16` sends signed 16-bit little-endian PCM samples.
  * `8` sends signed 8-bit PCM samples.

  Before the conversion, RTLSDR-Airband limits each sample to `[-1.0, 1.0]`. If
  the AGC makes a sample too large, this prevents an incorrect value. Use this
  setting if the program that receives the stream must have a specified format,
  for example the UDP audio plugin of
  [trunk-recorder](https://github.com/robotastic/trunk-recorder).
* `sample_rate` (integer, optional, **added by this project**) - The sample rate
  of the stream, in Hz. RTLSDR-Airband converts the stream to this rate before
  it sends it. The conversion uses linear interpolation. This is satisfactory
  for narrowband voice, but it does not have broadcast quality. In a stereo
  stream, RTLSDR-Airband converts the left and right channels independently. If
  you do not set `sample_rate`, or if it is equal to the rate of the build,
  there is no conversion.

## How to receive

This example receives the UDP stream on port 2000 with Netcat. It converts the
samples from 32-bit float to 16-bit signed integers, and plays the stream with
mplayer:

```text
nc -ulp 2000 | \
csdr convert_f_s16 | \
mplayer -cache 1024 -quiet -rawaudio samplesize=2:channels=1:rate=16000 -demuxer rawaudio -
```

Change the command if one of these conditions applies:

* If the build does not include NFM support, change `rate=16000` to `rate=8000`.
* If the output is on a stereo mixer (with the `balance` setting), change
  `channels=1` to `channels=2`.
* If you set `bit_depth = 16;`, remove `csdr convert_f_s16` and use
  `samplesize=2`. The samples are then 16-bit integers when they arrive.
* If you set `sample_rate`, use this value for `rate=`, and not 8000 or 16000.

You can now read about the other types of output:

* [[Icecast|Configuring Icecast outputs]]
* [[PulseAudio|Configuring PulseAudio outputs]]
* [[Audio file|Configuring file outputs]]
* [[Raw I/Q file|Configuring rawfile outputs]]

As an alternative, continue with:

* [[Running]]
