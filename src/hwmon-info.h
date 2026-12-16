#ifndef _GSM_HWMON_INFO_H_
#define _GSM_HWMON_INFO_H_

#include <glib.h>

typedef enum
{
  HWMON_SENSOR_CPU,
  HWMON_SENSOR_GPU,
  HWMON_SENSOR_MEMORY,
  HWMON_SENSOR_NETWORK,
  HWMON_SENSOR_DISK
} HwmonSensor;

/* Reads one real temperature in degrees Celsius. Returns FALSE when the
 * requested sensor is absent or has no plausible reading, so callers can hide
 * their label instead of showing a fake value. */
gboolean hwmon_read_temperature (HwmonSensor sensor,
                                 gdouble    *celsius);

/* Returns TRUE when the requested sensor exists and has a plausible reading. */
gboolean hwmon_sensor_available (HwmonSensor sensor);

#endif /* _GSM_HWMON_INFO_H_ */
