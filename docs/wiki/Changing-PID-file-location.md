When the program operates in the background, it writes its process ID (PID) to a
file. The default file is `/run/rtl_airband.pid`. Usually, only the root user
can write to this directory. If a different user account starts RTLSDR-Airband,
it can be necessary to select a different path for the PID file. To do this, use
the global setting `pidfile`:

```text
pidfile = "/var/tmp/rtl_airband.pid";
```

***

**Note:** If you start RTLSDR-Airband as a systemd service of the type `simple`,
this change is not necessary. The systemd program records the PID of the
service. RTLSDR-Airband does not write a PID file. Refer to
[Starting at Boot](Running#debian-and-raspbian-jessie-or-newer).
