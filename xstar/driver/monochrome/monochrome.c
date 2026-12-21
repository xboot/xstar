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
