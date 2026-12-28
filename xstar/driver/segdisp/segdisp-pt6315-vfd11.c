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
 * PT6315 driver for the VFD11 11-digit vacuum fluorescent display.
 *
 * In 11-grid mode (0x07), each grid drives one seven-segment digit
 * with separate decimal point and comma indicators.
 *
 * Example device tree node:
 * "segdisp-pt6315-vfd11:0": {
 *     "dat-gpio": 1029,
 *     "dat-gpio-config": -1,
 *     "clk-gpio": 1031,
 *     "clk-gpio-config": -1,
 *     "cs-gpio": 1030,
 *     "cs-gpio-config": -1,
 *     "brightness": 1000
 * }
 */

enum {
	PT6315_MODE		= 0x07,
	PT6315_AUTO		= 0x40,
	PT6315_OFF		= 0x80,
	PT6315_ON		= 0x88,
	PT6315_ADDR		= 0xc0,
};

struct segdisp_pt6315_vfd11_pdata_t {
	struct gpiodesc_t * dat;
	struct gpiodesc_t * clk;
	struct gpiodesc_t * cs;
	int brightness;
	int xpos;
	uint16_t digits[11];
};

static void pt6315_select(struct segdisp_pt6315_vfd11_pdata_t * pdat)
{
	gpiod_set_value(pdat->cs, 0);
}

static void pt6315_deselect(struct segdisp_pt6315_vfd11_pdata_t * pdat)
{
	gpiod_set_value(pdat->cs, 1);
	udelay(1);
}

static void pt6315_write(struct segdisp_pt6315_vfd11_pdata_t * pdat, uint8_t data)
{
	for(int i = 0; i < 8; i++, data >>= 1)
	{
		gpiod_set_value(pdat->clk, 0);
		gpiod_set_value(pdat->dat, data & 1);
		udelay(1);
		gpiod_set_value(pdat->clk, 1);
		udelay(1);
	}
}

static void segdisp_pt6315_vfd11_cursor(struct segdisp_t * seg, int x, int y)
{
	struct segdisp_pt6315_vfd11_pdata_t * pdat = seg->priv;

	if((x >= 0) && (x < 11))
		pdat->xpos = x;
}

static void segdisp_pt6315_vfd11_putch(struct segdisp_t * seg, char c)
{
	static const uint8_t segments[] = {
		8, 7, 6, 4, 3, 1, 2, 5, 0,
	};
	struct segdisp_pt6315_vfd11_pdata_t * pdat = seg->priv;
	uint16_t val = 0;
	uint8_t bits;

	if((c == '\r') || (c == '\n'))
	{
		pdat->xpos = 0;
		return;
	}
	if((c == '.') || (c == ','))
	{
		val = 1 << segments[(c == '.') ? 7 : 8];
		if(pdat->xpos > 0)
			pdat->digits[pdat->xpos - 1] |= val;
		else
			pdat->digits[pdat->xpos++] = val;
		return;
	}
	if(pdat->xpos >= 11)
		return;
	switch(c)
	{
	case '0':
		bits = 0x3f;
		break;
	case '1':
		bits = 0x06;
		break;
	case '2':
		bits = 0x5b;
		break;
	case '3':
		bits = 0x4f;
		break;
	case '4':
		bits = 0x66;
		break;
	case '5':
		bits = 0x6d;
		break;
	case '6':
		bits = 0x7d;
		break;
	case '7':
		bits = 0x07;
		break;
	case '8':
		bits = 0x7f;
		break;
	case '9':
		bits = 0x6f;
		break;
	case '-':
		bits = 0x40;
		break;
	case 'E':
	case 'e':
		bits = 0x79;
		break;
	case 'H':
	case 'h':
		bits = 0x76;
		break;
	case 'L':
	case 'l':
		bits = 0x38;
		break;
	case 'P':
	case 'p':
		bits = 0x73;
		break;
	default:
		bits = 0;
		break;
	}
	for(int i = 0; i < 7; i++)
	{
		if(bits & (1 << i))
			val |= 1 << segments[i];
	}
	pdat->digits[pdat->xpos++] = val;
}

static void segdisp_pt6315_vfd11_set(struct segdisp_t * seg, const char * name)
{
}

static void segdisp_pt6315_vfd11_unset(struct segdisp_t * seg, const char * name)
{
}

static void segdisp_pt6315_vfd11_clear(struct segdisp_t * seg)
{
	struct segdisp_pt6315_vfd11_pdata_t * pdat = seg->priv;

	xos_memset(pdat->digits, 0, sizeof(pdat->digits));
	pdat->xpos = 0;
}

