################################################################################
# Generate files

desktop_files = []

desktop_files += i18n.merge_file(
        input: configure_file(
                  input: 'org.gnome.SystemMonitorGpu.desktop.in.in',
                 output: '@0@.desktop.in'.format(app_id),
          configuration: dataconf,
        ),
       output: '@0@.desktop'.format(app_id),
         type: 'desktop',
       po_dir: '../po',
      install: true,
  install_dir: join_paths(get_option('datadir'), 'applications')
)

metainfo_file = i18n.merge_file(
  input : configure_file(
  configuration: dataconf,
  input : 'org.gnome.SystemMonitorGpu.metainfo.xml.in.in',
  output: '@0@.metainfo.xml.in'.format(app_id),
  ),
  output: '@0@.metainfo.xml'.format(app_id),
  po_dir: '../po',
  install: true,
  install_dir: join_paths(get_option('datadir'), 'metainfo'),
)

# Catalog copy for GNOME Software details lookup (local .deb, no distro repo catalog).
# The "details" action searches components/component/... (swcatalog roots), while a
# standalone metainfo file is exposed as a root component only. Providing a catalog
# entry (with origin) makes keyword/desktop-id lookup work for the details action.
custom_target('swcatalog',
  input: metainfo_file,
  output: '@0@.xml'.format(app_id),
  command: [
    'sh', '-c',
    '''appstreamcli convert --format=xml "$1" "$2.tmp" && sed 's|<components version="1.0">|<components version="1.0" origin="gnome-system-monitor-gpu">|' "$2.tmp" > "$2" && rm -f "$2.tmp"''',
    'sh', '@INPUT@', '@OUTPUT@'
  ],
  install: true,
  install_dir: join_paths(get_option('datadir'), 'swcatalog', 'xml'),
)

i18n.merge_file(
  input : configure_file(
  configuration: dataconf,
  input : 'org.gnome.gnome-system-monitor-gpu.policy.in.in',
  output: 'org.gnome.gnome-system-monitor-gpu.policy.in'
  ),
  output: 'org.gnome.gnome-system-monitor-gpu.policy',
  po_dir: '../po',
  data_dirs: '../po',
  install: true,
  install_dir: join_paths(get_option('datadir'), 'polkit-1', 'actions'),
)


################################################################################
# Tests

appstreamcli = find_program('appstreamcli', required: false)
if appstreamcli.found()
  test('validate_metainfo',
    appstreamcli,
    args: [ 'validate', '--no-net', '--explain', metainfo_file ],
  )
endif

desktop_validate = find_program('desktop-file-validate', required: false)
if desktop_validate.found()
  test('validate_desktop',
    desktop_validate,
    args: [ desktop_files ],
  )
endif


subdir('icons')
