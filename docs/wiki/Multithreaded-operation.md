## Multithreaded demodulation

By default, one thread demodulates the channels of all devices. This is
satisfactory for most configurations. But many devices, or devices with high
sample rates, can use all the capacity of the CPU core on which this thread
operates. Then there are gaps in the audio. If this occurs, use multithreaded
demodulation.

To enable it, set the global setting `multiple_demod_threads`:

```text
multiple_demod_threads = true;
```

**Note:** This feature is not available on a Raspberry Pi with GPU support (a
build with `PLATFORM=rpiv2` or `BCM_VC=ON`). The program does not start, and
shows this error:

```text
Using multiple_demod_threads not supported with BCM VideoCore for FFT.
```

To use this feature on a Raspberry Pi, compile the program again with
`PLATFORM=native`, which does not use the GPU. Refer to [[Installation]].

## Using multiple threads for output

By default, one thread makes the output for all channels and all devices. This
is usually satisfactory for 1 or 2 devices. If you have more devices or many
outputs, it can be better to divide the work between threads. To enable this,
set the global setting `multiple_output_threads`:

```text
multiple_output_threads = true;
```

RTLSDR-Airband then starts one output thread for each device.
