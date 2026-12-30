# 单色图形显示 (monochrome)

`monochrome` 是面向像素寻址单色显示屏的统一驱动接口，适用于单色 OLED、单色 LCD、Memory LCD 和其他 1bpp 图形显示设备。

它与 `framebuffer` 的主要区别是：驱动不需要接收 RGB surface，也不需要在提交阶段进行颜色到黑白的抖动转换；应用或上层渲染器直接提供单色位图。它与 `segdisp` 的区别是：`monochrome` 面向像素图形，而不是段码或字符输出。

## 设备类型

`DEVICE_TYPE_MONOCHROME`

## 结构体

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

`name` 是设备名称；`width` 和 `height` 是像素分辨率；`pwidth` 和 `pheight` 是毫米单位的物理尺寸。`priv` 保存具体硬件驱动的私有数据。

所有回调的第一个参数都是当前 `monochrome_t` 对象。颜色参数 `c` 取 `MONOCHROME_COLOR_DARK`（灭）或 `MONOCHROME_COLOR_LIGHT`（亮）。

## 位图布局

`blit` 接收打包的 1bpp 位图缓冲区：

- `buf` 指向位图首行数据；
- `stride` 是每行占用的字节数；
- 每个字节表示水平方向的 8 个像素；
- 一个矩形区域的首个像素位于该行第一个字节的最高位（bit 7）；
- `x`、`y` 是目标区域左上角坐标，`w`、`h` 是目标区域尺寸。

例如，宽度为 10 像素的位图每行至少需要 2 个字节，`stride` 至少为 2。驱动应对目标区域进行边界检查，并根据硬件需要更新自己的显示缓存。

## 关键 API

| 函数 | 说明 |
|------|------|
| `search_monochrome(name)` | 按名称查找单色显示设备 |
| `search_first_monochrome()` | 查找第一个单色显示设备 |
| `register_monochrome(mono, drv)` | 注册单色显示设备 |
| `unregister_monochrome(mono)` | 注销单色显示设备 |
| `monochrome_setpixel(mono, x, y, c)` | 设置单个像素 |
| `monochrome_blit(mono, buf, x, y, w, h, stride)` | 写入打包的 1bpp 位图区域 |
| `monochrome_clear(mono, c)` | 使用指定像素值清空显示内容 |
| `monochrome_hline(mono, x, y, w, c)` | 绘制水平线 |
| `monochrome_vline(mono, x, y, h, c)` | 绘制垂直线 |
| `monochrome_rectangle(mono, x, y, w, h, thickness, c)` | 绘制矩形，`thickness` 为 0 时填充 |
| `monochrome_xbitmap(mono, x, y, width, height, pixels, c)` | 只绘制位值为 1 的像素，其余像素保持不变 |
| `monochrome_text(mono, x, y, wrap, family, style, size, c, fmt, ...)` | 使用颜色 `c` 绘制格式化文本 |
| `monochrome_icon(mono, x, y, family, size, code, c)` | 使用颜色 `c` 绘制图标 |
| `monochrome_refresh(mono, x, y, w, h)` | 刷新指定区域到硬件 |
| `monochrome_set/get_backlight(mono, brightness)` | 设置/读取背光亮度 |
| `monochrome_ioctl(mono, cmd, arg)` | 执行设备相关控制命令 |

未实现的可选回调不会执行；未实现 `getbl` 时，`monochrome_get_backlight()` 返回 `0`；未实现 `ioctl` 时返回 `-1`。

## 刷新模型

推荐驱动维护一份 1bpp 显示缓存：

1. `setpixel` 修改单个像素；
2. `blit` 将位图区域合并到显示缓存；
3. `refresh` 将指定区域传输到显示控制器。

`clear` 使用传入的像素值填充驱动维护的显示内容。是否立即向硬件传输由驱动实现决定；需要显式提交时，应在 `clear` 后调用 `refresh`。

对于 SSD1306/SSD1308 一类按 page 组织显存的控制器，`refresh` 可以将矩形区域扩展到受影响的 page，再只传输对应的列数据，以减少 I2C 或 SPI 流量。

## KOBJ 调试节点

注册设备后，会在 `/device/monochrome/<name>/` 下创建以下节点：

| 节点 | 操作 | 说明 |
|------|------|------|
| `width` | 读取 | 显示宽度，单位为像素 |
| `height` | 读取 | 显示高度，单位为像素 |
| `pwidth` | 读取 | 物理宽度，单位为毫米 |
| `pheight` | 读取 | 物理高度，单位为毫米 |
| `dpi` | 读取 | 根据像素尺寸和物理尺寸计算的 DPI |
| `brightness` | 读写 | 背光亮度，范围为 `0~1000` |

例如：

```sh
cat /sys/kobj/device/monochrome/mono-ssd1308.0/width
echo 800 > /sys/kobj/device/monochrome/mono-ssd1308.0/brightness
```

## 驱动实现要点

具体硬件驱动在 `probe` 中填充 `struct monochrome_t`，并调用 `register_monochrome()` 注册；在 `remove` 中调用 `unregister_monochrome()`。驱动通常在 `priv` 中保存 I2C/SPI 设备、1bpp 显示缓存和亮度状态。

单色驱动不应把彩色 `surface_t` 作为基础输入，也不应默认使用抖动算法。若上层确实需要从灰度或彩色图像转换，应在独立的渲染层完成阈值化或抖动。
