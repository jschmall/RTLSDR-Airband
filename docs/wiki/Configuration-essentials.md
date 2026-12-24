RTLSDR-Airband must have a configuration file. By default, it reads
`/usr/local/etc/rtl_airband.conf`. If your file is in a different location, use
the option `-c <config_path>` on the command line.

These pages describe only the settings that are necessary for a first
configuration. You can start with one of the example files. They are in the
`config` directory of the source tree, and
[on GitHub](https://github.com/jschmall/RTLSDR-Airband/tree/main/config).

* [[Grammar basics]]
* [[General configuration file structure]]
* [[Global Settings|Configuring-Global-settings]]
* Configuring devices
  * [[RTLSDR|Configuring RTLSDR devices]]
  * [[MiriSDR|Configuring MiriSDR devices]]
  * [[SoapySDR|Configuring SoapySDR devices]]
* Configuring channels
  * [[Multichannel mode|Configuring channels for multichannel mode]]
  * [[Scan mode|Configuring channels for scan mode]]
* Configuring outputs
  * [[Icecast|Configuring Icecast outputs]]
  * [[PulseAudio|Configuring PulseAudio outputs]]
  * [[UDP audio stream|Configuring UDP outputs]]
  * [[Audio file|Configuring file outputs]]
  * [[Raw I/Q file|Configuring rawfile outputs]]
  * [[Broadcastify Calls uploads|Configuring Broadcastify Calls uploads]]
