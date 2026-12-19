panels_list += cappletname
desktop = 'gnome-@0@-panel.desktop'.format(cappletname)

arrera_edition = get_option('arrera_edition')
is_education = (arrera_edition == 'education')

if is_education
  desktop_in = 'education/' + desktop + '.in'
  ui_sources = files('education/cc-dock-panel.blp')
  bp_source_root = join_paths(meson.current_source_dir(), 'education')
  c_sources = files('education/cc-dock-panel.c')
  gresource_xml = 'education/' + cappletname + '.gresource.xml'
  gresource_source_dirs = ['education', '.']
else
  desktop_in = desktop + '.in'
  ui_sources = files('cc-dock-panel.blp')
  bp_source_root = meson.current_source_dir()
  c_sources = files('cc-dock-panel.c')
  gresource_xml = cappletname + '.gresource.xml'
  gresource_source_dirs = ['.']
endif

i18n.merge_file(
  type: 'desktop',
  input: desktop_in,
  output: desktop,
  po_dir: po_dir,
  install: true,
  install_dir: control_center_desktopdir
)

ui_compiled = []
foreach ui_source : ui_sources
  ui_compiled += fs.name(fs.replace_suffix(ui_source, '.ui'))
endforeach

blueprints = custom_target(
  input: ui_sources,
  output: ui_compiled,
  command: [blueprint_compiler, 'batch-compile', '@OUTDIR@', bp_source_root, '@INPUT@']
)

# Code commun aux deux éditions
sources = c_sources + files('cc-dock-common.c', 'cc-dock-extensions.c')

sources += gnome.compile_resources(
  'cc-' + cappletname + '-resources',
  gresource_xml,
  c_name: 'cc_' + cappletname,
  source_dir: gresource_source_dirs,
  export: true,
  dependencies: blueprints,
)

cflags += [
  '-DDATADIR="@0@"'.format(control_center_datadir)
]

panels_libs += static_library(
  cappletname,
  sources: sources,
  include_directories: [ top_inc, common_inc, include_directories('.') ],
  dependencies: common_deps,
  c_args: cflags
)

subdir('icons')

