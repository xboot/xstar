# PNG内存解码 (pngd)

`pngd` 是一个面向内存缓冲区的轻量 PNG 解码器。它在 `libx` 内部实现 PNG 解析、zlib 数据流处理和 DEFLATE 解压，不依赖 libpng 或外部 zlib，适合希望减少外部库依赖的场景。

解码结果直接采用 XSTAR Surface 的像素格式：每个像素是 native-endian、预乘 Alpha 的 `0xAARRGGBB`。在小端平台中，四个内存字节依次为 `B, G, R, A`。头文件为 `<libx/pngd.h>`，也可通过 `<xos/xos.h>` 间接引入。

## 格式支持

| PNG颜色类型 | 通道 | 支持的位深 |
| --- | --- | --- |
| `0` | 灰度 | 1、2、4、8、16 |
| `2` | RGB | 8、16 |
| `3` | 索引色 | 1、2、4、8 |
| `4` | 灰度 + Alpha | 8、16 |
| `6` | RGBA | 8、16 |

解码器还支持：

- 非隔行扫描和 Adam7 隔行扫描；
- None、Sub、Up、Average、Paeth 五种 PNG 行过滤器；
- 索引色调色板 `PLTE`，以及灰度、RGB 和索引色的 `tRNS` 透明度；
- 连续的多个 `IDAT` 数据块；
- DEFLATE 的无压缩块、固定 Huffman 块和动态 Huffman 块；
- PNG 数据块 CRC 和 zlib Adler-32 完整性检查。

未知辅助数据块会被忽略，未知关键数据块会导致解码失败。颜色配置、Gamma、文本等辅助元数据不会参与像素转换。APNG 动画数据不会被解析，只解码普通 `IDAT` 所表示的默认图像。

## API

```c
#include <libx/pngd.h>

int pngd_info(const void * buf, int len, int * width, int * height);
int pngd_decode(const void * buf, int len, void * pixels, int stride);
```

两个函数成功时返回 `1`，失败时返回 `0`。

### pngd_info

检查 PNG 签名和 `IHDR`，验证其 CRC、尺寸、压缩方式、过滤方式、隔行方式、颜色类型及位深，并通过 `width` 和 `height` 返回尺寸。两个输出指针均可为 `NULL`。

`pngd_info` 只检查文件头，不遍历后续数据块，也不执行解压。因此返回成功仅表示头部可被 `pngd` 接受，不能保证 `pngd_decode` 一定成功。

### pngd_decode

将 `buf` 中的完整 PNG 解码到调用方提供的 `pixels`：

- `len` 是 PNG 缓冲区的字节数，必须大于零且能用 `int` 表示；
- `pixels` 至少需要容纳 `stride * height` 字节；
- `pixels` 和每行起点应按 4 字节对齐；
- `stride` 是相邻输出行起点之间的字节数，必须不小于 `width * 4`，通常应为 4 的倍数；
- 每个像素直接写成 native-endian、预乘 Alpha 的 `0xAARRGGBB`；
- 行尾由 `stride` 产生的填充字节不会被写入。

低位深灰度样本会缩放到 `0 ~ 255`。16 位样本只保留高 8 位，因此输出始终是每通道 8 位。RGB 分量按 Alpha 预乘；完全透明像素归零，完全不透明像素保持原色。输入和输出缓冲区不应重叠。

失败时，输出缓冲区可能已被部分写入，调用方必须丢弃其中的内容。接口只返回成功或失败，不提供详细错误码。

## 使用示例

以下函数把内存中的 PNG 解码为紧密排列的预乘 ARGB 缓冲区：

```c
static void * decode_png(const void * buf, int len, int * width, int * height)
{
	void * pixels;
	int w;
	int h;
	int stride;

	if(!pngd_info(buf, len, &w, &h))
		return NULL;
	stride = w * 4;
	pixels = xos_mem_malloc((size_t)stride * h);
	if(!pixels)
		return NULL;
	if(!pngd_decode(buf, len, pixels, stride))
	{
		xos_mem_free(pixels);
		return NULL;
	}
	if(width)
		*width = w;
	if(height)
		*height = h;
	return pixels;
}
```

使用结束后，通过 `xos_mem_free` 释放返回的缓冲区。

## 与Surface配合

需要创建图形 Surface 时，通常直接使用 `surface_alloc_from_buf`：

```c
struct surface_t * s = surface_alloc_from_buf(buf, len);
```

该接口会自动识别 PNG。由于 `pngd_decode` 已直接生成 Surface 使用的 native-endian 预乘 ARGB，解码后不需要交换颜色通道、执行 Alpha 预乘或再次转换像素。

## 解码过程与内存占用

解码器先解析并校验数据块，再拼接全部 `IDAT` 数据，执行 zlib/DEFLATE 解压，恢复每行过滤数据，最后按普通行或 Adam7 扫描顺序转换为 native-endian 预乘 ARGB。

除调用方提供的输出缓冲区外，解码期间还会分配两块临时内存：一块保存拼接后的压缩数据，另一块保存完整的解压扫描线数据。因此峰值额外内存约为全部 `IDAT` 大小加解压后的过滤扫描线大小。所有临时内存都会在成功或失败时释放。

解码器会拒绝零尺寸、非法颜色/位深组合、损坏的 CRC 或 Adler-32、无效数据块顺序、异常 DEFLATE 数据，以及 RGBA 输出大小超出有符号 `int` 范围的图像。

## 限制

- 仅解码 PNG，不提供编码功能；
- 仅接受完整的内存缓冲区，不支持文件句柄或增量流式解码；
- 输出格式固定为 native-endian 预乘 ARGB，不支持保留 16 位精度或选择其他像素格式；
- 不执行色彩管理，也不应用 Gamma 或 ICC 配置；
- 不支持 APNG 动画帧；
- 不提供详细错误信息。
