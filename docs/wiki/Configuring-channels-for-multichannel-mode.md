## Multichannel mode explained

Multichannel mode is almost the same as a graphical SDR program, such as
SDRSharp or GQRX. In such a program, you tune the device to a center frequency,
and the waterfall shows a part of the frequency spectrum. The width of this part
is equal to the sample rate of the device. You can then click a narrowband
channel in the waterfall to listen to it.

RTLSDR-Airband does the same, but it can demodulate many narrowband channels at
the same time. It makes a different audio stream for each channel.

## Channel configuration

`channels` is a list of the channels that RTLSDR-Airband receives. Each channel
is a section of settings in braces `{ }`. In multichannel mode, you can have as
many channels as you want.

### Syntax

A `#` at the start of a line identifies an optional setting, and the line shows
its default value.

```text
devices: ({
  mode = "multichannel";    # this can be omitted as it's the default setting
  ...                       # other device settings
  channels: (
    {
      freq = 123.45;
#     modulation = "am";
#     label = "";
#     ampfactor = 1.0;
#     afc = 0;
#     ctcss = N/A;          # default is disabled (no value)
#     notch = N/A;          # default is disabled (no value)
#     notch_q = 10.0;
#     bandwidth = N/A;          # default is disabled (no value)
#     highpass = 100;
#     lowpass = 2500;
#     squelch_threshold = -35;
#     squelch_snr_threshold = 20;
#     tau = 200;
#     ppm_reference = true;     # added by this project
      outputs: ( ... );
    }
  );
});
```

To add more channels, add more sections. Put a comma between the sections:

```text
devices: ({
  mode = "multichannel";    # this can be omitted as it's the default setting
  ...                       # other device settings
  channels: (
    {
      freq = 123.45;
      outputs: ( ... );
    },
    {
      freq = 123.6;
      modulation = "nfm";
      ampfactor = 1.0;
      afc = 0;
      ctcss = 110.9;
      notch = 110.9;
      bandwidth = 8000;
      outputs: ( ... );
    }
#   , .... more channels here
  );
});
```

**Do not** put a comma after the closing brace of the last channel. This is a
syntax error.

### Explanation of settings

* `freq`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  required) - The frequency of the channel.
* `modulation` (string, optional) - The modulation of the channel, `am` (the
  default) or `nfm`. You can use `nfm` only if the build includes NFM support.
  If it does not, the program shows the error "unknown modulation" when it
  starts.
* `label` (string, optional) - The name or description of the channel.
  RTLSDR-Airband uses it in the log, in Icecast metadata and in other locations.
* `ampfactor` (float, optional) - The amplification factor, which is the volume
  control of this channel. All positive values are permitted. Values between 0.0
  and 1.0 make the audio quieter. Values above 1.0 make it louder. This setting
  changes the volume of all outputs of this channel. **Note:** A `mixer` output
  can also have an `ampfactor`, which RTLSDR-Airband applies after this one.
* `afc` (integer, optional) - The automatic frequency control. The default is 0
  (disabled). To enable it, use a positive number. RTLSDR-Airband then uses an
  adjacent FFT bin if the signal is stronger there than in the bin of the
  channel frequency. Usually, this setting is not necessary.
* `ctcss` (float, optional) - Refer to [[CTCSS]].
* `notch` (float, optional) - Refer to [[Notch filter]].
* `notch_q` (float, optional) - Refer to [[Notch filter]].
* `bandwidth`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  optional) - Refer to [[Limiting channel bandwidth]].
* `highpass` (integer, optional) - Refer to [[Audio filters in MP3 outputs]].
* `lowpass` (integer, optional) - Refer to [[Audio filters in MP3 outputs]].
* `squelch_threshold` (integer, optional) - Refer to [[Manual squelch setting]].
* `squelch_snr_threshold` (integer or float, optional) - Refer to
  [[Manual squelch setting]].
* `tau` (integer, optional) - The value for this channel. It overrides the
  global value and the value of the device. Refer to [[NFM deemphasis]].
* `ppm_reference` (boolean, optional, **added by this project** in v7.8.0) -
  With `false`, [[Automatic PPM correction]] does not use the frequency error of
  this channel. The default is `true`.
* `enabled` (boolean, optional, **added by this project**) - With `false`,
  RTLSDR-Airband prepares the channel but does not start it. You can then enable
  it live, without a restart. This is different from `disable`, with which
  RTLSDR-Airband ignores the channel section. Refer to
  [[Live reconfiguration via control socket]].
* `outputs` (list, required) - The outputs to which RTLSDR-Airband sends the
  audio. Each channel must have one output or more.

You can now read:

* [[Configuring channels for scan mode]]

If you do not use scan mode, continue with the outputs:

* Configuring outputs
  * [[Icecast|Configuring Icecast outputs]]
  * [[PulseAudio|Configuring PulseAudio outputs]]
  * [[Audio file|Configuring file outputs]]
  * [[Raw I/Q file|Configuring rawfile outputs]]
  * [[Broadcastify Calls uploads|Configuring Broadcastify Calls uploads]]
