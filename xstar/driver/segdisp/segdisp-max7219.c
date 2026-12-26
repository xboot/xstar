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

#include <driver/gpio/gpio.h>
#include <kernel/time/delay.h>
#include <driver/segdisp/segdisp.h>

/*
 * Max7219 - Serially Interfaced 8-Digit LED Display Drivers
 *
 * Example device tree node:
 * "segdisp-max7219:0": {
 *     "dat-gpio": 1029,
 *     "dat-gpio-config": -1,
 *     "clk-gpio": 1031,
 *     "clk-gpio-config": -1,
 *     "cs-gpio": 1030,
 *     "cs-gpio-config": -1
 *     "brightness": 1000
 * }
 */

enum {
	MAX7219_DECODE		= 0x09,
	MAX7219_INTENSITY	= 0x0a,
	MAX7219_SCAN_LIMIT	= 0x0b,
	MAX7219_SHUTDOWN	= 0x0c,
	MAX7219_TEST		= 0x0f,
};

struct segdisp_max7219_pdata_t {
	struct gpiodesc_t * dat;
	struct gpiodesc_t * clk;
	struct gpiodesc_t * cs;
	int brightness;
	int xpos;
	uint8_t digits[8];
};

static void max7219_write(struct segdisp_max7219_pdata_t * pdat, uint8_t addr, uint8_t val)
{
	uint16_t data = (addr << 8) | val;

	gpiod_set_value(pdat->cs, 0);
	for(uint16_t mask = 0x8000; mask; mask >>= 1)
	{
		gpiod_set_value(pdat->clk, 0);
		gpiod_set_value(pdat->dat, (data & mask) ? 1 : 0);
		udelay(1);
		gpiod_set_value(pdat->clk, 1);
		udelay(1);
	}
	gpiod_set_value(pdat->cs, 1);
	udelay(1);
}

static void segdisp_max7219_cursor(struct segdisp_t * seg, int x, int y)
{
	struct segdisp_max7219_pdata_t * pdat = seg->priv;

	if((x >= 0) && (x < 8))
		pdat->xpos = x;
}

static void segdisp_max7219_putch(struct segdisp_t * seg, char c)
{
	struct segdisp_max7219_pdata_t * pdat = seg->priv;
	uint8_t val;

	if((c == '\r') || (c == '\n'))
	{
		pdat->xpos = 0;
		return;
	}
	if((c == '.') && (pdat->xpos > 0))
	{
		pdat->digits[pdat->xpos - 1] |= 0x80;
		return;
	}
	if(pdat->xpos >= 8)
		return;
	switch(c)
	{
	case '-':
		val = 0x0a;
		break;
	case 'E':
	case 'e':
		val = 0x0b;
		break;
	case 'H':
	case 'h':
		val = 0x0c;
		break;
	case 'L':
	case 'l':
		val = 0x0d;
		break;
	case 'P':
	case 'p':
		val = 0x0e;
		break;
	case '.':
		val = 0x0f | 0x80;
		break;
	default:
		val = ((c >= '0') && (c <= '9')) ? c - '0' : 0x0f;
		break;
	}
	pdat->digits[pdat->xpos++] = val;
}

static void segdisp_max7219_set(struct segdisp_t * seg, const char * name)
{
}

static void segdisp_max7219_unset(struct segdisp_t * seg, const char * name)
{
}

static void segdisp_max7219_clear(struct segdisp_t * seg)
{
	struct segdisp_max7219_pdata_t * pdat = seg->priv;

	xos_memset(pdat->digits, 0x0f, sizeof(pdat->digits));
	pdat->xpos = 0;
}

static void segdisp_max7219_refresh(struct segdisp_t * seg)
{
	struct segdisp_max7219_pdata_t * pdat = seg->priv;

	for(int i = 0; i < 8; i++)
		max7219_write(pdat, 8 - i, pdat->digits[i]);
}

static void segdisp_max7219_setbl(struct segdisp_t * seg, int brightness)
{
	struct segdisp_max7219_pdata_t * pdat = seg->priv;

	if(pdat->brightness != brightness)
	{
		pdat->brightness = brightness;
		if(pdat->brightness > 0)
		{
			max7219_write(pdat, MAX7219_INTENSITY, (pdat->brightness - 1) * 16 / 1000);
			max7219_write(pdat, MAX7219_SHUTDOWN, 1);
		}
		else
			max7219_write(pdat, MAX7219_SHUTDOWN, 0);
	}
}

static int segdisp_max7219_getbl(struct segdisp_t * seg)
{
	struct segdisp_max7219_pdata_t * pdat = seg->priv;

	return pdat->brightness;
}

static int segdisp_max7219_ioctl(struct segdisp_t * seg, const char * cmd, void * arg)
{
	return -1;
}

static struct device_t * segdisp_max7219_probe(struct driver_t * drv, struct dtnode_t * n)
{
	struct segdisp_max7219_pdata_t * pdat;
	struct segdisp_t * seg;
	struct device_t * dev;
	int dat = dt_read_int(n, "dat-gpio", -1);
	int clk = dt_read_int(n, "clk-gpio", -1);
	int cs = dt_read_int(n, "cs-gpio", -1);
	int cfg;

