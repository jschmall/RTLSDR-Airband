## Privileges

If you use the Broadcom VideoCore GPU on a Raspberry Pi, start RTLSDR-Airband as
the root user. If you do not, the program cannot use the GPU.

In all other conditions, you can start the program as a usual user. The user
must have permission to use the USB devices. To give this permission, find the
group that can write to the device nodes in `/dev/bus/usb`. Usually, this group
is `usb` or `plugdev`. Add your user to this group.

This is also necessary if you use a dedicated service account, for example for
the [[control socket|Live reconfiguration via control socket]]. Add the account
to the group with `sudo usermod -aG plugdev <account>`. If you do not, and the
configuration selects a dongle by its `serial`, the program shows the incorrect
error `RTLSDR device with serial number N not found`.

## Running in Foreground

By default, RTLSDR-Airband operates in the background. But if you have a new
configuration file, first start the program in the foreground. You can then see
if the program accepts the configuration, and if the noise levels and signal
levels are good. Use the option `-f`:

```text
/usr/local/bin/rtl_airband -f
```

If you use the GPU, start the program as root or with sudo:

```text
sudo /usr/local/bin/rtl_airband -f
```

RTLSDR-Airband reads the configuration from `/usr/local/etc/rtl_airband.conf` by
default. If your configuration file is in a different location, add the option
`-c` and the path:

```text
/usr/local/bin/rtl_airband -f -c /home/pi/new_config.conf
```

First, the program examines the configuration. If there is a syntax error or an
incorrect setting, the program shows an error message and stops. Correct the
configuration file and try again.

Then RTLSDR-Airband opens and configures all the devices in the configuration.
If this is successful, the screen looks almost the same as this example:

![User interface screenshot](images/tui_screenshot.png)

The example shows three devices in multichannel mode, with one waterfall for
each channel. The waterfall contains these data:

* The number at the top is the frequency of the channel. In scan mode, this is
  the first frequency in the `freqs` list.
* The number before the slash is the signal level in dBFS. This unit is relative
  to the full scale of the analog-to-digital converter. The full scale is 0
  dBFS, and all other values are lower.
* The number after the slash is the noise floor in dBFS.
* An asterisk `*` after the second number shows that the squelch is open.
* A tilde `~` after the second number shows that there is a signal, but it is
  not in the band of the channel filter. RTLSDR-Airband ignores this signal.
* A `>` or `<` after the second number shows that the automatic frequency
  control (AFC) corrects the frequency in that direction.

In scan mode, there is only one waterfall for each device. Each line also shows
the frequency at that time.

***

**Note:** You do not hear audio from the speakers of the computer by default,
also if the devices operate and the squelch opens. RTLSDR-Airband plays audio on
the sound card only if you configure PulseAudio outputs for your channels. Refer
to [[Configuring PulseAudio outputs]].

***

To stop the program, push Ctrl+C.

## Running in Background

If you do not use the option `-f`, RTLSDR-Airband goes to the background after
it reads the configuration file. It writes its process ID to the file
`/run/rtl_airband.pid`, if it has permission to write to this directory. To stop
the program, use this command:

```text
killall rtl_airband
```

On a Raspberry Pi, add `sudo` before the command.

***

**Note:** Do not stop RTLSDR-Airband with SIGKILL (`kill -9`), especially on a
Raspberry Pi. The program cannot then release the GPU memory. After you do this
some times, there is not sufficient GPU memory, and RTLSDR-Airband cannot start.
You must then reboot the Raspberry Pi.

***

**Note:** To change the path of the PID file, use the global setting `pidfile`:

```text
pidfile = "/tmp/rtl_airband.pid";
```

***

## Logging

During the start, RTLSDR-Airband sends configuration errors to standard error
(the terminal). After it reads the configuration, it sends all messages to the
system log (syslog) by default. This is the same in the foreground and in the
background.

The configuration of syslog controls the location of the log files.
RTLSDR-Airband uses the log facility "daemon". Usually, its messages go to
`/var/log/daemon.log`, `/var/log/messages` or `/var/log/syslog`. To find the
correct file, start RTLSDR-Airband and look for files in `/var/log` that changed
recently. You can then monitor the file, for example with this command:

```text
tail -f /var/log/daemon.log
```

