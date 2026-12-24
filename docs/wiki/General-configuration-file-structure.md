This page shows the structure of the configuration file. The example comes from
the file `config/basic_multichannel.conf`. The installation also copies this file
as the default configuration file.

```text
fft_size = 512;
devices: (
  {
    type = "rtlsdr";
    index = 0;
    gain = 25;
    centerfreq = 120000000;
    correction = 80;
    channels:
    (
      {
        freq = 119.5;
        outputs: (
          {
            type = "icecast";
            server = "icecast.server.example.org";
            port = 8080;
            mountpoint = "TWR.mp3";
            name = "Tower";
            genre = "ATC";
            username = "source";
            password = "mypassword";
          }
        );
      },
      {
        freq = "120.225M";
        outputs: (
          {
            type = "icecast";
            server = "icecast.server.example.org";
            port = 8080;
            mountpoint = "GND.mp3";
            name = "Ground";
            genre = "ATC";
            description = "My local airport - ground feed";
            username = "source";
            password = "mypassword";
          }
        );
      }
    );
  }
);
```

The example has these parts:

* The global settings are first. They are not in a list or a section. The example
  has one global setting, `fft_size`.
* The remaining part of the file is a list with the name `devices`. Each element
  of this list is a section with the settings of one device. If you use two
  RTL-SDR dongles and an Airspy, the list has three sections. The example has
  only one device, to keep it simple.
* Each device section starts with some scalar settings for the hardware. Examples
  are the type of the device, the center frequency and the gain. After them comes
  a list with the name `channels`.
* Each element of the `channels` list is a section with the settings of one
  channel. The device receives this channel, and RTLSDR-Airband demodulates it.
  The scalar settings of the channel are first. In the example, this is only its
  frequency. After them comes the `outputs` list.
* Each element of the `outputs` list is a section with the settings of one
  output. An output is a location to which RTLSDR-Airband sends the audio of the
  channel. The most important setting is `type`, which is `icecast` in the
  example. The other settings are different for each type:
  * For a file output, set the directory for the files and the start of the file
    name.
  * For an Icecast output, set the data of the server: the host name, the port,
    the user name and the password.

This is the general structure:

```text
# global settings
...
# device list
devices: (
  {                              # device 0
    ...                          # device settings
    channels: (
      {                          # device 0, channel 0
        ...                      # channel settings
        outputs: (
          {                      # device 0, channel 0, output 0
            ...                  # output settings
          },                     # end of device 0, channel 0, output 0
          {                      # device 0, channel 0, output 1
            ...
          },                     # end of device 0, channel 0, output 1
          ...
          {                      # device 0, channel 0, output N
            ...
          }                      # end of device 0, channel 0, output N
        );                       # end of outputs list
      },                         # end of device 0, channel 0
      ...
      {                          # device 0, channel N
        ...
        outputs: (
           ...
        );                       # end of outputs list
      }                          # end of device 0, channel N
    );                           # end of channels list
  },                             # end of device 0
  ...
  {                              # device N
    ...
  }                              # end of device N
);                               # end of device list
```

## Specifying frequency values

Some settings have a frequency as their value (the number of cycles in one
second). The example on this page has two of them, `centerfreq` and `freq`. You
can write the value in three formats:

* An integer. The value is in hertz:

```text
freq = 121500000;
```

* A floating point number. The value is in megahertz:

```text
freq = 121.5;
```

* A string that contains a floating point number and a letter for the multiplier.
  The multipliers are k or K (1000), m or M (1000000), and g or G (1000000000).
  If there is no letter, the value is in hertz:

```text
freq = "121.5M";
freq = "121500k";
freq = "0.1215G";
freq = "121500000";
```

All these examples give the same frequency, 121500000 Hz. Use the format that you
prefer.

Next, read the pages for the parts of your configuration:

* Configuring devices
  * [[RTLSDR|Configuring RTLSDR devices]]
  * [[MiriSDR|Configuring MiriSDR devices]]
  * [[SoapySDR|Configuring SoapySDR devices]]
* Configuring channels
  * [[Configuring channels for multichannel mode]]
  * [[Configuring channels for scan mode]]
