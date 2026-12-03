/*
 * Copyright(c) Jianjun Jiang <8192542@qq.com>
 * Mobile phone: +86-18665388956
 * QQ: 8192542
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <xos/xos.h>
#include <driver/camera/frame.h>

static inline void yuv2argb(uint8_t y, uint8_t u, uint8_t v, uint8_t * argb)
{
	int8_t tu = u - 128;
	int8_t tv = v - 128;
	int16_t tb = (135 * tu) >> 6;
	int16_t tr = (115 * tv) >> 6;
	int16_t tg = (27 * tu + 68 * tv) >> 7;
	int16_t ty = (149 * (y - 16)) >> 7;
	argb[0] = XCLAMP(ty + tb, 0, 255);
	argb[1] = XCLAMP(ty - tg, 0, 255);
	argb[2] = XCLAMP(ty + tr, 0, 255);
	argb[3] = 255;
}

static inline void yuyv_to_argb(unsigned char * argb, unsigned char * yuv, int width, int height)
{
	unsigned char * q = argb;
	unsigned char * p = yuv;
	int len = width * height;
	int y0, u, y1, v;
	int i;

	for(i = 0; i < len; i += 2)
	{
		y0 = *p++;
		u = *p++;
		y1 = *p++;
		v = *p++;

		yuv2argb(y0, u, v, q);
		q += 4;

		yuv2argb(y1, u, v, q);
		q += 4;
	}
}

static inline void uyvy_to_argb(unsigned char * argb, unsigned char * yuv, int width, int height)
{
	unsigned char * q = argb;
	unsigned char * p = yuv;
	int len = width * height;
	int y0, u, y1, v;
	int i;

	for(i = 0; i < len; i += 2)
	{
		u = *p++;
		y0 = *p++;
		v = *p++;
		y1 = *p++;

		yuv2argb(y0, u, v, q);
		q += 4;

		yuv2argb(y1, u, v, q);
		q += 4;
	}
}

static inline void nv12_to_argb(unsigned char * argb, unsigned char * yuv, int width, int height)
{
	unsigned char * q = argb;
	unsigned char * py = yuv;
	unsigned char * puv = yuv + width * height;
	int y, u, v, t;
	int i, j;

	for(j = 0; j < height; j++)
	{
		for(i = 0; i < width; i++)
		{
			y = *py++;
			t = ((j >> 1) * ((width + 1) >> 1) + (i >> 1)) << 1;
			u = puv[t];
			v = puv[t + 1];

			yuv2argb(y, u, v, q);
			q += 4;
		}
	}
}

static inline void nv21_to_argb(unsigned char * argb, unsigned char * yuv, int width, int height)
{
	unsigned char * q = argb;
	unsigned char * py = yuv;
	unsigned char * puv = yuv + width * height;
	int y, u, v, t;
	int i, j;

	for(j = 0; j < height; j++)
	{
		for(i = 0; i < width; i++)
		{
			y = *py++;
			t = ((j >> 1) * ((width + 1) >> 1) + (i >> 1)) << 1;
			u = puv[t + 1];
			v = puv[t];

			yuv2argb(y, u, v, q);
			q += 4;
		}
	}
}

static inline void yu12_to_argb(unsigned char * argb, unsigned char * yuv, int width, int height)
{
	unsigned char * q = argb;
	unsigned char * py = yuv;
	unsigned char * pu = yuv + width * height;
	unsigned char * pv = yuv + width * height + ((width + 1) >> 1) * ((height + 1) >> 1);
	int y, u, v, t;
	int i, j;

	for(j = 0; j < height; j++)
	{
		for(i = 0; i < width; i++)
		{
			y = *py++;
			t = (j >> 1) * ((width + 1) >> 1) + (i >> 1);
			u = pu[t];
			v = pv[t];

			yuv2argb(y, u, v, q);
			q += 4;
		}
	}
}

static inline void yv12_to_argb(unsigned char * argb, unsigned char * yuv, int width, int height)
{
	unsigned char * q = argb;
	unsigned char * py = yuv;
	unsigned char * pu = yuv + width * height + ((width + 1) >> 1) * ((height + 1) >> 1);
	unsigned char * pv = yuv + width * height;
	int y, u, v, t;
	int i, j;

	for(j = 0; j < height; j++)
	{
		for(i = 0; i < width; i++)
		{
			y = *py++;
			t = (j >> 1) * ((width + 1) >> 1) + (i >> 1);
			u = pu[t];
			v = pv[t];

			yuv2argb(y, u, v, q);
			q += 4;
		}
	}
}

static void mjpg_to_argb(unsigned char * argb, unsigned char * mjpg, int len, int stride)
{
	jpegd_decode(mjpg, len, argb, stride);
}

void camera_frame_to_argb(struct camera_frame_t * frame, void * pixels)
{
	switch(frame->fmt)
	{
	case CAMERA_FORMAT_ARGB:
		xos_memcpy(pixels, frame->buf, frame->buflen);
		break;
	case CAMERA_FORMAT_YUYV:
		yuyv_to_argb(pixels, frame->buf, frame->width, frame->height);
		break;
	case CAMERA_FORMAT_UYVY:
		uyvy_to_argb(pixels, frame->buf, frame->width, frame->height);
		break;
	case CAMERA_FORMAT_NV12:
		nv12_to_argb(pixels, frame->buf, frame->width, frame->height);
		break;
	case CAMERA_FORMAT_NV21:
		nv21_to_argb(pixels, frame->buf, frame->width, frame->height);
		break;
	case CAMERA_FORMAT_YU12:
		yu12_to_argb(pixels, frame->buf, frame->width, frame->height);
		break;
	case CAMERA_FORMAT_YV12:
		yv12_to_argb(pixels, frame->buf, frame->width, frame->height);
		break;
	case CAMERA_FORMAT_MJPG:
		mjpg_to_argb(pixels, frame->buf, frame->buflen, frame->width << 2);
		break;
	default:
		xos_memcpy(pixels, frame->buf, frame->buflen);
		break;
	}
}