If you do not know Linux well, use some time to read your log files and to see
which data they contain. If there is a problem with RTLSDR-Airband, look in the
log first.

This example shows the log of a successful start:

```text
Jan 18 17:48:41 mypi rtl_airband[12407]: RTLSDR-Airband version v2.4.0-58-g3b716b0-dirty starting
Jan 18 17:48:41 mypi rtl_airband[12407]: pulse: <default_server>: connecting...
Jan 18 17:48:41 mypi rtl_airband[12407]: pulse: <default_server>: connecting...
Jan 18 17:48:41 mypi rtl_airband[12407]: SoapySDR: device 'driver=airspy,device_id=0': sample rate set to 3000000 sps
Jan 18 17:48:41 mypi rtl_airband[12407]: SoapySDR: device 'driver=airspy,device_id=0': gain set to 15.0 dB
Jan 18 17:48:41 mypi rtl_airband[12407]: SoapySDR: device 'driver=airspy,device_id=0' initialized
Jan 18 17:48:41 mypi rtl_airband[12407]: SoapySDR: device 'driver=airspy,device_id=0' started
Jan 18 17:48:41 mypi rtl_airband[12407]: pulse: <default_server>: connected
Jan 18 17:48:41 mypi rtl_airband[12407]: pulse: <default_server>: stream "VOLMET" connected
Jan 18 17:48:41 mypi rtl_airband[12407]: pulse: <default_server>: connected
Jan 18 17:48:41 mypi rtl_airband[12407]: pulse: <default_server>: stream "APP" connected
Jan 18 17:48:45 mypi rtl_airband[12407]: Appending from pos 680000 to /home/pi/recordings/APP_20180118_17.mp3
Jan 18 17:48:53 mypi rtl_airband[12407]: Got signal 2, exiting
Jan 18 17:48:53 mypi rtl_airband[12407]: Cleaning up
Jan 18 17:48:53 mypi rtl_airband[12407]: Input threads closed
```

The log shows this sequence:

1. RTLSDR-Airband configured the SDR device (an Airspy).
2. The two PulseAudio outputs connected.
3. A file output continued to write to a file from the previous start.
4. The user stopped the program with Ctrl+C, and the program stopped correctly.

If you do not want to use syslog, add the option `-e`. RTLSDR-Airband then sends
the log to standard error. In the foreground, you see the messages in the
terminal. In the background, there is no terminal, and you cannot see the
messages. If there is a problem, you then have no data about its cause.

**Added by this project:** With the option `-j`, each log line is a JSON object
on one line, and not plain text. This applies to syslog and to standard error.
It is useful if you collect the logs of many instances in one system, for
example Loki, ELK or journald. This is an example of a line:

```json
{"timestamp":"2026-01-18T17:48:41.123Z","level":"info","pid":12407,"message":"RTLSDR-Airband version v5.3.0 starting"}
```

The fields are:

* `timestamp` - The time in UTC, with millisecond precision.
* `level` - The priority of the message in lowercase letters: `emerg`, `alert`,
  `crit`, `error`, `warning`, `notice`, `info` or `debug`.
* `pid` - The process ID.
* `message` - The same text as in the plain text format, with JSON escape
  characters.

The default is plain text.

## Checking which build you are running

The command `rtl_airband -v` shows the version. A build of this project also
shows its features and the librtlsdr library that it uses:

```text
$ rtl_airband -v
RTLSDR-Airband version 7.10.0
Features: fork control_socket device_status reserve mixer_remote send_tx_tags stats_http json_log post_write_script auto_ppm usb_chunk_sizing auto_ppm_voting tx_tag_idle_text ppm_reference file_queue rdio_scanner broadcastify_calls nfm fm_demod
librtlsdr: /usr/lib/x86_64-linux-gnu/librtlsdr.so.2.0.1 (pkg-config at build: 2.0.1)
```

The `Features:` line always starts with `fork`. The features of this project are
next, and the optional parts of the build are last (`rdio_scanner`,
`broadcastify_calls`, `soapysdr`, `pulseaudio`, `nfm`, and `mirisdr` before
v7.1.0). A build with NFM support also
shows `fm_demod`.

Use this line to identify a build, because the version number is not sufficient.
This project and the original project use the same `vN.x` numbers. Some tags
(`v5.3.0`, `v6.3.0`, `v6.3.1`) identify different code in each project. A build
of the original project does not show a `Features:` line.

