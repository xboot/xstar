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

#include <xstar.h>
#include <driver/monochrome/monochrome.h>

/*
 * SSD1315 - Solomon oled display controller
 *
 * Required properties:
 * - i2c-bus: i2c bus name which the device is attached to
 *
 * Optional properties:
 * - slave-address: i2c slave address (default: 0x3c)
 * - physical-width: display physical width in millimeters
 * - physical-height: display physical height in millimeters
 *
 * Example device tree node:
 *   "mono-ssd1315": {
 *       "i2c-bus": "i2c-gpio.0",
 *       "slave-address": 60,
 *       "physical-width": 22,
 *       "physical-height": 11
 *   }
 */

struct mono_ssd1315_pdata_t {
	struct i2c_device_t * dev;
	uint8_t buffer[128 * 64 / 8];
	int brightness;
};

static int mono_ssd1315_read(struct i2c_device_t * dev, uint8_t reg, uint8_t * buf, int len)
{
	struct i2c_msg_t msgs[2];

	msgs[0].addr = dev->addr;
	msgs[0].flags = 0;
	msgs[0].len = 1;
	msgs[0].buf = &reg;

	msgs[1].addr = dev->addr;
	msgs[1].flags = I2C_MODE_RD;
	msgs[1].len = len;
	msgs[1].buf = buf;

	if(i2c_transfer(dev->i2c, msgs, 2) != 2)
		return 0;
	return 1;
}

static int mono_ssd1315_write(struct i2c_device_t * dev, uint8_t reg, uint8_t * buf, int len)
{
	struct i2c_msg_t msg;
	uint8_t mbuf[256];

	if(len > (int)(sizeof(mbuf) - 1))
		len = sizeof(mbuf) - 1;
	mbuf[0] = reg;
	xos_memcpy(&mbuf[1], buf, len);

	msg.addr = dev->addr;
	msg.flags = 0;
	msg.len = len + 1;
	msg.buf = &mbuf[0];

	if(i2c_transfer(dev->i2c, &msg, 1) != 1)
		return 0;
	return 1;
}

static int mono_ssd1315_detect(struct i2c_device_t * dev)
{
	uint8_t val;

	if(!mono_ssd1315_read(dev, 0x00, &val, 1))
		return 0;
	return 1;
}

static void mono_ssd1315_initial(struct mono_ssd1315_pdata_t * pdat)
{
	mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xae }, 1);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0x00, 0x10, 0x40, 0xb0 }, 4);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0x81, 0xff }, 2);
	mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xa1 }, 1);
	mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xa6 }, 1);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xa8, 0x3f }, 2);
	mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xc8 }, 1);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xd3, 0x00 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xd5, 0x80 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xd8, 0x05 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xd9, 0xf1 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xda, 0x12 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0xdb, 0x30 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0x8d, 0x14 }, 2);
	mono_ssd1315_write(pdat->dev, 0x00, (uint8_t[]){ 0x20, 0x02 }, 2);
	mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xaf }, 1);
}

static void mono_ssd1315_setpixel(struct monochrome_t * mono, unsigned int x, unsigned int y, enum monochrome_color_t c)
{
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;

	if((x < 128) && (y < 64))
	{
		uint8_t mask = 1 << (y & 0x7);
		if(c == MONOCHROME_COLOR_LIGHT)
			pdat->buffer[(y >> 3) * 128 + x] |= mask;
		else
			pdat->buffer[(y >> 3) * 128 + x] &= ~mask;
	}
}

static void mono_ssd1315_blit(struct monochrome_t * mono, unsigned char * buf, unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int stride)
{
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;

	if((stride >= ((w + 7) >> 3)) && (x < 128) && (y < 64))
	{
		if(w > 128 - x)
			w = 128 - x;
		if(h > 64 - y)
			h = 64 - y;
		for(unsigned int sy = 0; sy < h; sy++)
		{
			for(unsigned int sx = 0; sx < w; sx++)
			{
				unsigned int dx = x + sx;
				unsigned int dy = y + sy;
				unsigned char mask = 1 << (dy & 0x7);
				unsigned char pixel = buf[sy * stride + (sx >> 3)] & (0x80 >> (sx & 0x7));
				if(pixel)
					pdat->buffer[(dy >> 3) * 128 + dx] |= mask;
				else
					pdat->buffer[(dy >> 3) * 128 + dx] &= ~mask;
			}
		}
	}
}

static void mono_ssd1315_clear(struct monochrome_t * mono, enum monochrome_color_t c)
{
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;
	xos_memset(pdat->buffer, (c == MONOCHROME_COLOR_LIGHT) ? 0xff : 0x00, sizeof(pdat->buffer));
}

