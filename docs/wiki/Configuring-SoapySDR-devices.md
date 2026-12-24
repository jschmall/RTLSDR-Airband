RTLSDR-Airband can use a SoapySDR device only if the device supports one or more
of these sample formats:

* CU8 (complex unsigned 8-bit)
* CS8 (complex signed 8-bit)
* CS16 (complex signed 16-bit)
* CF32 (complex float 32-bit)

RTLSDR-Airband selects the format automatically. Its first selection is the
native format of the device, because then no conversion is necessary. Its second
selection is an 8-bit format, because this uses less CPU time.

## Syntax

This is the configuration of a SoapySDR device. A `#` at the start of a line
identifies an optional setting, and the line shows its default value.

```text
devices:
({
  type = "soapysdr";
  device_string = "driver=airspy,device_id=0";
# channel = 0;
# gain = 25.0;
# gain = "LNA=15,MIX=15,VGA=5";
# correction = 0.0;
# antenna = "";
# mode = "multichannel";
# sample_rate = 2.56;
  centerfreq = 120.0;
# tau = 200;
  channels: ( ... );
});
```

## Explanation of settings

* `type` (string, required) - The type of the device. **Note:** For all SoapySDR
  devices, this value must be `"soapysdr"`. The type and the model of the
  hardware have no effect on it.
* `device_string` (string) - A list of `variable=value` items with commas
  between them. It selects the driver and the device. RTLSDR-Airband does not
  examine this string, but sends it to the SoapySDR library. To find your
  devices and the variables that you can use, use the SoapySDRUtil program.
  Refer also to [Device string examples](#device-string-examples).
* `channel` (integer, optional) - The number of the physical channel on the
  device. Most devices have only channel 0, which is the default.
* `gain` (optional) - The gain of the device. If you do not set it, the
  automatic gain control (AGC) of the device is enabled. There are two formats:
  * `gain = 25.0` - Sets the total gain. Many SDR devices have two or more gain
    components. For these devices, SoapySDR automatically divides the gain
    between the components.
  * `gain = "LNA=15,MIX=15,VGA=5"` - Sets the gain of each component. This gives
    you more control, if the automatic procedure is not satisfactory. To find
    the components of your device and their ranges, use the command
    `SoapySDRUtil --probe="driver=<driver_name>"`.
* `correction` (float, optional) - The correction for the frequency error of the
  device, in ppm. If the device tunes too high, use a positive value. If it
  tunes too low, use a negative value. The default is 0.0.
* `antenna` (string, optional) - The antenna port, if the device has more than
  one.
* `mode` (string, optional) - The mode of the device, `"multichannel"` or
  `"scan"`. The default is `"multichannel"`.
* `sample_rate`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  optional) - The sample rate of the device. In multichannel mode, this is also
  the bandwidth that the device receives. If you do not set it, RTLSDR-Airband
  selects the rate nearest to 2.56 Msps from the rates that the device supports.
* `centerfreq`
  ([frequency](General-configuration-file-structure#specifying-frequency-values),
  required in multichannel mode) - The center frequency of the device. In scan
  mode, RTLSDR-Airband ignores this setting.
* `tau` (integer, optional) - The value for this device. It overrides the global
  value, and a value in a channel section overrides it. Refer to
  [[NFM deemphasis]].
* `reserve_channels` (integer, optional, **added by this project**) - The number
  of channels that you can add later without a restart. You cannot use this
  setting in scan mode. Refer to [[Live reconfiguration via control socket]].

**Added by this project:** [[Automatic PPM correction]] supports only RTL-SDR
devices. If a SoapySDR device has the setting `auto_ppm`, RTLSDR-Airband rejects
the configuration when it starts.

**Note:** RTLSDR-Airband has SoapySDR support only if you compiled it with this
support. If it does, `rtl_airband -v` shows `soapysdr` on the `Features:` line.
Refer to
[Checking which build you are running](Running#checking-which-build-you-are-running).

**Note:** RTLSDR-Airband does not make sure that the hardware supports the
values in the configuration. This applies to the channel number, the gain, the
correction, the center frequency and the sample rate. For example, if the device
does not support the sample rate, one of these conditions occurs:

* The device does not start.
* The device operates at a different sample rate from the one that
  RTLSDR-Airband uses. This causes unusual problems, for example an incorrect
  audio speed.

There is a reason for this behavior. For example, the Airspy Mini can operate at
10 Msps, but its driver does not include this rate in the list of supported
rates. If RTLSDR-Airband rejected rates that are not in the list, you could not
use this rate.

To find the correct values, use SoapySDRUtil to get the data of the device.

## Device string examples

An RTL-SDR dongle through the SoapySDR library, with the SoapyRTLSDR plugin:

```text
device_string = "driver=rtlsdr,rtl=0";
```

The same dongle, identified by its serial number:

```text
device_string = "driver=rtlsdr,serial=00000349";
```

A different number of RTL-SDR buffers:

```text
device_string = "driver=rtlsdr,serial=00000349,buffers=10";
```

An SDRPlay RSP1, identified by its serial number, with an RF gain selection of
3:

```text
device_string = "driver=sdrplay,hardware=46493836302,rfgain_sel=3";
```

An Airspy:

```text
device_string = "driver=airspy,device_id=0";
```

An RTL-SDR dongle that is connected to a different computer (SoapyRemote must be
installed and must operate on that computer):

```text
device_string = "remote=10.0.0.5,driver=remote,remote:timeout=100000,remote:driver=rtlsdr,rtl=0";
```
