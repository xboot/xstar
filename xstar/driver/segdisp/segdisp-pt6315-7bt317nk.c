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
 * PT6315 driver for the Futaba 7-BT-317NK vacuum fluorescent display.
 *
 * In 7-grid mode (0x03), grids G0-G5 drive six alphanumeric characters,
 * two colons and a decimal point. Grid G6 drives the left dot pattern
 * and the REC, clock, 3D and Wi-Fi icons.
 *
 * Example device tree node:
 * "segdisp-pt6315-7bt317nk:0": {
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
	PT6315_MODE		= 0x03,
	PT6315_AUTO		= 0x40,
	PT6315_OFF		= 0x80,
	PT6315_ON		= 0x88,
	PT6315_ADDR		= 0xc0,
};

struct segdisp_pt6315_7bt317nk_pdata_t {
	struct gpiodesc_t * dat;
	struct gpiodesc_t * clk;
	struct gpiodesc_t * cs;
	int brightness;
	int xpos;
	uint32_t digits[7];
};

static void pt6315_select(struct segdisp_pt6315_7bt317nk_pdata_t * pdat)
{
	gpiod_set_value(pdat->cs, 0);
}

static void pt6315_deselect(struct segdisp_pt6315_7bt317nk_pdata_t * pdat)
{
	gpiod_set_value(pdat->cs, 1);
	udelay(1);
}

static void pt6315_write(struct segdisp_pt6315_7bt317nk_pdata_t * pdat, uint8_t data)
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

static void segdisp_pt6315_7bt317nk_cursor(struct segdisp_t * seg, int x, int y)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

	if((x >= 0) && (x < 6))
		pdat->xpos = x;
}

static uint32_t pt6315_glyph(char c)
{
	static const uint32_t glyphs[128] = {
		['0'] = 0xf8a8f,
		['1'] = 0xf2222,
		['2'] = 0xf0f87,
		['3'] = 0xf8787,
		['4'] = 0x8878d,
		['5'] = 0xf870f,
		['6'] = 0xf8f0f,
		['7'] = 0x42647,
		['8'] = 0xf8f8f,
		['9'] = 0xf878f,
		['A'] = 0x98f8f,
		['B'] = 0xf9796,
		['C'] = 0xf080f,
		['D'] = 0xf9096,
		['E'] = 0xf0f0f,
		['F'] = 0x10f0f,
		['G'] = 0xf8e0f,
		['H'] = 0x98f8d,
		['I'] = 0xf2227,
		['J'] = 0xf8884,
		['K'] = 0x14b49,
		['L'] = 0xf0809,
		['M'] = 0x98add,
		['N'] = 0x9ca9d,
		['O'] = 0xf888f,
		['P'] = 0x10f8f,
		['Q'] = 0xfc88f,
		['R'] = 0x14f8f,
		['S'] = 0x7870e,
		['T'] = 0x42227,
		['U'] = 0xf888d,
		['V'] = 0x01a49,
		['W'] = 0x9da8d,
		['X'] = 0x05250,
		['Y'] = 0x42250,
		['Z'] = 0xf1247,
		['!'] = 0x40222,
		['"'] = 0x00088,
		['#'] = 0x65752,
		['$'] = 0xfa72f,
		['%'] = 0x81241,
		['&'] = 0xf4b1b,
		['\''] = 0x00040,
		['('] = 0x04340,
		[')'] = 0x01610,
		['*'] = 0x07770,
		['+'] = 0x02720,
		['-'] = 0x00700,
		['/'] = 0x01240,
		[';'] = 0x01220,
		['<'] = 0x04240,
		['='] = 0xf0700,
		['>'] = 0x01210,
		['?'] = 0x40687,
		['@'] = 0xf0eaf,
		['['] = 0x7080b,
		['\\'] = 0x04210,
		[']'] = 0xe8086,
		['^'] = 0x00050,
		['_'] = 0xf0000,
		['`'] = 0x00010,
		['{'] = 0x62322,
		['|'] = 0x42220,
		['}'] = 0x62622,
		['~'] = 0x01340,
	};
	if((c >= 'a') && (c <= 'z'))
		c -= 'a' - 'A';
	return ((unsigned char)c < ARRAY_SIZE(glyphs)) ? glyphs[(unsigned char)c] : 0;
}

static void segdisp_pt6315_7bt317nk_putch(struct segdisp_t * seg, char c)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

	switch(c)
	{
	case '\r':
	case '\n':
		pdat->xpos = 0;
		break;
	case ':':
		if((pdat->xpos == 2) || (pdat->xpos == 4))
			pdat->digits[pdat->xpos - 1] |= 1 << 20;
		break;
	case '.':
	case ',':
		pdat->digits[4] |= 1 << 20;
		break;
	default:
		if(pdat->xpos < 6)
		{
			uint32_t dot = (pdat->xpos == 4) ? (pdat->digits[4] & (1 << 20)) : 0;
			if(pdat->xpos == 3)
				pdat->digits[4] &= ~(1 << 20);
			pdat->digits[pdat->xpos++] = pt6315_glyph(c) | dot;
		}
		break;
	}
}

