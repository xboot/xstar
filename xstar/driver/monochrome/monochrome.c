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

#include <kernel/font/font.h>
#include <driver/monochrome/monochrome.h>

static ssize_t monochrome_read_width(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	return xos_sprintf(buf, "%u", monochrome_get_width(mono));
}

static ssize_t monochrome_read_height(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	return xos_sprintf(buf, "%u", monochrome_get_height(mono));
}

static ssize_t monochrome_read_pwidth(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	return xos_sprintf(buf, "%u", monochrome_get_pwidth(mono));
}

static ssize_t monochrome_read_pheight(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	return xos_sprintf(buf, "%u", monochrome_get_pheight(mono));
}

static ssize_t monochrome_read_dpi(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	return xos_sprintf(buf, "%u", monochrome_get_dpi(mono));
}

static ssize_t monochrome_read_brightness(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	return xos_sprintf(buf, "%d", monochrome_get_backlight(mono));
}

static ssize_t monochrome_write_brightness(struct kobj_t * kobj, void * buf, size_t size)
{
	struct monochrome_t * mono = (struct monochrome_t *)kobj->priv;
	monochrome_set_backlight(mono, xos_strtol(buf, NULL, 0));
	return size;
}

struct monochrome_t * search_monochrome(const char * name)
{
	struct device_t * dev = search_device(name, DEVICE_TYPE_MONOCHROME);
	if(!dev)
		return NULL;
	return (struct monochrome_t *)dev->priv;
}

struct monochrome_t * search_first_monochrome(void)
{
	struct device_t * dev = search_first_device(DEVICE_TYPE_MONOCHROME);
	if(!dev)
		return NULL;
	return (struct monochrome_t *)dev->priv;
}

struct device_t * register_monochrome(struct monochrome_t * mono, struct driver_t * drv)
{
	struct device_t * dev;

	if(!mono || !mono->name || !mono->setpixel || !mono->blit || !mono->clear || !mono->refresh)
		return NULL;

	dev = xos_mem_malloc(sizeof(struct device_t));
	if(!dev)
		return NULL;

	dev->name = xos_strdup(mono->name);
	dev->type = DEVICE_TYPE_MONOCHROME;
	dev->driver = drv;
	dev->priv = mono;
	dev->kobj = kobj_alloc_directory(dev->name);
	kobj_add_regular(dev->kobj, "width", monochrome_read_width, NULL, mono);
	kobj_add_regular(dev->kobj, "height", monochrome_read_height, NULL, mono);
	kobj_add_regular(dev->kobj, "pwidth", monochrome_read_pwidth, NULL, mono);
	kobj_add_regular(dev->kobj, "pheight", monochrome_read_pheight, NULL, mono);
	kobj_add_regular(dev->kobj, "dpi", monochrome_read_dpi, NULL, mono);
	kobj_add_regular(dev->kobj, "brightness", monochrome_read_brightness, monochrome_write_brightness, mono);

	if(mono->setbl)
		mono->setbl(mono, 0);

	if(!register_device(dev))
	{
		kobj_remove_self(dev->kobj);
		xos_mem_free(dev->name);
		xos_mem_free(dev);
		return NULL;
	}
	return dev;
}

void unregister_monochrome(struct monochrome_t * mono)
{
	struct device_t * dev;

	if(mono && mono->name)
	{
		if(mono->setbl)
			mono->setbl(mono, 0);
		dev = search_device(mono->name, DEVICE_TYPE_MONOCHROME);
		if(dev && unregister_device(dev))
		{
			kobj_remove_self(dev->kobj);
			xos_mem_free(dev->name);
			xos_mem_free(dev);
		}
	}
}

void monochrome_set_backlight(struct monochrome_t * mono, int brightness)
{
	if(mono && mono->setbl)
		mono->setbl(mono, XCLAMP(brightness, 0, 1000));
}

int monochrome_get_backlight(struct monochrome_t * mono)
{
	if(mono && mono->getbl)
		return mono->getbl(mono);
	return 0;
}

int monochrome_ioctl(struct monochrome_t * mono, const char * cmd, void * arg)
{
	if(mono && mono->ioctl)
		return mono->ioctl(mono, cmd, arg);
	return -1;
}

