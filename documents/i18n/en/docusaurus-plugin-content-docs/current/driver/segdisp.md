# Segment Display (segdisp)

A common driver interface for seven-segment displays, segment-code panels, and other small character-oriented displays. The driver maintains the display content, while applications control it through cursor positioning, character/string output, clearing, and refreshing.

## Device Type

`DEVICE_TYPE_SEGDISP`

## Structure

```c
struct segdisp_t {
    char * name;

    void (*cursor)(struct segdisp_t * seg, int x, int y);
    void (*putch)(struct segdisp_t * seg, char c);
    void (*putstr)(struct segdisp_t * seg, const char * s);
    void (*clear)(struct segdisp_t * seg);
    void (*refresh)(struct segdisp_t * seg);
    void (*brightness)(struct segdisp_t * seg, int brightness);
    int (*ioctl)(struct segdisp_t * seg, const char * cmd, void * arg);
    void * priv;
};
```

`name` is the device name, and `priv` stores hardware-driver private data. Every callback receives the current `segdisp_t` object as its first argument.

## Key API

| Function | Description |
|------|------|
| `search_segdisp(name)` | Find a segment display by name |
| `search_first_segdisp()` | Find the first segment display |
| `register_segdisp(seg, drv)` | Register a segment display |
| `unregister_segdisp(seg)` | Unregister a segment display |
| `segdisp_cursor(seg, x, y)` | Set the current cursor position |
| `segdisp_putch(seg, c)` | Output one character |
| `segdisp_putstr(seg, s)` | Output a string |
| `segdisp_clear(seg)` | Clear the display buffer |
| `segdisp_refresh(seg)` | Refresh cached contents to hardware |
| `segdisp_set_brightness(seg, brightness)` | Set brightness in the `0~1000` range |
| `segdisp_ioctl(seg, cmd, arg)` | Execute a device-specific control command |

If the driver does not implement `putstr`, `segdisp_putstr()` automatically falls back to calling `putch` one character at a time. Missing optional callbacks are ignored; `segdisp_ioctl()` returns `-1` when `ioctl` is not implemented.

## KOBJ Debug Nodes

After registration, the following nodes are created under `/device/segdisp/<name>/`:

| Node | Operation | Format |
|------|------|------|
| `cursor` | Write | `x,y`, for example `0,1` |
| `putstr` | Write | String to display |
| `clear` | Write | Clear the display buffer; does not refresh automatically |
| `refresh` | Write | Any content triggers a refresh |
| `brightness` | Write | An integer from `0~1000` |

For example:

```sh
echo '0,0' > /sys/kobj/device/segdisp/segdisp.0/cursor
echo '12.34' > /sys/kobj/device/segdisp/segdisp.0/putstr
echo 1 > /sys/kobj/device/segdisp/segdisp.0/clear
echo '12.34' > /sys/kobj/device/segdisp/segdisp.0/putstr
echo 800 > /sys/kobj/device/segdisp/segdisp.0/brightness
echo 1 > /sys/kobj/device/segdisp/segdisp.0/refresh
```

`clear` only changes the display buffer maintained by the driver, similar to replacing the contents with blank characters. To make the cleared buffer visible on the hardware, call `refresh` afterward.

## Driver Implementation Notes

A hardware driver fills in `struct segdisp_t` during `probe` and registers it with `register_segdisp()`. It should call `unregister_segdisp()` from `remove`. Display buffering and hardware transfer are implementation-specific and are normally committed in the `refresh` callback.
