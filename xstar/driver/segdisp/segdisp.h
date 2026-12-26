#ifndef __XSTAR_DRIVER_SEGDISP_H__
#define __XSTAR_DRIVER_SEGDISP_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <xos/xos.h>
#include <driver/device.h>
#include <driver/driver.h>

struct segdisp_t {
	char * name;

	void (*cursor)(struct segdisp_t * seg, int x, int y);
	void (*putch)(struct segdisp_t * seg, char c);
	void (*putstr)(struct segdisp_t * seg, const char * s);
	void (*set)(struct segdisp_t * seg, const char * name);
	void (*unset)(struct segdisp_t * seg, const char * name);
	void (*clear)(struct segdisp_t * seg);
	void (*refresh)(struct segdisp_t * seg);
	void (*setbl)(struct segdisp_t * seg, int brightness);
	int (*getbl)(struct segdisp_t * seg);
	int (*ioctl)(struct segdisp_t * seg, const char * cmd, void * arg);
	void * priv;
};

struct segdisp_t * search_segdisp(const char * name);
struct segdisp_t * search_first_segdisp(void);
struct device_t * register_segdisp(struct segdisp_t * seg, struct driver_t * drv);
void unregister_segdisp(struct segdisp_t * seg);

void segdisp_cursor(struct segdisp_t * seg, int x, int y);
void segdisp_putch(struct segdisp_t * seg, char c);
void segdisp_putstr(struct segdisp_t * seg, const char * s);
void segdisp_set(struct segdisp_t * seg, const char * name);
void segdisp_unset(struct segdisp_t * seg, const char * name);
void segdisp_clear(struct segdisp_t * seg);
void segdisp_refresh(struct segdisp_t * seg);
void segdisp_set_backlight(struct segdisp_t * seg, int brightness);
int segdisp_get_backlight(struct segdisp_t * seg);
int segdisp_ioctl(struct segdisp_t * seg, const char * cmd, void * arg);

#ifdef __cplusplus
}
#endif

#endif /* __XSTAR_DRIVER_SEGDISP_H__ */
