RTLSDR-Airband uses the LAME library to encode audio to MP3. LAME can apply a
lowpass filter and a highpass filter to the audio. To set the cutoff frequencies
of a channel, use the `lowpass` and `highpass` settings:

```text
channels: (
  {
    freq = 123.00;
    lowpass = 3200;
    highpass = 200;
    outputs: ( ... );
  },
  ...
);
```

By default, the two filters are enabled. The default cutoff frequencies are 2500
Hz for `lowpass` and 100 Hz for `highpass`. To disable a filter, set its cutoff
frequency to 0.