void monochrome_hline(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, enum monochrome_color_t c)
{
	if((x < mono->width) && (y < mono->height))
	{
		unsigned int x1 = (w > mono->width - x) ? mono->width : x + w;
		for(unsigned int i = x; i < x1; i++)
			monochrome_setpixel(mono, i, y, c);
	}
}

void monochrome_vline(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int h, enum monochrome_color_t c)
{
	if((x < mono->width) && (y < mono->height))
	{
		unsigned int y1 = (h > mono->height - y) ? mono->height : y + h;
		for(unsigned int i = y; i < y1; i++)
			monochrome_setpixel(mono, x, i, c);
	}
}

static void monochrome_fill(struct monochrome_t * mono, int x, int y, int w, int h, enum monochrome_color_t c)
{
	int x1 = (x < 0) ? 0 : x;
	int x2 = (x + w > mono->width) ? mono->width : x + w;
	int y1 = (y < 0) ? 0 : y;
	int y2 = (y + h > mono->height) ? mono->height : y + h;
	if((x1 < x2) && (y1 < y2))
	{
		for(; y1 < y2; y1++)
			monochrome_hline(mono, (unsigned int)x1, (unsigned int)y1, (unsigned int)(x2 - x1), c);
	}
}

void monochrome_rectangle(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int thickness, enum monochrome_color_t c)
{
	if(thickness > 0)
	{
		int x0 = (int)x - (thickness >> 1);
		int y0 = (int)y - (thickness >> 1);
		int width = (int)w + thickness;
		int height = (int)h + thickness;
		monochrome_fill(mono, x0, y0, width, thickness, c);
		monochrome_fill(mono, x0, y0 + height - thickness, width, thickness, c);
		monochrome_fill(mono, x0, y0 + thickness, thickness, height - (int)thickness * 2, c);
		monochrome_fill(mono, x0 + width - thickness, y0 + thickness, thickness, height - (int)thickness * 2, c);
	}
	else
	{
		monochrome_fill(mono, x, y, w, h, c);
	}
}

void monochrome_xbitmap(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int width, unsigned int height, unsigned char * pixels, enum monochrome_color_t c)
{
	if((width > 0) && (height > 0) && pixels)
	{
		unsigned int stride = (width + 7) >> 3;
		for(unsigned int j = 0; j < height; j++)
		{
			for(unsigned int i = 0; i < width; i++)
			{
				if((pixels[j * stride + (i >> 3)] & (1 << (i & 0x7))) && (x + i < mono->width) && (y + j < mono->height))
					monochrome_setpixel(mono, x + i, y + j, c);
			}
		}
	}
}

struct monochrome_font_context_t {
	struct monochrome_t * mono;
	enum monochrome_color_t c;
};

static void monochrome_font_callback(void * data, int x, int y, void * bitmap, int width, int height)
{
	struct {
		struct monochrome_t * mono;
		enum monochrome_color_t c;
	} * ctx = data;
	unsigned char * pixels = bitmap;

	for(int j = 0; j < height; j++)
	{
		for(int i = 0; i < width; i++)
		{
			if((pixels[j * width + i] >= 128) && (x + i >= 0) && (x + i < ctx->mono->width) && (y + j >= 0) && (y + j < ctx->mono->height))
				monochrome_setpixel(ctx->mono, x + i, y + j, ctx->c);
		}
	}
}

void monochrome_text(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int wrap, const char * family, enum font_style_t style, unsigned int size, enum monochrome_color_t c, const char * fmt, ...)
{
	va_list ap;
	char * str = NULL;

	va_start(ap, fmt);
	int len = xos_vasprintf(&str, fmt, ap);
	va_end(ap);
	if(str && (len > 0))
	{
		font_text_render(family, style, size, x, y, wrap, str, monochrome_font_callback, (void *)&(struct{struct monochrome_t * mono;enum monochrome_color_t c;}){mono, c});
		xos_mem_free(str);
	}
}

void monochrome_icon(struct monochrome_t * mono, unsigned int x, unsigned int y, const char * family, unsigned int size, uint32_t code, enum monochrome_color_t c)
{
	font_icon_render(family, size, x, y, code, monochrome_font_callback, (void *)&(struct{struct monochrome_t * mono;enum monochrome_color_t c;}){mono, c});
}