static void segdisp_pt6315_vfd11_refresh(struct segdisp_t * seg)
{
	struct segdisp_pt6315_vfd11_pdata_t * pdat = seg->priv;

	pt6315_select(pdat);
	pt6315_write(pdat, PT6315_ADDR);
	for(int i = 0; i < 11; i++)
	{
		uint16_t val = pdat->digits[i];
		pt6315_write(pdat, (val >> 0) & 0xff);
		pt6315_write(pdat, (val >> 8) & 0xff);
		pt6315_write(pdat, 0);
	}
	pt6315_deselect(pdat);
}

static void segdisp_pt6315_vfd11_setbl(struct segdisp_t * seg, int brightness)
{
	struct segdisp_pt6315_vfd11_pdata_t * pdat = seg->priv;

	if(pdat->brightness != brightness)
	{
		pdat->brightness = brightness;
		pt6315_select(pdat);
		if(pdat->brightness > 0)
			pt6315_write(pdat, PT6315_ON | ((brightness - 1) * 8 / 1000));
		else
			pt6315_write(pdat, PT6315_OFF);
		pt6315_deselect(pdat);
	}
}

static int segdisp_pt6315_vfd11_getbl(struct segdisp_t * seg)
{
	struct segdisp_pt6315_vfd11_pdata_t * pdat = seg->priv;

	return pdat->brightness;
}

static int segdisp_pt6315_vfd11_ioctl(struct segdisp_t * seg, const char * cmd, void * arg)
{
	return -1;
}

static struct device_t * segdisp_pt6315_vfd11_probe(struct driver_t * drv, struct dtnode_t * n)
{
	struct segdisp_pt6315_vfd11_pdata_t * pdat;
	struct segdisp_t * seg;
	struct device_t * dev;
	int dat = dt_read_int(n, "dat-gpio", -1);
	int clk = dt_read_int(n, "clk-gpio", -1);
	int cs = dt_read_int(n, "cs-gpio", -1);
	int cfg;

	if(!gpio_is_valid(dat) || !gpio_is_valid(clk) || !gpio_is_valid(cs))
		return NULL;

	pdat = xos_mem_malloc(sizeof(struct segdisp_pt6315_vfd11_pdata_t));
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
	seg->cursor = segdisp_pt6315_vfd11_cursor;
	seg->putch = segdisp_pt6315_vfd11_putch;
	seg->putstr = NULL;
	seg->set = segdisp_pt6315_vfd11_set;
	seg->unset = segdisp_pt6315_vfd11_unset;
	seg->clear = segdisp_pt6315_vfd11_clear;
	seg->refresh = segdisp_pt6315_vfd11_refresh;
	seg->setbl = segdisp_pt6315_vfd11_setbl;
	seg->getbl = segdisp_pt6315_vfd11_getbl;
	seg->ioctl = segdisp_pt6315_vfd11_ioctl;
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
		gpiod_set_value(pdat->cs, 1);
	}
	pt6315_select(pdat);
	pt6315_write(pdat, PT6315_OFF);
	pt6315_deselect(pdat);
	pt6315_select(pdat);
	pt6315_write(pdat, PT6315_MODE);
	pt6315_deselect(pdat);
	pt6315_select(pdat);
	pt6315_write(pdat, PT6315_AUTO);
	pt6315_deselect(pdat);
	segdisp_pt6315_vfd11_clear(seg);
	segdisp_pt6315_vfd11_refresh(seg);
	segdisp_pt6315_vfd11_setbl(seg, XCLAMP(dt_read_int(n, "brightness", 1000), 0, 1000));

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

static void segdisp_pt6315_vfd11_remove(struct device_t * dev)
{
	struct segdisp_t * seg = dev->priv;
	struct segdisp_pt6315_vfd11_pdata_t * pdat = (struct segdisp_pt6315_vfd11_pdata_t *)seg->priv;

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

static void segdisp_pt6315_vfd11_suspend(struct device_t * dev)
{
}

static void segdisp_pt6315_vfd11_resume(struct device_t * dev)
{
}

static struct driver_t segdisp_pt6315_vfd11 = {
	.name		= "segdisp-pt6315-vfd11",
	.probe		= segdisp_pt6315_vfd11_probe,
	.remove		= segdisp_pt6315_vfd11_remove,
	.suspend	= segdisp_pt6315_vfd11_suspend,
	.resume		= segdisp_pt6315_vfd11_resume,
};

static void segdisp_pt6315_vfd11_driver_init(void)
{
	register_driver(&segdisp_pt6315_vfd11);
}

static void segdisp_pt6315_vfd11_driver_exit(void)
{
	unregister_driver(&segdisp_pt6315_vfd11);
}

driver_initcall(segdisp_pt6315_vfd11_driver_init);
driver_exitcall(segdisp_pt6315_vfd11_driver_exit);
