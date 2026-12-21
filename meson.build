project('gedit-c-exttools', 'c')

gedit_dep = dependency('gedit')
# peas_dep = dependency('libpeas-1.0')
peas_dep = dependency('libpeas-2')
amtk_dep = dependency('libgedit-amtk-5')
peas_gtk_dep = dependency('libpeas-gtk-1.0')

plugin_dir = join_paths(get_option('prefix'), 'share/gedit/plugins')

shared_module('exttools',
  'exttools.c',
  dependencies: [gedit_dep, peas_dep, amtk_dep, peas_gtk_dep],
  install: true,
  install_dir: plugin_dir
)

install_data('exttools.plugin', install_dir: plugin_dir)

