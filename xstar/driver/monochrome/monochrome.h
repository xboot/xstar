#ifndef __XSTAR_DRIVER_MONOCHROME_H__
#define __XSTAR_DRIVER_MONOCHROME_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <xos/xos.h>
#include <driver/device.h>
#include <driver/driver.h>

enum monochrome_color_t {
	MONOCHROME_COLOR_DARK	= 0,
	MONOCHROME_COLOR_LIGHT	= 1,
};

struct monochrome_t {
	/* Device name */
	char * name;

	/* Display resolution in pixels */
	int width, height;

	/* Physical display size in millimeters */
	int pwidth, pheight;

	/* Set backlight brightness in the range [0, 1000] */
	void (*setbl)(struct monochrome_t * mono, int brightness);

	/* Get backlight brightness in the range [0, 1000] */
	int (*getbl)(struct monochrome_t * mono);

	/* Set the state of a single pixel */
	void (*setpixel)(struct monochrome_t * mono, unsigned int x, unsigned int y, enum monochrome_color_t c);

	/* Blit a packed 1bpp bitmap into a display region */
	void (*blit)(struct monochrome_t * mono, unsigned char * buf, unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int stride);

	/* Clear the entire display */
	void (*clear)(struct monochrome_t * mono, enum monochrome_color_t c);

	/* Refresh the specified display region */
	void (*refresh)(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, unsigned int h);

	/* Perform a device-specific control operation */
	int (*ioctl)(struct monochrome_t * mono, const char * cmd, void * arg);

	/* Private driver data */
	void * priv;
};

static inline int monochrome_get_width(struct monochrome_t * mono)
{
	return mono->width;
}

static inline int monochrome_get_height(struct monochrome_t * mono)
{
	return mono->height;
}

static inline int monochrome_get_pwidth(struct monochrome_t * mono)
{
	return mono->pwidth;
}

static inline int monochrome_get_pheight(struct monochrome_t * mono)
{
	return mono->pheight;
}

static inline int monochrome_get_dpi(struct monochrome_t * mono)
{
	if((mono->pwidth > 0) && (mono->pheight > 0))
	{
		float p = mono->width * mono->width + mono->height * mono->height;
		float m = mono->pwidth * mono->pwidth + mono->pheight * mono->pheight;
		return (int)(25.4f * sqrtf(p / m));
	}
	return 0;
}

static inline void monochrome_setpixel(struct monochrome_t * mono, unsigned int x, unsigned int y, enum monochrome_color_t c)
{
	mono->setpixel(mono, x, y, c);
}

static inline void monochrome_blit(struct monochrome_t * mono, unsigned char * buf, unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int stride)
{
	mono->blit(mono, buf, x, y, w, h, stride);
}

static inline void monochrome_clear(struct monochrome_t * mono, enum monochrome_color_t c)
{
	mono->clear(mono, c);
}

static inline void monochrome_refresh(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, unsigned int h)
{
	mono->refresh(mono, x, y, w, h);
}

struct monochrome_t * search_monochrome(const char * name);
struct monochrome_t * search_first_monochrome(void);
struct device_t * register_monochrome(struct monochrome_t * mono, struct driver_t * drv);
void unregister_monochrome(struct monochrome_t * mono);

void monochrome_set_backlight(struct monochrome_t * mono, int brightness);
int monochrome_get_backlight(struct monochrome_t * mono);
int monochrome_ioctl(struct monochrome_t * mono, const char * cmd, void * arg);

void monochrome_hline(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, enum monochrome_color_t c);
void monochrome_vline(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int h, enum monochrome_color_t c);
void monochrome_rectangle(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int thickness, enum monochrome_color_t c);
void monochrome_xbitmap(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int width, unsigned int height, unsigned char * pixels, enum monochrome_color_t c);
void monochrome_text(struct monochrome_t * mono, unsigned int x, unsigned int y, unsigned int wrap, const char * family, enum font_style_t style, unsigned int size, enum monochrome_color_t c, const char * fmt, ...);
void monochrome_icon(struct monochrome_t * mono, unsigned int x, unsigned int y, const char * family, unsigned int size, uint32_t code, enum monochrome_color_t c);

#ifdef __cplusplus
}
#endif

#endif /* __XSTAR_DRIVER_MONOCHROME_H__ */
