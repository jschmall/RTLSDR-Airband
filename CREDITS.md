# Credits

This project is based on **RTLSDR-Airband**, published at
[`rtl-airband/RTLSDR-Airband`](https://github.com/rtl-airband/RTLSDR-Airband). Most of what makes it work (the receiver,
the demodulators, squelch, scanning, mixers and outputs) was designed and written by the people below. This repository
keeps their complete commit history.

## Authors of RTLSDR-Airband

| Who | Part |
|---|---|
| Wong Man Hang ([microtony](https://github.com/microtony/RTLSDR-Airband)) | Created RTLSDR-Airband in 2014 |
| Tomasz Lemiech (szpajder) | Maintained it for years and wrote much of the program and its manual; copyright 2015-2022 |
| charlie-foxtrot | Maintainer of the project at `rtl-airband`; copyright 2022 onward |

## Contributors to RTLSDR-Airband

Names as they appear in the commit history: Aaron Sierra, clam-i-am, clydebarrow, Darryl Pogue, Dominik Winter,
Dylan Reinhold, Gabe Schine (gabeschine), Henry Galleguillos, Jeff Lawson, John Ratke, mister-r, Sebastien Chaumontet,
Snaky-SPB, Strix technica, Tony Wong, Torbjørn.

The project also thanks, in its README and `NEWS.md`: Dave Pascoe, SDR Guru, Marcus Ströbel, cdknox, eshaz, jratke and
marcin-osowski.

## Changes made in this repository

- Jared Schmall: changes from 2026 onward. [`FORK-DELTA.md`](FORK-DELTA.md) describes each one.
- Yegor S ([yegors](https://github.com/yegors/RTLSDR-Airband)): `post_write_script` and `min_rx_seconds`, 2025.

Modified files from the original project say so near the top, with dates. Git history has the detail.

## Bundled code

| Code | Author | License | Where |
|---|---|---|---|
| GPU_FFT 2.0 | Andrew Holme, 2014 | BSD 3-clause, text in the [README](README.md#gpu_fft) | `src/hello_fft/` |
| Parts of rtl-sdr | Steve Markgraf, 2012; Kyle Keen, 2015 | GPL, version 2 | `src/` |
| `FindRTLSDR.cmake` | The Iris Project Developers, 2012-2013 | LGPL, version 3 or later | `src/CMakeModules/` |

Some files in `src/hello_fft/` also carry a Broadcom Europe Ltd. copyright (2012), with the license in the file.

## License

RTLSDR-Airband is under the GNU General Public License, version 2 or (at your option) any later version. This project keeps
that license. See [`LICENSE`](LICENSE) and the [README](README.md#license).
