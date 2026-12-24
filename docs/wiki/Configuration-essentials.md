RTLSDR-Airband requires a configuration file to run. By default it reads
`/usr/local/etc/rtl_airband.conf`, however you may have you config anywhere you
want - just use `-c <config_path>` command line option to point at it.

This chapter covers only essential settings to quickly get you to a working
config. As a starting point, you may use any example config files stored in the
`config` subdirectory of RTLSDR-Airband's source tree or
[here](https://github.com/rtl-airband/RTLSDR-Airband/tree/main/config).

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

