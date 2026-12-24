This page tells you how to install and configure your own Icecast server. The
computer must have a Linux distribution that is based on Debian and uses
systemd, for example Ubuntu or Raspbian.

## Installing Icecast

1. Install the package:

```text
sudo apt-get update
sudo apt-get install icecast2
```

2. If this is the first installation on this computer, the installer shows a
   full-screen window. It asks if you want to configure the server and set
   passwords. Select "Yes".
3. The first question is about the host name in the stream URLs. You can keep
   the default.
4. The subsequent question is about the source password. Set this password, and
   write it in the RTLSDR-Airband configuration file, in each Icecast output
   that uses this server.
5. Set the relay password and the administrator password. RTLSDR-Airband does
   not use them.
6. The installer completes the installation and starts the server. Make sure
   that the server operates:

```text
sudo systemctl status icecast2
```

   The state must be "active (running)".

## Configure

The configuration of Icecast is in the file `/etc/icecast2/icecast.xml`. It can
be necessary to change these settings:

* The `<limits>` section:
  * `<sources>` - The maximum number of stream sources that can connect to the
    server at the same time. The default is 2. If you have more than 2 Icecast
    outputs for this server, increase this value. If you do not, only the first
    two streams operate, and the server rejects the other connections from
    RTLSDR-Airband.
  * `<burst-on-connect>` - Enabled by default. To decrease the delay of the
    stream, disable it.
  * `<burst-size>` - The default is 64 kilobytes, which is good for music
    streams with a high bit rate. For voice with a low bit rate, this is too
    large and increases the delay. You can use a smaller value, for example 12
    kilobytes.
* The `<authentication>` section:
  * This section contains the passwords that you set during the installation.
    `<source-password>` is the password for the output section in
    `rtl_airband.conf`.
* The `<listen-socket>` section:
  * `<port>` - The port number for connections from sources and listeners. Use
    the same port number in the output section in `rtl_airband.conf`.
  * `<bind-address>` - The IP address for connections. If this setting is not in
    the file, Icecast uses all IP addresses of the computer. Make sure that the
    value is not `127.0.0.1`. With this value, sources and listeners on other
    computers cannot connect.

If you changed the configuration, save the file and restart the server:

```text
sudo systemctl restart icecast2
```

You can now start RTLSDR-Airband and send audio to your Icecast server.

## Troubleshooting

If there is a problem, first read the log files. By default, they are in the
directory `/var/log/icecast2`. The server writes all HTTP requests from sources
and listeners to `access_log`, and error messages to `error_log`.
