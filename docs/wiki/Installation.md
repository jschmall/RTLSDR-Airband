You can compile RTLSDR-Airband on your computer, use prebuilt binaries, or build
a Docker image.

**Prebuilt binaries** come with
[rtl-airband-panel](https://github.com/jschmall/rtl-airband-panel), a web
control panel for RTLSDR-Airband instances. Each release of the panel includes a
statically linked `rtl_airband` for amd64 and arm64. This binary supports
RTL-SDR, NFM and rdio-scanner, but not SoapySDR or PulseAudio.

The `install.sh` script of the panel can also compile the program on your
computer, with the features that you select. For example, use
`--build-rtl-airband --with-soapysdr`. The script installs the necessary
packages with apt or dnf.

## Local Build

### Mandatory dependencies

These items are necessary to compile RTLSDR-Airband on all hardware platforms:

* A C++11 compiler (GCC, clang, AppleClang)
* CMake
* GNU make
* pkg-config
* The LAME MP3 encoder library
* The libshout library
* The libconfig library
* The FFTW library. This is not necessary for a build with Broadcom VideoCore
  GPU support, which uses an FFT library in the source tree.

#### `apt` Commands

Use this command on a Linux distribution with `apt`, such as Debian, Raspbian or
Ubuntu. Keep the single quotes around `libconfig++-dev`. Without them, `apt`
reads the name as a regular expression.

```text
sudo apt-get install build-essential cmake pkg-config libmp3lame-dev libshout3-dev 'libconfig++-dev' libfftw3-dev
```

For a build with Broadcom VideoCore GPU support (`-DBCM_VC=ON`), the FFTW
library is not necessary, and no other packages are necessary. The program gets
the board revision from the mailbox interface of the kernel. The package
`libraspberrypi-dev`, which older versions used, is not necessary now.

#### Mac with Homebrew

Use this command on a Mac with Homebrew:

```text
brew install pkg-config lame libshout libconfig fftw
```

#### Alpine (apk)

Use this command on Alpine Linux. The package `build-base` contains GCC and
make:

```text
apk add build-base cmake pkgconf lame-dev libshout-dev libconfig-dev fftw-dev
```

### Optional dependencies

Install only the items for your hardware and for the features that you want to
use.

#### SDR hardware drivers

##### RTLSDR dongles

**Note:** For the "RTL-SDR Blog V4" dongle, a different version of librtlsdr can
be necessary. Refer to the
[user guide of the dongle](https://www.rtl-sdr.com/V4/).

RTL-SDR dongles use the rtl-sdr library. Most Linux distributions have a package
for it. On Raspbian, Debian or Ubuntu, use this command:

```text
apt-get install librtlsdr-dev
```

On a Mac with Homebrew:

```text
brew install librtlsdr
```

On Alpine:

```text
apk add librtlsdr-dev libusb-dev
```

##### Mirics DVB-T dongles

**Note:** The original project removed the MiriSDR driver in v7.0.0, and this
project removed it in v7.1.0. These instructions apply only to older versions.

These dongles use the library
[libmirisdr-4](https://github.com/f4exb/libmirisdr-4). Compile it from the
source code:

```text
cd
git clone https://github.com/f4exb/libmirisdr-4
cd libmirisdr-4
mkdir build
cd build
cmake ../
make
sudo make install
sudo ldconfig
```

##### Other SDRs

For other devices, install [SoapySDR](https://github.com/pothosware/SoapySDR)
and the SoapySDR plugin (driver) for your device. Follow the instructions in the
[SoapySDR wiki](https://github.com/pothosware/SoapySDR/wiki).

On Alpine, install SoapySDR with this command:

```text
apk add soapy-sdr-dev
```

Alpine does not have packages for the SoapySDR drivers of the devices, for
example airspy. Compile them from the source code.

#### Other optional features

##### PulseAudio output support

Install the PulseAudio library:

```text
sudo apt-get install libpulse-dev
```

On a Mac with Homebrew:

```text
brew install pulseaudio
```

On Alpine:

```text
apk add pulseaudio-dev
```

##### rdio-scanner uploads

**Added by this project.** For
[[rdio-scanner uploads|Configuring rdio-scanner uploads]] and
[[Broadcastify Calls uploads|Configuring Broadcastify Calls uploads]],
install libcurl:

```text
sudo apt-get install libcurl4-openssl-dev
```

On Alpine:

```text
apk add curl-dev
```

##### Profiling support

For a build with `-DPROFILING=ON`, install these packages:

```text
sudo apt-get install google-perftools libgoogle-perftools-dev
```

### Get the code

Get the source code and check out a release tag. The
[tags page](https://github.com/jschmall/RTLSDR-Airband/tags) shows the newest
tag:

```text
git clone https://github.com/jschmall/RTLSDR-Airband.git
cd RTLSDR-Airband
git checkout v7.10.0
```

The original project is at
[rtl-airband/RTLSDR-Airband](https://github.com/rtl-airband/RTLSDR-Airband). It
has its own
[releases page](https://github.com/rtl-airband/RTLSDR-Airband/releases). It does
not have the features that this manual identifies with **Added by this
project**.

### Build and install the program

First, make the build directory and configure the build with CMake:

```text
mkdir build
cd build
cmake ../
```

**Note (CMake 4 and later):** CMake 4.0 does not support projects with a
`cmake_minimum_required` value below 3.5. If CMake shows this error, add
`-DCMAKE_POLICY_VERSION_MINIMUM=3.5` to the `cmake` command. As an alternative,
use `export CMAKE_POLICY_VERSION_MINIMUM=3.5` before the build.

CMake looks for all the necessary libraries and SDR drivers. If a mandatory item
is not installed, CMake shows an error and stops. At the end, CMake shows a
summary of the configuration. This is the summary for `v7.10.0` with the default
options:

```text
-- RTLSDR-Airband configuration summary:

-- - Version string:            v7.10.0
-- - Build type:                Release
-- - Operating system:          Linux
-- - SDR drivers:
--   - librtlsdr:               requested: ON, enabled: TRUE
--   - soapysdr:                requested: ON, enabled: TRUE
-- - Other options:
--   - Platform:                native
--   - Build Unit Tests:        FALSE
--   - Broadcom VideoCore GPU:  FALSE
--   - NFM support:             OFF
--   - PulseAudio:              requested: ON, enabled: TRUE
--   - rdio-scanner upload:     requested: ON, enabled: TRUE
--   - Broadcastify Calls:      requested: ON, enabled: TRUE
--   - Profiling:               requested: OFF, enabled: FALSE
--   - Icecast TLS support:     TRUE
-- Configuring done
-- Generating done
```

Look at these lines in the summary:

* `rdio-scanner upload` and `Broadcastify Calls` (**added by this project**). If
  they show `enabled: FALSE`, CMake did not find libcurl, and the build has no
  support for these uploads. Refer to
  [rdio-scanner uploads](#rdio-scanner-uploads).
* The version string comes from `git describe`. If you did not check out a tag,
  it shows a commit hash, or the nearest tag and a number of commits.

There is no line for `mirisdr`, because the driver is not in v7.1.0 and later.

Make sure that the summary shows all the optional items that you want. Then
compile and install the program:

```text
make
sudo make install
```

This installs the binary `rtl_airband` in the default directory for binaries. On
Linux, this is usually `/usr/local/bin`.

### Build options

Give the build options to CMake with `-D`. The most important option is
`PLATFORM`:

```text
cmake -DPLATFORM=<platform_name>
```

This option optimizes the program for a hardware platform. The possible values
of `<platform_name>` are:

* `native` (default) - The compiler finds the type of the CPU and selects the
  best optimizations for it. It does **not** find a VideoCore GPU.
* `rpiv2` - Raspberry Pi version 2 or 3 (ARMv7 CPU, Broadcom VideoCore IV GPU).
* `generic` - A build without optimizations for a platform. Use this value to
  make a binary for different computers, or if your compiler does not support
  the option `-march=native`.

Other options enable or disable optional features. For example, this command
disables the support for RTL-SDR dongles, also if the librtlsdr library is
installed:

```text
cmake -DRTLSDR=OFF ../
```

This is the full list of options:

* `-DNFM=ON` - Enables the support for narrow FM demodulation (default: off).
* `-DPLATFORM=generic` - Sets the compiler optimization (default: native).
* `-DBCM_VC=ON` - Enables the support for the Broadcom VideoCore GPU (default:
  off). `PLATFORM=rpiv2` also enables it.
* `-DRTLSDR=OFF -DSOAPYSDR=OFF` - Disables the SDR driver (default: on).
* `-DPULSEAUDIO=OFF` - Disables the PulseAudio support (default: on).
* `-DRDIO_SCANNER=OFF` (**added by this project**) - Disables
  [[rdio-scanner uploads|Configuring rdio-scanner uploads]] (default: on).
* `-DBROADCASTIFY_CALLS=OFF` (**added by this project**, v7.9.0 and later) -
  Disables
  [[Broadcastify Calls uploads|Configuring Broadcastify Calls uploads]]
  (default: on).
* `-DPROFILING=ON` - Enables the support for profiling with Google Perftools
  (default: off). The packages `google-perftools` and `libgoogle-perftools-dev`
  are necessary.
* `-DBUILD_UNITTESTS=ON` - Compiles the unit tests.
* `-DDEBUG_SQUELCH=ON` - Writes files with debug data about the squelch.

**If a library is not installed:** The options `RTLSDR`, `SOAPYSDR`,
`PULSEAUDIO` and `PROFILING` are strict. If the option is on and CMake does not
find the library, CMake shows an error and stops. To build without the feature,
use `-D<OPTION>=OFF`. The options `RDIO_SCANNER` and `BROADCASTIFY_CALLS` are
different. If CMake does not find libcurl, it disables these features and
continues. The option `MIRISDR` does
not exist in v7.1.0 and later.

After the build, use `rtl_airband -v` to see the features in the binary. Refer
to
[Checking which build you are running](Running#checking-which-build-you-are-running).

**Note:** The names of the options are `NFM` and `PULSEAUDIO`, not `WITH_NFM` or
`WITH_PULSEAUDIO`. If the name of an option is incorrect, CMake does not stop,
and the feature keeps its default.

These options set the type of the build:

* `-DCMAKE_BUILD_TYPE=Release` - A build without debug messages (the default).
* `-DCMAKE_BUILD_TYPE=Debug` - A build without optimizations. It adds the
  command line option `--debug`, which enables debug messages. Use it to find
  problems, but not for usual operation.

Example:

```text
cmake -DPLATFORM=rpiv2 -DSOAPYSDR=OFF -DNFM=ON ../
```

**Note:** If you change the CMake options, always compile the program again with
`make`.

**Note:** CMake keeps the values of the options in its cache. If you start CMake
again, it uses the previous values. For example, you disabled a feature with
`-DRTLSDR=OFF` and want to enable it again. It is not sufficient to remove
`-DRTLSDR=OFF` from the command. You must use `-DRTLSDR=ON`.

The path of the installed binary is `/usr/local/bin/rtl_airband`. The next step
is to make a configuration file. No default configuration is correct for all
users, so read [[Configuration essentials]].

## Docker

This project does not publish a Docker image. To build one, go to the top
directory of the source tree and use this command:

```text
docker build -t rtlsdr-airband .
```

To start the container, refer to [Docker](Running#docker).

This image includes support for RTL-SDR, SoapySDR (with the Airspy driver),
PulseAudio and NFM. It does not include uploads to rdio-scanner or
Broadcastify Calls.

The build uses the `generic` platform. As a result, the image operates on all
computers with the same architecture, but it can be slower than a `native`
build.

The image uses Alpine Linux (musl libc), so it is small. To open a shell in a
container, use `sh`, because there is no `bash`. For example, use
`docker exec -it <container> sh`.

### Images of the original project

The original project builds Docker images for each pull request and for each
merge to `main`, from v5.0.x. They do not have the features that this project
added. They are on
[GitHub Packages](https://github.com/rtl-airband/RTLSDR-Airband/pkgs/container/rtlsdr-airband)
for these architectures:

* linux/386
* linux/amd64
* linux/arm/v6
* linux/arm/v7
* linux/arm64

To get the newest image, use this command:

```text
docker pull ghcr.io/rtl-airband/rtlsdr-airband:latest
```