A new version can add names to this line, but never changes or removes them. As
a result, you can use the names in scripts.

The `librtlsdr:` line (v7.6.0 and later) is only in builds with RTL-SDR support.
The log also shows it when the program starts. It contains:

* The path of the library file that the program uses. If the library is a part of
  the binary, the line shows `static`.
* The version of the library that CMake found during the build.

This is important because the library has an effect on the signal level. The
library of a Linux distribution and the library of RTL-SDR Blog can give
different levels for the same `gain`. The difference can be some dB. If the
levels change after an update, compare this line with the line of the previous
build.

## Reloading Configuration with SIGHUP

**Added by this project.** The original project does not have this feature.

If you send the signal `SIGHUP`, RTLSDR-Airband stops all devices, channels and
threads, as it does for a usual stop (`SIGTERM` or `SIGINT`). Then it starts a
new copy of itself with the *same PID*, which reads the configuration file
again:

```text
kill -HUP $(pidof rtl_airband)
```

This is a full restart in the same process, not a live change. There is a short
gap in the audio, as for a usual restart. To change settings *without* a gap,
refer to [[Live reconfiguration via control socket]]. Use SIGHUP for the changes
that you cannot make live.

This operates correctly only if you start the program with the option `-F`. This
is also the recommended option with systemd (refer to the note in
[Starting at Boot](#starting-at-boot)). Without `-F`, the program goes to the
background again at each `SIGHUP`. Then a tool that uses the PID file cannot
find the process.

## Starting at Boot

To start the program automatically when the computer boots, use the example
startup scripts in the directory `init.d` of the source tree. These scripts use
the default paths: `/usr/local/bin/rtl_airband` for the program and
`/usr/local/etc/rtl_airband.conf` for the configuration file.

### Debian and Raspbian Jessie or newer

These commands are for all distributions that use systemd:

```text
sudo cp init.d/rtl_airband.service /etc/systemd/system
sudo chown root.root /etc/systemd/system/rtl_airband.service
sudo systemctl daemon-reload
sudo systemctl enable rtl_airband
```

You can then start, stop and restart RTLSDR-Airband manually with systemctl:

```text
sudo systemctl start rtl_airband
sudo systemctl stop rtl_airband
sudo systemctl restart rtl_airband
```

RTLSDR-Airband writes its log to the system journal. To read it, use the
`journalctl` command:

```text
journalctl -u rtl_airband
```

***

**Note:** With systemd, the best procedure is to use the service type `simple`
and to start the program with the options `-F -e`. The example unit file does
this. The options have these functions:

* `-F` keeps the program in the foreground, but without waterfalls.
* `-e` sends the log to standard error and not to syslog.

systemd then keeps the program in the background, and sends its log to the
system journal.

***

### Debian / Raspbian Wheezy or older (sysvinit-based)

```text
sudo cp init.d/rtl_airband-debian.sh /etc/init.d/rtl_airband
sudo chown root.root /etc/init.d/rtl_airband
sudo chmod 755 /etc/init.d/rtl_airband
sudo update-rc.d rtl_airband defaults
```

You can then start RTLSDR-Airband manually with the startup script:

```text
/etc/init.d/rtl_airband start       # or "stop" or "restart"
```

There are also example startup scripts for Gentoo Linux and FreeBSD.

## Docker

The Docker container starts this command:

```text
/app/rtl_airband -F -e -c /app/rtl_airband.conf
```

The container must have access to these items:

* The USB bus.
* A configuration file at the path `/app/rtl_airband.conf`.
* The network, if you send audio streams.
* The directories for the recordings, if you record to files.

First, build the image. Refer to [Docker](Installation#docker). Then go to the
top directory of the source tree and use the example command that follows. It
starts RTLSDR-Airband with an example configuration, which uses the first
RTL-SDR dongle. It records the seven frequencies of the
[NOAA Weather Radio stations](https://www.weather.gov/nwr/) to the new local
directory `recordings/`.

```text
docker run -it --rm --device=/dev/bus/usb --network=host -v ./config/noaa.conf:/app/rtl_airband.conf -v ./recordings/:/recordings/ rtlsdr-airband
```