static void mono_ssd1315_refresh(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, unsigned int h)
{
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;

	if((x < 128) && (y < 64) && (w > 0) && (h > 0))
	{
		if(w > 128 - x)
			w = 128 - x;
		if(h > 64 - y)
			h = 64 - y;
		unsigned int p0 = y >> 3;
		unsigned int p1 = (y + h - 1) >> 3;
		for(unsigned int page = p0; page <= p1; page++)
		{
			mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xb0 + page }, 1);
			mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0x00 | (x & 0x0f) }, 1);
			mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0x10 | ((x >> 4) & 0x07) }, 1);
			mono_ssd1315_write(pdat->dev, 0x40, &pdat->buffer[128 * page + x], w);
		}
	}
}

static void mono_ssd1315_setbl(struct monochrome_t * mono, int brightness)
{
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;

	if(pdat->brightness != brightness)
	{
		mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0x81 }, 1);
		mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ (0xff * brightness / 1000) & 0xff }, 1);
		if(brightness == 0)
			mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xae }, 1);
		else
			mono_ssd1315_write(pdat->dev, 0x80, (uint8_t[]){ 0xaf }, 1);
		pdat->brightness = brightness;
	}
}

static int mono_ssd1315_getbl(struct monochrome_t * mono)
{
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;
	return pdat->brightness;
}

static struct device_t * mono_ssd1315_probe(struct driver_t * drv, struct dtnode_t * n)
{
	struct mono_ssd1315_pdata_t * pdat;
	struct monochrome_t * mono;
	struct device_t * dev;
	struct i2c_device_t * i2cdev;

	i2cdev = i2c_device_alloc(dt_read_string(n, "i2c-bus", NULL), dt_read_int(n, "slave-address", 0x3c), 0);
	if(!i2cdev)
		return NULL;

	if(!mono_ssd1315_detect(i2cdev))
	{
		i2c_device_free(i2cdev);
		return NULL;
	}

	pdat = xos_mem_malloc(sizeof(struct mono_ssd1315_pdata_t));
	if(!pdat)
	{
		i2c_device_free(i2cdev);
		return NULL;
	}

	mono = xos_mem_malloc(sizeof(struct monochrome_t));
	if(!mono)
	{
		i2c_device_free(i2cdev);
		xos_mem_free(pdat);
		return NULL;
	}

	xos_memset(pdat, 0, sizeof(struct mono_ssd1315_pdata_t));
	pdat->dev = i2cdev;
	pdat->brightness = -1;

	mono->name = alloc_device_name(dt_read_name(n), dt_read_id(n));
	if(!mono->name)
	{
		i2c_device_free(i2cdev);
		xos_mem_free(pdat);
		xos_mem_free(mono);
		return NULL;
	}
	mono->width = 128;
	mono->height = 64;
	mono->pwidth = dt_read_int(n, "physical-width", 22);
	mono->pheight = dt_read_int(n, "physical-height", 11);
	mono->setbl = mono_ssd1315_setbl;
	mono->getbl = mono_ssd1315_getbl;
	mono->setpixel = mono_ssd1315_setpixel;
	mono->blit = mono_ssd1315_blit;
	mono->clear = mono_ssd1315_clear;
	mono->refresh = mono_ssd1315_refresh;
	mono->priv = pdat;

	mono_ssd1315_initial(pdat);
	mono_ssd1315_clear(mono, MONOCHROME_COLOR_DARK);
	mono_ssd1315_refresh(mono, 0, 0, 128, 64);

	dev = register_monochrome(mono, drv);
	if(!dev)
	{
		i2c_device_free(pdat->dev);
		free_device_name(mono->name);
		xos_mem_free(pdat);
		xos_mem_free(mono);
		return NULL;
	}
	return dev;
}

static void mono_ssd1315_remove(struct device_t * dev)
{
	struct monochrome_t * mono = (struct monochrome_t *)dev->priv;
	struct mono_ssd1315_pdata_t * pdat = (struct mono_ssd1315_pdata_t *)mono->priv;

	unregister_monochrome(mono);
	i2c_device_free(pdat->dev);
	free_device_name(mono->name);
	xos_mem_free(pdat);
	xos_mem_free(mono);
}

static void mono_ssd1315_suspend(struct device_t * dev)
{
}

static void mono_ssd1315_resume(struct device_t * dev)
{
}

static struct driver_t mono_ssd1315 = {
	.name		= "mono-ssd1315",
	.probe		= mono_ssd1315_probe,
	.remove		= mono_ssd1315_remove,
	.suspend	= mono_ssd1315_suspend,
	.resume		= mono_ssd1315_resume,
};

static void mono_ssd1315_driver_init(void)
{
	register_driver(&mono_ssd1315);
}

static void mono_ssd1315_driver_exit(void)
{
	unregister_driver(&mono_ssd1315);
}

driver_initcall(mono_ssd1315_driver_init);
driver_exitcall(mono_ssd1315_driver_exit);
