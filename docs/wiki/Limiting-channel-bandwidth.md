RTLSDR-Airband uses an FFT to get the narrowband channels from the wideband
input signal. Three items control the bandwidth of a channel: the sample rate of
the device, the FFT size and the window function.

The bandwidth of a channel is not equal to the width of one FFT bin. It is a
minimum of two times larger, because of the spectral leakage of the window
function (Blackman-Harris). If there are other signals in the adjacent bins,
they cause interference or aliasing in your channel.

This is usually not a problem in the VHF airband, because air traffic services
do not use adjacent frequencies in the same area. But in other communication
systems, for example public services, strong transmissions can be near each
other. For these systems, the default channel bandwidth can be too large.

The `bandwidth` setting of a channel enables a lowpass filter. This filter
operates on the I/Q signal of the channel, before demodulation. It has two
effects:

* It rejects interference from adjacent FFT bins.
* It decreases the audio bandwidth and the high-frequency noise (hiss).

This syntax is for multichannel mode and for scan mode:

```text
devices: ({
  channels: (
    {
      freq = 145.35;
      bandwidth = 8000;
      (...)
    }
  );
});
```

In scan mode, you can also use a list:

```text
devices: ({
  channels: (
    {
      freqs = ( 145.35, 145.65, 145.85 );
      bandwidth = ( 8000, 10000, 7000 );
      (...)
    }
  );
});
```

The value of `bandwidth` is a frequency. Refer to
[Specifying frequency values](General-configuration-file-structure#specifying-frequency-values).
If the value is 0, the filter is disabled for that frequency.

The value must be less than the audio rate: 16 kHz if the build includes NFM
support, and 8 kHz if it does not. In v7.6.0 and later, if the value is equal to
this rate or larger, the filter is disabled and the log shows a warning. In
older versions, the filter became unstable.

**Note:** The center of the filter is at 0 Hz, and the filter goes from -(f/2)
to f/2. For example, to keep audio up to 4 kHz, the value of `bandwidth` must be
8 kHz.

**Note:** The `file` and `icecast` outputs have their own lowpass and highpass
filters. They are enabled by default, and operate during the MP3 compression. If
you also set `bandwidth`, there are two filters on the signal, and the level of
the high tones can become too low. In this case, the output filters are possibly
not necessary. Refer to [[Audio filters in MP3 outputs]].
