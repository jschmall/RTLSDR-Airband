A notch filter removes interference that has a very narrow bandwidth. For
example, a constant carrier near your channel can cause a constant tone in the
audio.

You can also use a notch filter to remove CTCSS tones. Some communication
systems use these tones to isolate talkgroups from each other. During a
transmission, the tone is constant, and its frequency identifies the talkgroup.

**Note:** If you also use `ctcss`, the notch filter operates *after* the
squelch. The filter changes the output audio, but it has no effect on the
squelch.

To enable the notch filter, set the `notch` setting of the channel to the
frequency of the tone that you want to remove:

```text
devices: ({
  (...)
  channels: (
    {
      freq = 145.35;
      modulation = "nfm";
      notch = 103.5;
    }
  )
});
```

This decreases the level of the CTCSS tone at 103.5 Hz.

The same setting operates in scan mode:

```text
devices: ({
  mode = "scan";
  (...)
  channels: (
    {
      freqs = ( 145.35, 145.65, 145.85 );
      notch = 103.5;
    }
  )
});
```

This sets the notch filter to 103.5 Hz for all the frequencies in the `freqs`
list.

If each frequency must have a different notch frequency, set `notch` to a list:

```text
devices: ({
  mode = "scan";
  (...)
  channels: (
    {
      freqs = ( 145.35, 145.65, 145.85 );
      notch = ( 103.5, 67.0, 0.0 );
    }
  )
});
```

This example has these results:

* For 145.35 MHz, the notch filter is at 103.5 Hz.
* For 145.65 MHz, the notch filter is at 67.0 Hz.
* For 145.85 MHz, the notch filter is disabled.

The `notch` list and the `freqs` list must have the same number of elements.

`notch_q` sets the selectivity of the notch filter. The default is 10.0. A
higher value makes the filter narrower. `notch_q` has the same syntax as
`notch`. You can use one value:

```text
notch_q = 15.0;
```

In scan mode, you can also use a list:

```text
notch_q = ( 10.0, 10.0, 15.5 );
```

If a value in the list is 0.0, that frequency uses the default selectivity.
