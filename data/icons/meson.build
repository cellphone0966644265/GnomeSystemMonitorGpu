# Only install the icons that are unique to this mod.  Installing the whole
# hicolor tree would overwrite files owned by the original gnome-system-monitor
# package.
# The app icon uses the system icon name (gnome-system-monitor) so it
# replaces the original Ubuntu icon.
install_data(
  join_paths('public', 'hicolor', 'scalable', 'apps', 'gnome-system-monitor.svg'),
  install_dir: join_paths(datadir, 'icons', 'hicolor', 'scalable', 'apps')
)

install_data(
  join_paths('public', 'hicolor', 'symbolic', 'apps', 'gnome-system-monitor-symbolic.svg'),
  join_paths('public', 'hicolor', 'symbolic', 'apps', 'gnome-system-monitor-gpu-resources-symbolic.svg'),
  join_paths('public', 'hicolor', 'symbolic', 'apps', 'gnome-system-monitor-gpu-processes-symbolic.svg'),
  install_dir: join_paths(datadir, 'icons', 'hicolor', 'symbolic', 'apps')
)
