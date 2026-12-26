* [Visualizing RF spectrum](#visualizing-rf-spectrum)
* [Problems on startup](#problems-on-startup)
  * [Program terminates without printing any errors](#program-terminates-without-printing-any-errors)
  * ["Unable to enable V3D. Please check your firmware is up to date."](#unable-to-enable-v3d-please-check-your-firmware-is-up-to-date)
  * [Cannot open the vcio device file: No such file or directory](#cannot-open-the-vcio-device-file-no-such-file-or-directory)
  * [Cannot open the vcio device file: No such device or address](#cannot-open-the-vcio-device-file-no-such-device-or-address)
* [Problems on exit](#problems-on-exit)
  * [The rtlsdr_demod_write_reg error](#the-rtlsdr_demod_write_reg-error)
* [Problems during program run](#problems-during-program-run)
  * [Audio bleeding between channels](#audio-bleeding-between-channels)
  * [Audio speed is wrong](#audio-speed-is-wrong)
  * [Cannot use four RTL-SDR dongles at the same time](#cannot-use-four-rtl-sdr-dongles-at-the-same-time)
* [Problems with features added by this project](#problems-with-features-added-by-this-project)

## Visualizing RF spectrum

Some programs show a waterfall of the RF spectrum. You can use them to examine
your settings and to find problems. One example is
[SDR++](https://www.sdrpp.org), which operates on many platforms and supports
most SDR devices.

Start the program on the computer with the devices, or use `rtl_tcp` or an
equivalent program. This helps you to set the gain and the ppm correction, and
to find images and aliasing.

**Note:** Raw SDR data uses much network bandwidth, so a local cable connection
is better.

## Problems on startup

### Program terminates without printing any errors

During the start, the program sends configuration errors to standard error, so
you see them in the terminal. After it reads the configuration, it sends all
messages to the system log (syslog) by default. This is the same in the
foreground and in the background.

If the program stops and there is no error on the screen, the configuration file
has no syntax errors. The error occurred later, for example when the program
tried to start a device. To find it:

* **Read the log.** Refer to [Logging](Running#logging) to find it.
* As an alternative, start the program manually with the option `-e`. This sends
  the log to standard error.

### "Unable to enable V3D. Please check your firmware is up to date."

The usual cause is that the program has support for the VideoCore IV GPU, but
the computer does not have this GPU. Only the Raspberry Pi v1, v2 and v3 have
the VideoCore IV. The Raspberry Pi v4 has the VideoCore VI, which is fully
different. RTLSDR-Airband does not support it. For a Raspberry Pi v4, compile
the program without GPU support (`PLATFORM=native`). Refer to
[Local Build](Installation#local-build).

These are other possible causes:

* The operating system is a 64-bit version. The GLES driver does not support it.
  Refer to
  [this comment](https://github.com/raspberrypi/linux/issues/4030#issuecomment-751721244).
* The file `/boot/config.txt` contains `dtoverlay=vc4-kms-v3d` or
  `dtoverlay=vc4-fkms-v3d`. The GPU library `hello_fft` cannot operate with
  these settings. Make the line a comment and reboot. Refer to
  [this comment](https://github.com/raspberrypi/linux/issues/4030#issuecomment-751719013).
* The GPU has less than 64 MB of memory. If the file `/boot/config.txt` contains
  the setting `gpu_mem`, remove it. Then save the file and reboot the Raspberry
  Pi.

### Cannot open the vcio device file: No such file or directory

The full message is "Can't open device file /dev/vcio: No such file or
directory".

The program uses the device node `/dev/vcio` to connect to the Broadcom
VideoCore IV GPU. If it does not exist, make it:

1. Find the major number. Old Raspbian kernels (before 4.0) use 100, and newer
   kernels use 249:

```text
pi@mypi:~$ grep vcio /proc/devices
249 vcio
```

2. Make `/dev/vcio` with this major number. For the number 249, use this
   command:

```text
sudo mknod /dev/vcio c 249 0
```

   If the output of `grep` shows a different number, use that number.

### Cannot open the vcio device file: No such device or address

The full message is one of these:

* "Can't open device file /dev/vcio: No such device or address"
* "mbox_property(): ioctl_set_msg failed: Inappropriate ioctl for device"

The device node `/dev/vcio` exists, but its major number is possibly incorrect:

```text
pi@mypi:~$ ls -l /dev/vcio
crw-rw---T 1 root video 100, 0 Jan  1  1970 /dev/vcio
```

In this example, the major number is 100. Use `grep vcio /proc/devices` to find
the correct number. If it is different, delete the device node
(`sudo rm /dev/vcio`) and make it again. Refer to the previous section.

## Problems on exit

### The rtlsdr_demod_write_reg error

When you stop the program (for example with Ctrl+C), there is a segmentation
fault, or errors such as these:

```text
r82xx_write: i2c wr failed=-1 reg=1a len=1
r82xx_set_freq: failed=-1
rtlsdr_demod_write_reg failed with -1
rtlsdr_demod_read_reg failed with -7
```

The cause is a bug in libusb versions before 1.0.17. Install a newer version.

## Problems during program run

### Audio bleeding between channels

Sometimes, you hear an unwanted signal in your channel (crosstalk). There are
some possible causes.

#### Strong signals present nearby or gain set too high

If the gain is too high, strong unwanted signals can overload a wideband device.
You can see this with an RTL-SDR dongle and a graphical SDR program, such as
SDRSharp or GQRX. Tune the dongle to the VHF airband and set a very high gain.
The spectrum then usually shows false signals from FM broadcast stations. If one
of them is on the frequency of your channel, RTLSDR-Airband receives it. This
applies to all strong signals, not only to FM stations.

Decrease the gain until the false signals go away, and find out if this corrects
the problem. If the unwanted signals are very strong, the necessary gain can be
too low for your channel. Then install a notch filter or a bandpass filter in
the antenna cable before the device. The filter removes the interference before
it gets to the device.

#### Aliasing artifacts at high sampling rates

Some devices do not operate well near the limits of their sample rate range. For
RTL-SDR dongles, RTLSDR-Airband uses a default of 2.56 Msps, which is usually
satisfactory. But if there are strong signals in the bandwidth of the dongle,
the spectrum can look like this:

![RTL-SDR dongle with a sample rate of 2.56 Msps - screenshot with artifacts](images/rtl_256M_artifacts.png)

There are two strong digital transmissions immediately above 170.2 MHz, and some
copies of them on the two sides. The copies are the result of aliasing that no
filter removed. If one of them is on the frequency of your channel, you hear it
in the audio.

If the full bandwidth of 2.5 MHz is not necessary, decrease the sample rate a
small quantity. This is the same part of the spectrum with a rate of 2.4 Msps.
The artifacts are gone:

![RTL-SDR dongle with a sample rate of 2.4 Msps - screenshot with no artifacts](images/rtl_24M.png)

#### Crosstalk between two very close channels

The FFT size, which is 512 by default, has the largest effect on the channel
resolution:

* If the FFT size is too low, the program cannot isolate two channels that are
  near each other.
* If it is too high, a channel can be wider than one FFT bin. The program then
  removes a part of the signal, and the audio is not clear.

A larger FFT size also increases the load. For example, a Raspberry Pi with two
RTL-SDR dongles, NFM support and an FFT size of 1024 can have gaps in the audio.
The GPU of the Raspberry Pi cannot calculate 32000 FFTs of this size each
second.

To correct the problem, try these steps:

* Increase the FFT size by one or two steps, if your hardware is sufficiently
  fast.
* Increase the gain a small quantity. This makes the squelch less sensitive. It
  is then possible that the weak crosstalk signal does not open the squelch.

### Audio speed is wrong

The usual cause is that the sample rate of the device is different from the
value that the program uses. This can occur with devices that support only some
sample rates, such as the Airspy. If you set a rate that the device does not
support, the Airspy library does not show an error. The program then uses the
incorrect rate.

To correct the problem, remove the `sample_rate` setting from the device
section, or make it a comment. RTLSDR-Airband then automatically selects a rate
that the device supports. If you want to use a different rate, make sure that
the hardware supports it. RTLSDR-Airband does not examine this.

### Cannot use four RTL-SDR dongles at the same time

If you use four or more RTL-SDR dongles, it is possible that only three of them
operate correctly. The waterfalls of the others do not change, and there is no
audio from their channels. Frequently, the log shows the message "Failed to
submit transfer 12!". The number at the end can be different.

The usual solution is to decrease the number of USB buffers of each dongle. Use
the `buffers` setting of the device. Refer to [[Configuring RTLSDR devices]].

**Added by this project** (v7.2.0 and later): The default number of buffers
changes with the sample rate. It is 25 at 1.024 Msps, and 10 at 2.56 Msps or
more. The total memory is the same as before. If you have this problem, set
`buffers` to a specified value.

Four RTL-SDR dongles use almost all the capacity of a Raspberry Pi. It has only
one USB controller for all USB ports, and the Ethernet controller uses the same
bandwidth. If the full bandwidth of 2.5 MHz is not necessary on all dongles,
decrease their sample rates.

## Problems with features added by this project

### Output overruns (`output_overrun_count` keeps climbing)

An output overrun occurs when the thread that sends the audio is too slow. A
part of the audio is then lost. These are the known causes. This project
corrected all of them:

* A `file` or `rawfile` output on slow storage, in versions before v7.10.0. For
  example, a network file system did not answer for a short time. Refer to
  [Slow storage](#slow-storage-for-recordings).
* An RTL-SDR dongle with a low sample rate (below 2.56 Msps), in versions before
  v7.2.0 or with `buffer_size = 320000`. Each USB transfer contained more than
  one audio batch, so two batches arrived at the same time. Refer to
  `buffer_size` in [[Configuring RTLSDR devices]].
* Icecast metadata updates (`send_tx_tags`, `send_scan_freq_tags`) in versions
  before v7.4.1. Each update to a slow server stopped the audio for a short
  time. Refer to [[Icecast metadata updates for multichannel mode and mixers]].
* A statistics file on a file system that stops, in versions before v7.4.1. This
  can occur during the backup of a virtual machine. Refer to
  [[Channel usage statistics]].
* A mixer with an input that stopped, in versions before v7.6.0. This caused
  `input_overrun_count` to increase for the other inputs. Refer to
  [[Cross-instance mixer input]].

In v7.9.0 and later, the log shows which output stopped the thread for 100 ms or
longer. For example:

```text
Output thread held for 1912 ms (CPU 3 ms) from 14:03:09.128 PST by icecast output 1 of device 0 channel 2 (154.265 MHz)
```

* If the CPU time is short, the output waited. In v7.9.x, the line also shows the
  time of each file operation of a `file` output.
* If the CPU time is almost the same as the full time, the CPU load is too high.
* If there are overruns and no such line, the cause is not in the outputs.

For each output, there is a maximum of one line in 10 seconds. The metric
`output_slow_count` counts all these events.

If there are overruns in an older version, compare `buffer_underrun_count` and
`process_cpu_seconds_total` (refer to [[Channel usage statistics]]). They show
if the cause is the CPU load or a slow output.

### Slow storage for recordings

In v7.10.0 and later, slow storage does not stop the output thread. The log
shows each file operation that took 100 ms or longer:

```text
Storage slow for 1904 ms (CPU 3 ms) from 14:03:09.128 PST, file output 1 of device 0 channel 2 (154.265 MHz): directory 2 ms, open 1902 ms
```

For each output, there is a maximum of one line in 10 seconds. No audio is lost
at this time. These lines show a larger problem:

| Line in the log | Meaning |
|---|---|
| `Storage does not answer: 10 s without a result for ...` | A file operation is not completed after 10 seconds. The audio waits in memory. |
| `Storage too slow: the file queue is full (16 MiB). File outputs lose audio` | The limit is reached. Recordings now lose audio. The other outputs continue. |
| `Storage answers again: recording continues. ...` | There is space in the queue. The line shows the quantity of lost audio. |
| `The storage does not answer. Unfinished recordings: ...` | The program stopped before it wrote all the recordings. |

Do a check of the network and the file server. To record through longer
failures, increase `file_queue_size`. Refer to
[Slow storage](Configuring-file-outputs#slow-storage).

### "RTLSDR device with serial number N not found"

If the dongle is connected and `rtl_test` finds it, the user account of
RTLSDR-Airband possibly does not have permission to use USB devices. Add the
account to the group `plugdev` (refer to [Privileges](Running#privileges)) and
restart the instance.

### The control socket refuses connections, or nothing answers

The control socket replies only to a client with the same user account as
RTLSDR-Airband. If the service operates as root (there is no `User=` in its
systemd unit), only root can use the socket. Refer to
[[Live reconfiguration via control socket]]. Also make sure that the directory
of the socket exists, and that the account has permission to write to it.

### Automatic PPM correction stopped adjusting

Send the `status` command (refer to [[Device health status]]) and look at the
`auto_ppm` object of the device:

* If `disabled_reason` has a value, the error increased after two adjustments in
  the same direction. RTLSDR-Airband set `correction` back to the value in the
  configuration, and stopped the adjustments. Look at the `freq_offset_hz` of
  the channels to find a transmitter with an incorrect frequency. Then use
  `reload_diff` or a restart to enable the correction again.
* If `reason` shows that it waits for measurements or votes, there are two
  possible causes:
  * The squelch never opens, because there is a constant carrier. Set
    `squelch_threshold`.
  * `auto_ppm_min_voters` is more than the number of channels that receive
    transmissions.

Refer to [[Automatic PPM correction]].
