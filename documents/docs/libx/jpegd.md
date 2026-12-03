# JPEG内存解码 (jpegd)

`jpegd` 是一个面向完整内存缓冲区的轻量 JPEG 解码器。标记解析、Huffman 熵解码、反量化、IDCT、色度上采样和颜色转换均在 `libx` 内部实现，不依赖 jpeg-9d、libjpeg 或其他外部 JPEG 库。

解码结果直接采用 XSTAR Surface 的像素格式：每个像素是 native-endian `0xAARRGGBB`，Alpha 固定为 `0xff`。在小端平台中，四个内存字节依次为 `B, G, R, A`。头文件为 `<libx/jpegd.h>`，也可通过 `<xos/xos.h>` 间接引入。

## 格式支持

解码器支持：

- 8 位基线顺序和扩展顺序 DCT JPEG（`SOF0`、`SOF1`）；
- 灰度、YCbCr、RGB、CMYK 和 YCCK 图像；
- 单分量和多分量扫描；
- 常见的 4:4:4、4:2:2、4:2:0，以及帧头允许的其他水平/垂直采样组合；
- 8 位和 16 位量化表；
- 文件自带的 Huffman 表；
- 缺少 `DHT` 时使用标准亮度和色度 Huffman 表，兼容常见 MJPEG 数据；
- `DRI` 重启间隔和 `RST0` 至 `RST7` 重启标记；
- Adobe `APP14` 标记描述的 RGB、CMYK 和 YCCK 颜色转换；
- 色度分量中心对齐的双线性上采样。

不支持渐进式 JPEG、算术编码 JPEG、无损 JPEG 和分层 JPEG。`jpegd_info` 与 `jpegd_decode` 会拒绝这些帧类型。

## API

```c
#include <libx/jpegd.h>

int jpegd_info(const void * buf, int len, int * width, int * height);
int jpegd_decode(const void * buf, int len, void * pixels, int stride);
```

两个函数成功时返回 `1`，失败时返回 `0`。

### jpegd_info

检查 JPEG `SOI`，遍历标记并查找受支持的顺序 DCT 帧头，然后返回图像宽度和高度。`width` 和 `height` 均可为 `NULL`。

该函数只验证识别图像所需的标记和帧头，不解码扫描数据，也不完整验证量化表、Huffman 表和熵编码数据。因此返回成功不保证 `jpegd_decode` 一定成功。

### jpegd_decode

将 `buf` 中的完整 JPEG 解码到调用方提供的 `pixels`：

- `len` 是 JPEG 缓冲区的字节数，必须大于零且能用 `int` 表示；
- `pixels` 至少需要容纳 `stride * height` 字节；
- `pixels` 和每行起点应按 4 字节对齐；
- `stride` 是相邻输出行起点之间的字节数，必须不小于 `width * 4`，通常应为 4 的倍数；
- 每个像素直接写成 native-endian `0xffRRGGBB`；
- 行尾由 `stride` 产生的填充字节不会被写入。

输入和输出缓冲区不能重叠。解码失败时输出缓冲区可能已被部分写入，调用方必须丢弃其中的内容。接口只返回成功或失败，不提供详细错误码。

## 使用示例

以下函数把内存中的 JPEG 解码为紧密排列的预乘 ARGB 缓冲区。JPEG 不含 Alpha，因此所有输出像素均完全不透明。

```c
static void * decode_jpeg(const void * buf, int len, int * width, int * height)
{
	void * pixels;
	int w;
	int h;
	int stride;

	if(!jpegd_info(buf, len, &w, &h))
		return NULL;
	stride = w * 4;
	pixels = xos_mem_malloc((size_t)stride * h);
	if(!pixels)
		return NULL;
	if(!jpegd_decode(buf, len, pixels, stride))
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

需要从 JPEG 创建图形 Surface 时，通常直接使用：

```c
struct surface_t * s = surface_alloc_from_buf(buf, len);
```

或从 XFS 文件加载：

```c
struct surface_t * s = surface_alloc_from_xfs(ctx, "image.jpg");
```

这两个接口会自动识别 JPEG。由于 `jpegd_decode` 已直接生成 Surface 使用的 native-endian ARGB，解码后不需要交换颜色通道或再次转换像素。

摄像头的 `CAMERA_FORMAT_MJPG` 转换也直接使用 `jpegd_decode`，其中缺失 `DHT` 的帧会使用内置的标准 Huffman 表。

## 解码过程与内存占用

解码器先读取量化表、Huffman 表、帧头和扫描头，再按 MCU 解码 DC/AC 系数，执行反量化和整数 IDCT，将结果写入各分量采样平面，最后完成上采样和颜色转换。

除调用方提供的输出缓冲区外，每个图像分量会分配一个按 MCU 边界扩展的 8 位采样平面。典型 4:2:0 JPEG 的临时采样平面总大小约为 `width * height * 1.5`，另有固定大小的解码状态和单个 8×8 系数块。所有临时内存都会在成功或失败时释放。

解码器会检查标记长度、表索引、采样因子、Huffman 编码空间、系数范围、重启序列、尺寸乘法溢出和输入边界。

## 限制

- 仅解码 JPEG，不提供编码功能；
- 仅接受完整内存缓冲区，不支持文件句柄或增量流式解码；
- 不支持渐进式、算术编码、无损或分层 JPEG；
- 不处理 EXIF Orientation，输出方向与 JPEG 编码数据一致；
- 不执行 ICC 色彩管理；
- 输出固定为不透明 native-endian ARGB；
- 不提供缩放解码和详细错误信息。
