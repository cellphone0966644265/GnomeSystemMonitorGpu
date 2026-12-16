#include <config.h>

#include <dirent.h>
#include <stdlib.h>

#include <glib.h>
#include <glib/gstdio.h>

#include "hwmon-info.h"

static char *
read_trimmed_file (const gchar *path)
{
  gchar *content = NULL;

  if (!g_file_get_contents (path, &content, NULL, NULL))
    return NULL;

  g_strstrip (content);
  return content;
}

static gboolean
read_millidegrees (const gchar *path,
                   gint64      *out)
{
  gchar *content = read_trimmed_file (path);
  gchar *end = NULL;
  gint64 value;

  if (!content || !*content)
    {
      g_free (content);
      return FALSE;
    }

  value = g_ascii_strtoll (content, &end, 10);

  if (end == NULL || *end != '\0')
    {
      g_free (content);
      return FALSE;
    }

  g_free (content);

  /* Hide unplugged/uninitialised sensors instead of showing a fake zero. */
  if (value <= 0 || value > 250000)
    return FALSE;

  *out = value;
  return TRUE;
}

static gboolean
is_temp_input_name (const gchar *name)
{
  const gsize prefix = 4;  /* "temp" */
  const gsize suffix = 6;  /* "_input" */

  if (!g_str_has_prefix (name, "temp") || !g_str_has_suffix (name, "_input"))
    return FALSE;

  if (strlen (name) <= prefix + suffix)
    return FALSE;

  for (const gchar *p = name + prefix; p < name + strlen (name) - suffix; ++p)
    {
      if (!g_ascii_isdigit (*p))
        return FALSE;
    }

  return TRUE;
}

static gint
label_score (HwmonSensor  sensor,
             const gchar *label)
{
  gchar *lower;
  gint score = 0;

  if (!label || !*label)
    return 1;

  lower = g_ascii_strdown (label, -1);

  switch (sensor)
    {
      case HWMON_SENSOR_CPU:
        if (strstr (lower, "tctl"))
          score = 3;
        else if (strstr (lower, "tdie"))
          score = 2;
        break;

      case HWMON_SENSOR_GPU:
        if (strstr (lower, "edge"))
          score = 3;
        else if (strstr (lower, "junction"))
          score = 2;
        else if (strstr (lower, "mem"))
          score = 1;
        break;

      case HWMON_SENSOR_DISK:
        if (strstr (lower, "composite"))
          score = 3;
        else if (strstr (lower, "sensor 1"))
          score = 2;
        break;

      case HWMON_SENSOR_MEMORY:
        if (strstr (lower, "spd"))
          score = 3;
        else if (strstr (lower, "dimm"))
          score = 2;
        break;

      case HWMON_SENSOR_NETWORK:
        if (strstr (lower, "phy"))
          score = 2;
        break;
    }

  g_free (lower);
  return score;
}

static gboolean
read_best_temperature_in_hwmon (const gchar *hwmon_path,
                                HwmonSensor  sensor,
                                gdouble     *celsius)
{
  GDir *dir;
  const gchar *name;
  gboolean found = FALSE;
  gint best_score = -1;
  gint64 best_value = 0;

  dir = g_dir_open (hwmon_path, 0, NULL);
  if (!dir)
    return FALSE;

  while ((name = g_dir_read_name (dir)) != NULL)
    {
      gchar *input_path;
      gchar *label_base;
      gchar *label_name;
      gchar *label_path;
      gchar *label;
      gint64 value;
      gint score;

      if (!is_temp_input_name (name))
        continue;

      input_path = g_build_filename (hwmon_path, name, NULL);
      if (!read_millidegrees (input_path, &value))
        {
          g_free (input_path);
          continue;
        }

      label_base = g_strndup (name, strlen (name) - strlen ("_input"));
      label_name = g_strconcat (label_base, "_label", NULL);
      g_free (label_base);
      label_path = g_build_filename (hwmon_path, label_name, NULL);
      label = read_trimmed_file (label_path);
      score = label_score (sensor, label);

      if (score > best_score)
        {
          best_score = score;
          best_value = value;
          found = TRUE;
        }

      g_free (label);
      g_free (label_name);
      g_free (label_path);
      g_free (input_path);
    }

  g_dir_close (dir);

  if (found)
    *celsius = best_value / 1000.0;

  return found;
}

gboolean
hwmon_read_temperature (HwmonSensor  sensor,
                        gdouble     *celsius)
{
  const gchar *driver_name;
  GDir *dir;
  const gchar *name;

  if (!celsius)
    return FALSE;

  switch (sensor)
    {
      case HWMON_SENSOR_CPU:
        driver_name = "k10temp";
        break;
      case HWMON_SENSOR_GPU:
        driver_name = "amdgpu";
        break;
      case HWMON_SENSOR_DISK:
        driver_name = "nvme";
        break;
      case HWMON_SENSOR_MEMORY:
        driver_name = "spd5118"; /* common DDR5 SPD hub temp; fallback scan below */
        break;
      case HWMON_SENSOR_NETWORK:
        driver_name = NULL; /* matched by name pattern below */
        break;
      default:
        return FALSE;
    }

  dir = g_dir_open ("/sys/class/hwmon", 0, NULL);
  if (!dir)
    return FALSE;

  while ((name = g_dir_read_name (dir)) != NULL)
    {
      gchar *hwmon_path;
      gchar *name_path;
      gchar *detected;
      gboolean matched;

      if (!g_str_has_prefix (name, "hwmon"))
        continue;

      hwmon_path = g_build_filename ("/sys/class/hwmon", name, NULL);
      name_path = g_build_filename (hwmon_path, "name", NULL);
      detected = read_trimmed_file (name_path);
      matched = FALSE;
      if (detected)
        {
          if (sensor == HWMON_SENSOR_NETWORK)
            matched = g_str_has_prefix (detected, "mt792") || g_str_has_suffix (detected, "_phy0") || g_str_has_prefix (detected, "iwlwifi");
          else if (sensor == HWMON_SENSOR_MEMORY)
            matched = g_str_has_prefix (detected, "spd") || g_str_has_prefix (detected, "ddr");
          else
            matched = (g_ascii_strcasecmp (detected, driver_name) == 0);
        }
      g_free (detected);
      g_free (name_path);

      if (matched && read_best_temperature_in_hwmon (hwmon_path, sensor, celsius))
        {
          g_free (hwmon_path);
          g_dir_close (dir);
          return TRUE;
        }

      g_free (hwmon_path);
    }

  g_dir_close (dir);
  return FALSE;
}
