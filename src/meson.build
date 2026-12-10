math = cc.find_library('m', required: false)


libdex_opts = [
  'introspection=disabled',
]

gtk_dep              = dependency('gtk4')
libadwaita_dep       = dependency('libadwaita-1', version: '>= 1.8')
libdex_dep           = dependency('libdex-1', version: '>= 1.2.0', default_options: libdex_opts)
flatpak_dep          = dependency('flatpak', version: '>= 1.9')
appstream_dep        = dependency('appstream', version: '>= 1.0')
xmlb_dep             = dependency('xmlb', version: '>= 0.3.4')
yaml_dep             = dependency('yaml-0.1', version: '>= 0.2.5')
libsoup_dep          = dependency('libsoup-3.0', version: '>= 3.6.0')
json_glib_dep        = dependency('json-glib-1.0', version: '>= 1.10.0')
glycin_dep           = dependency('glycin-2', version: '>= 2.0')
glycin_gtk4_dep      = dependency('glycin-gtk4-2', version: '>= 2.0')
md4c_dep             = dependency('md4c', version: '>= 0.5.1')
libsystemd_dep       = dependency('libsystemd', version: '>= 245')


dl_worker_sources = [
  'shuk-env.c',
  'shuk-global-net.c',
  'dl-worker.c',
]

dl_worker_deps = [
  math,
  libdex_dep,
  libsoup_dep,
  json_glib_dep,
]

dl_worker_exe = executable(dl_worker_bin_name, dl_worker_sources,
  dependencies: dl_worker_deps,
       install: true,
)


daemon_sources = [
  'shuk-daemon.c',
  'search-index.c',
]

daemon_exe = executable(daemon_bin_name, daemon_sources,
  dependencies: [libsystemd_dep],
       install: true,
)


marshalers = gnome.genmarshal('shuk-marshalers',
  sources: 'shuk-marshalers.list',
  prefix: 'shuk_marshal',
  valist_marshallers: true,
)

shuk_sources = [
  'shuk-addons-dialog.c',
  'shuk-age-rating-dialog.c',
  'shuk-app-size-dialog.c',
  'shuk-app-tile.c',
  'shuk-application-map-factory.c',
  'shuk-application.c',
  'shuk-apps-page.c',
  'shuk-appstream-description-render.c',
  'shuk-article.c',
  'shuk-article-list-view.c',
  'shuk-article-tile.c',
  'shuk-aspect-picture.c',
  'shuk-async-texture.c',
  'shuk-backend.c',
  'shuk-banner-view.c',
  'shuk-category-tile.c',
  'shuk-comet-overlay.c',
  'shuk-content-provider.c',
  'shuk-context-tile.c',
  'shuk-curated-view.c',
  'shuk-data-graph.c',
  'shuk-decorated-screenshot.c',
  'shuk-detailed-app-tile.c',
  'shuk-developer-badge.c',
  'shuk-download-worker.c',
  'shuk-dynamic-list-view.c',
  'shuk-entry-cache-manager.c',
  'shuk-entry-group.c',
  'shuk-entry-inspector.c',
  'shuk-entry.c',
  'shuk-env.c',
  'shuk-error.c',
  'shuk-fading-clamp.c',
  'shuk-featured-carousel.c',
  'shuk-featured-carousel-view.c',
  'shuk-template-callbacks.c',
  'shuk-featured-tile.c',
  'shuk-flathub-category-section.c',
  'shuk-flathub-category.c',
  'shuk-flathub-category.c',
  'shuk-flathub-page.c',
  'shuk-flathub-state.c',
  'shuk-flatpak-entry.c',
  'shuk-flatpak-instance.c',
  'shuk-full-view.c',
  'shuk-global-net.c',
  'shuk-global-progress.c',
  'shuk-group-tile-css-watcher.c',
  'shuk-hardware-support-dialog.c',
  'shuk-inspector.c',
  'shuk-installed-page.c',
  'shuk-installed-tile.c',
  'shuk-io.c',
  'shuk-lazy-async-texture-model.c',
  'shuk-license-dialog.c',
  'shuk-list-tile.c',
  'shuk-newline-parser.c',
  'shuk-parser.c',
  'shuk-preferences-dialog.c',
  'shuk-progress-bar.c',
  'shuk-refresh-worker.c',
  'shuk-releases-list.c',
  'shuk-result.c',
  'shuk-rich-app-tile.c',
  'shuk-rounded-picture.c',
  'shuk-row-view.c',
  'search-index-write.c',
  'shuk-update-worker.c',
  'shuk-screenshot-page.c',
  'shuk-screenshot.c',
  'shuk-screenshots-carousel.c',
  'shuk-search-engine.c',
  'shuk-search-bar.c',
  'shuk-search-page.c',
  'shuk-section-view.c',
  'shuk-serializable.c',
  'shuk-share-list.c',
  'shuk-spdx.c',
  'shuk-stats-dialog.c',
  'shuk-tag-list.c',
  'shuk-themed-entry-group-rect.c',
  'shuk-transaction-entry-tracker.c',
  'shuk-transaction-manager.c',
  'shuk-transaction-view.c',
  'shuk-transaction.c',
  'shuk-update-dialog.c',
  'shuk-window.c',
  'shuk-world-map-parser.c',
  'shuk-world-map.c',
  'shuk-yaml-parser.c',
  'shuk-zoom.c',
  'main.c',
]

