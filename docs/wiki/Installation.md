RTLSDR-Airband can be built locally or run from a pre-built Docker container

**Prebuilt binaries of this fork** come with
[rtl-airband-panel](https://github.com/jschmall/rtl-airband-panel), a web
control panel for rtl_airband instances. Each panel release includes a
statically linked `rtl_airband` (amd64 and arm64) built from a fork release,
with RTL-SDR, NFM and rdio-scanner support but no SoapySDR or PulseAudio.
Its `install.sh` can instead build the fork on your machine with the features
you choose (`--build-rtl-airband --with-soapysdr`, for example), installing
the build dependencies with apt or dnf.

## Local Build

### Mandatory dependencies

The following third-party software is required to compile RTLSDR-Airband,
regardless of used hardware platform:

* C++11-capable compiler (GCC, clang, AppleClang...)
* CMake
* GNU make
* pkg-config
* LAME MP3 encoding library
* libshout library
* libconfig library
* FFTW library (not required when building with Broadcom VideoCore GPU support, which uses a bundled in-tree FFT library)

#### `apt` Commands

To install these dependencies on an `apt`-based Linux distribution (Debian,
Raspbian, Ubuntu, etc), execute the following _**(NOTE: single quotes around libconfig++-dev so it isn't treated as a regular expression)**_:

```text
sudo apt-get install build-essential cmake pkg-config libmp3lame-dev libshout3-dev 'libconfig++-dev' libfftw3-dev
```

When building with Broadcom VideoCore GPU support (`-DBCM_VC=ON`) the FFTW library is not required and no additional packages need to be installed (board revision is queried via the kernel mailbox interface; the previously required `libraspberrypi-dev` is no longer needed).

#### Mac with Homebrew

To install these dependencies on a Mac running homebrew, execute:

```text
brew install pkg-config lame libshout libconfig fftw
```

#### Alpine (apk)

To install the mandatory dependencies on Alpine Linux (`build-base` provides GCC and make):

```text
apk add build-base cmake pkgconf lame-dev libshout-dev libconfig-dev fftw-dev
```

### Optional dependencies

You don't need all of these. Install only what's needed for the hardware you
have and features you want to use.

#### SDR hardware drivers

##### RTLSDR dongles

NOTE: If you are using the "RTL-SDR Blog V4" dongle you may need a custom version of librtlsdr,
for more information [see the user guide](https://www.rtl-sdr.com/V4/)

These are handled by rtl-sdr library, which is packaged in most Linux
distributions. On a Raspbian/Debian/Ubuntu install it with:

```text
apt-get install librtlsdr-dev
```

or on a Mac running homebrew:

```text
brew install librtlsdr
```

or on Alpine:

```text
apk add librtlsdr-dev libusb-dev
```

##### Mirics DVB-T dongles

**Note:** the MiriSDR driver was removed in upstream v7.0.0 and fork v7.1.0.
These instructions apply only to older versions.

These are handled by [libmirisdr-4](https://github.com/f4exb/libmirisdr-4). If
you have this type of hardware, you need to build it from source, as follows:

```text
cd
git clone https://github.com/f4exb/libmirisdr-4
cd libmirisdr-4
mkdir build
cd build
sudo make install
sudo ldconfig
```

##### Other SDRs

You need [SoapySDR](https://github.com/pothosware/SoapySDR) and a Soapy plugin
(driver) for your SDR. To install these, follow the instructions in [SoapySDR
wiki](https://github.com/pothosware/SoapySDR/wiki).

On Alpine, install SoapySDR with:

```text
apk add soapy-sdr-dev
```

The per-device Soapy driver modules (e.g. airspy) are not packaged on Alpine and must be
built from source against SoapySDR.

#### Other optional features

##### PulseAudio output support

You need PulseAudio (of course):

```text
sudo apt-get install libpulse-dev
```

or

```text
brew install pulseaudio
```

or on Alpine:

```text
apk add pulseaudio-dev
```

##### rdio-scanner uploads (fork-only)

[[rdio-scanner uploads|Configuring rdio-scanner uploads]] need libcurl:

```text
sudo apt-get install libcurl4-openssl-dev
```

or on Alpine:

```text
apk add curl-dev
```

##### Profiling support

When compiling with `-DPROFILING=ON`:

```text
sudo apt-get install google-perftools libgoogle-perftools-dev
```

### Get the code

The recommendation is to checkout the latest version of source on the `main` branch.

```text
git clone https://github.com/rtl-airband/RTLSDR-Airband.git
cd RTLSDR-Airband
git checkout main && git pull
```

A release artifact is created for each major or minor (not patch) version.  These artifacts
will not be as up to date as `main` but and can be found here [[https://github.com/rtl-airband/RTLSDR-Airband/releases]]

**To build this fork** instead, clone it and check out a release tag (the
newest is shown on the [tags page](https://github.com/jschmall/RTLSDR-Airband/tags)):

```text
git clone https://github.com/jschmall/RTLSDR-Airband.git
cd RTLSDR-Airband
git checkout v7.4.1
```

### Build and install the program

First create the build directory and configure the build with CMake. The basic
command sequence is:

```text
mkdir build
cd build
cmake ../
```

**Note (CMake 4+):** CMake 4.0 removed support for projects that declare a
`cmake_minimum_required` below 3.5, add `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`
to the `cmake` command or `export CMAKE_POLICY_VERSION_MINIMUM=3.5` before
building to workaround as needed.

CMake attempts to find all required libraries and SDR drivers. If a mandatory
dependency is not installed, it will throw out an error. Missing optional
dependencies cause relevant features to be disabled. At the end of the process
CMake displays a short configuration summary. For this fork at `v7.4.1` with
default options it looks like this:

```text
-- RTLSDR-Airband configuration summary:

-- - Version string:            v7.4.1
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
--   - Profiling:               requested: OFF, enabled: FALSE
--   - Icecast TLS support:     TRUE
-- Configuring done
-- Generating done
```

The `rdio-scanner upload` line is **fork-only**. If it says `enabled: FALSE`,
libcurl wasn't found and the build will have no rdio-scanner support (see
[[rdio-scanner uploads (fork-only)|Installation#rdio-scanner-uploads-fork-only]]).
There is no `mirisdr` line: the driver was removed in upstream v7.0.0 and fork
v7.1.0. The version string is `git describe` output, so an untagged checkout
shows a commit hash, or the nearest tag plus a commit count.

Here you can verify whether all the optional components that you need were
properly detected and enabled. Then compile and install the program:

```text
make
sudo make install
```

This will install the compiled binary named `rtl_airband` to the default binary
directory (on Linux this is usually `/usr/local/bin`).

### Build options

Build options can be given to CMake with `-D` command line switch. The most
important option is `PLATFORM`:

```text
cmake -DPLATFORM=<platform_name>
```

This option is used to optimize the program for the given hardware platform.
`<platform_name>` might be one of:

* `native` (default) - causes the compiler to figure out the CPU type automatically and
  pick the most appropriate set of optimizations for it. This will **NOT**
  autodetect the presence of VideoCode GPU!
* `rpiv2` - Raspberry Pi version 2 or 3 (ARMv7 CPU, Broadcom VideoCore IV GPU)
* `generic` - generic build with no platform-specific optimizations. Use this
  in case when you want a portable binary or if your compiler does not support
  `-march=native` option.

Other build options can be used to enable or disable optional features, for
example:

```text
cmake -DRTLSDR=OFF ../
```

causes RTLSDR dongle support in the program to be disabled. It will not be
compiled in, even if librtlsdr library is installed.

Here is a full list of options:

* `-DNFM=ON` - enables narrow FM demodulation support (default: off).
* `-DPLATFORM=generic` - compiler optimization (default: native).
* `-DRTLSDR=OFF -DSOAPYSDR=OFF` - disable respective SDR driver (default: on).
* `-DPULSEAUDIO=OFF` - disables PulseAudio support (default: on)
* `-DRDIO_SCANNER=OFF` (**fork-only**) - disables
  [[rdio-scanner uploads|Configuring rdio-scanner uploads]] (default: on).
* `-DPROFILING=ON` - enable profiling support with Google Perftools (default:
  off). Requires `google-perftools` and `libgoogle-perftools-dev` to be
  installed.
* `-DBUILD_UNITTESTS` - build unit tests
* `-DDEBUG_SQUELCH` - generate output files with squelch debugging info

**Fork note:** in this fork, `RTLSDR`, `SOAPYSDR`, `PULSEAUDIO` and
`PROFILING` are hard requirements when on: if the library isn't found, CMake
stops with an error instead of quietly leaving the feature out. Pass
`-D<OPTION>=OFF` to build without it. `MIRISDR` no longer exists (fork v7.1.0
and later). `RDIO_SCANNER` is the exception: without libcurl it is quietly
left out. After building, check `rtl_airband -v`'s `Features:` line (see
[[Checking which build you are running|Running#checking-which-build-you-are-running]]) to confirm what's in.

The option names are `NFM` and `PULSEAUDIO`, not `WITH_NFM` or
`WITH_PULSEAUDIO`. CMake accepts a misspelled option without complaint and
leaves the feature at its default.

Setting build type:

* `-DCMAKE_BUILD_TYPE=Debug` - builds the program without optimizations and
  adds `--debug` command line option for enabling debug messages (useful for
  troubleshooting, not recommended for general use)
* `-DCMAKE_BUILD_TYPE=Release` - debugging output disabled (the default)

Example:

```text
cmake -DPLATFORM=rpiv2 -DSOAPYSDR=OFF -DNFM=ON ../
```

**Note:** Always recompile the program with `make` command after changing CMake
build options.

**Note:** CMake stores build option values in its cache. Subsequent runs of
CMake will cause values set during previous runs to be preserved, unless they
are explicitly overriden with `-D` option. So if you disable a feature with,
eg.  `-DRTLSDR=OFF` and you want to re-enable it later, you have to explicitly
use `-DRTLSDR=ON` option. Just omitting `-DRTLSDR=OFF` will not revert the
option value to the default.

The binary will be installed to `/usr/local/bin/rtl_airband`. To get the
program running you now need to prepare a configuration file. As there is no
default configuration which works for everyone, you have to customize it first,
so head on to [[Configuration essentials]].

## Docker

As of v5.0.x docker containers are built for every Pull Request and merge to `main`.  Pre-built
containers are published to GitHub Packages [here](https://github.com/rtl-airband/RTLSDR-Airband/pkgs/container/rtlsdr-airband) and are available for the following architectures:

* linux/386
* linux/amd64
* linux/arm/v6
* linux/arm/v7
* linux/arm64

NOTE: Container builds use the `generic` build platform to avoid hardware-specific optimizations,
meaning they should be compatible with any host with the corresponding architecture, but may
not be as performant as a `native` build.

The image is built on Alpine Linux (musl libc), so it is small and minimal. To get a
shell inside a running container use `sh` (there is no `bash`), e.g.
`docker exec -it <container> sh`.

**Fork note:** these images are built from upstream RTLSDR-Airband and
don't include this fork's features. For the fork, build it yourself or use
the binaries from rtl-airband-panel (above).

To pull the latest docker container run:

```text
docker pull ghcr.io/rtl-airband/rtlsdr-airband:latest
```
