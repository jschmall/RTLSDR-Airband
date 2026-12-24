With the Continuous Tone-Coded Squelch System (CTCSS), the squelch opens only
when the signal contains the tone that you configured. Refer to
[Wikipedia](https://en.wikipedia.org/wiki/Continuous_Tone-Coded_Squelch_System).

To enable CTCSS, set the `ctcss` setting of the channel to the frequency of the
tone:

```text
devices: ({
  (...)
  channels: (
    {
      freq = 145.35;
      modulation = "nfm";
      ctcss = 103.5;
    }
  )
});
```

**Note:** `ctcss` *does not* remove the tone from the output audio. The `notch`
setting can remove it. Refer to [[Notch filter]]. If a harmonic of the tone
causes a problem, refer to
[FM demodulator](Configuring-Global-settings#fm-demodulator).

In scan mode, `ctcss` can be one value for all frequencies, or a list of values.
If you use a list, write `0.0` for each frequency that does not use CTCSS:

```text
devices: ({
  mode = "scan";
  (...)
  channels: (
    {
      freqs = ( 145.35, 145.65, 145.85 );
      ctcss = ( 0.0, 103.5, 0.0);
#     ctcss = 103.5;
    }
  )
});
```