shuk_deps = [
  # Shuk GTK Extensions (bge); see ../bge/
  bge_dep,

  math,
  gtk_dep,
  libadwaita_dep,
  flatpak_dep,
  appstream_dep,
  xmlb_dep,
  yaml_dep,
  libsoup_dep,
  json_glib_dep,
  libdex_dep,
  glycin_dep,
  glycin_gtk4_dep,
  md4c_dep,
]

gen_gobject = find_program('./gen_gobject.sh')
gen_gobject_header = generator(
  gen_gobject,
  output: '@BASENAME@.h',
  arguments: ['--header', '@INPUT@', '@OUTPUT@'],
)
gen_gobject_code = generator(
  gen_gobject,
  output: '@BASENAME@.c',
  arguments: ['--code', '@INPUT@', '@OUTPUT@'],
)

gobject_specs = files(
  'shuk-backend-notification.txt',
  'shuk-backend-transaction-op-payload.txt',
  'shuk-backend-transaction-op-progress-payload.txt',
  'shuk-blocklist-condition-match-envvar.txt',
  'shuk-blocklist-condition-match-locale.txt',
  'shuk-blocklist-condition.txt',
  'shuk-blocklist.txt',
  'shuk-comet.txt',
  'shuk-country-data-point.txt',
  'shuk-country.txt',
  'shuk-curated-appids-info.txt',
  'shuk-curated-article.txt',
  'shuk-curated-articles-info.txt',
  'shuk-curated-banner.txt',
  'shuk-curated-featured-carousel.txt',
  'shuk-curated-image-info.txt',
  'shuk-curated-markdown-info.txt',
  'shuk-curated-row.txt',
  'shuk-curated-section.txt',
  'shuk-data-point.txt',
  'shuk-hash-table-object.txt',
  'shuk-hook-dialog-option.txt',
  'shuk-hook-dialog.txt',
  'shuk-hook.txt',
  'shuk-issue.txt',
  'shuk-main-config.txt',
  'shuk-release.txt',
  'shuk-root-blocklist.txt',
  'shuk-root-curated-config.txt',
  'shuk-search-result.txt',
  'shuk-state-info.txt',
  'shuk-transaction-task.txt',
  'shuk-url.txt',
  'shuk-verification-status.txt',
)

gen_gobject_srcs = []
foreach f : gobject_specs
  header = gen_gobject_header.process(f)
  code = gen_gobject_code.process(f)
  gen_gobject_srcs += [header, code]
endforeach

generated_gobjects = declare_dependency(
  sources: gen_gobject_srcs,
)
shuk_deps += [ generated_gobjects ]

blueprints = custom_target('blueprints',
  input: files(
    'shuk-addons-dialog.blp',
    'shuk-age-rating-dialog.blp',
    'shuk-app-size-dialog.blp',
    'shuk-app-tile.blp',
    'shuk-apps-page.blp',
    'shuk-appstream-description-render.blp',
    'shuk-article.blp',
    'shuk-article-tile.blp',
    'shuk-banner-view.blp',
    'shuk-category-tile.blp',
    'shuk-context-tile.blp',
    'shuk-curated-view.blp',
    'shuk-decorated-screenshot.blp',
    'shuk-detailed-app-tile.blp',
    'shuk-developer-badge.blp',
    'shuk-entry-inspector.blp',
    'shuk-featured-carousel.blp',
    'shuk-featured-tile.blp',
    'shuk-flathub-category-section.blp',
    'shuk-flathub-page.blp',
    'shuk-full-view.blp',
    'shuk-hardware-support-dialog.blp',
    'shuk-inspector.blp',
    'shuk-installed-page.blp',
    'shuk-installed-tile.blp',
    'shuk-license-dialog.blp',
    'shuk-preferences-dialog.blp',
    'shuk-progress-bar.blp',
    'shuk-releases-dialog.blp',
    'shuk-releases-list.blp',
    'shuk-rich-app-tile.blp',
    'shuk-screenshot-page.blp',
    'shuk-search-bar.blp',
    'shuk-screenshots-carousel.blp',
    'shuk-search-page.blp',
    'shuk-section-view.blp',
    'shuk-stats-dialog.blp',
    'shuk-transaction-view.blp',
    'shuk-update-dialog.blp',
    'shuk-window.blp',
    'gtk/shortcuts-dialog.blp',
  ),
  output: '.',
  command: [
    find_program('blueprint-compiler', version: '>= 0.18.0'),
    'batch-compile',
    '@OUTPUT@',
    '@CURRENT_SOURCE_DIR@',
    '@INPUT@'
  ],
)

shuk_sources += gnome.compile_resources('shuk-resources',
  'shuk.gresource.xml',
  c_name: 'shuk',
  dependencies: blueprints
)

executable('shuk', shuk_sources, marshalers,
           dependencies: shuk_deps,
           install: true,
)
