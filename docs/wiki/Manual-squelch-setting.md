The squelch in RTLSDR-Airband has the same function as in an analog scanner.
When the signal level is less than a set value, the squelch closes and the audio
stops.

By default, the squelch is automatic. RTLSDR-Airband continuously calculates the
noise floor of each channel. The squelch opens when the signal level is
approximately 10 dB higher than the noise floor. To operate correctly, the
automatic squelch must have some time without a signal on each channel. If the
carrier is on but no person speaks, there is still a signal.

This is satisfactory for most channels. But some stations transmit continuously,
for example ATIS (automatic airport information) or AWOS (weather information).
For these channels, it can be necessary to set the squelch manually. There are
two settings:

* `squelch_threshold` (integer, 0 or less) - The minimum signal level (in dBFS)
  that opens the squelch. With the value 0, the squelch is automatic.
* `squelch_snr_threshold` (integer or float, 0 or more) - The minimum
  signal-to-noise ratio (in dB) that opens the squelch.

You can set these for each channel. Do not use the two settings on the same
channel.

For a station that transmits continuously, use `squelch_threshold`. While there
is a signal, the calculated noise floor increases slowly. After some time, the
automatic squelch can close although the station continues to transmit.
`squelch_snr_threshold` uses the same noise floor. The value 0 sets the
threshold equal to the noise floor, which continues to change.

The signal level in dBFS changes with the FFT size. If you multiply `fft_size`
by two, the level of a steady carrier increases by 3 dB. Adjust
`squelch_threshold` by the same quantity.

## Multichannel mode

```text
channels: (
  {
    freq = 123.00;
    squelch_threshold = -30;        # in dB relative to the full scale
    outputs: ( ... );
  },
  {
    freq = 124.00;
    squelch_snr_threshold = 20.5;   # in dB relative to the noise floor
    outputs: ( ... );
  },
  ...
);
```

The example has two channels:

* On the first channel, the squelch opens when the signal level is more than -30
  dBFS. The unit dBFS is relative to the full scale of the analog-to-digital
  converter. The maximum possible value is 0 dBFS, and all other values are
  negative. To keep the squelch open all the time, set a value that is always
  below the noise floor, for example -80.
* On the second channel, the squelch opens when the signal level is 20.5 dB
  higher than the noise floor, which RTLSDR-Airband continuously calculates. The
  default is 9.54 dB, so with 20.5 dB the squelch is less sensitive than usual
  and opens only for strong transmissions. To keep the squelch open all the
  time, set `squelch_snr_threshold` to 0.

## Scan mode

```text
channels: (
  {
    freqs = ( 126.3, 121.5, 128.225, 131.375 );
    squelch_threshold = -30;
# or...
    squelch_threshold = ( -30, -25, 0, -35 );
    outputs: ( ... );
  },
  ...
);
```

In scan mode, there are four ways to set the squelch:

* `squelch_threshold = -30;` - Sets the threshold to -30 dBFS for all
  frequencies.
* `squelch_threshold = ( -30, -25, 0, -35 );` - Sets a threshold for each
  frequency. The sequence is the same as in the `freqs` list. This list must
  have as many values as `freqs`, or more. With the value 0, the squelch is
  automatic for that frequency.
* `squelch_snr_threshold = 20.5;` - Sets the signal-to-noise threshold to 20.5
  dB for all frequencies.
* `squelch_snr_threshold = ( 30, 5, 0, -1.0 );` - Sets a signal-to-noise
  threshold for each frequency. With the value 0, the squelch is open all the
  time. With the value -1.0, the frequency keeps the default threshold. No other
  negative value is permitted.

## How to find the proper squelch value

In multichannel mode:

1. Set `squelch_threshold` to a low value, for example -80. This keeps the
   squelch open all the time.
2. [Start the program in the foreground](Running#running-in-foreground).
3. Monitor the signal level in the waterfall of the channel.
4. Select a value that is lower than the usual signal level of the channel.
5. Write this value in the configuration file.

In scan mode, do not use a very low value, because it stops the scan. Try
different values until you find one that is sufficiently high. Then make small
adjustments. First, use one value for all frequencies. Use a list only if one
value is not satisfactory.
