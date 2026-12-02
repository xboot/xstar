#ifndef __XSTAR_LIBX_PNGD_H__
#define __XSTAR_LIBX_PNGD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <xstarcfg.h>

int pngd_info(const void * buf, int len, int * width, int * height);
int pngd_decode(const void * buf, int len, void * pixels, int stride);

#ifdef __cplusplus
}
#endif

#endif /* __XSTAR_LIBX_PNGD_H__ */
