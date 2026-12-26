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

#include <driver/segdisp/segdisp.h>

static ssize_t segdisp_write_cursor(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	char * p = buf, * r, * v;
	int x = 0, y = 0;
	int index = 0;

	while((r = xos_strsep(&p, ":, ")) != NULL)
	{
		v = xos_strim(r);
		if(v && (*v != '\0'))
		{
			switch(index++)
			{
			case 0:
				x = xos_strtol(v, NULL, 0);
				break;
			case 1:
				y = xos_strtol(v, NULL, 0);
				break;
			default:
				break;
			}
		}
	}
	if(index >= 2)
		segdisp_cursor(seg, x, y);
	return size;
}

static ssize_t segdisp_write_text(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	segdisp_putstr(seg, (char *)buf);
	return size;
}

static ssize_t segdisp_write_set(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	segdisp_set(seg, (const char *)buf);
	return size;
}

static ssize_t segdisp_write_unset(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	segdisp_unset(seg, (const char *)buf);
	return size;
}

static ssize_t segdisp_write_clear(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	segdisp_clear(seg);
	return size;
}

static ssize_t segdisp_write_refresh(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	segdisp_refresh(seg);
	return size;
}

static ssize_t segdisp_read_brightness(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	return xos_sprintf(buf, "%d", segdisp_get_backlight(seg));
}

static ssize_t segdisp_write_brightness(struct kobj_t * kobj, void * buf, size_t size)
{
	struct segdisp_t * seg = (struct segdisp_t *)kobj->priv;
	segdisp_set_backlight(seg, xos_strtol(buf, NULL, 0));
	return size;
}

struct segdisp_t * search_segdisp(const char * name)
{
	struct device_t * dev;

	dev = search_device(name, DEVICE_TYPE_SEGDISP);
	if(!dev)
		return NULL;
	return (struct segdisp_t *)dev->priv;
}

struct segdisp_t * search_first_segdisp(void)
{
	struct device_t * dev;

	dev = search_first_device(DEVICE_TYPE_SEGDISP);
	if(!dev)
		return NULL;
	return (struct segdisp_t *)dev->priv;
}

struct device_t * register_segdisp(struct segdisp_t * seg, struct driver_t * drv)
{
	struct device_t * dev;

	if(!seg || !seg->name)
		return NULL;

	dev = xos_mem_malloc(sizeof(struct device_t));
	if(!dev)
		return NULL;

	dev->name = xos_strdup(seg->name);
	dev->type = DEVICE_TYPE_SEGDISP;
	dev->driver = drv;
	dev->priv = seg;
	dev->kobj = kobj_alloc_directory(dev->name);
	kobj_add_regular(dev->kobj, "cursor", NULL, segdisp_write_cursor, seg);
	kobj_add_regular(dev->kobj, "text", NULL, segdisp_write_text, seg);
	kobj_add_regular(dev->kobj, "set", NULL, segdisp_write_set, seg);
	kobj_add_regular(dev->kobj, "unset", NULL, segdisp_write_unset, seg);
	kobj_add_regular(dev->kobj, "clear", NULL, segdisp_write_clear, seg);
	kobj_add_regular(dev->kobj, "refresh", NULL, segdisp_write_refresh, seg);
	kobj_add_regular(dev->kobj, "brightness", segdisp_read_brightness, segdisp_write_brightness, seg);

	if(!register_device(dev))
	{
		kobj_remove_self(dev->kobj);
		xos_mem_free(dev->name);
		xos_mem_free(dev);
		return NULL;
	}
	return dev;
}

void unregister_segdisp(struct segdisp_t * seg)
{
	struct device_t * dev;

	if(seg && seg->name)
	{
		dev = search_device(seg->name, DEVICE_TYPE_SEGDISP);
		if(dev && unregister_device(dev))
		{
			kobj_remove_self(dev->kobj);
			xos_mem_free(dev->name);
			xos_mem_free(dev);
		}
	}
}

void segdisp_cursor(struct segdisp_t * seg, int x, int y)
{
	if(seg && seg->cursor)
		seg->cursor(seg, x, y);
}

void segdisp_putch(struct segdisp_t * seg, char c)
{
	if(seg && seg->putch)
		seg->putch(seg, c);
}

void segdisp_putstr(struct segdisp_t * seg, const char * s)
{
	if(seg && s)
	{
		if(seg->putstr)
			seg->putstr(seg, s);
		else if(seg->putch)
		{
			while(*s != '\0')
				seg->putch(seg, *s++);
		}
	}
}

void segdisp_set(struct segdisp_t * seg, const char * name)
{
	if(seg && name && seg->set)
		seg->set(seg, name);
}

void segdisp_unset(struct segdisp_t * seg, const char * name)
{
	if(seg && name && seg->unset)
		seg->unset(seg, name);
}

void segdisp_clear(struct segdisp_t * seg)
{
	if(seg && seg->clear)
		seg->clear(seg);
}

void segdisp_refresh(struct segdisp_t * seg)
{
	if(seg && seg->refresh)
		seg->refresh(seg);
}

void segdisp_set_backlight(struct segdisp_t * seg, int brightness)
{
	if(seg && seg->setbl)
		seg->setbl(seg, XCLAMP(brightness, 0, 1000));
}

int segdisp_get_backlight(struct segdisp_t * seg)
{
	if(seg && seg->getbl)
		return seg->getbl(seg);
	return 0;
}

int segdisp_ioctl(struct segdisp_t * seg, const char * cmd, void * arg)
{
	if(seg && seg->ioctl)
		return seg->ioctl(seg, cmd, arg);
	return -1;
}
