If you do many tests with your devices, you possibly have many configuration
files, and you frequently add or remove devices, channels or outputs. For
example, this configuration file has two devices:

```text
devices:
({
  type = "rtlsdr";
  index = 0;
  gain = 25;
  centerfreq = 120.0;
  channels:
  (
    ... # your channels go here
  )
},
{
  type = "rtlsdr";
  index = 1;
  gain = 28;
  centerfreq = 133.5;
  channels:
  (
    ... # your channels go here
  )
}
);
```

In this example, the second dongle is now connected to a different computer. You
want RTLSDR-Airband to use only the first dongle. But if you start it with this
configuration file, it stops with a fatal error, because it cannot find the
second dongle.

You can delete the section of the second dongle, or make it a comment. But there
is an easier procedure, which is better for a temporary change. Put the setting
`disable = true` in the section of the second dongle:

```text
devices:
({
  type = "rtlsdr";
  index = 0;
  gain = 25;
  centerfreq = 120.0;
  channels:
  (
    ... # your channels go here
  )
},
{
  disable = true;
  type = "rtlsdr";
  index = 1;
  gain = 28;
  centerfreq = 133.5;
  channels:
  (
    ... # your channels go here
  )
}
);
```

RTLSDR-Airband now ignores the second device section, as if it is not in the
file.

To use the section again, change `disable` to `false`, or delete the setting.

You can disable channels, outputs and mixers in the same way. The subsequent
example has one device with two channels:

* The second channel, with the frequency 119.6 MHz, is disabled. Only the first
  channel operates.
* The first channel has two outputs. The file output is disabled, so
  RTLSDR-Airband uses only the `pulse` output.

```text
devices:
({
  type = "rtlsdr";
  index = 0;
  gain = 25;
  mode = "scan";
  channels:
  (
    {
      modulation = "nfm";
      freqs = ( 152.1, 168.25, 168.375 );
      outputs: (
        {
          disable = true;
          type = "file";
          directory = "/home/pi/recordings";
          filename_template = "utility"
        },
        {
          type = "pulse";
          server = "192.168.11.10";
          stream_name = "Utility channels";
          continuous = false;
        }
      )
    },
    {
      disable = true;
      freq = 119.6;
      modulation = "nfm";
      outputs: (
        {
          type = "file";
          directory = "/home/pi/recordings";
          filename_template = "somechannel";
        }
      );
    }
  )
});
```

Obey these rules:

* The configuration file must have a minimum of one device that is not disabled.
* Each device that is not disabled must have a minimum of one channel that is
  not disabled.
* Each channel that is not disabled must have a minimum of one output that is
  not disabled.

If you disable all the items in a list, the program shows an error when it
starts.
