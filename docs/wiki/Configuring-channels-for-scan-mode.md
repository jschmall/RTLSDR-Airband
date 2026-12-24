## Scan mode explained

In scan mode, RTLSDR-Airband operates as an analog scanner does. It goes through
a list of frequencies again and again, and stops when it detects a signal. When
the signal stops, the squelch closes, and the scan continues.

To go to a different frequency, RTLSDR-Airband changes the center frequency of
the device. For this reason, the frequencies can be as far apart as you want.
The bandwidth does not limit them, as it does in multichannel mode.
RTLSDR-Airband makes one audio stream from all the frequencies in the list.

The scan speed is always 5 frequencies each second, because of the design of the
demodulator. A future release can possibly improve this.

## Channel configuration

First, set the mode of the device to `"scan"`, as the example shows.

`channels` is a list of the channels that RTLSDR-Airband receives. A channel is
a section of settings in braces `{ }`. In scan mode, a device can have only one
channel section. If there are more, the program shows an error when it starts.

### Syntax

```text
devices: ({
  mode = "scan";            # switches the device into scanning mode
  ...                       # other device settings
  channels: (
    {
      freqs = ( 126.3, 121.5, 128.225, 161.375 );
#     modulation = "am";
# or
#     modulations = ( "am", "am", "am", "nfm" );
#     labels = ( "Radar", "Tower", "Ground", "Emergency services" );
#     ampfactor = 1.0;
# or
#     ampfactor = (1.0, 1.5, 0.75, 1.0);
#     afc = 0;
#     ctcss = 110.9;
# or
#     ctcss = (0, 0, 0, 110.9);
#     notch = N/A;          # default is disabled (no value)
#     notch_q = 10.0;
#     bandwidth = N/A;          # default is disabled (no value)
#     highpass = 100;
#     lowpass = 2500;
#     squelch_threshold = -35;
# or
#     squelch_threshold = ( -30, -25, 0, -35.5 );
# or
#     squelch_snr_threshold = 20;
# or
#     squelch_snr_threshold = ( 30, 5, 0, -1.0 );
#
#     tau = 200;
      outputs: ( ... );
    }
  );
});
```

### Explanation of settings

* `freqs` (list of
  [frequencies](General-configuration-file-structure#specifying-frequency-values),
  required) - The frequencies that RTLSDR-Airband scans.
* `modulation` (string, optional) - The modulation of the channel, `am` (the
  default) or `nfm`. You can use `nfm` only if the build includes NFM support.
  If it does not, the program shows the error "unknown modulation" when it
  starts.
* `modulations` (list of strings, optional) - The modulation of each frequency.
  The sequence of this list must agree with the sequence of the `freqs` list,
  and the two lists must have the same length.
* `labels` (list of strings, optional) - The names or descriptions of the
  frequencies. RTLSDR-Airband uses them in the log, in Icecast metadata and in
  other locations.
* `ampfactor` (float or list of floats, optional) - The amplification factor,
  which is the volume control of this channel. All positive values are
  permitted. Values between 0.0 and 1.0 make the audio quieter. Values above 1.0
  make it louder. This setting changes the volume of all outputs of this
  channel. **Note:** A `mixer` output can also have an `ampfactor`, which
  RTLSDR-Airband applies after this one.
* `afc` (integer, optional) - The automatic frequency control. The default is 0
  (disabled). To enable it, use a positive number. RTLSDR-Airband then uses an
  adjacent FFT bin if the signal is stronger there than in the bin of the
  channel frequency. Usually, this setting is not necessary.
* `ctcss` (float or list of floats, optional) - Refer to [[CTCSS]].
* `notch` (float or list of floats, optional) - Refer to [[Notch filter]].
* `notch_q` (float or list of floats, optional) - Refer to [[Notch filter]].
* `bandwidth` (one
  [frequency](General-configuration-file-structure#specifying-frequency-values)
  or a list of frequencies, optional) - Refer to [[Limiting channel bandwidth]].
* `highpass` (integer, optional) - Refer to [[Audio filters in MP3 outputs]].
* `lowpass` (integer, optional) - Refer to [[Audio filters in MP3 outputs]].
* `squelch_threshold` (integer or list of integers, optional) - Refer to
  [[Manual squelch setting]].
* `squelch_snr_threshold` (integer, float, list of integers, or list of floats,
  optional) - Refer to [[Manual squelch setting]].
* `tau` (integer, optional) - The value for this channel. It overrides the
  global value and the value of the device. Refer to [[NFM deemphasis]].
* `outputs` (list, required) - The outputs to which RTLSDR-Airband sends the
  audio. There must be one output or more.

You can now read:

* [[Configuring channels for multichannel mode]]

As an alternative, continue with the outputs:

* Configuring outputs
  * [[Icecast|Configuring Icecast outputs]]
  * [[PulseAudio|Configuring PulseAudio outputs]]
  * [[Audio file|Configuring file outputs]]
  * [[Raw I/Q file|Configuring rawfile outputs]]
