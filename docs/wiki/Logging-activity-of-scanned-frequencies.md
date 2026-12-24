In scan mode, RTLSDR-Airband can write a message to the log when there is
activity on a frequency:

```text
Jan 17 11:25:32 pi rtl_airband[409]: Activity on 123.400 MHz (Tower)
```

The label in parentheses comes from the `labels` list of the channel (refer to
[[Configuring channels for scan mode]]). If you did not set `labels`, the label
is empty or `(null)`.

This feature is disabled by default. To enable it, set the global setting
`log_scan_activity` to `true`:

```text
# global parameters go here
log_scan_activity = true;

# here goes devices configuration
devices: ({
( ... )
});
```

To make the log easier to read, also set the `labels` list, so that each
frequency has a name.
