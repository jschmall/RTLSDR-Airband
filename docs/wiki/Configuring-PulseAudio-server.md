Usually, PulseAudio operates on a Linux desktop computer with a graphical
environment such as Gnome or KDE. For this type of computer:

* It is usually not necessary to start the PulseAudio server manually, because
  the first sound starts it. To make sure that it operates:
  1. Play a sound.
  2. Open a terminal and use the command `ps xa|grep pulseaudio`. It must show a
     PulseAudio process.
  3. Use the command `pacmd info`. It must show data about the status of the
     server.
* If RTLSDR-Airband is on the same computer, use the default server. Remove the
  `server` setting from the `pulse` output in `rtl_airband.conf`, or make it a
  comment. RTLSDR-Airband then connects to the local server through a UNIX
  socket. No other step is necessary.
* If RTLSDR-Airband is on a different computer, configure the server to accept
  audio streams from the network.

## Enabling network access to PA server

1. Find out if network access is enabled:

```text
user@localhost:~ $ pacmd list-modules|grep protocol-tcp
user@localhost:~ $
```

   If the command shows nothing, network access is disabled. Continue with step
   2.

2. Open the PulseAudio startup script `/etc/pulse/default.pa`:

```text
sudo nano /etc/pulse/default.pa
```

3. Find a line that contains `load-module module-native-protocol-tcp`. Usually,
   there is no such line, or it is a comment with a `#` at the start. If so, add
   this line at the end of the file:

```text
load-module module-native-protocol-tcp auth-ip-acl=127.0.0.1;10.1.1.0/24
```

   The last part (`auth-ip-acl=127.0.0.1;10.1.1.0/24`) is an access control
   list. Only the computers and networks in this list can connect to the server
   and play audio. The example permits the same computer (127.0.0.1), and all
   computers with an IP address from 10.1.1.0 to 10.1.1.255.

4. Replace 10.1.1.0/24 with the IP address of the computer on which
   RTLSDR-Airband operates. You can use IP addresses and network prefixes.
5. Save the file and close the editor.
6. Stop the PulseAudio server:

```text
pulseaudio -k
```

7. Play a sound. This starts the server again. Make sure that it operates:

```text
ps xa|grep pulseaudio
```

8. Make sure that the server loaded `module-native-protocol-tcp`:

```text
user@localhost:~ $ pacmd list-modules|grep protocol-tcp
        name: <module-native-protocol-tcp>
user@localhost:~ $
```

9. Make sure that the server listens on its default TCP port, 4713:

```text
user@localhost:~ $ netstat -anp|grep 4713
(Not all processes could be identified, non-owned process info
 will not be shown, you would have to be root to see it all.)
tcp        0      0 0.0.0.0:4713            0.0.0.0:*               LISTEN      4966/pulseaudio
tcp6       0      0 :::4713                 :::*                    LISTEN      4966/pulseaudio
```

   The fourth column must show `0.0.0.0:4713` or `:::4713`. This means that
   other computers can connect to this port.

The PulseAudio server can now accept audio streams from RTLSDR-Airband. Start
RTLSDR-Airband. The audio must start immediately, and the desktop mixer must
show a volume control for each stream. If not, read the log files. Refer to
[Logging](Running#logging) to find them.
