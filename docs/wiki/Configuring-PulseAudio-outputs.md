PulseAudio is a sound server. It lets many programs use the same sound card at
the same time, for example a web browser and a media player. Most Linux
distributions include it as the default sound server.

RTLSDR-Airband can send uncompressed audio to a PulseAudio server, which plays
it in real time. The server can be on the same computer as RTLSDR-Airband, or on
a different computer in your local network.

RTLSDR-Airband is the PulseAudio client. The computer with the sound card and
the speakers is the PulseAudio server. The client connects to the IP address and
the port of the server and sends the audio, and the server plays it. An audio
player is not necessary, as it is for Icecast streams. You hear the audio
immediately after RTLSDR-Airband connects.

## Prerequisites

* The RTLSDR-Airband build must include PulseAudio support. Refer to
  [PulseAudio output support](Installation#pulseaudio-output-support).
* There must be a PulseAudio server on the computer that plays the sound. Refer
  to [[Configuring PulseAudio server]].

## Syntax

`outputs` is a list of the outputs to which RTLSDR-Airband sends the audio of a
channel. An output is a section of settings in braces `{ }`. A channel can have
as many outputs as you want.

```text
outputs: (
  {
    type = "pulse";
#   server = "192.168.11.10";
#   sink = ... /* default sink */
#   name = "rtl_airband";
#   stream_name = "Utility channels";
#   continuous = false;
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

* `type` (string, required) - The type of the output. Use `"pulse"`.
* `server` (string, optional) - The host name or IP address of the server. You
  can also add a port number. If you do not set it, RTLSDR-Airband connects to
  the default server. This is usually the same computer, but the configuration
  of the PulseAudio library controls it. For the full syntax, refer to the
  [PulseAudio documentation](https://www.freedesktop.org/wiki/Software/PulseAudio/Documentation/User/ServerStrings/).
* `name` (string, optional) - The program name that PulseAudio shows.
* `sink` (string, optional) - The name of the sink to which the server sends the
  audio. If you do not set it, the server selects the sink. Use this setting if
  you have more than one sound card and want to select one. To see the available
  sinks, use `pacmd list-sinks` on the computer with the PulseAudio server. To
  see only their names, use `pacmd list-sinks|grep name:`.
* `stream_name` (string, optional) - The name of the stream. The desktop mixer
  shows it adjacent to the volume control of the stream. The default is the
  frequency of the channel in MHz.
* `continuous` (boolean, optional) - With `true`, RTLSDR-Airband sends the audio
  continuously. With `false` (the default), it stops when the squelch is closed.

You can now read about the other types of output:

* [[Icecast|Configuring Icecast outputs]]
* [[UDP audio stream|Configuring UDP outputs]]
* [[Audio file|Configuring file outputs]]
* [[Raw I/Q file|Configuring rawfile outputs]]

As an alternative, continue with:

* [[Running]]
