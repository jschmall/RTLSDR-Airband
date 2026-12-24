Most noise is at the highest audio frequencies. For this reason, an NFM
transmitter increases the level of the high frequencies, and the receiver
decreases it by the same quantity. This also decreases the high-frequency noise.
The names of these two processes are pre-emphasis and de-emphasis.

The time constant of a simple RC filter circuit gives the quantity of
pre-emphasis and de-emphasis. The default time constant for NFM channels in
RTLSDR-Airband is 200 µs. To change it, use the `tau` setting.

`tau` is an integer, in microseconds. You can set it in three locations:

* In the global settings
* In a device section
* In a channel section

If you do not set it, RTLSDR-Airband uses the default value of `200`
microseconds.

Example:

```text
# this is the global tau setting
tau = 100;
devices: ({
  index = 0;
  gain = 25;
  centerfreq = 150.0;
  channels: ({
      freq = 150.5;
      modulation = "nfm";
# no tau setting here - a global value of 100 takes effect
      outputs: ( ... );
  },
  {
      freq = 150.6;
      modulation = "nfm";
# no tau setting here - a global value of 100 takes effect
      outputs: ( ... );
  });
},
{
  index = 1;
  gain = 25;
  centerfreq = 170.0;
# this overrides the global value for all channels on this device
  tau = 200;
  channels: ({
      freq = 170.5;
      modulation = "nfm";
# no tau setting here - a per device value of 200 takes effect
      outputs: ( ... );
  },
  {
      freq = 170.6;
      modulation = "nfm";
# this overrides the global value and per-device value for this channel only
      tau = 0;
      outputs: ( ... );
  });
});
```

If you increase `tau`, the filter decreases the level of the high frequencies
more. If you set `tau` to 0, there is no de-emphasis.
