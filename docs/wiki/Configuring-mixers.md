RTLSDR-Airband can mix the audio of two or more channels into one audio stream.
The channels can come from the same device or from different devices. You can
adjust the volume and the stereo balance of each channel. You can send the mixed
audio to all supported types of output, as for a usual channel.

The configuration has two steps:

1. Define a mixer. Give it a name and configure its outputs.
2. In each channel for this mixer, add an output of the type `mixer` with the
   name of the mixer.

## Defining mixers

Define the mixers in a top-level section with the name `mixers`. Each mixer is a
section of settings, as a device is. But a mixer has a name, and a device does
not.

This example has two mixers, `mixer1` and `mixer2`. The first mixer has two
outputs, Icecast and a file. The second mixer has one Icecast output.

```text
mixers: {
  mixer1: { # NOTE: this is the `name` of the mixer
#   disable = false;
#   highpass = 100;
#   lowpass = 2500;

    outputs: (
        {
          type = "icecast";
          server = "icecast.server.example.org";
          port = 8080;
          mountpoint = "mixer1.mp3";
          name = "VOLMET + Approach + Director";
          genre = "ATC";
          username = "source";
          password = "mypassword";
        },
        {
          type = "file";
          directory = "/home/pi/recordings";
          filename_template = "mixer1";
        }
    );
  },
  mixer2: {
    outputs: (
        {
          type = "icecast";
          server = "icecast.server.example.org";
          port = 8080;
          mountpoint = "mixer2.mp3";
          name = "Ground + Delivery";
          genre = "ATC";
          username = "source";
          password = "mypassword";
        }
    );
  }
};
```

If a mixer is not necessary, put the `disable = true` setting in its section.
You can disable other sections in the same way. Refer to
[[Disabling configuration sections]].

## Configuring component channels

Configure the channel as you do for all other channels. It can have as many
outputs as you want. To connect the channel to a mixer, add an output of the
type `mixer`:

```text
devices: ({
  ...
  channels: ({
    freq = 120.875;
    outputs: (
      {
        type = "mixer";
        name = "mixer1";
        balance = 0.0;
        ampfactor = 1.0;
      }
    );
  });
});
```

## Explanation of settings

* Settings in the mixer section:
  * `name` (string, required) - The name of the mixer. This is the name of the
    section, not a setting in it.
  * `disable` (boolean, optional) - Refer to
    [[Disabling configuration sections]].
  * `highpass` (integer, optional) - Refer to [[Audio filters in MP3 outputs]].
  * `lowpass` (integer, optional) - Refer to [[Audio filters in MP3 outputs]].
  * `enabled` (boolean, optional, **added by this project**) - With `false`,
    RTLSDR-Airband prepares the mixer but does not start it. You can then enable
    it live. Refer to [[Live reconfiguration via control socket]].
  * `reserve_inputs` (integer, optional, **added by this project**) - The number
    of inputs that you can connect later without a restart. Refer to
    [[Live reconfiguration via control socket]].
  * `remote_inputs` (list, optional, **added by this project**) - Inputs from a
    channel in a different RTLSDR-Airband instance on the same computer. Refer
    to [[Cross-instance mixer input]].

* Settings in an output of the type `mixer`:
  * `name` (string, required) - The name of the mixer that receives the audio.
  * `balance` (float, optional) - The stereo position of the channel, from -1.0
    to 1.0. A value of -1.0 is fully left, 0.0 is the center, and 1.0 is fully
    right. A value of 0.5 is at an equal distance from the center and the right.
  * `ampfactor` (float, optional) - The amplification factor, which is the
    volume control of this channel in the mixer. All positive values are
    permitted. Values between 0.0 and 1.0 make the audio quieter. Values above
    1.0 make it louder.

***

**Note:** The outputs of a mixer cannot be of the type `mixer` or
`broadcastify_calls`.

***

**Note:** You can define a mixer and not use it. If a mixer has no inputs,
RTLSDR-Airband does not start its outputs.

***
