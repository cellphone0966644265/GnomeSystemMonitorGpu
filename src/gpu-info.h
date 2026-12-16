#ifndef _GSM_GPU_INFO_H_
#define _GSM_GPU_INFO_H_

#include <glib.h>

typedef struct _GpuInfo GpuInfo;

struct _GpuInfo
{
  gchar  *card_path;          /* /sys/class/drm/cardN/device */
  guint64 vram_total;
  guint64 vram_used;
  guint64 shared_vram_total;  /* GTT / visible VRAM */
  guint64 shared_vram_used;
  guint64 freq_mhz;           /* current sclk in MHz */
  guint64 freq_max_mhz;       /* highest advertised sclk in MHz */
  gboolean available;
};

GpuInfo *gpu_info_new (void);
void     gpu_info_free (GpuInfo *info);
gboolean gpu_info_update (GpuInfo *info);

#endif /* _GSM_GPU_INFO_H_ */
