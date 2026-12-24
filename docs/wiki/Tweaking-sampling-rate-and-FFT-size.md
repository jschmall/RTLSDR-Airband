The sample rate and the FFT size are two important settings. They control the
bandwidth of the device and the bandwidth of the channels.

## Configuring sampling rate

RTLSDR-Airband automatically selects a sample rate for each device. For RTL-SDR
and MiriSDR devices, the default is 2.56 Msps. For SoapySDR devices, the program
selects the rate nearest to 2.56 Msps from the rates that the hardware supports.
In some conditions, it is better to set the rate manually:

* If your device supports rates higher than 2.56 Msps, a higher rate gives a
  larger bandwidth in multichannel mode. If the full bandwidth of 2.5 MHz is not
  necessary, a lower rate uses less CPU time and less USB bandwidth.
* A lower rate can give a cleaner spectrum, without aliasing and unwanted
  signals. For an example, refer to
  [Aliasing artifacts at high sampling rates](Troubleshooting#aliasing-artifacts-at-high-sampling-rates).
* In scan mode, the program sets the center frequency near the frequency that it
  scans. A large bandwidth is not necessary, so a lower rate uses less CPU time
  and less USB bandwidth.

To set the sample rate, add the `sample_rate` setting to the device section:

```text
devices:
({
  type = "rtlsdr";
  index = 0;
  gain = 25.0;
  sample_rate = 2.4;
  channels: ( ... );
});
```

The value of `sample_rate` is a frequency, so you can write it in different
formats. Refer to
[Specifying frequency values](General-configuration-file-structure#specifying-frequency-values).

## Configuring FFT size

RTLSDR-Airband uses a Fast Fourier Transform to divide the wideband input signal
into narrowband channels of equal bandwidth. Refer to the
[Overview](Home#optimized-for-high-performance). The number of these narrowband
channels (FFT bins) is equal to the FFT size. The program uses one bin for each
of your channels.

In v7.6.0 and later, this is the bin that is nearest to the frequency of the
channel. Older versions frequently used the adjacent bin. The signal was then
weaker by a maximum of 2 dB. With a large FFT size, the bin could be much
farther away. If you set `squelch_threshold` with an older version, examine the
signal levels again.

These items control the bandwidth of one channel:

* The sample rate of the device.
* The FFT size.
* The audio output rate. This is 16 kHz if the build includes NFM support, and 8
  kHz if it does not.

A larger FFT size gives more bins that are narrower. The channel selectivity is
better, but the CPU (or GPU) load is higher. If the FFT size is too large, a bin
can be narrower than the signal that you want to receive.

The default FFT size is 512. In some conditions, it is better to set it
manually:

* With a high sample rate (for example, 6 Msps or more), the channel bandwidth
  can be too large, and there is more background noise. A larger FFT size can
  improve the selectivity and decrease the noise. The CPU load (or the GPU load,
  on a Raspberry Pi) increases.
* With a low sample rate (less than 1 Msps), the default channel bandwidth can
  be too small. This removes a part of the channel spectrum, and the audio is
  not clear. A smaller FFT size can help.

To set the FFT size, use the global setting `fft_size`. The value must be a
power of two from 256 to 8192.

```text
fft_size = 1024;
devices: (
...
);
```
