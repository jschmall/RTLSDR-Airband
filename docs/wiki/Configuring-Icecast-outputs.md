Icecast is a protocol for internet radio services. It uses HTTP. RTLSDR-Airband
can make MP3 audio streams and send them to one or more Icecast servers, where
other persons can listen to them. To do this, configure an Icecast output for
your channel.

## Prerequisites

You must have access to an Icecast server. There are two possibilities:

* Use the server of a different person. Usually, you must get permission from
  the owner. Also get the connection data: the server name, the port, the user
  name, the password and the name of the Icecast mount point.
* Install your own Icecast server. It can be on the same Raspberry Pi as
  RTLSDR-Airband. Refer to [[Setting up your own Icecast server]].

## Syntax

`outputs` is a list of the outputs to which RTLSDR-Airband sends the audio of a
channel. An output is a section of settings in braces `{ }`. A channel can have
as many outputs as you want.

```text
outputs: (
  {
    type = "icecast";
    server = "icecast.server.example.org";
    port = 8080;
    mountpoint = "TWR.mp3";
    username = "source";
    password = "mypassword";
#   tls = "auto|auto_no_plain|transport|upgrade|disabled";
#   name = "Tower";
#   description = "This is a Tower feed from my local airport";
#   genre = "ATC";
#   send_scan_freq_tags = false;
#   send_tx_tags = false;
#   tx_tag_idle_text = "";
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

* `type` (string, required) - The type of the output. Use `"icecast"`.
* `server` (string, required) - The host name or IP address of the server.
* `port` (integer, required) - The port number of the server.
* `mountpoint` (string, required) - The Icecast mount point. This is the file
  part of the stream URL, and it identifies the stream on the server. For
  example, if the mount point is `"TWR.mp3"`, the URL of the stream is
  `http://icecast.server.example.org:port_number/TWR.mp3`. An Icecast server
  accepts only one source for each mount point at a time. If you send more than
  one stream to the same server, each stream must have a different mount point.
* `username` (string, required) - The user name that RTLSDR-Airband sends to the
  server.
* `password` (string, required) - The password for this user name.
* `tls` (string, optional) - The type of encryption with Transport Layer
  Security (TLS). **Note:** This setting is an error if the libshout library in
  the build has no TLS support. These values are possible:
  * `transport` - Use TLS in transport mode (RFC2818). The connection starts
    with TLS immediately, without an HTTP negotiation.
  * `upgrade` - Use the HTTP/1.1 Upgrade mechanism to start TLS (RFC2817).
  * `auto` - Automatically find if TLS is available, and which mode.
  * `auto_no_plain` - The same as `auto`, but if TLS is not available,
    disconnect with an error.
  * `disabled` - Do not use TLS (the default).
* `name` (string, optional) - The name of the stream. The audio player of the
  listener shows it.
* `description` (string, optional) - The description of the stream. Most audio
  players do not show it.
* `genre` (string, optional) - The type of content, for example rock, pop or
  jazz.
* `send_scan_freq_tags` (boolean, optional) - In scan mode, send the current
  channel in a metadata tag. Refer to [[Icecast metadata updates in scan mode]].
* `send_tx_tags` (boolean, optional, **added by this project**) - When a
  transmission starts, send the label of the channel in a metadata tag. When the
  transmission stops, clear the tag. For a mixer, this is the label of the
  channel that transmits at that time. You cannot use this setting in scan mode.
  For scan mode, use `send_scan_freq_tags`. Refer to
  [[Icecast metadata updates for multichannel mode and mixers]].
* `tx_tag_idle_text` (string, optional, **added by this project** in v7.7.0) -
  The text that `send_tx_tags` shows between transmissions, for example
  `"Scanning"`. By default, there is no text. This setting is an error if the
  same output does not have `send_tx_tags = true`. Refer to
  [Text between transmissions](Icecast-metadata-updates-for-multichannel-mode-and-mixers#text-between-transmissions).

You can now read about the other types of output:

* [[PulseAudio|Configuring PulseAudio outputs]]
* [[UDP audio stream|Configuring UDP outputs]]
* [[Audio file|Configuring file outputs]]
* [[Raw I/Q file|Configuring rawfile outputs]]

As an alternative, continue with:

* [[Running]]