	if(!gpio_is_valid(dat) || !gpio_is_valid(clk) || !gpio_is_valid(cs))
		return NULL;

	pdat = xos_mem_malloc(sizeof(struct segdisp_max7219_pdata_t));
	if(!pdat)
		return NULL;

	seg = xos_mem_malloc(sizeof(struct segdisp_t));
	if(!seg)
	{
		xos_mem_free(pdat);
		return NULL;
	}

	pdat->dat = gpiod_alloc(dat);
	pdat->clk = gpiod_alloc(clk);
	pdat->cs = gpiod_alloc(cs);
	pdat->brightness = -1;

	seg->name = alloc_device_name(dt_read_name(n), dt_read_id(n));
	seg->cursor = segdisp_max7219_cursor;
	seg->putch = segdisp_max7219_putch;
	seg->putstr = NULL;
	seg->set = segdisp_max7219_set;
	seg->unset = segdisp_max7219_unset;
	seg->clear = segdisp_max7219_clear;
	seg->refresh = segdisp_max7219_refresh;
	seg->setbl = segdisp_max7219_setbl;
	seg->getbl = segdisp_max7219_getbl;
	seg->ioctl = segdisp_max7219_ioctl;
	seg->priv = pdat;

	if(pdat->dat)
	{
		cfg = dt_read_int(n, "dat-gpio-config", -1);
		if(cfg >= 0)
			gpiod_set_cfg(pdat->dat, cfg);
		gpiod_set_pull(pdat->dat, GPIO_PULL_UP);
		gpiod_set_direction(pdat->dat, GPIO_DIRECTION_OUTPUT);
		gpiod_set_value(pdat->dat, 1);
	}
	if(pdat->clk)
	{
		cfg = dt_read_int(n, "clk-gpio-config", -1);
		if(cfg >= 0)
			gpiod_set_cfg(pdat->clk, cfg);
		gpiod_set_pull(pdat->clk, GPIO_PULL_UP);
		gpiod_set_direction(pdat->clk, GPIO_DIRECTION_OUTPUT);
		gpiod_set_value(pdat->clk, 1);
	}
	if(pdat->cs)
	{
		cfg = dt_read_int(n, "cs-gpio-config", -1);
		if(cfg >= 0)
			gpiod_set_cfg(pdat->cs, cfg);
		gpiod_set_pull(pdat->cs, GPIO_PULL_UP);
		gpiod_set_direction(pdat->cs, GPIO_DIRECTION_OUTPUT);
		gpiod_set_value(pdat->cs, 0);
	}
	max7219_write(pdat, MAX7219_TEST, 0);
	max7219_write(pdat, MAX7219_SHUTDOWN, 0);
	max7219_write(pdat, MAX7219_DECODE, 0xff);
	max7219_write(pdat, MAX7219_SCAN_LIMIT, 8 - 1);
	segdisp_max7219_clear(seg);
	segdisp_max7219_refresh(seg);
	segdisp_max7219_setbl(seg, XCLAMP(dt_read_int(n, "brightness", 1000), 0, 1000));

	dev = register_segdisp(seg, drv);
	if(!dev)
	{
		if(pdat->dat)
			gpiod_free(pdat->dat);
		if(pdat->clk)
			gpiod_free(pdat->clk);
		if(pdat->cs)
			gpiod_free(pdat->cs);
		free_device_name(seg->name);
		xos_mem_free(seg->priv);
		xos_mem_free(seg);
		return NULL;
	}
	return dev;
}

static void segdisp_max7219_remove(struct device_t * dev)
{
	struct segdisp_t * seg = dev->priv;
	struct segdisp_max7219_pdata_t * pdat = (struct segdisp_max7219_pdata_t *)seg->priv;

	unregister_segdisp(seg);
	if(pdat->dat)
		gpiod_free(pdat->dat);
	if(pdat->clk)
		gpiod_free(pdat->clk);
	if(pdat->cs)
		gpiod_free(pdat->cs);
	free_device_name(seg->name);
	xos_mem_free(seg->priv);
	xos_mem_free(seg);
}

static void segdisp_max7219_suspend(struct device_t * dev)
{
}

static void segdisp_max7219_resume(struct device_t * dev)
{
}

static struct driver_t segdisp_max7219 = {
	.name		= "segdisp-max7219",
	.probe		= segdisp_max7219_probe,
	.remove		= segdisp_max7219_remove,
	.suspend	= segdisp_max7219_suspend,
	.resume		= segdisp_max7219_resume,
};

static void segdisp_max7219_driver_init(void)
{
	register_driver(&segdisp_max7219);
}

static void segdisp_max7219_driver_exit(void)
{
	unregister_driver(&segdisp_max7219);
}

driver_initcall(segdisp_max7219_driver_init);
driver_exitcall(segdisp_max7219_driver_exit);
