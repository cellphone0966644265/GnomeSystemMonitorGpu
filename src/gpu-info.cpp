#include <config.h>

#include <dirent.h>
#include <string.h>
#include <glib.h>
#include <glib/gstdio.h>

#include "gpu-info.h"

static gboolean
read_u64_file (const gchar *path, guint64 *out)
{
  gchar *content = NULL;
  gsize length = 0;
  GError *error = NULL;

  if (!g_file_get_contents (path, &content, &length, &error))
    {
      g_clear_error (&error);
      return FALSE;
    }

  *out = g_ascii_strtoull (g_strstrip (content), NULL, 10);
  g_free (content);
  return TRUE;
}

static gboolean
is_amdgpu_card (const gchar *card_name)
{
  gchar *driver_path = g_build_filename ("/sys/class/drm", card_name, "device", "driver", NULL);
  gchar *link_target = g_file_read_link (driver_path, NULL);
  gboolean ok = FALSE;

  if (link_target)
    {
      gchar *base = g_path_get_basename (link_target);
      ok = (g_strcmp0 (base, "amdgpu") == 0);
      g_free (base);
    }

  g_free (link_target);
  g_free (driver_path);
  return ok;
}

static void
read_sclk_levels (const gchar *card_path,
                  guint64     *current_mhz,
                  guint64     *max_mhz)
{
  gchar *path = g_build_filename (card_path, "pp_dpm_sclk", NULL);
  gchar *content = NULL;

  if (g_file_get_contents (path, &content, NULL, NULL))
    {
      gchar **lines = g_strsplit (content, "\n", -1);

      for (guint i = 0; lines[i]; ++i)
        {
          const gchar *colon = strchr (lines[i], ':');
          const gchar *p = colon ? colon + 1 : lines[i];
          gchar *end = NULL;
          guint64 mhz;

          while (*p && g_ascii_isspace (*p))
            ++p;

          mhz = g_ascii_strtoull (p, &end, 10);
          if (end == p || mhz == 0)
            continue;

          /* pp_dpm_sclk lines look like "0: 800Mhz *". */
          if (mhz > *max_mhz)
            *max_mhz = mhz;
          if (strchr (lines[i], '*'))
            *current_mhz = mhz;
        }

      g_strfreev (lines);
      g_free (content);
    }

  g_free (path);
}

static void
read_hwmon_frequency (const gchar *card_path,
                      guint64     *current_mhz)
{
  gchar *hwmon_root = g_build_filename (card_path, "hwmon", NULL);
  GDir *dir = g_dir_open (hwmon_root, 0, NULL);

  if (dir)
    {
      const gchar *name;

      while ((name = g_dir_read_name (dir)) != NULL)
        {
          if (!g_str_has_prefix (name, "hwmon"))
            continue;

          gchar *card_hwmon = g_build_filename (hwmon_root, name, NULL);
          GDir *entries = g_dir_open (card_hwmon, 0, NULL);

          if (entries)
            {
              const gchar *entry;

              while ((entry = g_dir_read_name (entries)) != NULL)
                {
                  gchar *path;
                  guint64 hz = 0;

                  if (!g_str_has_prefix (entry, "freq") ||
                      !g_str_has_suffix (entry, "_input"))
                    continue;

                  path = g_build_filename (card_hwmon, entry, NULL);
                  if (read_u64_file (path, &hz) && hz > 0)
                    {
                      /* hwmon freq*_input is in Hz. */
                      *current_mhz = hz / 1000000;
                    }
                  g_free (path);

                  if (*current_mhz > 0)
                    break;
                }

              g_dir_close (entries);
            }

          g_free (card_hwmon);

          if (*current_mhz > 0)
            break;
        }

      g_dir_close (dir);
    }

  g_free (hwmon_root);
}

GpuInfo *
gpu_info_new (void)
{
  GpuInfo *info = g_new0 (GpuInfo, 1);
  GDir *dir = NULL;
  const gchar *name;

  /* Prefer the primary card exactly as requested; fall back to any amdgpu card. */
  const gchar *primary = "/sys/class/drm/card0/device";
  gchar *primary_total = g_build_filename (primary, "mem_info_vram_total", NULL);
  if (g_file_test (primary_total, G_FILE_TEST_EXISTS))
    {
      info->card_path = g_strdup (primary);
      info->available = TRUE;
    }
  g_free (primary_total);

  if (!info->available)
    {
      dir = g_dir_open ("/sys/class/drm", 0, NULL);
      if (dir)
        {
          while ((name = g_dir_read_name (dir)) != NULL)
            {
              /* Match card0, card1, ... but not card0-DP-1 */
              if (!g_str_has_prefix (name, "card"))
                continue;
              if (g_strrstr (name, "-") != NULL)
                continue;
              if (is_amdgpu_card (name))
                {
                  info->card_path = g_build_filename ("/sys/class/drm", name, "device", NULL);
                  info->available = TRUE;
                  break;
                }
            }
          g_dir_close (dir);
        }
    }

  return info;
}

void
gpu_info_free (GpuInfo *info)
{
  if (!info)
    return;
  g_free (info->card_path);
  g_free (info);
}

gboolean
gpu_info_update (GpuInfo *info)
{
  gchar *path;
  guint64 v;

  if (!info || !info->available || !info->card_path)
    return FALSE;

  info->vram_total = 0;
  info->vram_used = 0;
  info->shared_vram_total = 0;
  info->shared_vram_used = 0;
  info->freq_mhz = 0;
  info->freq_max_mhz = 0;

  path = g_build_filename (info->card_path, "mem_info_vram_total", NULL);
  if (read_u64_file (path, &v)) info->vram_total = v;
  g_free (path);

  path = g_build_filename (info->card_path, "mem_info_vram_used", NULL);
  if (read_u64_file (path, &v)) info->vram_used = v;
  g_free (path);

  /* Prefer GTT (system/shared VRAM as exposed by amdgpu). Fall back to visible VRAM. */
  path = g_build_filename (info->card_path, "mem_info_gtt_total", NULL);
  if (read_u64_file (path, &v)) info->shared_vram_total = v;
  g_free (path);

  path = g_build_filename (info->card_path, "mem_info_gtt_used", NULL);
  if (read_u64_file (path, &v)) info->shared_vram_used = v;
  g_free (path);

  if (info->shared_vram_total == 0)
    {
      path = g_build_filename (info->card_path, "mem_info_vis_vram_total", NULL);
      if (read_u64_file (path, &v)) info->shared_vram_total = v;
      g_free (path);

      path = g_build_filename (info->card_path, "mem_info_vis_vram_used", NULL);
      if (read_u64_file (path, &v)) info->shared_vram_used = v;
      g_free (path);
    }

  /* Current and maximum shader clock. pp_dpm_sclk is authoritative for the
   * active level; hwmon freq1_input is the fallback on other kernels. */
  read_sclk_levels (info->card_path, &info->freq_mhz, &info->freq_max_mhz);
  if (info->freq_mhz == 0)
    read_hwmon_frequency (info->card_path, &info->freq_mhz);

  if (info->freq_max_mhz > 0 && info->freq_mhz > info->freq_max_mhz)
    info->freq_max_mhz = info->freq_mhz;

  return (info->vram_total > 0 || info->shared_vram_total > 0 ||
          info->freq_mhz > 0);
}
