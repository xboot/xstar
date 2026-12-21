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
    void (*clear)(struct segdisp_t * seg);
    void (*refresh)(struct segdisp_t * seg);
    void (*brightness)(struct segdisp_t * seg, int brightness);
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
| `segdisp_clear(seg)` | 清空显示缓冲区 |
| `segdisp_refresh(seg)` | 将缓存内容刷新到硬件 |
| `segdisp_set_brightness(seg, brightness)` | 设置亮度，范围为 `0~1000` |
| `segdisp_ioctl(seg, cmd, arg)` | 执行设备相关控制命令 |

如果驱动没有实现 `putstr`，`segdisp_putstr()` 会自动回退为逐字符调用 `putch`。未实现的可选回调不会执行；未实现 `ioctl` 时返回 `-1`。

## KOBJ 调试节点

注册设备后，会在 `/device/segdisp/<name>/` 下创建以下节点：

| 节点 | 操作 | 格式 |
|------|------|------|
| `cursor` | 写入 | `x,y`，例如 `0,1` |
| `putstr` | 写入 | 要显示的字符串 |
| `clear` | 写入 | 任意内容均清空显示缓冲区，不自动刷新 |
| `refresh` | 写入 | 任意内容均触发刷新 |
| `brightness` | 写入 | `0~1000` 的整数 |

例如：

```sh
echo '0,0' > /sys/kobj/device/segdisp/segdisp.0/cursor
echo '12.34' > /sys/kobj/device/segdisp/segdisp.0/putstr
echo 1 > /sys/kobj/device/segdisp/segdisp.0/clear
echo '12.34' > /sys/kobj/device/segdisp/segdisp.0/putstr
echo 800 > /sys/kobj/device/segdisp/segdisp.0/brightness
echo 1 > /sys/kobj/device/segdisp/segdisp.0/refresh
```

`clear` 只修改驱动维护的显示缓冲区，效果类似于将内容替换为空白字符；如需让清空后的内容显示到硬件，必须随后调用 `refresh`。

## 驱动实现要点

具体硬件驱动在 `probe` 中填充 `struct segdisp_t`，并调用 `register_segdisp()` 注册；在 `remove` 中调用 `unregister_segdisp()`。显示缓存和硬件传输由具体驱动实现，通常在 `refresh` 回调中提交缓存内容。
