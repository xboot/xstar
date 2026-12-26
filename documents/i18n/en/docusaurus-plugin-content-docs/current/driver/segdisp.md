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
    void (*set)(struct segdisp_t * seg, const char * name);
    void (*unset)(struct segdisp_t * seg, const char * name);
    void (*clear)(struct segdisp_t * seg);
    void (*refresh)(struct segdisp_t * seg);
    void (*setbl)(struct segdisp_t * seg, int brightness);
    int (*getbl)(struct segdisp_t * seg);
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
| `segdisp_set(seg, name)` | Turn on a named indicator |
| `segdisp_unset(seg, name)` | Turn off a named indicator |
| `segdisp_clear(seg)` | Clear the display buffer |
| `segdisp_refresh(seg)` | Refresh cached contents to hardware |
| `segdisp_set_backlight(seg, brightness)` | Set brightness, clamped to 0–1000 |
| `segdisp_get_backlight(seg)` | Return the brightness setting, or 0 if the device or `getbl` callback is missing |
| `segdisp_ioctl(seg, cmd, arg)` | Execute a device-specific control command |

If the driver does not implement `putstr`, `segdisp_putstr()` automatically falls back to calling `putch` one character at a time. Missing optional callbacks are ignored; `segdisp_ioctl()` returns `-1` when `ioctl` is not implemented.

The 7-BT-317NK accepts one case-insensitive name per call and ignores unknown names. Use `wifi`, `clock`, `rec` and `3d` to control the four right-side indicators independently.

The left matrix supports `pause`, `eject`, `alert` (exclamation mark), `face` and `wink`. Setting a pattern replaces the current one without affecting the right-side indicators or text. Calling `segdisp_unset()` with any left-side pattern name clears the entire left panel, regardless of the current pattern.

```c
segdisp_set(seg, "wifi");
segdisp_set(seg, "pause");
segdisp_refresh(seg);
```

## KOBJ Debug Nodes

After registration, the following nodes are created under `/sys/device/segdisp/<name>/`:

| Node | Operation | Format |
|------|------|------|
| `cursor` | Write | `x,y`, for example `0,0` |
| `text` | Write | String to display |
| `set` | Write | One indicator name (optional node) |
| `unset` | Write | One indicator name (optional node) |
| `clear` | Write | Clear the display buffer; does not refresh automatically |
| `refresh` | Write | Any content triggers a refresh |
| `brightness` | Read/write | Brightness setting from 0 to 1000 |

The following commands display `12.34` on the MAX7219 configured below, then read back the brightness setting.

```sh
write 1 /sys/device/segdisp/segdisp-max7219.0/clear
write 0,0 /sys/device/segdisp/segdisp-max7219.0/cursor
write 12.34 /sys/device/segdisp/segdisp-max7219.0/text
write 1 /sys/device/segdisp/segdisp-max7219.0/refresh
write 800 /sys/device/segdisp/segdisp-max7219.0/brightness
cat /sys/device/segdisp/segdisp-max7219.0/brightness
```

## MAX7219 Eight-Digit Display

### Device Tree

Enable `CONFIG_DRV_SEGDISP_MAX7219=y` in the project configuration. The driver is disabled by default. Add this node to `romdisk/dtree/default.json` in your project and adjust the GPIO numbers to match your wiring.

```json
{
    "segdisp-max7219:0": {
        "brightness": 1000,
        "dat-gpio": 1029,
        "dat-gpio-config": -1,
        "clk-gpio": 1031,
        "clk-gpio-config": -1,
        "cs-gpio": 1030,
        "cs-gpio-config": -1
    }
}
```

Connect `dat-gpio` to DIN, `clk-gpio` to CLK, and `cs-gpio` to LOAD (CS). All three GPIOs are required. Each `*-gpio-config` property is optional and defaults to `-1`, which leaves the pin multiplexing unchanged.

The initial `brightness` defaults to 1000. A value of 0 turns off the display and preserves the buffer. Values from 1 to 1000 map to 16 hardware intensity levels. Brightness changes take effect immediately. Reading the brightness returns the requested value after clamping, so a setting of 800 reads back as 800.

### Displaying a Value

```c
#include <driver/segdisp/segdisp.h>

void show_value(void)
{
    struct segdisp_t * seg = search_segdisp("segdisp-max7219.0");

    if(!seg)
        return;

    segdisp_clear(seg);
    segdisp_putstr(seg, "1234.5678");
    segdisp_refresh(seg);
    segdisp_set_backlight(seg, 800);
}
```

The example uses all eight digits. To replace a value with a shorter one, clear the buffer first so that old digits do not remain visible. To blank the display, call `segdisp_clear()` followed by `segdisp_refresh()`.

- The cursor moves from left to right. Valid `x` positions are 0–7. The driver ignores `y` and out-of-range `x` values. Clearing the buffer, writing `\r`, or writing `\n` returns the cursor to position 0.
- The driver uses Code B decoding for digits, `-`, and the letters `E`, `H`, `L`, and `P` in either case. Spaces and unsupported characters each occupy one blank position.
- A period lights the decimal point on the preceding digit without moving the cursor. At position 0, it occupies the first position by itself. After eight digits, a period can still light the last decimal point. Further ordinary characters are ignored until the cursor moves back into range.

## Driver Implementation Notes

A hardware driver fills in `struct segdisp_t` during `probe` and registers it with `register_segdisp()`. It should call `unregister_segdisp()` from `remove`. Display buffering and hardware transfer are implementation-specific and are normally committed in the `refresh` callback.
