# Overview

This manual describes RTLSDR-Airband v7.10.0.

RTLSDR-Airband receives analog radio voice channels and makes audio streams from
them. It sends each stream to one or more outputs, for example to an internet
service such as [LiveATC.net](https://www.liveatc.net). The first versions
operated only with the Realtek DVB-T dongle, which gave the program its name.
The [SoapySDR library](https://github.com/pothosware/SoapySDR) now lets the
program operate with many other SDR devices.

## Credits

This project is based on **RTLSDR-Airband**, published at
[rtl-airband/RTLSDR-Airband](https://github.com/rtl-airband/RTLSDR-Airband).
This manual calls it "the original project". Most of the program is the work of
its authors:

* Wong Man Hang (microtony) created RTLSDR-Airband in 2014.
* Tomasz Lemiech (szpajder) was its maintainer for years, and wrote much of the
  program and most of the pages of this manual.
* charlie-foxtrot is the maintainer of the original project, and also wrote
  pages of this manual.

The file
[CREDITS.md](https://github.com/jschmall/RTLSDR-Airband/blob/main/CREDITS.md)
gives the full list of authors and contributors.

## This project

This is the manual of
[jschmall/RTLSDR-Airband](https://github.com/jschmall/RTLSDR-Airband). This
project adds the features that follow. The label **Added by this project**
identifies the pages and settings that the original project does not have.

* [[Live reconfiguration via control socket]]: change the frequency, the gain
  and the channels of an instance without a restart.
* [[Device health status]]: see how near the input is to clipping, and the
  frequency error of each channel. The `status` command of the control socket
  and the statistics file show these values.
* [[Automatic PPM correction]]: adjust the `correction` of an RTL-SDR dongle
  when its frequency drifts.
* [[Cross-instance mixer input]]: send audio to a mixer from a channel in a
  different instance on the same computer.
* [[rdio-scanner uploads|Configuring rdio-scanner uploads]]: send recorded
  transmissions directly to an rdio-scanner server.
* [[Broadcastify Calls uploads|Configuring Broadcastify Calls uploads]]:
  send each transmission directly to Broadcastify Calls.
* [[Icecast tx tags|Icecast metadata updates for multichannel mode and mixers]]
  (`send_tx_tags`): show the label of the active channel on the Icecast streams
  of mixers and of channels in multichannel mode.
* `post_write_script` and `min_rx_seconds` for
  [[file outputs|Configuring file outputs]].
* [[UDP outputs|Configuring UDP outputs]] with a bit depth and a sample rate
  that you select.
* [[Channel usage statistics]] with many more counters. RTLSDR-Airband can also
  supply them through HTTP.
* USB transfers for RTL-SDR dongles with a size that agrees with the sample rate
  (`buffer_size`), and the `bandwidth` of the tuner. Refer to
  [[Configuring RTLSDR devices]].
* An FM demodulator that you can select (`fm_demod`). Refer to
  [FM demodulator](Configuring-Global-settings#fm-demodulator).
* Log lines in JSON format (`-j`), and SIGHUP to load the configuration again.
  Refer to [[Running]].

The releases of this project and of the original project use the same version
numbers. Some tags identify different code in each project. To know which one
you have, use `rtl_airband -v`. Refer to
[Checking which build you are running](Running#checking-which-build-you-are-running).

## Supported Platforms

* GNU/Linux
  * x86/x86_64
  * ARMv6 (Raspberry Pi v1)
  * ARMv7 (Raspberry Pi v2, v3, Cubieboard)
  * ARMv8
* FreeBSD
  * x86/x86_64
* MacOS (the build is correct, but the tests are not complete. Tell us your
  results)
  * Intel
  * Apple silicon

## Features

### Multichannel Mode

Most SDR devices receive a wide band. As a result, RTLSDR-Airband can receive
many AM or NFM channels at the same time and does not tune the device again. The
frequencies must be near each other, because all of them must be in the
bandwidth of the device. In multichannel mode, RTLSDR-Airband makes a different
audio stream for each channel.

### Scan Mode

If the frequencies are too far apart, the device cannot receive them at the same
time. For this condition, set RTLSDR-Airband to scan mode. It then goes from
frequency to frequency, as an analog scanner does. In scan mode, it makes one
audio stream for each device.

### Multiple Receivers

One RTL-SDR dongle receives a bandwidth of approximately 2.5 MHz. For a larger
bandwidth, use two or more devices. Tune them to different center frequencies,
and divide your channels between them. Each device can have its own mode
(multichannel or scan) and its own sample rate, which sets the bandwidth.

### Auto Squelch

RTLSDR-Airband calculates the noise floor of each channel and adjusts the
squelch to it. This is satisfactory for most channels. It is not satisfactory
for some channels, for example those of stations that transmit continuously. For
these channels, set the squelch level manually. Refer to
[[Manual squelch setting]].

### Automatic AM Volume Equalization

An AM transmitter changes the amplitude of the carrier to send the voice signal.
When the radio wave moves away from the transmitter, its amplitude decreases. As
a result, a transmission from a distant station is quieter than one from a near
station. RTLSDR-Airband automatically adjusts the volume of AM channels to
remove this effect.

### Streaming to Icecast Servers

Many internet radio services use [Icecast](http://icecast.org). RTLSDR-Airband
can encode the audio to MP3 and send the stream to Icecast servers, where other
persons can listen to it.

### Recording MP3 Files

RTLSDR-Airband can record audio to files. It can record continuously, or ignore
the time when there is no audio. It starts a new file at the start of each hour,
and the file name includes the time. It can also start a new file for each
transmission.

### Recording Raw I/Q Files

RTLSDR-Airband can convert a channel to narrowband I/Q samples and write them to
a file. Other DSP programs can then process the samples.

### Streaming to PulseAudio Server

[PulseAudio](http://pulseaudio.org) is a sound server. It lets many programs use
the same sound card and speakers. Most Linux distributions include it as the
default sound server.

RTLSDR-Airband can send uncompressed audio to a PulseAudio server, which plays
it in real time. The server can be on the same computer or on a different
computer in your local network. For example:

* Play the sound through the sound card of the Raspberry Pi that operates
  RTLSDR-Airband.
* Send the audio from a Raspberry Pi near the antenna to the speakers of your
  desktop computer.

Icecast can do the same, but PulseAudio is easier to use:

* It is not necessary to install an Icecast server or to start an audio player
  such as VLC.
* The mixer on your desktop shows a volume control for each stream.
* The audio quality is better, because there is no compression.
* The delay is short, usually less than half a second.

### Stream via UDP

This feature is almost the same as PulseAudio streaming. But it sends only raw
audio samples through the network, without a control protocol.

### Multiple Destinations Per Channel

Each channel can have more than one output. For example, you can send one
channel to all of these outputs at the same time:

* A private Icecast server at home
* A public Icecast server on the internet
* Files on the local disk
* A PulseAudio server

### Mixing Channels

RTLSDR-Airband can mix all the channels that you select into one audio stream.
Use this feature if you want to hear related channels at the same time. Examples
are Ground and Tower at the same airport, or two adjacent Approach sectors.

The channels can come from one device or from different devices. The mix can be
stereo. For example, you can put Tower in your left ear and Ground in your right
ear. You can then send the mixed audio to all supported types of output
(Icecast, PulseAudio, UDP, file).

### Optimized for High Performance

The usual procedure to get a narrowband channel from a wideband signal is direct
frequency conversion. The program multiplies the input signal by the signal of a
local oscillator. Then it decreases the sample rate and applies a lowpass
filter. The results are very good: the frequency is accurate and the selectivity
is high. But this procedure uses much CPU time, so it is not practical for a
large number of channels.

RTLSDR-Airband uses a Fast Fourier Transform (FFT) as an alternative. An FFT is
equivalent to a set of filters that divide the input signal into narrowband
channels of equal width. The quantity of work is almost constant for all numbers
of channels.

On a Raspberry Pi, the Broadcom VideoCore graphics unit (GPU) can calculate the
FFT, which decreases the load on the CPU. One RTL-SDR dongle with a bandwidth of
2.5 MHz uses less than 15% of the CPU time of a Raspberry Pi version 3.

**Note:** RTLSDR-Airband can use the GPU only on units with the Broadcom
VideoCore IV graphics chip (Raspberry Pi v1, v2 and v3). It cannot use the
VideoCore VI of the Raspberry Pi v4. But the CPU of the Raspberry Pi v4 is
sufficiently fast to do all the work.

### Minimalistic User Interface

RTLSDR-Airband does not replace a graphical SDR program. It operates in the
background without an operator, and a monitor is not necessary. It can also
operate in the foreground, where it shows a simple waterfall for each channel.
Use the waterfalls to find problems or to adjust the configuration.

![User interface screenshot](images/tui_screenshot.png)
