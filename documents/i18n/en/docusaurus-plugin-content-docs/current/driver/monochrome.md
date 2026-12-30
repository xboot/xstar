# Monochrome Graphics Display (monochrome)

`monochrome` is a common driver interface for pixel-addressable monochrome displays, including monochrome OLEDs, monochrome LCDs, Memory LCDs, and other 1bpp graphics displays.

Unlike `framebuffer`, it does not require RGB surfaces or color-to-monochrome dithering during presentation. Applications or upper rendering layers provide a monochrome bitmap directly. Unlike `segdisp`, it targets pixel graphics rather than segment-code or character output.

## Device Type

`DEVICE_TYPE_MONOCHROME`

## Structure

```c
enum monochrome_color_t {
    MONOCHROME_COLOR_DARK = 0,
    MONOCHROME_COLOR_LIGHT = 1,
};

struct monochrome_t {
    char * name;

    int width, height;
    int pwidth, pheight;

    void (*setbl)(struct monochrome_t * mono, int brightness);
    int (*getbl)(struct monochrome_t * mono);

    void (*setpixel)(struct monochrome_t * mono,
            unsigned int x, unsigned int y, enum monochrome_color_t c);
    void (*blit)(struct monochrome_t * mono, unsigned char * buf,
            unsigned int x, unsigned int y,
            unsigned int w, unsigned int h,
            unsigned int stride);
    void (*clear)(struct monochrome_t * mono, enum monochrome_color_t c);
    void (*refresh)(struct monochrome_t * mono,
            unsigned int x, unsigned int y,
            unsigned int w, unsigned int h);

    int (*ioctl)(struct monochrome_t * mono, const char * cmd, void * arg);
    void * priv;
};
```

`name` is the device name. `width` and `height` are the pixel resolution, while `pwidth` and `pheight` are the physical dimensions in millimeters. `priv` stores hardware-driver private data.

Every callback receives the current `monochrome_t` object as its first argument. Use `MONOCHROME_COLOR_DARK` (off) or `MONOCHROME_COLOR_LIGHT` (on) for the color argument `c`.

## Bitmap Layout

`blit` accepts a packed 1bpp bitmap buffer:

- `buf` points to the first row of the bitmap;
- `stride` is the number of bytes per row;
- each byte represents 8 horizontal pixels;
- the first pixel in a row is stored in the most significant bit (bit 7) of the first byte;
- `x` and `y` specify the top-left destination coordinate, while `w` and `h` specify the destination size.

A 10-pixel-wide bitmap therefore requires at least 2 bytes per row, so `stride` must be at least 2. The driver should validate the destination rectangle and update its display cache as required by the hardware.

## Key API

| Function | Description |
|------|------|
| `search_monochrome(name)` | Find a monochrome display by name |
| `search_first_monochrome()` | Find the first monochrome display |
| `register_monochrome(mono, drv)` | Register a monochrome display |
| `unregister_monochrome(mono)` | Unregister a monochrome display |
| `monochrome_setpixel(mono, x, y, c)` | Set one pixel |
| `monochrome_blit(mono, buf, x, y, w, h, stride)` | Write a packed 1bpp bitmap region |
| `monochrome_clear(mono, c)` | Fill the display with the specified pixel value |
| `monochrome_hline(mono, x, y, w, c)` | Draw a horizontal line |
| `monochrome_vline(mono, x, y, h, c)` | Draw a vertical line |
| `monochrome_rectangle(mono, x, y, w, h, thickness, c)` | Draw a rectangle, filled when `thickness` is zero |
| `monochrome_xbitmap(mono, x, y, width, height, pixels, c)` | Draw set bits only, leaving other pixels unchanged |
| `monochrome_text(mono, x, y, wrap, family, style, size, c, fmt, ...)` | Draw formatted text in color `c` |
| `monochrome_icon(mono, x, y, family, size, code, c)` | Draw an icon in color `c` |
| `monochrome_refresh(mono, x, y, w, h)` | Refresh a region to hardware |
| `monochrome_set/get_backlight(mono, brightness)` | Set/get backlight brightness |
| `monochrome_ioctl(mono, cmd, arg)` | Execute a device-specific control command |

Missing optional callbacks are ignored. If `getbl` is not implemented, `monochrome_get_backlight()` returns `0`; if `ioctl` is not implemented, it returns `-1`.

## Refresh Model

A driver is generally expected to maintain a 1bpp display cache:

1. `setpixel` changes one pixel;
2. `blit` merges a bitmap region into the display cache;
3. `refresh` transfers the selected region to the display controller.

`clear` fills the display contents maintained by the driver with the specified pixel value. Whether it immediately transfers data to hardware is implementation-specific; call `refresh` after `clear` when an explicit hardware update is required.

For controllers such as SSD1306/SSD1308 that organize memory in pages, `refresh` can expand a rectangle to the affected pages and transfer only the corresponding column data, reducing I2C or SPI traffic.

## KOBJ Debug Nodes

After registration, the following nodes are created under `/device/monochrome/<name>/`:

| Node | Operation | Description |
|------|------|------|
| `width` | Read | Display width in pixels |
| `height` | Read | Display height in pixels |
| `pwidth` | Read | Physical width in millimeters |
| `pheight` | Read | Physical height in millimeters |
| `dpi` | Read | DPI calculated from pixel and physical dimensions |
| `brightness` | Read/write | Backlight brightness from `0~1000` |

For example:

```sh
cat /sys/kobj/device/monochrome/mono-ssd1308.0/width
echo 800 > /sys/kobj/device/monochrome/mono-ssd1308.0/brightness
```

## Driver Implementation Notes

A hardware driver fills in `struct monochrome_t` during `probe` and registers it with `register_monochrome()`. It should call `unregister_monochrome()` from `remove`. The driver normally stores the I2C/SPI device, 1bpp display cache, and brightness state in `priv`.

A monochrome driver should not use a color `surface_t` as its basic input or apply dithering by default. If an upper layer needs to convert grayscale or color images, thresholding or dithering should be performed in a separate rendering layer.
