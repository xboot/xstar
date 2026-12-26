# 数码管显示 (segdisp)

数码管、段码显示屏和其他字符型小型显示器的统一驱动接口。驱动负责维护显示内容，应用通过光标定位、字符/字符串输出、清屏和刷新完成显示控制。

## 设备类型

`DEVICE_TYPE_SEGDISP`

## 结构体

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

`name` 是设备名称，`priv` 保存具体硬件驱动的私有数据。所有回调的第一个参数都是当前 `segdisp_t` 对象。

## 关键 API

| 函数 | 说明 |
|------|------|
| `search_segdisp(name)` | 按名称查找数码管显示设备 |
| `search_first_segdisp()` | 查找第一个数码管显示设备 |
| `register_segdisp(seg, drv)` | 注册数码管显示设备 |
| `unregister_segdisp(seg)` | 注销数码管显示设备 |
| `segdisp_cursor(seg, x, y)` | 设置当前光标位置 |
| `segdisp_putch(seg, c)` | 输出一个字符 |
| `segdisp_putstr(seg, s)` | 输出字符串 |
| `segdisp_set(seg, name)` | 点亮指定名称的图标 |
| `segdisp_unset(seg, name)` | 熄灭指定名称的图标 |
| `segdisp_clear(seg)` | 清空显示缓冲区 |
| `segdisp_refresh(seg)` | 将缓存内容刷新到硬件 |
| `segdisp_set_backlight(seg, brightness)` | 设置亮度，框架将参数限制在 0～1000 |
| `segdisp_get_backlight(seg)` | 读取当前亮度设置，设备或 `getbl` 回调为空时返回 0 |
| `segdisp_ioctl(seg, cmd, arg)` | 执行设备相关控制命令 |

如果驱动没有实现 `putstr`，`segdisp_putstr()` 会自动回退为逐字符调用 `putch`。未实现的可选回调不会执行；未实现 `ioctl` 时返回 `-1`。

7-BT-317NK 每次接受一个图标名称，不区分大小写。未知名称会被忽略。`wifi`、`clock`、`rec` 和 `3d` 分别控制右侧四个图标。

左侧点阵支持 `pause`（暂停）、`eject`（弹出）、`alert`（感叹号）、`face`（表情）和 `wink`（眨眼）。设置新图案会自动替换当前图案，右侧图标和字符保持不变。对任意左侧图案名称调用 `segdisp_unset()` 都会清空整个左侧，无需匹配当前图案。

```c
segdisp_set(seg, "wifi");
segdisp_set(seg, "pause");
segdisp_refresh(seg);
```

## KOBJ 调试节点

注册设备后，会在 `/sys/device/segdisp/<name>/` 下创建以下节点：

| 节点 | 操作 | 格式 |
|------|------|------|
| `cursor` | 写入 | `x,y`，例如 `0,0` |
| `text` | 写入 | 要显示的字符串 |
| `set` | 写入 | 单个图标名称，仅在驱动实现对应回调时提供 |
| `unset` | 写入 | 单个图标名称，仅在驱动实现对应回调时提供 |
| `clear` | 写入 | 任意内容均清空显示缓冲区，不自动刷新 |
| `refresh` | 写入 | 任意内容均触发刷新 |
| `brightness` | 读写 | 亮度设置，范围为 0～1000 |

以下命令在下文配置的 MAX7219 上显示 `12.34`，然后读回亮度设置。

```sh
write 1 /sys/device/segdisp/segdisp-max7219.0/clear
write 0,0 /sys/device/segdisp/segdisp-max7219.0/cursor
write 12.34 /sys/device/segdisp/segdisp-max7219.0/text
write 1 /sys/device/segdisp/segdisp-max7219.0/refresh
write 800 /sys/device/segdisp/segdisp-max7219.0/brightness
cat /sys/device/segdisp/segdisp-max7219.0/brightness
```

## MAX7219 八位数码管

### 设备树配置

驱动默认关闭。在项目配置中启用 `CONFIG_DRV_SEGDISP_MAX7219=y`，将以下节点加入项目的 `romdisk/dtree/default.json`，并按实际接线修改 GPIO 编号。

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

`dat-gpio` 接 DIN，`clk-gpio` 接 CLK，`cs-gpio` 接 LOAD（CS）。三个 GPIO 均为必填项。对应的 `*-gpio-config` 可省略，默认值为 `-1`，表示保持引脚复用配置不变。

`brightness` 默认为 1000。设为 0 时关闭显示并保留缓冲区，1～1000 映射到 16 级硬件亮度。亮度修改立即生效，读回的是限幅后的设置值。例如，设置为 800 时读回 800。

### 显示数值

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

示例中的数值正好占满八位。用较短的数值替换原内容时，先清空缓冲区可避免末尾残留旧数字。要让硬件显示空白，依次调用 `segdisp_clear()` 和 `segdisp_refresh()`。

- 光标从左向右移动，`x` 的有效范围为 0～7。驱动忽略 `y` 和越界的 `x`。清空缓冲区、写入 `\r` 或 `\n` 都会使光标回到第 0 位。
- 驱动采用 Code B 译码，支持数字、负号和字母 `E`、`H`、`L`、`P`，字母不区分大小写。空格和不支持的字符各占一个空白位。
- 小数点 `.` 点亮前一位的点段，光标不移动。在第 0 位写入小数点时，它单独占用第一位。写满八位后仍可追加小数点点亮最后一位的点段，后续普通字符会被忽略，直到光标移回有效范围。

## 驱动实现要点

具体硬件驱动在 `probe` 中填充 `struct segdisp_t`，并调用 `register_segdisp()` 注册；在 `remove` 中调用 `unregister_segdisp()`。显示缓存和硬件传输由具体驱动实现，通常在 `refresh` 回调中提交缓存内容。