static uint32_t pt6315_icon_mask(const char * name)
{
	static const struct {
		const char * name;
		uint32_t mask;
	} icons[] = {
		{ "pause", 0x00d8 },
		{ "eject", 0x01e0 },
		{ "alert", 0x0120 },
		{ "face",  0x0006 },
		{ "wink",  0x0004 },
		{ "rec",   0x0200 },
		{ "clock", 0x0400 },
		{ "3d",    0x0800 },
		{ "wifi",  0x1000 },
	};
	for(int i = 0; i < ARRAY_SIZE(icons); i++)
	{
		if(xos_strcasecmp(name, icons[i].name) == 0)
			return icons[i].mask;
	}
	return 0;
}

static void segdisp_pt6315_7bt317nk_set(struct segdisp_t * seg, const char * name)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;
	uint32_t mask = pt6315_icon_mask(name);

	if(mask & 0x01ff)
		pdat->digits[6] = (pdat->digits[6] & ~0x01ff) | mask;
	else
		pdat->digits[6] |= mask;
}

static void segdisp_pt6315_7bt317nk_unset(struct segdisp_t * seg, const char * name)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;
	uint32_t mask = pt6315_icon_mask(name);

	if(mask & 0x01ff)
		pdat->digits[6] &= ~0x01ff;
	else
		pdat->digits[6] &= ~mask;
}

static void segdisp_pt6315_7bt317nk_clear(struct segdisp_t * seg)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

	xos_memset(pdat->digits, 0, sizeof(pdat->digits));
	pdat->xpos = 0;
}

static void segdisp_pt6315_7bt317nk_refresh(struct segdisp_t * seg)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

	pt6315_select(pdat);
	pt6315_write(pdat, PT6315_ADDR);
	for(int i = 0; i < 7; i++)
	{
		uint32_t val = pdat->digits[i];
		pt6315_write(pdat, (val >>  0) & 0xff);
		pt6315_write(pdat, (val >>  8) & 0xff);
		pt6315_write(pdat, (val >> 16) & 0xff);
	}
	pt6315_deselect(pdat);
}

static void segdisp_pt6315_7bt317nk_setbl(struct segdisp_t * seg, int brightness)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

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

static int segdisp_pt6315_7bt317nk_getbl(struct segdisp_t * seg)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

	return pdat->brightness;
}

static int segdisp_pt6315_7bt317nk_ioctl(struct segdisp_t * seg, const char * cmd, void * arg)
{
	return -1;
}

static struct device_t * segdisp_pt6315_7bt317nk_probe(struct driver_t * drv, struct dtnode_t * n)
{
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat;
	struct segdisp_t * seg;
	struct device_t * dev;
	int dat = dt_read_int(n, "dat-gpio", -1);
	int clk = dt_read_int(n, "clk-gpio", -1);
	int cs = dt_read_int(n, "cs-gpio", -1);
	int cfg;

	if(!gpio_is_valid(dat) || !gpio_is_valid(clk) || !gpio_is_valid(cs))
		return NULL;

	pdat = xos_mem_malloc(sizeof(struct segdisp_pt6315_7bt317nk_pdata_t));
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
	seg->cursor = segdisp_pt6315_7bt317nk_cursor;
	seg->putch = segdisp_pt6315_7bt317nk_putch;
	seg->putstr = NULL;
	seg->set = segdisp_pt6315_7bt317nk_set;
	seg->unset = segdisp_pt6315_7bt317nk_unset;
	seg->clear = segdisp_pt6315_7bt317nk_clear;
	seg->refresh = segdisp_pt6315_7bt317nk_refresh;
	seg->setbl = segdisp_pt6315_7bt317nk_setbl;
	seg->getbl = segdisp_pt6315_7bt317nk_getbl;
	seg->ioctl = segdisp_pt6315_7bt317nk_ioctl;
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
	segdisp_pt6315_7bt317nk_clear(seg);
	segdisp_pt6315_7bt317nk_refresh(seg);
	segdisp_pt6315_7bt317nk_setbl(seg, XCLAMP(dt_read_int(n, "brightness", 1000), 0, 1000));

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

static void segdisp_pt6315_7bt317nk_remove(struct device_t * dev)
{
	struct segdisp_t * seg = dev->priv;
	struct segdisp_pt6315_7bt317nk_pdata_t * pdat = seg->priv;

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

static void segdisp_pt6315_7bt317nk_suspend(struct device_t * dev)
{
}

static void segdisp_pt6315_7bt317nk_resume(struct device_t * dev)
{
}

static struct driver_t segdisp_pt6315_7bt317nk = {
	.name		= "segdisp-pt6315-7bt317nk",
	.probe		= segdisp_pt6315_7bt317nk_probe,
	.remove		= segdisp_pt6315_7bt317nk_remove,
	.suspend	= segdisp_pt6315_7bt317nk_suspend,
	.resume		= segdisp_pt6315_7bt317nk_resume,
};

static void segdisp_pt6315_7bt317nk_driver_init(void)
{
	register_driver(&segdisp_pt6315_7bt317nk);
}

static void segdisp_pt6315_7bt317nk_driver_exit(void)
{
	unregister_driver(&segdisp_pt6315_7bt317nk);
}

driver_initcall(segdisp_pt6315_7bt317nk_driver_init);
driver_exitcall(segdisp_pt6315_7bt317nk_driver_exit);
