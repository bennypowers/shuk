/* bz-application.c
 *
 * Copyright 2025 Adam Masciola
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#define G_LOG_DOMAIN  "SHUK::CORE"
#define SHUK_MODULE "core"

#define MAX_IDS_PER_BLOCKLIST 2048

#define CACHE_ENUM_BATCH_SIZE 64

#define MIN_STARTUP_REFRESH_INTERVAL_SECONDS (3 * 60 * 60)

#include "config.h"

#include <glib/gi18n.h>
#include <malloc.h>

#include "shuk-application-map-factory.h"
#include "shuk-application.h"
#include "shuk-backend-notification.h"
#include "shuk-content-provider.h"
#include "shuk-entry-cache-manager.h"
#include "shuk-entry-group.h"
#include "shuk-env.h"
#include "shuk-error.h"
#include "shuk-flathub-state.h"
#include "shuk-flatpak-entry.h"
#include "shuk-flatpak-instance.h"
#include "shuk-hash-table-object.h"
#include "shuk-inspector.h"
#include "shuk-io.h"
#include "shuk-newline-parser.h"
#include "shuk-parser.h"
#include "shuk-preferences-dialog.h"
#include "shuk-result.h"
#include "shuk-root-blocklist.h"
#include "shuk-root-curated-config.h"
#include "shuk-serializable.h"
#include "search-index-write.h"
#include "shuk-state-info.h"
#include "shuk-transaction-manager.h"
#include "shuk-util.h"
#include "shuk-window.h"
#include "shuk-yaml-parser.h"

struct _ShukApplication
{
  AdwApplication parent_instance;

  ShukApplicationMapFactory    *application_factory;
  ShukApplicationMapFactory    *entry_factory;
  ShukContentProvider          *blocklists_provider;
  ShukContentProvider          *curated_provider;
  ShukContentProvider          *txt_blocklists_provider;
  ShukEntryCacheManager        *cache;
  ShukFlathubState             *flathub;
  ShukFlathubState             *tmp_flathub;
  ShukFlatpakInstance          *flatpak;
  ShukMainConfig               *config;
  ShukNewlineParser            *txt_blocklist_parser;
  ShukSearchEngine             *search_engine;
  ShukStateInfo                *state;
  ShukTransactionManager       *transactions;
  ShukYamlParser               *blocklist_parser;
  ShukYamlParser               *curated_parser;
  DexChannel                 *flatpak_notifs;
  DexFuture                  *notif_watch;
  DexFuture                  *sync;
  GHashTable                 *eol_runtimes;
  GHashTable                 *ids_to_groups;
  GHashTable                 *installed_set;
  GHashTable                 *sys_name_to_addons;
  GHashTable                 *usr_name_to_addons;
  GListStore                 *groups;
  GListStore                 *installed_apps;
  GNetworkMonitor            *network;
  GPtrArray                  *blocklist_regexes;
  GPtrArray                  *txt_blocked_id_sets;
  GSettings                  *settings;
  GTimer                     *init_timer;
  DexPromise                 *ready_to_open_files;
  GWeakRef                    main_window;
  GtkCustomFilter            *appid_filter;
  GtkCustomFilter            *group_filter;
  GtkFilterListModel         *group_filter_model;
  GtkMapListModel            *blocklists_to_files;
  GtkMapListModel            *curated_configs_to_files;
  GtkMapListModel            *txt_blocklists_to_files;
  GtkStringList              *blocklists;
  GtkStringList              *curated_configs;
  GtkStringList              *txt_blocklists;
  gboolean                    running;
  guint                       periodic_timeout_source;
  int                         n_notifications_incoming;
};

G_DEFINE_FINAL_TYPE (ShukApplication, shuk_application, ADW_TYPE_APPLICATION)

SHUK_DEFINE_DATA (
    blocklist_regex,
    BlocklistRegex,
    {
      int     priority;
      GRegex *block;
      GRegex *allow;
    },
    SHUK_RELEASE_DATA (block, g_regex_unref);
    SHUK_RELEASE_DATA (allow, g_regex_unref))

SHUK_DEFINE_DATA (
    respond_to_flatpak,
    RespondToFlatpak,
    {
      GWeakRef              *self;
      ShukBackendNotification *notif;
    },
    SHUK_RELEASE_DATA (self, shuk_weak_release);
    SHUK_RELEASE_DATA (notif, g_object_unref))

SHUK_DEFINE_DATA (
    open_flatpakref,
    OpenFlatpakref,
    {
      ShukApplication *self;
      GFile         *file;
    },
    SHUK_RELEASE_DATA (self, g_object_unref);
    SHUK_RELEASE_DATA (file, g_object_unref))

SHUK_DEFINE_DATA (
    open_appstream,
    OpenAppstream,
    {
      ShukApplication *self;
      char            *id;
    },
    SHUK_RELEASE_DATA (self, g_object_unref);
    SHUK_RELEASE_DATA (id, g_free))

static DexFuture *
init_fiber (GWeakRef *wr);

static DexFuture *
enumerate_disk_entries_fiber (GWeakRef *wr);

static DexFuture *
cache_flathub_fiber (GWeakRef *wr);

static DexFuture *
respond_to_flatpak_fiber (RespondToFlatpakData *data);

static DexFuture *
open_flatpakref_fiber (OpenFlatpakrefData *data);

static DexFuture *
open_appstream_fiber (OpenAppstreamData *data);

static DexFuture *
backend_sync_finally (DexFuture *future,
                      GWeakRef  *wr);

static DexFuture *
init_finally (DexFuture *future,
              GWeakRef  *wr);

static DexFuture *
init_sync_finally (DexFuture *future,
                   GWeakRef  *wr);

static DexFuture *
sync_finally (DexFuture *future,
              GWeakRef  *wr);

static DexFuture *
flathub_update_finally (DexFuture *future,
                        GWeakRef  *wr);

static DexFuture *
watch_backend_notifs_then_loop_cb (DexFuture *future,
                                   GWeakRef  *wr);

static void
fiber_replace_entry (ShukApplication *self,
                     ShukEntry       *entry);

static void
fiber_check_for_updates (ShukApplication *self);

static DexFuture *
check_for_updates_fiber (GWeakRef *wr);

static void
finish_with_background_task_label (ShukApplication *self);

static GFile *
fiber_dup_flathub_cache_file (char   **path_out,
                              GError **error);

static gboolean
periodic_timeout_cb (ShukApplication *self);

static gboolean
scheduled_timeout_cb (GWeakRef *wr);

static void
network_status_changed (ShukApplication   *self,
                        GParamSpec      *pspec,
                        GNetworkMonitor *network);

static void
show_hide_app_setting_changed (ShukApplication *self,
                               const char    *key,
                               GSettings     *settings);

static gboolean
window_close_request (ShukApplication *self,
                      GtkWidget     *window);

static void
blocklists_changed (ShukApplication *self,
                    guint          position,
                    guint          removed,
                    guint          added,
                    GListModel    *model);

static void
txt_blocklists_changed (ShukApplication *self,
                        guint          position,
                        guint          removed,
                        guint          added,
                        GListModel    *model);

static void
init_service_struct (ShukApplication *self,
                     GtkStringList *blocklists,
                     GtkStringList *txt_blocklists,
                     GtkStringList *curated_configs);

static GtkWindow *
new_window (ShukApplication *self);

static void
open_appstream_take (ShukApplication *self,
                     char          *appstream);

static void
open_flatpakref_take (ShukApplication *self,
                      GFile         *file);

static void
command_line_open_location (ShukApplication           *self,
                            GApplicationCommandLine *cmdline,
                            const char              *path);

static void
open_generic_id (ShukApplication *self,
                 const char    *generic_id);

static gpointer
map_strings_to_files (GtkStringObject *string,
                      gpointer         data);

static gpointer
map_generic_ids_to_groups (GtkStringObject *string,
                           ShukApplication   *self);

static gpointer
map_ids_to_entries (GtkStringObject *string,
                    ShukApplication   *self);

static gboolean
filter_application_ids (GtkStringObject *string,
                        ShukApplication   *self);

static gboolean
filter_entry_groups (ShukEntryGroup  *group,
                     ShukApplication *self);

static gint
cmp_group (ShukEntryGroup *a,
           ShukEntryGroup *b,
           gpointer      user_data);

static gint
cmp_entry (ShukEntry *a,
           ShukEntry *b,
           gpointer user_data);

static gboolean
validate_group_for_ui (ShukApplication *self,
                       ShukEntryGroup  *group);

static DexFuture *
make_sync_future (ShukApplication *self);

static void
shuk_application_dispose (GObject *object)
{
  ShukApplication *self = SHUK_APPLICATION (object);

  dex_clear (&self->sync);
  dex_clear (&self->notif_watch);
  dex_clear (&self->flatpak_notifs);
  dex_clear (&self->ready_to_open_files);
  g_clear_handle_id (&self->periodic_timeout_source, g_source_remove);
  g_clear_object (&self->appid_filter);
  g_clear_object (&self->application_factory);
  g_clear_object (&self->blocklist_parser);
  g_clear_object (&self->blocklists);
  g_clear_object (&self->blocklists_provider);
  g_clear_object (&self->blocklists_to_files);
  g_clear_object (&self->cache);
  g_clear_object (&self->curated_configs);
  g_clear_object (&self->curated_configs_to_files);
  g_clear_object (&self->curated_parser);
  g_clear_object (&self->curated_provider);
  g_clear_object (&self->entry_factory);
  g_clear_object (&self->flathub);
  g_clear_object (&self->flatpak);
  g_clear_object (&self->group_filter);
  g_clear_object (&self->group_filter_model);
  g_clear_object (&self->groups);
  g_clear_object (&self->installed_apps);
  g_clear_object (&self->network);
  g_clear_object (&self->search_engine);
  g_clear_object (&self->settings);
  g_clear_object (&self->state);
  g_clear_object (&self->tmp_flathub);
  g_clear_object (&self->transactions);
  g_clear_object (&self->txt_blocklist_parser);
  g_clear_object (&self->txt_blocklists);
  g_clear_object (&self->txt_blocklists_provider);
  g_clear_object (&self->txt_blocklists_to_files);
  g_clear_pointer (&self->blocklist_regexes, g_ptr_array_unref);
  g_clear_pointer (&self->eol_runtimes, g_hash_table_unref);
  g_clear_pointer (&self->ids_to_groups, g_hash_table_unref);
  g_clear_pointer (&self->init_timer, g_timer_destroy);
  g_clear_pointer (&self->installed_set, g_hash_table_unref);
  g_clear_pointer (&self->sys_name_to_addons, g_hash_table_unref);
  g_clear_pointer (&self->txt_blocked_id_sets, g_ptr_array_unref);
  g_clear_pointer (&self->usr_name_to_addons, g_hash_table_unref);
  g_weak_ref_clear (&self->main_window);

  G_OBJECT_CLASS (shuk_application_parent_class)->dispose (object);
}

static void
shuk_application_activate (GApplication *app)
{
  ShukApplication *self = SHUK_APPLICATION (app);

  new_window (self);
}

static int
shuk_application_command_line (GApplication            *app,
                             GApplicationCommandLine *cmdline)
{
  ShukApplication *self                 = SHUK_APPLICATION (app);
  g_autoptr (GError) local_error      = NULL;
  gint argc                           = 0;
  g_auto (GStrv) argv                 = NULL;
  gboolean help                       = FALSE;
  gboolean no_window                  = FALSE;
  g_auto (GStrv) blocklists_strv      = NULL;
  g_auto (GStrv) content_configs_strv = NULL;
  g_auto (GStrv) locations            = NULL;
  g_autofree char *search_term        = NULL;

  GOptionEntry main_entries[] = {
    { "help", 0, 0, G_OPTION_ARG_NONE, &help, "Print help" },
    { "no-window", 0, 0, G_OPTION_ARG_NONE, &no_window, "Ensure the service is running without creating a new window (daemon)" },
    { "extra-blocklist", 0, 0, G_OPTION_ARG_FILENAME_ARRAY, &blocklists_strv, "Add an extra blocklist to read from" },
    { "extra-curated-config", 0, 0, G_OPTION_ARG_FILENAME_ARRAY, &content_configs_strv, "Add an extra yaml file with which to configure the app browser" },
    /* Here for backwards compat */
    { "extra-content-config", 0, 0, G_OPTION_ARG_FILENAME_ARRAY, &content_configs_strv, "Add an extra yaml file with which to configure the app browser (backwards compat)" },
    { "search-for", 0, 0, G_OPTION_ARG_STRING, &search_term, "Open search with this term" },
    { G_OPTION_REMAINING, 0, 0, G_OPTION_ARG_FILENAME_ARRAY, &locations, "flatpakref file to open" },
    { NULL }
  };

  argv = g_application_command_line_get_arguments (cmdline, &argc);
  g_debug ("Handling gapplication command line; argc=%d, argv= \\", argc);
  for (guint i = 0; i < argc; i++)
    {
      g_debug ("  [%d] %s", i, argv[i]);
    }

  if (argv != NULL && argc > 0)
    {
      g_autofree GStrv argv_shallow      = NULL;
      g_autoptr (GOptionContext) context = NULL;

      argv_shallow = g_memdup2 (argv, sizeof (*argv) * argc);

      context = g_option_context_new ("- an app center for GNOME");
      g_option_context_set_help_enabled (context, FALSE);
      g_option_context_add_main_entries (context, main_entries, NULL);
      if (!g_option_context_parse (context, &argc, &argv_shallow, &local_error))
        {
          g_application_command_line_printerr (cmdline, "%s\n", local_error->message);
          return EXIT_FAILURE;
        }

      if (help)
        {
          g_autofree char *help_text = NULL;

          if (self->running)
            g_application_command_line_printerr (cmdline, "The Shuk service is running.\n\n");
          else
            g_application_command_line_printerr (cmdline, "The Shuk service is not running.\n\n");

          help_text = g_option_context_get_help (context, TRUE, NULL);
          g_application_command_line_printerr (cmdline, "%s\n", help_text);
          return EXIT_SUCCESS;
        }
      if (no_window)
        g_print ("--no-window only works with shuk-daemon\n");
    }

  if (!self->running)
    {
      g_autoptr (GtkStringList) blocklists      = NULL;
      g_autoptr (GtkStringList) txt_blocklists  = NULL;
      g_autoptr (GtkStringList) content_configs = NULL;
      g_autoptr (DexFuture) init                = NULL;

      self->running = TRUE;

      blocklists      = gtk_string_list_new (NULL);
      txt_blocklists  = gtk_string_list_new (NULL);
      content_configs = gtk_string_list_new (NULL);
      init_service_struct (self, blocklists, txt_blocklists, content_configs);

#ifdef HARDCODED_BLOCKLIST
      g_debug ("Shuk was configured with a hardcoded txt blocklist at %s, adding that now...",
               HARDCODED_BLOCKLIST);
      gtk_string_list_append (txt_blocklists, HARDCODED_BLOCKLIST);
#endif
      if (blocklists_strv != NULL)
        gtk_string_list_splice (
            txt_blocklists,
            g_list_model_get_n_items (G_LIST_MODEL (txt_blocklists)),
            0,
            (const char *const *) blocklists_strv);

#ifdef HARDCODED_CONTENT_CONFIG
      g_debug ("Shuk was configured with a hardcoded curated content config at %s, adding that now...",
               HARDCODED_CONTENT_CONFIG);
      gtk_string_list_append (content_configs, HARDCODED_CONTENT_CONFIG);
#endif
      if (content_configs_strv != NULL)
        gtk_string_list_splice (
            content_configs,
            g_list_model_get_n_items (G_LIST_MODEL (content_configs)),
            0,
            (const char *const *) content_configs_strv);

      g_timer_start (self->init_timer);
      init = dex_scheduler_spawn (
          dex_scheduler_get_default (),
          shuk_get_dex_stack_size (),
          (DexFiberFunc) init_fiber,
          shuk_track_weak (self),
          shuk_weak_release);
      init = dex_future_finally (
          init,
          (DexFutureCallback) init_finally,
          shuk_track_weak (self),
          shuk_weak_release);
      dex_future_disown (g_steal_pointer (&init));
    }

  /* Backport of upstream bazaar commit 3fa54de (#1733): the daemon
     passes search terms through so LaunchSearch opens the app
     directly on its search page. */
  if (search_term == NULL)
    new_window (self);

  if (locations != NULL && *locations != NULL)
    command_line_open_location (self, cmdline, locations[0]);

  if (search_term != NULL)
    {
      GtkWindow *window = NULL;

      window = gtk_application_get_active_window (GTK_APPLICATION (self));
      if (window == NULL)
        window = new_window (self);

      shuk_window_search (SHUK_WINDOW (window), search_term);
    }

  return EXIT_SUCCESS;
}

static gboolean
shuk_application_local_command_line (GApplication *application,
                                   gchar      ***arguments,
                                   int          *exit_status)
{
  return FALSE;
}

static void
shuk_application_class_init (ShukApplicationClass *klass)
{
  GObjectClass      *object_class = G_OBJECT_CLASS (klass);
  GApplicationClass *app_class    = G_APPLICATION_CLASS (klass);

  object_class->dispose = shuk_application_dispose;

  app_class->activate           = shuk_application_activate;
  app_class->command_line       = shuk_application_command_line;
  app_class->local_command_line = shuk_application_local_command_line;

  g_type_ensure (SHUK_TYPE_RESULT);
}

static void
shuk_application_toggle_debug_mode_action (GSimpleAction *action,
                                         GVariant      *parameter,
                                         gpointer       user_data)
{
  ShukApplication *self       = user_data;
  gboolean       debug_mode = FALSE;

  debug_mode = shuk_state_info_get_debug_mode (self->state);
  shuk_state_info_set_debug_mode (self->state, !debug_mode);
}

static void
shuk_application_shuk_inspector_action (GSimpleAction *action,
                                        GVariant      *parameter,
                                        gpointer       user_data)
{
  ShukApplication *self      = user_data;
  ShukInspector   *inspector = NULL;

  g_assert (SHUK_IS_APPLICATION (self));

  inspector = shuk_inspector_new ();
  shuk_inspector_set_state (inspector, self->state);

  gtk_application_add_window (GTK_APPLICATION (self), GTK_WINDOW (inspector));
  gtk_window_present (GTK_WINDOW (inspector));
}

static void
shuk_application_flatseal_action (GSimpleAction *action,
                                GVariant      *parameter,
                                gpointer       user_data)
{
  ShukApplication *self   = user_data;
  GtkWindow     *window = NULL;

  g_assert (SHUK_IS_APPLICATION (self));

  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  if (window != NULL)
    shuk_show_error_for_widget (
        GTK_WIDGET (window),
        _ ("This functionality is currently disabled. It is recommended "
           "you download and install Flatseal to manage app permissions."));
}


static void
shuk_application_toggle_transactions_action (GSimpleAction *action,
                                           GVariant      *parameter,
                                           gpointer       user_data)
{
  ShukApplication *self   = user_data;
  GtkWindow     *window = NULL;

  g_assert (SHUK_IS_APPLICATION (self));

  window = gtk_application_get_active_window (GTK_APPLICATION (self));

  shuk_window_toggle_transactions (SHUK_WINDOW (window));
}

static void
shuk_application_search_action (GSimpleAction *action,
                              GVariant      *parameter,
                              gpointer       user_data)
{
  ShukApplication *self         = user_data;
  GtkWindow     *window       = NULL;
  const char    *initial_text = NULL;

  g_assert (SHUK_IS_APPLICATION (self));

  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  if (window == NULL)
    window = new_window (self);

  if (parameter != NULL)
    initial_text = g_variant_get_string (parameter, NULL);

  shuk_window_search (SHUK_WINDOW (window), initial_text);
}

static void
shuk_application_sync_remotes_action (GSimpleAction *action,
                                    GVariant      *parameter,
                                    gpointer       user_data)
{
  ShukApplication *self = user_data;

  g_assert (SHUK_IS_APPLICATION (self));

  if (self->sync != NULL &&
      dex_future_is_pending (self->sync))
    return;

  dex_clear (&self->sync);
  self->sync = make_sync_future (self);
}

static void
shuk_application_about_action (GSimpleAction *action,
                             GVariant      *parameter,
                             gpointer       user_data)
{
  ShukApplication *self                    = user_data;
  GtkWindow     *window                  = NULL;
  AdwDialog     *dialog                  = NULL;
  g_autoptr (GBytes) release_notes_bytes = NULL;
  const char *release_notes_text         = NULL;

  const char *developers[] = {
    C_ ("About Dialog Developer Credit", "Benny Powers"),
    /* This array MUST be NULL terminated */
    NULL
  };

  g_assert (SHUK_IS_APPLICATION (self));

  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  dialog = adw_about_dialog_new ();

  release_notes_bytes = g_resources_lookup_data (
      "/dev/bennypowers/Shuk/release-notes.xml",
      G_RESOURCE_LOOKUP_FLAGS_NONE,
      NULL);

  if (release_notes_bytes != NULL)
    release_notes_text = g_bytes_get_data (release_notes_bytes, NULL);

  g_object_set (
      dialog,
      "application-name", "Shuk",
      "application-icon", "dev.bennypowers.Shuk",
      "developer-name", _ ("Benny Powers"),
      "developers", developers,
      // Translators: Put one translator per line, in the form NAME <EMAIL>, YEAR1, YEAR2
      "translator-credits", _ ("translator-credits"),
      "version", PACKAGE_VERSION,
      "copyright", "© 2025 Benny Powers\nBased on Bazaar © 2025 Adam Masciola",
      "license-type", GTK_LICENSE_GPL_3_0,
      "website", "https://github.com/bennypowers/shuk",
      "issue-url", "https://github.com/bennypowers/shuk/issues",
      "release-notes", release_notes_text,
      NULL);

  const char *original_authors[] = {
    "Adam Masciola",
    "Alexander Vanhee",
    NULL
  };

  adw_about_dialog_add_credit_section (
      ADW_ABOUT_DIALOG (dialog),
      _ ("Original Authors (Bazaar)"),
      original_authors);

  adw_dialog_present (dialog, GTK_WIDGET (window));
}

static void
shuk_application_preferences_action (GSimpleAction *action,
                                   GVariant      *parameter,
                                   gpointer       user_data)
{
  ShukApplication *self        = user_data;
  GtkWindow     *window      = NULL;
  AdwDialog     *preferences = NULL;

  g_assert (SHUK_IS_APPLICATION (self));

  window      = gtk_application_get_active_window (GTK_APPLICATION (self));
  preferences = shuk_preferences_dialog_new (self->state);

  adw_dialog_present (preferences, GTK_WIDGET (window));
}

static void
shuk_application_quit_action (GSimpleAction *action,
                            GVariant      *parameter,
                            gpointer       user_data)
{
  ShukApplication              *self  = user_data;
  g_autoptr (GDBusConnection) conn  = NULL;
  g_autoptr (GError)          error = NULL;

  g_assert (SHUK_IS_APPLICATION (self));

  /* Backport of upstream bazaar commit 3dd1497 (#1732): ask the
     daemon to shut itself (and us) down as well. */
  conn = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, &error);
  if (conn != NULL)
    {
      g_dbus_connection_call_sync (
          conn, "dev.bennypowers.Shuk.SearchProvider",
          "/dev/bennypowers/Shuk/SearchProvider",
          "dev.bennypowers.Shuk.Daemon",
          "Quit", NULL, NULL, G_DBUS_CALL_FLAGS_NONE,
          -1, NULL, &error);
    }

  if (error != NULL)
    g_warning ("Failed to quit daemon: %s", error->message);

  g_application_quit (G_APPLICATION (self));
}

static const GActionEntry app_actions[] = {
  {                "quit",                shuk_application_quit_action, NULL },
  {         "preferences",         shuk_application_preferences_action, NULL },
  {               "about",               shuk_application_about_action, NULL },
  {        "sync-remotes",        shuk_application_sync_remotes_action, NULL },
  {              "search",              shuk_application_search_action,  "s" },
  { "toggle-transactions", shuk_application_toggle_transactions_action, NULL },
  {            "flatseal",            shuk_application_flatseal_action, NULL },
  {    "shuk-inspector",    shuk_application_shuk_inspector_action, NULL },
  {   "toggle-debug-mode",   shuk_application_toggle_debug_mode_action, NULL },
};

static void
shuk_application_init (ShukApplication *self)
{
  self->running = FALSE;
  g_weak_ref_init (&self->main_window, NULL);

  g_action_map_add_action_entries (
      G_ACTION_MAP (self),
      app_actions,
      G_N_ELEMENTS (app_actions),
      self);
  gtk_application_set_accels_for_action (
      GTK_APPLICATION (self),
      "app.quit",
      (const char *[]) { "<primary>q", NULL });
  gtk_application_set_accels_for_action (
      GTK_APPLICATION (self),
      "app.preferences",
      (const char *[]) { "<primary>comma", NULL });
  gtk_application_set_accels_for_action (
      GTK_APPLICATION (self),
      "app.search('')",
      (const char *[]) { "<primary>f", NULL });
  gtk_application_set_accels_for_action (
      GTK_APPLICATION (self),
      "app.toggle-transactions",
      (const char *[]) { "<primary>d", NULL });
  gtk_application_set_accels_for_action (
      GTK_APPLICATION (self),
      "app.shuk-inspector",
      (const char *[]) { "<primary><alt><shift>i", NULL });
  gtk_application_set_accels_for_action (
      GTK_APPLICATION (self),
      "app.toggle-debug-mode",
      (const char *[]) { "<primary><alt>d", NULL });
}

ShukStateInfo *
shuk_state_info_get_default (void)
{
  GApplication  *app  = NULL;
  ShukApplication *self = NULL;

  app = g_application_get_default ();
  if G_UNLIKELY (app == NULL)
    {
      /* Backport of upstream bazaar commit b9a7650 (PR #1438): the
         refresh worker subprocess runs without a GApplication; give
         state-info consumers a fallback instance instead of NULL. */
      static ShukStateInfo *fallback_state = NULL;

      if (g_once_init_enter_pointer (&fallback_state))
        {
          g_autoptr (ShukStateInfo) tmp = NULL;

          tmp = shuk_state_info_new ();

          g_once_init_leave_pointer (
              &fallback_state,
              g_steal_pointer (&tmp));
        }

      return fallback_state;
    }

  self = (ShukApplication *) app;
  g_assert (SHUK_IS_APPLICATION (self));

  return self->state;
}

static DexFuture *
init_fiber (GWeakRef *wr)
{
  g_autoptr (ShukApplication) self        = NULL;
  g_autoptr (GError) local_error        = NULL;
  g_autofree char *root_cache_dir       = NULL;
  g_autoptr (GFile) root_cache_dir_file = NULL;
  gboolean has_flathub                  = FALSE;
  gboolean result                       = FALSE;
  g_autofree char *flathub_cache        = NULL;
  g_autoptr (GFile) flathub_cache_file  = NULL;
  g_autofree char *cache_version_path   = NULL;
  g_autoptr (GFile) cache_version_file  = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  shuk_state_info_set_online (self->state, TRUE);
  shuk_state_info_set_busy (self->state, TRUE);
  shuk_state_info_set_background_task_label (self->state, _ ("Performing setup..."));

  root_cache_dir      = shuk_dup_root_cache_dir ();
  root_cache_dir_file = g_file_new_for_path (root_cache_dir);
  cache_version_path = g_build_filename (root_cache_dir, "cache-version", NULL);
  cache_version_file = g_file_new_for_path (cache_version_path);

  if (dex_await (dex_file_query_exists (root_cache_dir_file), NULL))
    {
      gboolean wipe_cache = TRUE;

      if (dex_await (dex_file_query_exists (cache_version_file), NULL))
        {
          g_autoptr (GBytes) bytes = NULL;

          bytes = dex_await_boxed (dex_file_load_contents_bytes (cache_version_file), NULL);
          if (bytes != NULL)
            {
              g_autoptr (GVariant) variant = NULL;

              variant = g_variant_new_from_bytes (G_VARIANT_TYPE_STRING, bytes, FALSE);
              if (variant != NULL)
                {
                  const char *version = NULL;

                  version    = g_variant_get_string (variant, NULL);
                  /* Backport of upstream bazaar commit 8fde159 (PR #1796)
                     plus its predecessor #1781: decouple cache invalidation
                     from PACKAGE_VERSION so routine version bumps do not
                     wipe the cache. */
                  wipe_cache = g_strcmp0 (version, CACHE_VERSION) != 0;
                }
            }
        }

      if (wipe_cache)
        {
          g_info ("Version incompatibility detected: clearing cache");
          dex_await (shuk_reap_file_dex (root_cache_dir_file), NULL);
        }
    }

  {
    g_autoptr (GError) mkdir_error = NULL;

    dex_await (dex_file_make_directory_with_parents (root_cache_dir_file), &mkdir_error);
    if (mkdir_error == NULL || mkdir_error->code == G_IO_ERROR_EXISTS)
      {
        g_autoptr (GVariant) variant = NULL;
        g_autoptr (GBytes) bytes     = NULL;

        variant = g_variant_new_string (CACHE_VERSION);
        bytes   = g_variant_get_data_as_bytes (variant);
        dex_await (dex_file_replace_contents_bytes (
                       cache_version_file, bytes, NULL, FALSE,
                       G_FILE_CREATE_REPLACE_DESTINATION),
                   NULL);
      }
    else
      g_warning ("Unable to ensure cache directory: %s", mkdir_error->message);
  }

  g_clear_object (&self->flatpak);
  self->flatpak = dex_await_object (shuk_flatpak_instance_new (), &local_error);
  if (self->flatpak == NULL)
    return dex_future_new_for_error (g_steal_pointer (&local_error));
  shuk_transaction_manager_set_backend (self->transactions, SHUK_BACKEND (self->flatpak));
  shuk_state_info_set_backend (self->state, SHUK_BACKEND (self->flatpak));

  has_flathub = dex_await_boolean (
      shuk_flatpak_instance_has_flathub (self->flatpak, NULL),
      &local_error);
  if (local_error != NULL)
    return dex_future_new_for_error (g_steal_pointer (&local_error));

  if (!has_flathub)
    {
      GtkWindow       *window   = NULL;
      g_autofree char *response = NULL;

      window = gtk_application_get_active_window (GTK_APPLICATION (self));
      if (window != NULL)
        {
          AdwDialog *alert = NULL;

          alert = adw_alert_dialog_new (NULL, NULL);
          adw_alert_dialog_set_prefer_wide_layout (ADW_ALERT_DIALOG (alert), TRUE);
          adw_alert_dialog_format_heading (
              ADW_ALERT_DIALOG (alert),
              _ ("Set Up Flathub"));
          adw_alert_dialog_format_body (
              ADW_ALERT_DIALOG (alert),
              _ ("Flathub is not set up on this system. "
                 "You will not be able to browse and install applications in Shuk if its unavailable.\n\n"
                 "You can still use Shuk to browse and remove already installed apps."));
          adw_alert_dialog_add_responses (
              ADW_ALERT_DIALOG (alert),
              "later", _ ("Later"),
              "add", _ ("Set Up Flathub"),
              NULL);
          adw_alert_dialog_set_response_appearance (
              ADW_ALERT_DIALOG (alert), "add", ADW_RESPONSE_SUGGESTED);
          adw_alert_dialog_set_default_response (ADW_ALERT_DIALOG (alert), "add");
          adw_alert_dialog_set_close_response (ADW_ALERT_DIALOG (alert), "later");

          adw_dialog_present (alert, GTK_WIDGET (window));
          response = dex_await_string (
              shuk_make_alert_dialog_future (ADW_ALERT_DIALOG (alert)),
              NULL);
        }

      if (response != NULL &&
          g_strcmp0 (response, "add") == 0)
        {
          result = dex_await (
              shuk_flatpak_instance_ensure_has_flathub (self->flatpak, NULL),
              &local_error);
          if (!result)
            {
              g_warning ("Failed to install flathub: %s",
                         local_error->message);
              g_clear_error (&local_error);
            }
        }
    }

  self->installed_set = dex_await_boxed (
      shuk_backend_retrieve_install_ids (
          SHUK_BACKEND (self->flatpak), NULL),
      &local_error);
  if (self->installed_set == NULL)
    {
      g_warning ("Unable to enumerate installed entries from flatpak backend; "
                 "no entries will appear to be installed: %s",
                 local_error->message);
      g_clear_error (&local_error);

      self->installed_set = g_hash_table_new_full (
          g_str_hash, g_str_equal, g_free, g_free);
    }

  /* Revive old cache from previous Shuk process.

     Backport of upstream bazaar commit b9a7650 (PR #1438): the revival
     moved into its own fiber so the refresh worker subprocess path can
     reuse it once a remote refresh completes. */
  dex_await (
      dex_scheduler_spawn (
          dex_scheduler_get_default (),
          shuk_get_dex_stack_size (),
          (DexFiberFunc) enumerate_disk_entries_fiber,
          shuk_track_weak (self),
          shuk_weak_release),
      NULL);

  flathub_cache_file = fiber_dup_flathub_cache_file (&flathub_cache, &local_error);
  if (flathub_cache_file != NULL)
    {
      if (dex_await (dex_file_query_exists (flathub_cache_file), NULL))
        {
          g_autoptr (GBytes) bytes = NULL;

          bytes = dex_await_boxed (
              dex_file_load_contents_bytes (flathub_cache_file),
              &local_error);
          if (bytes != NULL)
            {
              g_autoptr (GVariant) variant       = NULL;
              g_autoptr (ShukFlathubState) flathub = NULL;

              variant = g_variant_new_from_bytes (G_VARIANT_TYPE_VARDICT, bytes, FALSE);
              if (variant == NULL)
                {
                  g_warning ("Failed to interpret cached flathub state from %s: %s",
                             flathub_cache, local_error->message);
                  g_clear_error (&local_error);
                }

              flathub = shuk_flathub_state_new ();
              result  = shuk_serializable_deserialize (
                  SHUK_SERIALIZABLE (flathub), variant, &local_error);
              if (result)
                {
                  shuk_state_info_set_busy (self->state, FALSE);
                  self->flathub = g_steal_pointer (&flathub);
                  shuk_flathub_state_set_map_factory (self->flathub, self->application_factory);
                  shuk_state_info_set_flathub (self->state, self->flathub);
                }
              else
                {
                  g_warning ("Failed to deserialize cached flathub state from %s: %s",
                             flathub_cache, local_error->message);
                  g_clear_error (&local_error);
                }
            }
          else
            {
              g_warning ("Failed to decache cache flathub state from %s: %s",
                         flathub_cache, local_error->message);
              g_clear_error (&local_error);
            }
        }
    }
  else
    {
      g_warning ("Unable to ensure cache directory: %s", local_error->message);
      g_clear_error (&local_error);
    }

  return dex_future_new_true ();
}

static DexFuture *
enumerate_disk_entries_fiber (GWeakRef *wr)
{
  g_autoptr (ShukApplication) self      = NULL;
  g_autoptr (GError)         local_error = NULL;
  g_autoptr (GHashTable)     cached_set  = NULL;
  GHashTableIter             iter        = { 0 };
  g_autoptr (GPtrArray)      entries     = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  cached_set = dex_await_boxed (
      shuk_entry_cache_manager_enumerate_disk (self->cache),
      &local_error);
  if (cached_set == NULL)
    {
      g_warning ("Unable to enumerate cached entries: %s", local_error->message);
      return dex_future_new_for_error (g_steal_pointer (&local_error));
    }

  g_hash_table_iter_init (&iter, cached_set);

  entries = g_ptr_array_new_with_free_func (g_object_unref);

  /* Backport of upstream bazaar commit 6362c91 (PR #1621):
     enumerate cached entries in batches instead of queueing one
     future per installed entry at once. */
  for (;;)
    {
      g_autoptr (GPtrArray) batch = NULL;
      char                 *checksum = NULL;

      batch = g_ptr_array_new_with_free_func (dex_unref);

      while (batch->len < CACHE_ENUM_BATCH_SIZE &&
             g_hash_table_iter_next (&iter, (gpointer *) &checksum, NULL))
        g_ptr_array_add (
            batch,
            shuk_entry_cache_manager_get_by_checksum (
                self->cache, checksum));

      if (batch->len > 0)
        dex_await (dex_future_allv (
                       (DexFuture *const *) batch->pdata,
                       batch->len),
                   NULL);

      for (guint i = 0; i < batch->len; i++)
        {
          DexFuture    *future = NULL;
          const GValue *value  = NULL;

          future = g_ptr_array_index (batch, i);
          value  = dex_future_get_value (future, &local_error);
          if (value != NULL)
            g_ptr_array_add (entries, g_value_dup_object (value));
          else
            {
              g_warning ("Unable to retrieve cached entry: %s", local_error->message);
              g_clear_error (&local_error);
            }
        }

      if (batch->len < CACHE_ENUM_BATCH_SIZE)
        break;
    }

  g_ptr_array_sort_values_with_data (
      entries, (GCompareDataFunc) cmp_entry, NULL);
  for (guint i = 0; i < entries->len; i++)
    {
      ShukEntry *entry = NULL;

      entry = g_ptr_array_index (entries, i);
      fiber_replace_entry (self, entry);
    }

  /* The GHashTableIter above does not own a reference to cached_set;
     keep the table alive until iteration is done (upstream 6362c91
     keeps it in a g_autoptr for the whole function). */
  g_clear_pointer (&cached_set, g_hash_table_unref);

  gtk_filter_changed (GTK_FILTER (self->group_filter), GTK_FILTER_CHANGE_LESS_STRICT);
  gtk_filter_changed (GTK_FILTER (self->appid_filter), GTK_FILTER_CHANGE_LESS_STRICT);

  shuk_state_info_set_background_task_label (self->state, _ ("Checking for updates..."));
  fiber_check_for_updates (self);
  finish_with_background_task_label (self);

  /* Backport of upstream bazaar commit 3dd1497 (#1732): publish the
     groups to the on-disk search index the daemon serves to GNOME
     Shell. Upstream does this from its groups-cache fiber, which the
     fork does not have; the cache revival fiber is the equivalent
     point at which the full group list is known. */
  {
    g_autofree char *module_dir = NULL;
    g_autofree char *index_path = NULL;
    g_autoptr (GError) index_error = NULL;

    module_dir = shuk_dup_module_dir ();
    index_path = g_build_filename (module_dir, "search-index", NULL);

    if (!shuk_write_search_index (G_LIST_MODEL (self->groups), index_path, &index_error))
      g_warning ("Failed to write search index to %s: %s", index_path, index_error->message);
  }

  return dex_future_new_true ();
}

static DexFuture *
cache_flathub_fiber (GWeakRef *wr)
{
  g_autoptr (ShukApplication) self       = NULL;
  g_autoptr (GError) local_error       = NULL;
  gboolean         result              = FALSE;
  g_autofree char *flathub_cache       = NULL;
  g_autoptr (GFile) flathub_cache_file = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  flathub_cache_file = fiber_dup_flathub_cache_file (&flathub_cache, &local_error);
  if (flathub_cache_file != NULL)
    {
      g_autoptr (GVariantBuilder) builder = NULL;
      g_autoptr (GVariant) variant        = NULL;
      g_autoptr (GBytes) bytes            = NULL;

      builder = g_variant_builder_new (G_VARIANT_TYPE_VARDICT);
      shuk_serializable_serialize (SHUK_SERIALIZABLE (self->flathub), builder);
      variant = g_variant_builder_end (builder);
      bytes   = g_variant_get_data_as_bytes (variant);

      result = dex_await (
          dex_file_replace_contents_bytes (
              flathub_cache_file, bytes,
              NULL, FALSE,
              G_FILE_CREATE_REPLACE_DESTINATION),
          &local_error);
      if (!result)
        {
          g_warning ("Failed to cache flathub state to %s: %s",
                     flathub_cache, local_error->message);
          g_clear_error (&local_error);
        }
    }
  else
    {
      g_warning ("Unable to ensure cache directory: %s", local_error->message);
      g_clear_error (&local_error);
    }

  return dex_future_new_true ();
}

static DexFuture *
respond_to_flatpak_fiber (RespondToFlatpakData *data)
{
  g_autoptr (ShukApplication) self      = NULL;
  ShukBackendNotification *notif        = data->notif;
  g_autoptr (GError) local_error      = NULL;
  GtkWindow     *window               = NULL;
  GdkFrameClock *clock                = NULL;
  double         reread_timeout       = 0.0;
  g_autoptr (GPtrArray) build_futures = NULL;
  g_autoptr (DexFuture) read_future   = NULL;
  g_autoptr (GTimer) timer            = NULL;
  gboolean update_labels              = FALSE;
  gboolean update_filter              = FALSE;

  shuk_weak_get_or_return_reject (self, data->self);

  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  if (window != NULL)
    clock = gtk_widget_get_frame_clock (GTK_WIDGET (window));

  /* `reread_timeout` defines how long we are allowed to spend adding to
   `build-futures` on which we will await later */
  if (clock != NULL)
    {
      gint64 refresh_interval  = 0;
      gint64 presentation_time = 0;

      gdk_frame_clock_get_refresh_info (
          clock,
          g_get_monotonic_time (),
          &refresh_interval,
          &presentation_time);
      reread_timeout = (double) refresh_interval / (double) G_USEC_PER_SEC;

      /* take no longer than half a refresh interval */
      reread_timeout /= 2.0;
    }
  else
    reread_timeout = 1.0 / 60.0;

  clock  = NULL;
  window = NULL;

  build_futures = g_ptr_array_new_with_free_func (dex_unref);
  read_future   = dex_future_new_for_object (notif);

  timer = g_timer_new ();
  while (dex_future_is_resolved (read_future))
    {
      ShukBackendNotificationKind kind = 0;

      notif = g_value_get_object (dex_future_get_value (read_future, NULL));
      kind  = shuk_backend_notification_get_kind (notif);
      switch (kind)
        {
        case SHUK_BACKEND_NOTIFICATION_KIND_ERROR:
          {
            const char *error = NULL;

            error = shuk_backend_notification_get_error (notif);
            if (error == NULL)
              break;

            g_warning ("Received an error from the flatpak backend: %s", error);

            window = gtk_application_get_active_window (GTK_APPLICATION (self));
            if (window != NULL)
              shuk_show_error_for_widget (GTK_WIDGET (window), error);
          }
          break;
        case SHUK_BACKEND_NOTIFICATION_KIND_TELL_INCOMING:
          {
            int n_incoming = 0;

            n_incoming = shuk_backend_notification_get_n_incoming (notif);
            self->n_notifications_incoming += n_incoming;

            update_labels = TRUE;
          }
          break;
        case SHUK_BACKEND_NOTIFICATION_KIND_REPLACE_ENTRY:
          {
            ShukEntry *entry = NULL;

            entry = shuk_backend_notification_get_entry (notif);
            fiber_replace_entry (self, entry);

            g_ptr_array_add (build_futures, shuk_entry_cache_manager_add (self->cache, entry));
            if (shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_APPLICATION))
              update_filter = TRUE;

            self->n_notifications_incoming--;
            update_labels = TRUE;
          }
          break;
        case SHUK_BACKEND_NOTIFICATION_KIND_INSTALL_DONE:
        case SHUK_BACKEND_NOTIFICATION_KIND_UPDATE_DONE:
        case SHUK_BACKEND_NOTIFICATION_KIND_REMOVE_DONE:
          {
            const char *unique_id     = NULL;
            gboolean    was_rebased   = FALSE;
            g_autoptr (ShukEntry) entry = NULL;

            unique_id   = shuk_backend_notification_get_unique_id (notif);
            was_rebased = shuk_backend_notification_get_was_rebased (notif);
            entry     = dex_await_object (
                shuk_entry_cache_manager_get (self->cache, unique_id),
                &local_error);
            if (entry == NULL)
              {
                g_warning ("Backend notification references an entry "
                           "which couldn't be decached: %s",
                           local_error->message);
                break;
              }

            switch (kind)
              {
              case SHUK_BACKEND_NOTIFICATION_KIND_INSTALL_DONE:
                {
                  shuk_entry_set_installed (entry, TRUE);
                  g_hash_table_replace (self->installed_set, g_strdup (unique_id), NULL);

                  if (shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_APPLICATION))
                    {
                      ShukEntryGroup *group = NULL;

                      group = g_hash_table_lookup (self->ids_to_groups, shuk_entry_get_id (entry));
                      if (group != NULL)
                        {
                          gboolean found    = FALSE;
                          guint    position = 0;

                          found = g_list_store_find (self->installed_apps, group, &position);
                          if (!found)
                            g_list_store_insert_sorted (self->installed_apps, group, (GCompareDataFunc) cmp_group, NULL);
                        }
                    }
                }
                break;
              case SHUK_BACKEND_NOTIFICATION_KIND_UPDATE_DONE:
                {
                }
                break;
              case SHUK_BACKEND_NOTIFICATION_KIND_REMOVE_DONE:
                {
                  /* Backport of upstream bazaar commit 02bca1f (PR #1761):
                     an EOL rebase uninstalls the old ref, so also drop the
                     group from the installed list even when other refs of
                     the group are still removable. */
                  shuk_entry_set_installed (entry, FALSE);
                  g_hash_table_remove (self->installed_set, unique_id);

                  if (shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_APPLICATION))
                    {
                      ShukEntryGroup *group = NULL;

                      group = g_hash_table_lookup (self->ids_to_groups, shuk_entry_get_id (entry));
                      if (group != NULL &&
                          (was_rebased || !shuk_entry_group_get_removable (group)))
                        {
                          gboolean found    = FALSE;
                          guint    position = 0;

                          found = g_list_store_find (self->installed_apps, group, &position);
                          if (found)
                            g_list_store_remove (self->installed_apps, position);
                        }
                    }
                }
                break;
              case SHUK_BACKEND_NOTIFICATION_KIND_ERROR:
              case SHUK_BACKEND_NOTIFICATION_KIND_TELL_INCOMING:
              case SHUK_BACKEND_NOTIFICATION_KIND_REPLACE_ENTRY:
              case SHUK_BACKEND_NOTIFICATION_KIND_EXTERNAL_CHANGE:
              default:
                g_assert_not_reached ();
              };

            g_ptr_array_add (build_futures, shuk_entry_cache_manager_add (self->cache, entry));
          }
          break;
        case SHUK_BACKEND_NOTIFICATION_KIND_EXTERNAL_CHANGE:
          {
            g_autoptr (GHashTable) installed_set = NULL;
            g_autoptr (GPtrArray) diff_reads     = NULL;
            GHashTableIter old_iter              = { 0 };
            GHashTableIter new_iter              = { 0 };
            g_autoptr (GPtrArray) diff_writes    = NULL;

            shuk_state_info_set_background_task_label (self->state, _ ("Synchronizing..."));

            installed_set = dex_await_boxed (
                shuk_backend_retrieve_install_ids (
                    SHUK_BACKEND (self->flatpak), NULL),
                &local_error);
            if (installed_set == NULL)
              {
                g_warning ("Failed to enumerate installed entries: %s", local_error->message);
                shuk_state_info_set_background_task_label (self->state, NULL);
                break;
              }

            diff_reads = g_ptr_array_new_with_free_func (dex_unref);

            g_hash_table_iter_init (&old_iter, self->installed_set);
            for (;;)
              {
                char *unique_id = NULL;

                if (!g_hash_table_iter_next (
                        &old_iter, (gpointer *) &unique_id, NULL))
                  break;

                if (!g_hash_table_contains (installed_set, unique_id))
                  g_ptr_array_add (
                      diff_reads,
                      shuk_entry_cache_manager_get (self->cache, unique_id));
              }

            g_hash_table_iter_init (&new_iter, installed_set);
            for (;;)
              {
                char *unique_id = NULL;

                if (!g_hash_table_iter_next (
                        &new_iter, (gpointer *) &unique_id, NULL))
                  break;

                if (!g_hash_table_contains (self->installed_set, unique_id))
                  g_ptr_array_add (
                      diff_reads,
                      shuk_entry_cache_manager_get (self->cache, unique_id));
              }

            if (diff_reads->len > 0)
              {
                dex_await (dex_future_allv (
                               (DexFuture *const *) diff_reads->pdata,
                               diff_reads->len),
                           NULL);

                diff_writes = g_ptr_array_new_with_free_func (dex_unref);
                for (guint i = 0; i < diff_reads->len; i++)
                  {
                    DexFuture *future = NULL;

                    future = g_ptr_array_index (diff_reads, i);
                    if (dex_future_is_resolved (future))
                      {
                        ShukEntry      *entry     = NULL;
                        const char   *id        = NULL;
                        const char   *unique_id = NULL;
                        ShukEntryGroup *group     = NULL;
                        gboolean      installed = FALSE;

                        entry = g_value_get_object (dex_future_get_value (future, NULL));
                        id    = shuk_entry_get_id (entry);
                        group = g_hash_table_lookup (self->ids_to_groups, id);
                        if (group != NULL)
                          shuk_entry_group_connect_living (group, entry);

                        unique_id = shuk_entry_get_unique_id (entry);
                        installed = g_hash_table_contains (installed_set, unique_id);
                        shuk_entry_set_installed (entry, installed);

                        if (group != NULL)
                          {
                            gboolean found    = FALSE;
                            guint    position = 0;

                            found = g_list_store_find (self->installed_apps, group, &position);
                            if (installed && !found)
                              g_list_store_insert_sorted (
                                  self->installed_apps, group,
                                  (GCompareDataFunc) cmp_group, NULL);
                            else if (!installed && found &&
                                     shuk_entry_group_get_removable (group) == 0)
                              g_list_store_remove (self->installed_apps, position);
                          }

                        g_ptr_array_add (
                            diff_writes,
                            shuk_entry_cache_manager_add (self->cache, entry));
                      }
                  }

                dex_await (dex_future_allv (
                               (DexFuture *const *) diff_writes->pdata,
                               diff_writes->len),
                           NULL);
              }
            g_clear_pointer (&self->installed_set, g_hash_table_unref);
            self->installed_set = g_steal_pointer (&installed_set);

            fiber_check_for_updates (self);
            shuk_state_info_set_background_task_label (self->state, NULL);
          }
          break;
        default:
          g_assert_not_reached ();
        }

      dex_clear (&read_future);
      if (g_timer_elapsed (timer, NULL) > reread_timeout)
        break;

      read_future = dex_channel_receive (self->flatpak_notifs);
    }

  if (build_futures->len > 0)
    dex_await (
        dex_future_allv (
            (DexFuture *const *) build_futures->pdata,
            build_futures->len),
        NULL);

  if (update_filter)
    {
      gtk_filter_changed (GTK_FILTER (self->group_filter), GTK_FILTER_CHANGE_LESS_STRICT);
      gtk_filter_changed (GTK_FILTER (self->appid_filter), GTK_FILTER_CHANGE_LESS_STRICT);
    }

  if (update_labels)
    {
      if (self->n_notifications_incoming > 0)
        {
          g_autofree char *label = NULL;

          label = g_strdup_printf (_ ("Receiving %d entries..."), self->n_notifications_incoming);
          shuk_state_info_set_background_task_label (self->state, label);
        }
      else
        {
          shuk_state_info_set_background_task_label (self->state, _ ("Checking for updates..."));
          fiber_check_for_updates (self);
          shuk_state_info_set_background_task_label (self->state, NULL);
        }
    }

  if (read_future == NULL)
    read_future = dex_channel_receive (self->flatpak_notifs);
  return g_steal_pointer (&read_future);
}

static DexFuture *
open_flatpakref_fiber (OpenFlatpakrefData *data)
{
  ShukApplication *self            = data->self;
  GFile         *file            = data->file;
  g_autoptr (GError) local_error = NULL;
  g_autoptr (DexFuture) future   = NULL;
  GtkWindow    *window           = NULL;
  const GValue *value            = NULL;

  /* Backport of upstream bazaar 3dd1497 (#1732): with the daemon, the
     app can be started cold to service an open request; wait until
     init has populated the caches and backend. */
  dex_await (dex_ref (self->ready_to_open_files), NULL);

  future = shuk_backend_load_local_package (SHUK_BACKEND (self->flatpak), file, NULL);
  dex_await (dex_ref (future), NULL);

  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  if (window == NULL)
    window = new_window (self);

  value = dex_future_get_value (future, &local_error);
  if (value != NULL)
    {
      if (G_VALUE_HOLDS_OBJECT (value))
        {
          ShukEntry    *entry         = NULL;
          const char *unique_id     = NULL;
          g_autoptr (ShukEntry) equiv = NULL;

          entry     = g_value_get_object (value);
          unique_id = shuk_entry_get_unique_id (entry);

          equiv = dex_await_object (
              shuk_entry_cache_manager_get (self->cache, unique_id),
              NULL);

          if (equiv != NULL)
            {
              if (shuk_entry_is_of_kinds (equiv, SHUK_ENTRY_KIND_APPLICATION))
                {
                  const char   *generic_id = NULL;
                  ShukEntryGroup *group      = NULL;

                  generic_id = shuk_entry_get_id (entry);
                  group      = g_hash_table_lookup (self->ids_to_groups, generic_id);

                  if (group != NULL)
                    shuk_window_show_group (SHUK_WINDOW (window), group);
                  else
                    shuk_window_show_entry (SHUK_WINDOW (window), equiv);
                }
              else
                shuk_window_show_entry (SHUK_WINDOW (window), equiv);
            }
          else
            shuk_window_show_entry (SHUK_WINDOW (window), entry);
        }
      else
        open_generic_id (self, g_value_get_string (value));
    }
  else
    shuk_show_error_for_widget (GTK_WIDGET (window), local_error->message);

  return NULL;
}

static DexFuture *
init_finally (DexFuture *future,
              GWeakRef  *wr)
{
  g_autoptr (ShukApplication) self = NULL;
  g_autoptr (GError) local_error = NULL;
  const GValue *value            = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  value = dex_future_get_value (future, &local_error);
  if (value != NULL)
    {
      self->flatpak_notifs = shuk_backend_create_notification_channel (
          SHUK_BACKEND (self->flatpak));
      self->notif_watch = dex_future_then_loop (
          dex_channel_receive (self->flatpak_notifs),
          (DexFutureCallback) watch_backend_notifs_then_loop_cb,
          shuk_track_weak (self),
          shuk_weak_release);

      /* Backport of upstream bazaar commit 3b7e41e (#1740): refreshing
         on every startup burns CPU and bandwidth for little reason;
         only do a full sync when the last successful one is old
         enough. */
      {
        gint64 last_refresh          = 0;
        gint64 now                   = 0;
        gint64 seconds_since_refresh = 0;

        last_refresh          = g_settings_get_int64 (self->settings, "last-refresh-time");
        now                   = g_get_real_time () / G_USEC_PER_SEC;
        seconds_since_refresh = now - last_refresh;

        if (seconds_since_refresh >= MIN_STARTUP_REFRESH_INTERVAL_SECONDS)
          {
            g_autoptr (DexFuture) sync_future = NULL;

            sync_future = make_sync_future (self);
            sync_future = dex_future_finally (
                sync_future,
                (DexFutureCallback) init_sync_finally,
                shuk_track_weak (self),
                shuk_weak_release);
            self->sync = g_steal_pointer (&sync_future);
          }
        else
          {
            shuk_state_info_set_busy (self->state, FALSE);
            shuk_state_info_set_syncing (self->state, FALSE);

            /* Only check for updates if we skipped a full sync. */
            dex_future_disown (dex_scheduler_spawn (
                dex_scheduler_get_default (),
                shuk_get_dex_stack_size (),
                (DexFiberFunc) check_for_updates_fiber,
                shuk_track_weak (self),
                shuk_weak_release));
          }
      }

      self->periodic_timeout_source = g_timeout_add_seconds (
          /* Check every day */
          60 * 60 * 24, (GSourceFunc) periodic_timeout_cb, self);

      /* Backport of upstream bazaar 3dd1497 (#1732): init is done;
         pending open requests (appstream:/flatpakref from the daemon)
         may proceed. */
      dex_promise_resolve_boolean (self->ready_to_open_files, TRUE);
    }
  else
    {
      GtkWindow *window = NULL;

      shuk_state_info_set_online (self->state, FALSE);
      shuk_state_info_set_busy (self->state, FALSE);
      window = gtk_application_get_active_window (GTK_APPLICATION (self));
      if (window != NULL)
        {
          g_autofree char *error_string = NULL;

          error_string = g_strdup_printf (
              "Could not initialize: %s",
              local_error->message);
          shuk_show_error_for_widget (GTK_WIDGET (window), error_string);
        }
    }

  return dex_future_new_true ();
}

static DexFuture *
init_sync_finally (DexFuture *future,
                   GWeakRef  *wr)
{
  g_autoptr (ShukApplication) self = NULL;
  g_autoptr (GError) local_error = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  shuk_state_info_set_background_task_label (self->state, NULL);
  shuk_state_info_set_busy (self->state, FALSE);

  return dex_future_new_true ();
}

static DexFuture *
backend_sync_finally (DexFuture *future,
                      GWeakRef  *wr)
{
  g_autoptr (ShukApplication) self = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  /* Backport of upstream bazaar commit b9a7650 (PR #1438): once the
     refresh worker subprocess finishes, revive the UI state from the
     on-disk cache it just wrote. */
  if (dex_future_is_resolved (future))
    return dex_scheduler_spawn (
        dex_scheduler_get_default (),
        shuk_get_dex_stack_size (),
        (DexFiberFunc) enumerate_disk_entries_fiber,
        shuk_track_weak (self),
        shuk_weak_release);
  else
    return dex_ref (future);
}

static DexFuture *
sync_finally (DexFuture *future,
              GWeakRef  *wr)
{
  g_autoptr (ShukApplication) self = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  /* Backport of upstream bazaar commit 3b7e41e (#1740). */
  if (dex_future_is_resolved (future))
    g_settings_set_int64 (
        self->settings, "last-refresh-time",
        g_get_real_time () / G_USEC_PER_SEC);

  /* Backport of upstream bazaar commit b9a7650 (PR #1438): moved out
     of backend_sync_finally so state is only updated once the whole
     sync (worker + cache revival + flathub) is done. */
  shuk_state_info_set_online (self->state, dex_future_is_resolved (future));
  shuk_state_info_set_syncing (self->state, FALSE);
  shuk_state_info_set_busy (self->state, FALSE);
  shuk_state_info_set_background_task_label (self->state, NULL);

  return dex_future_new_true ();
}

static DexFuture *
flathub_update_finally (DexFuture *future,
                        GWeakRef  *wr)
{
  g_autoptr (ShukApplication) self = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  if (dex_future_is_resolved (future))
    {
      g_clear_object (&self->flathub);
      g_assert (self->tmp_flathub != NULL);
      self->flathub = g_steal_pointer (&self->tmp_flathub);
      shuk_flathub_state_set_map_factory (self->flathub, self->application_factory);
      shuk_state_info_set_flathub (self->state, self->flathub);

      return dex_scheduler_spawn (
          dex_scheduler_get_default (),
          shuk_get_dex_stack_size (),
          (DexFiberFunc) cache_flathub_fiber,
          shuk_track_weak (self), shuk_weak_release);
    }
  else
    {
      g_clear_object (&self->tmp_flathub);
      return dex_ref (future);
    }
}

static DexFuture *
watch_backend_notifs_then_loop_cb (DexFuture *future,
                                   GWeakRef  *wr)
{
  g_autoptr (ShukApplication) self        = NULL;
  g_autoptr (GError) local_error        = NULL;
  const GValue          *value          = NULL;
  ShukBackendNotification *notif          = NULL;
  g_autoptr (RespondToFlatpakData) data = NULL;
  g_autoptr (DexFuture) ret_future      = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  value = dex_future_get_value (future, NULL);
  g_assert (value != NULL);
  notif = g_value_get_object (value);

  data        = respond_to_flatpak_data_new ();
  data->self  = shuk_track_weak (self);
  data->notif = g_object_ref (notif);

  ret_future = dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) respond_to_flatpak_fiber,
      respond_to_flatpak_data_ref (data),
      respond_to_flatpak_data_unref);
  return g_steal_pointer (&ret_future);
}

static void
fiber_replace_entry (ShukApplication *self,
                     ShukEntry       *entry)
{
  const char *id                 = NULL;
  const char *unique_id          = NULL;
  const char *unique_id_checksum = NULL;
  gboolean    user               = FALSE;
  gboolean    installed          = FALSE;
  const char *flatpak_id         = NULL;

  id                 = shuk_entry_get_id (entry);
  unique_id          = shuk_entry_get_unique_id (entry);
  unique_id_checksum = shuk_entry_get_unique_id_checksum (entry);
  if (id == NULL ||
      unique_id == NULL ||
      unique_id_checksum == NULL)
    return;
  user = shuk_flatpak_entry_is_user (SHUK_FLATPAK_ENTRY (entry));

  installed = g_hash_table_contains (self->installed_set, unique_id);
  shuk_entry_set_installed (entry, installed);

  flatpak_id = shuk_flatpak_entry_get_flatpak_id (SHUK_FLATPAK_ENTRY (entry));
  if (flatpak_id != NULL)
    {
      GPtrArray *addons = NULL;

      addons = g_hash_table_lookup (
          user
              ? self->usr_name_to_addons
              : self->sys_name_to_addons,
          flatpak_id);
      if (addons != NULL)
        {
          g_debug ("Appending %d addons to %s", addons->len, unique_id);
          for (guint i = 0; i < addons->len; i++)
            {
              const char *addon_id = NULL;

              addon_id = g_ptr_array_index (addons, i);
              shuk_entry_append_addon (entry, addon_id);
            }
          g_hash_table_remove (
              user
                  ? self->usr_name_to_addons
                  : self->sys_name_to_addons,
              flatpak_id);
          addons = NULL;
        }
    }

  if (shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_APPLICATION))
    {
      ShukEntryGroup *group        = NULL;
      const char     *runtime_name = NULL;
      g_autoptr (ShukEntry) eol_runtime = NULL;

      group = g_hash_table_lookup (self->ids_to_groups, id);

      /* Backport of upstream bazaar commit b9a7650 (PR #1438): the
         eol_runtimes map holds checksums, resolved from the cache on
         demand, so EOL runtime entries do not linger as raw objects. */
      runtime_name = shuk_flatpak_entry_get_application_runtime (SHUK_FLATPAK_ENTRY (entry));
      if (runtime_name != NULL)
        {
          char *runtime_checksum = NULL;

          runtime_checksum = g_hash_table_lookup (self->eol_runtimes, runtime_name);
          if (runtime_checksum != NULL)
            eol_runtime = dex_await_object (
                shuk_entry_cache_manager_get_by_checksum (
                    self->cache,
                    runtime_checksum),
                NULL);
        }

      if (group != NULL)
        {
          shuk_entry_group_add (group, entry, eol_runtime);
          if (installed && !g_list_store_find (self->installed_apps, group, NULL))
            g_list_store_insert_sorted (
                self->installed_apps, group,
                (GCompareDataFunc) cmp_group, NULL);
        }
      else
        {
          g_autoptr (ShukEntryGroup) new_group = NULL;

          g_debug ("Creating new application group for id %s", id);
          new_group = shuk_entry_group_new (self->entry_factory);
          shuk_entry_group_add (new_group, entry, eol_runtime);

          g_list_store_append (self->groups, new_group);
          g_hash_table_replace (self->ids_to_groups, g_strdup (id), g_object_ref (new_group));

          if (installed)
            g_list_store_insert_sorted (
                self->installed_apps, new_group,
                (GCompareDataFunc) cmp_group, NULL);
        }
    }

  if (flatpak_id != NULL &&
      shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_RUNTIME) &&
      g_str_has_prefix (flatpak_id, "runtime/"))
    {
      const char *eol = NULL;

      eol = shuk_entry_get_eol (entry);
      if (eol != NULL)
        {
          g_autofree char *stripped = NULL;

          stripped = g_strdup (flatpak_id + strlen ("runtime/"));
          g_hash_table_replace (
              self->eol_runtimes,
              g_steal_pointer (&stripped),
              g_strdup (unique_id_checksum));
        }
      else
        g_hash_table_remove (self->eol_runtimes, flatpak_id + strlen ("runtime/"));
    }

  if (shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_ADDON))
    {
      const char *extension_of_what = NULL;

      extension_of_what = shuk_flatpak_entry_get_addon_extension_of_ref (
          SHUK_FLATPAK_ENTRY (entry));
      if (extension_of_what != NULL)
        {
          GPtrArray *addons = NULL;

          /* ShukFlatpakInstance ensures addons come before applications */
          addons = g_hash_table_lookup (
              user
                  ? self->usr_name_to_addons
                  : self->sys_name_to_addons,
              extension_of_what);
          if (addons == NULL)
            {
              addons = g_ptr_array_new_with_free_func (g_free);
              g_hash_table_replace (
                  user
                      ? self->usr_name_to_addons
                      : self->sys_name_to_addons,
                  g_strdup (extension_of_what), addons);
            }
          g_ptr_array_add (addons, g_strdup (unique_id));
        }
      else
        g_warning ("Entry with unique id %s is an addon but "
                   "does not seem to extend anything",
                   unique_id);
    }
}

static void
fiber_check_for_updates (ShukApplication *self)
{
  g_autoptr (GError) local_error   = NULL;
  g_autoptr (GPtrArray) update_ids = NULL;
  GtkWindow *window                = NULL;

  g_debug ("Checking for updates...");
  shuk_state_info_set_checking_for_updates (self->state, TRUE);

  update_ids = dex_await_boxed (
      shuk_backend_retrieve_update_ids (SHUK_BACKEND (self->flatpak), NULL),
      &local_error);
  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  if (update_ids != NULL &&
      update_ids->len > 0)
    {
      g_autoptr (GPtrArray) futures = NULL;
      g_autoptr (GListStore) store  = NULL;

      futures = g_ptr_array_new_with_free_func (dex_unref);
      for (guint i = 0; i < update_ids->len; i++)
        {
          const char *unique_id = NULL;

          unique_id = g_ptr_array_index (update_ids, i);
          g_ptr_array_add (futures, shuk_entry_cache_manager_get (self->cache, unique_id));
        }

      dex_await (
          dex_future_allv ((DexFuture *const *) futures->pdata, futures->len),
          NULL);

      store = g_list_store_new (SHUK_TYPE_ENTRY);
      for (guint i = 0; i < futures->len; i++)
        {
          DexFuture    *future = NULL;
          const GValue *value  = NULL;

          future = g_ptr_array_index (futures, i);
          value  = dex_future_get_value (future, &local_error);

          if (value != NULL)
            g_list_store_append (store, g_value_get_object (value));
          else
            {
              const char *unique_id = NULL;

              unique_id = g_ptr_array_index (update_ids, i);
              g_warning ("%s could not be resolved for the update list and thus will not be included: %s",
                         unique_id, local_error->message);
              g_clear_pointer (&local_error, g_error_free);
            }
        }

      if (g_list_model_get_n_items (G_LIST_MODEL (store)) > 0)
        shuk_state_info_set_available_updates (self->state, G_LIST_MODEL (store));
    }
  else if (local_error != NULL)
    {
      g_warning ("Failed to check for updates: %s", local_error->message);

      if (window != NULL)
        shuk_show_error_for_widget (GTK_WIDGET (window), local_error->message);
    }

  /* Backport of upstream bazaar af74932 (#1807): an in-app update
     check counts as a successful freshness signal for the stale-update
     notification in the update worker. */
  if (update_ids != NULL || local_error == NULL)
    g_settings_set_int64 (
        self->settings, "last-update-check",
        g_get_real_time () / G_USEC_PER_SEC);

  shuk_state_info_set_checking_for_updates (self->state, FALSE);
}

static DexFuture *
check_for_updates_fiber (GWeakRef *wr)
{
  g_autoptr (ShukApplication) self = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  fiber_check_for_updates (self);

  return dex_future_new_true ();
}

static GFile *
fiber_dup_flathub_cache_file (char   **path_out,
                              GError **error)
{
  gboolean         result           = FALSE;
  g_autofree char *module_dir       = NULL;
  g_autoptr (GFile) module_dir_file = NULL;
  g_autofree char *path             = NULL;
  g_autoptr (GFile) file            = NULL;

  module_dir      = shuk_dup_module_dir ();
  module_dir_file = g_file_new_for_path (module_dir);
  result          = dex_await (
      dex_file_make_directory_with_parents (
          module_dir_file),
      error);
  if (!result)
    return NULL;

  path = g_build_filename (module_dir, "flathub-cache", NULL);
  file = g_file_new_for_path (path);

  if (path_out != NULL)
    *path_out = g_steal_pointer (&path);
  return g_steal_pointer (&file);
}

static gboolean
periodic_timeout_cb (ShukApplication *self)
{
  gboolean have_connection    = FALSE;
  gboolean metered_connection = FALSE;

  if (self->sync != NULL &&
      dex_future_is_pending (self->sync))
    /* If for some reason the last update check is still happening, let it
       finish */
    goto done;

  dex_clear (&self->sync);

  have_connection    = shuk_state_info_get_have_connection (self->state);
  metered_connection = shuk_state_info_get_metered_connection (self->state);
  if (have_connection && !metered_connection)
    /* Do not do periodic sync on metered connections. The user will have to
       manually refresh instead. */
    self->sync = make_sync_future (self);

done:
  return G_SOURCE_CONTINUE;
}

static gboolean
scheduled_timeout_cb (GWeakRef *wr)
{
  g_autoptr (ShukApplication) self = NULL;
  gboolean have_connection       = FALSE;

  /* Use weak ref here since the source tag of this callback won't be tracked by
     the main application obj */
  self = g_weak_ref_get (wr);
  if (self == NULL)
    goto done;

  if (self->sync != NULL &&
      dex_future_is_pending (self->sync))
    goto done;

  dex_clear (&self->sync);

  have_connection = shuk_state_info_get_have_connection (self->state);
  if (have_connection)
    self->sync = make_sync_future (self);

done:
  return G_SOURCE_REMOVE;
}

static void
network_status_changed (ShukApplication   *self,
                        GParamSpec      *pspec,
                        GNetworkMonitor *network)
{
  gboolean             was_connected   = FALSE;
  gboolean             was_metered     = FALSE;
  GNetworkConnectivity connectivity    = 0;
  gboolean             have_connection = FALSE;
  gboolean             is_metered      = FALSE;

  was_connected = shuk_state_info_get_have_connection (self->state);
  was_metered   = shuk_state_info_get_metered_connection (self->state);

  connectivity    = g_network_monitor_get_connectivity (network);
  have_connection = connectivity == G_NETWORK_CONNECTIVITY_FULL;
  is_metered      = g_network_monitor_get_network_metered (network);

  if (!shuk_state_info_get_busy (self->state) &&
      ((!was_connected &&
        have_connection &&
        !is_metered) ||
       (was_metered &&
        !is_metered)))
    /* Wait a bit to prevent flakiness */
    g_timeout_add_full (
        G_PRIORITY_DEFAULT,
        500, (GSourceFunc) scheduled_timeout_cb,
        shuk_track_weak (self), shuk_weak_release);

  shuk_state_info_set_have_connection (self->state, have_connection);
  shuk_state_info_set_metered_connection (self->state, is_metered);
}

static void
show_hide_app_setting_changed (ShukApplication *self,
                               const char    *key,
                               GSettings     *settings)
{
  g_object_freeze_notify (G_OBJECT (self->state));

  shuk_state_info_set_hide_eol (self->state, g_settings_get_boolean (self->settings, "hide-eol"));
  shuk_state_info_set_show_only_foss (self->state, g_settings_get_boolean (self->settings, "show-only-foss"));
  shuk_state_info_set_show_only_flathub (self->state, g_settings_get_boolean (self->settings, "show-only-flathub"));

  gtk_filter_changed (GTK_FILTER (self->group_filter), GTK_FILTER_CHANGE_DIFFERENT);
  gtk_filter_changed (GTK_FILTER (self->appid_filter), GTK_FILTER_CHANGE_DIFFERENT);

  g_object_thaw_notify (G_OBJECT (self->state));
}

static gboolean
window_close_request (ShukApplication *self,
                      GtkWidget     *window)
{
  int width  = 0;
  int height = 0;

  width  = gtk_widget_get_width (window);
  height = gtk_widget_get_height (window);

  g_settings_set (self->settings, "window-dimensions",
                  "(ii)", width, height);

  /* Do not stop other handlers from being invoked for the signal */
  return FALSE;
}

static void
blocklists_changed (ShukApplication *self,
                    guint          position,
                    guint          removed,
                    guint          added,
                    GListModel    *model)
{
  g_autoptr (GError) local_error = NULL;

  if (removed > 0)
    g_ptr_array_remove_range (self->blocklist_regexes, position, removed);

  for (guint i = 0; i < added; i++)
    {
      g_autoptr (ShukRootBlocklist) root  = NULL;
      g_autoptr (GPtrArray) regex_datas = NULL;
      GListModel *blocklists            = NULL;

      root        = g_list_model_get_item (model, position + i);
      regex_datas = g_ptr_array_new_with_free_func (blocklist_regex_data_unref);

      blocklists = shuk_root_blocklist_get_blocklists (root);
      if (blocklists != NULL)
        {
          guint n_blocklists = 0;

          n_blocklists = g_list_model_get_n_items (blocklists);
          for (guint j = 0; j < n_blocklists; j++)
            {
              g_autoptr (ShukBlocklist) blocklist   = NULL;
              GListModel *conditions              = NULL;
              GListModel *allow                   = NULL;
              GListModel *allow_regex             = NULL;
              GListModel *block                   = NULL;
              GListModel *block_regex             = NULL;
              g_autoptr (BlocklistRegexData) data = NULL;

              blocklist   = g_list_model_get_item (blocklists, j);
              allow       = shuk_blocklist_get_allow (blocklist);
              allow_regex = shuk_blocklist_get_allow_regex (blocklist);
              block       = shuk_blocklist_get_block (blocklist);
              block_regex = shuk_blocklist_get_block_regex (blocklist);

              if (allow == NULL &&
                  allow_regex == NULL &&
                  block == NULL &&
                  block_regex == NULL)
                {
                  g_warning ("Blocklist file has an empty blocklist, ignoring");
                  continue;
                }

              conditions = shuk_blocklist_get_conditions (blocklist);
              if (conditions != NULL)
                {
                  guint    n_conditions = 0;
                  gboolean ignore       = FALSE;

                  n_conditions = g_list_model_get_n_items (conditions);
                  for (guint k = 0; k < n_conditions; k++)
                    {
                      gboolean condition_result                        = FALSE;
                      g_autoptr (ShukBlocklistCondition) condition       = NULL;
                      ShukBlocklistConditionMatchEnvvar    *match_envvar = NULL;
                      ShukBlocklistConditionMatchLocale    *match_locale = NULL;
                      ShukBlocklistConditionPostProcessKind postprocess  = SHUK_BLOCKLIST_CONDITION_POST_PROCESS_KIND_IDENTITY;

                      condition    = g_list_model_get_item (conditions, k);
                      match_envvar = shuk_blocklist_condition_get_match_envvar (condition);
                      match_locale = shuk_blocklist_condition_get_match_locale (condition);
                      postprocess  = shuk_blocklist_condition_get_post_process (condition);

                      if (match_envvar == NULL &&
                          match_locale == NULL)
                        {
                          g_warning ("Blocklist file has an empty condition");
                          continue;
                        }

                      if (!condition_result &&
                          match_envvar != NULL)
                        {
                          const char *var   = NULL;
                          const char *regex = NULL;

                          var   = shuk_blocklist_condition_match_envvar_get_var (match_envvar);
                          regex = shuk_blocklist_condition_match_envvar_get_regex (match_envvar);

                          if (var != NULL &&
                              regex != NULL)
                            {
                              g_autoptr (GRegex) compiled = NULL;
                              const char *value           = NULL;

                              compiled = g_regex_new (
                                  regex,
                                  G_REGEX_ANCHORED,
                                  G_REGEX_MATCH_ANCHORED,
                                  &local_error);
                              if (compiled == NULL)
                                {
                                  g_warning ("Blocklist condition contains invalid regex: %s",
                                             local_error->message);
                                  g_clear_error (&local_error);
                                  continue;
                                }

                              value = g_getenv (var);
                              if (value != NULL &&
                                  g_regex_match (
                                      compiled, value,
                                      G_REGEX_MATCH_ANCHORED, NULL))
                                condition_result = TRUE;
                              if (postprocess == SHUK_BLOCKLIST_CONDITION_POST_PROCESS_KIND_INVERT)
                                condition_result = !condition_result;
                            }
                          else
                            g_warning ("Blocklist file has a envvar condition "
                                       "missing a var and/or a regex pattern");
                        }

                      if (!condition_result &&
                          match_locale != NULL)
                        {
                          const char *regex = NULL;

                          regex = shuk_blocklist_condition_match_locale_get_regex (match_locale);

                          if (regex != NULL)
                            {
                              g_autoptr (GRegex) compiled = NULL;
                              const char *const *locales  = NULL;

                              compiled = g_regex_new (
                                  regex,
                                  G_REGEX_ANCHORED,
                                  G_REGEX_MATCH_ANCHORED,
                                  &local_error);
                              if (compiled == NULL)
                                {
                                  g_warning ("Blocklist condition contains invalid regex: %s",
                                             local_error->message);
                                  g_clear_error (&local_error);
                                  continue;
                                }

                              locales = g_get_language_names ();
                              for (guint l = 0; locales[l] != NULL; l++)
                                {
                                  if (g_regex_match (
                                          compiled, locales[i],
                                          G_REGEX_MATCH_ANCHORED, NULL))
                                    condition_result = TRUE;
                                  if (condition_result)
                                    break;
                                }
                              if (postprocess == SHUK_BLOCKLIST_CONDITION_POST_PROCESS_KIND_INVERT)
                                condition_result = !condition_result;
                            }
                          else
                            g_warning ("Blocklist file has a match-locale "
                                       "condition missing a regex pattern");
                        }

                      if (!condition_result)
                        {
                          ignore = TRUE;
                          break;
                        }
                    }

                  if (ignore)
                    continue;
                }

              data           = blocklist_regex_data_new ();
              data->priority = shuk_blocklist_get_priority (blocklist);

#define BUILD_REGEX(_name, _builder)                                                             \
  if (_name != NULL)                                                                             \
    {                                                                                            \
      guint _n_strings = 0;                                                                      \
                                                                                                 \
      _n_strings = g_list_model_get_n_items (_name);                                             \
      for (guint _i = 0; _i < _n_strings; _i++)                                                  \
        {                                                                                        \
          g_autoptr (GtkStringObject) _object = NULL;                                            \
          const char *_string                 = NULL;                                            \
          g_autoptr (GRegex) _regex           = NULL;                                            \
                                                                                                 \
          _object = g_list_model_get_item (_name, _i);                                           \
          _string = gtk_string_object_get_string (_object);                                      \
          _regex  = g_regex_new (_string, G_REGEX_DEFAULT, G_REGEX_MATCH_DEFAULT, &local_error); \
                                                                                                 \
          if (_regex != NULL)                                                                    \
            g_strv_builder_add (_builder, _string);                                              \
          else                                                                                   \
            {                                                                                    \
              g_warning ("Blocklist file has an invalid "                                        \
                         "regular expression '%s': %s",                                          \
                         _string, local_error->message);                                         \
              g_clear_error (&local_error);                                                      \
            }                                                                                    \
        }                                                                                        \
    }

#define BUILD_REGEX_ESCAPED(_name, _builder)                                   \
  if (_name != NULL)                                                           \
    {                                                                          \
      guint _n_strings = 0;                                                    \
                                                                               \
      _n_strings = g_list_model_get_n_items (_name);                           \
      for (guint _i = 0; _i < _n_strings; _i++)                                \
        {                                                                      \
          g_autoptr (GtkStringObject) _object = NULL;                          \
          const char *_string                 = NULL;                          \
                                                                               \
          _object = g_list_model_get_item (_name, _i);                         \
          _string = gtk_string_object_get_string (_object);                    \
                                                                               \
          g_strv_builder_take (_builder, g_regex_escape_string (_string, -1)); \
        }                                                                      \
    }

#define GATHER(name)                                                    \
  if (name != NULL ||                                                   \
      name##_regex != NULL)                                             \
    {                                                                   \
      g_autoptr (GStrvBuilder) _builder = NULL;                         \
      g_auto (GStrv) _patterns          = NULL;                         \
                                                                        \
      _builder = g_strv_builder_new ();                                 \
                                                                        \
      BUILD_REGEX_ESCAPED (name, _builder)                              \
      BUILD_REGEX (name##_regex, _builder)                              \
                                                                        \
      _patterns = g_strv_builder_end (_builder);                        \
      if (_patterns != NULL)                                            \
        {                                                               \
          g_autofree char *_joined       = NULL;                        \
          g_autofree char *_regex_string = NULL;                        \
                                                                        \
          _joined       = g_strjoinv ("|", _patterns);                  \
          _regex_string = g_strdup_printf ("^(%s)$", _joined);          \
          data->name    = g_regex_new (_regex_string, G_REGEX_OPTIMIZE, \
                                       G_REGEX_MATCH_DEFAULT, NULL);    \
        }                                                               \
    }

              GATHER (allow);
              GATHER (block);

#undef GATHER
#undef BUILD_REGEX_ESCAPED
#undef BUILD_REGEX

              if (data->allow != NULL || data->block != NULL)
                g_ptr_array_add (regex_datas, g_steal_pointer (&data));
            }
        }

      g_ptr_array_insert (self->blocklist_regexes,
                          position + i,
                          g_steal_pointer (&regex_datas));
    }

  gtk_filter_changed (GTK_FILTER (self->group_filter), GTK_FILTER_CHANGE_DIFFERENT);
  gtk_filter_changed (GTK_FILTER (self->appid_filter), GTK_FILTER_CHANGE_DIFFERENT);
}

static void
txt_blocklists_changed (ShukApplication *self,
                        guint          position,
                        guint          removed,
                        guint          added,
                        GListModel    *model)
{
  if (removed > 0)
    g_ptr_array_remove_range (self->txt_blocked_id_sets, position, removed);

  for (guint i = 0; i < added; i++)
    {
      g_autoptr (ShukHashTableObject) obj = NULL;
      GHashTable *set                   = NULL;

      obj = g_list_model_get_item (model, position + i);
      set = shuk_hash_table_object_get_hash_table (obj);

      g_ptr_array_insert (self->txt_blocked_id_sets,
                          position + i,
                          g_hash_table_ref (set));
    }

  gtk_filter_changed (GTK_FILTER (self->group_filter), GTK_FILTER_CHANGE_DIFFERENT);
  gtk_filter_changed (GTK_FILTER (self->appid_filter), GTK_FILTER_CHANGE_DIFFERENT);
}

static void
init_service_struct (ShukApplication *self,
                     GtkStringList *blocklists,
                     GtkStringList *txt_blocklists,
                     GtkStringList *curated_configs)
{
  const char *app_id = NULL;
#ifdef HARDCODED_MAIN_CONFIG
  g_autoptr (GError) local_error  = NULL;
  g_autoptr (GFile) config_file   = NULL;
  g_autoptr (GBytes) config_bytes = NULL;
#endif
  GtkCustomFilter *filter  = NULL;
  GNetworkMonitor *network = NULL;

  g_type_ensure (SHUK_TYPE_MAIN_CONFIG);
#ifdef HARDCODED_MAIN_CONFIG
  config_file  = g_file_new_for_path (HARDCODED_MAIN_CONFIG);
  config_bytes = g_file_load_bytes (config_file, NULL, NULL, &local_error);
  if (config_bytes != NULL)
    {
      g_autoptr (ShukYamlParser) parser      = NULL;
      g_autoptr (GHashTable) parse_results = NULL;

      parser = shuk_yaml_parser_new_for_resource_schema (
          "/dev/bennypowers/Shuk/main-config-schema.xml");

      parse_results = shuk_parser_process_bytes (
          SHUK_PARSER (parser), config_bytes, &local_error);
      if (parse_results != NULL)
        self->config = g_value_dup_object (g_hash_table_lookup (parse_results, "/"));
      else
        g_warning ("Could not load main config at %s: %s",
                   HARDCODED_MAIN_CONFIG, local_error->message);
    }
  g_clear_error (&local_error);
#endif

  self->init_timer = g_timer_new ();
  self->ready_to_open_files = dex_promise_new ();

  if (self->config != NULL &&
      shuk_main_config_get_yaml_blocklist_paths (self->config) != NULL)
    {
      GListModel *paths   = NULL;
      guint       n_paths = 0;

      paths   = shuk_main_config_get_yaml_blocklist_paths (self->config);
      n_paths = g_list_model_get_n_items (paths);
      for (guint i = 0; i < n_paths; i++)
        {
          g_autoptr (GtkStringObject) string = NULL;

          string = g_list_model_get_item (paths, i);
          gtk_string_list_append (blocklists, gtk_string_object_get_string (string));
        }
    }
  self->blocklists          = g_object_ref (blocklists);
  self->blocklists_to_files = gtk_map_list_model_new (
      NULL, (GtkMapListModelMapFunc) map_strings_to_files, NULL, NULL);
  gtk_map_list_model_set_model (
      self->blocklists_to_files,
      G_LIST_MODEL (self->blocklists));

  if (self->config != NULL &&
      shuk_main_config_get_txt_blocklist_paths (self->config) != NULL)
    {
      GListModel *paths   = NULL;
      guint       n_paths = 0;

      paths   = shuk_main_config_get_txt_blocklist_paths (self->config);
      n_paths = g_list_model_get_n_items (paths);
      for (guint i = 0; i < n_paths; i++)
        {
          g_autoptr (GtkStringObject) string = NULL;

          string = g_list_model_get_item (paths, i);
          gtk_string_list_append (txt_blocklists, gtk_string_object_get_string (string));
        }
    }
  self->txt_blocklists          = g_object_ref (txt_blocklists);
  self->txt_blocklists_to_files = gtk_map_list_model_new (
      NULL, (GtkMapListModelMapFunc) map_strings_to_files, NULL, NULL);
  gtk_map_list_model_set_model (
      self->txt_blocklists_to_files,
      G_LIST_MODEL (self->txt_blocklists));

  if (self->config != NULL &&
      shuk_main_config_get_curated_config_paths (self->config) != NULL)
    {
      GListModel *paths   = NULL;
      guint       n_paths = 0;

      paths   = shuk_main_config_get_curated_config_paths (self->config);
      n_paths = g_list_model_get_n_items (paths);
      for (guint i = 0; i < n_paths; i++)
        {
          g_autoptr (GtkStringObject) string = NULL;

          string = g_list_model_get_item (paths, i);
          gtk_string_list_append (curated_configs, gtk_string_object_get_string (string));
        }
    }

#ifdef DEVELOPMENT_BUILD
  if (g_list_model_get_n_items (G_LIST_MODEL (curated_configs)) == 0)
    {
      g_autofree char *dest_path  = NULL;
      g_autoptr (GFile) src       = NULL;
      g_autoptr (GFile) dest      = NULL;

      dest_path = g_build_filename (g_get_user_data_dir (), "example.yaml", NULL);
      src       = g_file_new_for_path (DEVELOPMENT_EXAMPLE_YAML);
      dest      = g_file_new_for_path (dest_path);
      g_file_copy (src, dest, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, NULL);

      gtk_string_list_append (curated_configs, dest_path);
    }
#endif

  self->curated_configs          = g_object_ref (curated_configs);
  self->curated_configs_to_files = gtk_map_list_model_new (
      NULL, (GtkMapListModelMapFunc) map_strings_to_files, NULL, NULL);
  gtk_map_list_model_set_model (
      self->curated_configs_to_files,
      G_LIST_MODEL (self->curated_configs));

  g_type_ensure (SHUK_TYPE_ROOT_BLOCKLIST);
  g_type_ensure (SHUK_TYPE_BLOCKLIST);
  g_type_ensure (SHUK_TYPE_BLOCKLIST_CONDITION);
  self->blocklist_parser = shuk_yaml_parser_new_for_resource_schema (
      "/dev/bennypowers/Shuk/blocklist-schema.xml");

  self->txt_blocklist_parser = shuk_newline_parser_new (
      TRUE, MAX_IDS_PER_BLOCKLIST);

  g_type_ensure (SHUK_TYPE_ROOT_CURATED_CONFIG);
  g_type_ensure (SHUK_TYPE_CURATED_ROW);
  g_type_ensure (SHUK_TYPE_CURATED_SECTION);
  g_type_ensure (SHUK_TYPE_CURATED_ARTICLE);
  self->curated_parser = shuk_yaml_parser_new_for_resource_schema (
      "/dev/bennypowers/Shuk/curated-config-schema.xml");

  self->cache = shuk_entry_cache_manager_new ();

  self->state = shuk_state_info_new ();
  shuk_state_info_set_busy (self->state, TRUE);

  network = g_network_monitor_get_default ();
  if (network != NULL)
    {
      GNetworkConnectivity connectivity = 0;
      gboolean             metered      = FALSE;

      connectivity = g_network_monitor_get_connectivity (network);
      shuk_state_info_set_have_connection (self->state, connectivity == G_NETWORK_CONNECTIVITY_FULL);

      metered = g_network_monitor_get_network_metered (network);
      shuk_state_info_set_metered_connection (self->state, metered);

      g_signal_connect_swapped (network, "notify", G_CALLBACK (network_status_changed), self);
    }
  else
    g_warning ("Unable to detect networking device! Continuing anyway...");

  app_id = g_application_get_application_id (G_APPLICATION (self));
  g_assert (app_id != NULL);
  g_debug ("Constructing gsettings for %s ...", app_id);
  self->settings = g_settings_new (app_id);

  shuk_state_info_set_hide_eol (
      self->state,
      g_settings_get_boolean (self->settings, "hide-eol"));
  g_signal_connect_swapped (
      self->settings,
      "changed::hide-eol",
      G_CALLBACK (show_hide_app_setting_changed),
      self);

  shuk_state_info_set_show_only_foss (
      self->state,
      g_settings_get_boolean (self->settings, "show-only-foss"));
  g_signal_connect_swapped (
      self->settings,
      "changed::show-only-foss",
      G_CALLBACK (show_hide_app_setting_changed),
      self);

  shuk_state_info_set_show_only_flathub (
      self->state,
      g_settings_get_boolean (self->settings, "show-only-flathub"));
  g_signal_connect_swapped (
      self->settings,
      "changed::show-only-flathub",
      G_CALLBACK (show_hide_app_setting_changed),
      self);

  self->blocklist_regexes = g_ptr_array_new_with_free_func (
      (GDestroyNotify) g_ptr_array_unref);
  self->blocklists_provider = shuk_content_provider_new ();
  shuk_content_provider_set_parser (self->blocklists_provider, SHUK_PARSER (self->blocklist_parser));
  shuk_content_provider_set_input_files (
      self->blocklists_provider, G_LIST_MODEL (self->blocklists_to_files));
  g_signal_connect_swapped (self->blocklists_provider, "items-changed", G_CALLBACK (blocklists_changed), self);

  self->txt_blocked_id_sets = g_ptr_array_new_with_free_func (
      (GDestroyNotify) g_hash_table_unref);
  self->txt_blocklists_provider = shuk_content_provider_new ();
  shuk_content_provider_set_parser (self->txt_blocklists_provider, SHUK_PARSER (self->txt_blocklist_parser));
  shuk_content_provider_set_input_files (
      self->txt_blocklists_provider, G_LIST_MODEL (self->txt_blocklists_to_files));
  g_signal_connect_swapped (self->txt_blocklists_provider, "items-changed", G_CALLBACK (txt_blocklists_changed), self);

  self->groups         = g_list_store_new (SHUK_TYPE_ENTRY_GROUP);
  self->installed_apps = g_list_store_new (SHUK_TYPE_ENTRY_GROUP);
  self->ids_to_groups  = g_hash_table_new_full (
      g_str_hash, g_str_equal, g_free, g_object_unref);
  self->eol_runtimes = g_hash_table_new_full (
      g_str_hash, g_str_equal, g_free, g_free);
  self->sys_name_to_addons = g_hash_table_new_full (
      g_str_hash, g_str_equal, g_free, (GDestroyNotify) g_ptr_array_unref);
  self->usr_name_to_addons = g_hash_table_new_full (
      g_str_hash, g_str_equal, g_free, (GDestroyNotify) g_ptr_array_unref);

  self->entry_factory = shuk_application_map_factory_new (
      (GtkMapListModelMapFunc) map_ids_to_entries,
      self, NULL, NULL, NULL);

  filter = gtk_custom_filter_new (
      (GtkCustomFilterFunc) filter_application_ids, self, NULL);
  self->appid_filter        = g_object_ref_sink (g_steal_pointer (&filter));
  self->application_factory = shuk_application_map_factory_new (
      (GtkMapListModelMapFunc) map_generic_ids_to_groups,
      self, NULL, NULL, GTK_FILTER (self->appid_filter));

  filter = gtk_custom_filter_new (
      (GtkCustomFilterFunc) filter_entry_groups, self, NULL);
  self->group_filter       = g_object_ref_sink (g_steal_pointer (&filter));
  self->group_filter_model = gtk_filter_list_model_new (
      g_object_ref (G_LIST_MODEL (self->groups)),
      g_object_ref (GTK_FILTER (self->group_filter)));

  self->search_engine = shuk_search_engine_new ();
  shuk_search_engine_set_model (self->search_engine, G_LIST_MODEL (self->group_filter_model));

  self->curated_provider = shuk_content_provider_new ();
  shuk_content_provider_set_input_files (
      self->curated_provider, G_LIST_MODEL (self->curated_configs_to_files));
  shuk_content_provider_set_parser (self->curated_provider, SHUK_PARSER (self->curated_parser));

  self->transactions = shuk_transaction_manager_new ();
  shuk_transaction_manager_set_config (self->transactions, self->config);

  shuk_state_info_set_all_entry_groups (self->state, G_LIST_MODEL (self->groups));
  shuk_state_info_set_all_installed_entry_groups (self->state, G_LIST_MODEL (self->installed_apps));
  shuk_state_info_set_application_factory (self->state, self->application_factory);
  shuk_state_info_set_blocklists (self->state, G_LIST_MODEL (self->blocklists));
  shuk_state_info_set_blocklists_provider (self->state, self->blocklists_provider);
  shuk_state_info_set_curated_configs (self->state, G_LIST_MODEL (self->curated_configs));
  shuk_state_info_set_curated_provider (self->state, self->curated_provider);
  shuk_state_info_set_entry_factory (self->state, self->entry_factory);
  shuk_state_info_set_main_config (self->state, self->config);
  shuk_state_info_set_search_engine (self->state, self->search_engine);
  shuk_state_info_set_settings (self->state, self->settings);
  shuk_state_info_set_transaction_manager (self->state, self->transactions);
  shuk_state_info_set_txt_blocklists (self->state, G_LIST_MODEL (self->txt_blocklists));
  shuk_state_info_set_txt_blocklists_provider (self->state, self->txt_blocklists_provider);
}

static GtkWindow *
new_window (ShukApplication *self)
{
  ShukWindow *window                  = NULL;
  g_autoptr (GtkWidget) main_window = NULL;
  int width                         = 0;
  int height                        = 0;

  window = shuk_window_new (self->state);
  gtk_application_add_window (GTK_APPLICATION (self), GTK_WINDOW (window));

  main_window = g_weak_ref_get (&self->main_window);
  if (main_window != NULL)
    {
      width  = gtk_widget_get_width (main_window);
      height = gtk_widget_get_height (main_window);

      g_settings_set (self->settings, "window-dimensions", "(ii)", width, height);
    }
  else
    {
      g_settings_get (self->settings, "window-dimensions", "(ii)", &width, &height);

      g_signal_connect_object (
          window, "close-request",
          G_CALLBACK (window_close_request),
          self, G_CONNECT_SWAPPED);
      g_weak_ref_init (&self->main_window, window);
    }

  gtk_window_set_default_size (GTK_WINDOW (window), width, height);
  gtk_window_present (GTK_WINDOW (window));

  return GTK_WINDOW (window);
}

static void
open_appstream_take (ShukApplication *self,
                     char          *appstream)
{
  const char                *id     = NULL;
  g_autoptr (OpenAppstreamData) data = NULL;
  g_autoptr (DexFuture)       future = NULL;

  g_assert (appstream != NULL);

  if (g_str_has_prefix (appstream, "appstream://"))
    id = appstream + strlen ("appstream://");
  else
    id = appstream + strlen ("appstream:");

  /* Backport of upstream bazaar 3dd1497 (#1732): resolve in a fiber
     that waits for init, so cold-started app instances (launched by
     the daemon to service a shell search activation) do not race the
     cache revival. */
  data       = open_appstream_data_new ();
  data->self = g_object_ref (self);
  data->id   = g_strdup (id);

  future = dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) open_appstream_fiber,
      open_appstream_data_ref (data),
      open_appstream_data_unref);
  dex_future_disown (g_steal_pointer (&future));

  g_free (appstream);
}

static DexFuture *
open_appstream_fiber (OpenAppstreamData *data)
{
  ShukApplication *self = data->self;
  char            *id   = data->id;

  dex_await (dex_ref (self->ready_to_open_files), NULL);

  open_generic_id (self, id);

  return dex_future_new_true ();
}

static void
open_flatpakref_take (ShukApplication *self,
                      GFile         *file)
{
  g_autofree char *path               = NULL;
  g_autoptr (OpenFlatpakrefData) data = NULL;
  g_autoptr (DexFuture) future        = NULL;

  path = g_file_get_path (file);
  g_debug ("Loading local flatpakref at %s now...", path);

  data       = open_flatpakref_data_new ();
  data->self = g_object_ref (self);
  data->file = g_steal_pointer (&file);

  future = dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) open_flatpakref_fiber,
      open_flatpakref_data_ref (data),
      open_flatpakref_data_unref);
  dex_future_disown (g_steal_pointer (&future));
}

static void
command_line_open_location (ShukApplication           *self,
                            GApplicationCommandLine *cmdline,
                            const char              *location)
{
  if (g_uri_is_valid (location, G_URI_FLAGS_NONE, NULL))
    {
      if (g_str_has_prefix (location, "appstream:"))
        open_appstream_take (self, g_strdup (location));
      else
        open_flatpakref_take (self, g_file_new_for_uri (location));
    }
  else if (g_path_is_absolute (location))
    open_flatpakref_take (self, g_file_new_for_path (location));
  else
    {
      const char *cwd = NULL;

      cwd = g_application_command_line_get_cwd (cmdline);
      if (cwd != NULL)
        open_flatpakref_take (self, g_file_new_build_filename (cwd, location, NULL));
      else
        open_flatpakref_take (self, g_file_new_for_path (location));
    }
}

static void
open_generic_id (ShukApplication *self,
                 const char    *generic_id)
{
  ShukEntryGroup *group        = NULL;
  GtkWindow      *window       = NULL;
  g_autofree char *corrected_id = NULL;
  const char     *original_id  = generic_id;
  gboolean        case_fixed   = FALSE;

  group = g_hash_table_lookup (self->ids_to_groups, generic_id);

  /* Backport of upstream bazaar commit 7643cd52 (PR #1524):
     KRunner likes to mangle IDs, e.g. lowercase them or append
     ".desktop". */
  if (group == NULL)
    {
      gsize len = 0;

      len = strlen (generic_id);

      /* if it has more than 3 parts and ends with ".desktop" then cut it off */
      if (len > 8 && g_str_has_suffix (generic_id, ".desktop"))
        {
          guint       n_dots = 0;
          const char *suffix = NULL;

          for (const char *p = strchr (generic_id, '.');
               p != NULL;
               p = strchr (p, '.'))
            {
              if (++n_dots >= 3)
                {
                  suffix = strstr (generic_id, ".desktop");
                  g_assert (suffix != NULL);
                  break;
                }
            }

          if (suffix != NULL)
            {
              corrected_id = g_strndup (generic_id, suffix - generic_id);
              generic_id   = corrected_id;
              group        = g_hash_table_lookup (self->ids_to_groups, generic_id);
            }
        }

      if (group == NULL)
        {
          GHashTableIter iter = { 0 };

          g_hash_table_iter_init (&iter, self->ids_to_groups);
          for (;;)
            {
              char          *key   = NULL;
              ShukEntryGroup *value = NULL;

              if (!g_hash_table_iter_next (
                      &iter, (gpointer *) &key, (gpointer *) &value))
                break;

              if (g_ascii_strcasecmp (key, generic_id) == 0)
                {
                  group      = value;
                  case_fixed = TRUE;
                  break;
                }
            }
        }
    }

  window = gtk_application_get_active_window (GTK_APPLICATION (self));
  if (window == NULL)
    window = new_window (self);

  if (group != NULL)
    {
      shuk_window_show_group (SHUK_WINDOW (window), group);

      if (case_fixed)
        shuk_show_error_for_widget (
            GTK_WIDGET (window),
            _ ("The link used to open this app has incorrect capitalisation "
               "and may stop working in the future.\n\n"
               "This is most likely caused by KRunner sending incorrect app IDs"));
    }
  else
    {
      g_autofree char *message = NULL;

      message = g_strdup_printf ("ID '%s' was not found", original_id);
      shuk_show_error_for_widget (GTK_WIDGET (window), message);
    }
}

static gpointer
map_strings_to_files (GtkStringObject *string,
                      gpointer         data)
{
  const char *path   = NULL;
  GFile      *result = NULL;

  path   = gtk_string_object_get_string (string);
  result = g_file_new_for_path (path);

  g_object_unref (string);
  return result;
}

static gpointer
map_generic_ids_to_groups (GtkStringObject *string,
                           ShukApplication   *self)
{
  ShukEntryGroup *group = NULL;

  group = g_hash_table_lookup (
      self->ids_to_groups,
      gtk_string_object_get_string (string));

  g_object_unref (string);
  return shuk_object_maybe_ref (group);
}

static gpointer
map_ids_to_entries (GtkStringObject *string,
                    ShukApplication   *self)
{
  g_autoptr (GError) local_error = NULL;
  const char *id                 = NULL;
  g_autoptr (DexFuture) future   = NULL;
  g_autoptr (ShukResult) result    = NULL;

  id     = gtk_string_object_get_string (string);
  future = shuk_entry_cache_manager_get (self->cache, id);
  result = shuk_result_new (future);

  g_object_unref (string);
  return g_steal_pointer (&result);
}

static gboolean
filter_application_ids (GtkStringObject *string,
                        ShukApplication   *self)
{
  ShukEntryGroup *group = NULL;

  group = g_hash_table_lookup (
      self->ids_to_groups,
      gtk_string_object_get_string (string));
  if (group != NULL)
    return validate_group_for_ui (self, group);
  else
    return FALSE;
}

static gboolean
filter_entry_groups (ShukEntryGroup  *group,
                     ShukApplication *self)
{
  return validate_group_for_ui (self, group);
}

static gint
cmp_group (ShukEntryGroup *a,
           ShukEntryGroup *b,
           gpointer      user_data)
{
  const char *title_a = NULL;
  const char *title_b = NULL;

  title_a = shuk_entry_group_get_title (a);
  title_b = shuk_entry_group_get_title (b);

  if (title_a == NULL)
    return 1;
  if (title_b == NULL)
    return -1;

  return g_strcmp0 (title_a, title_b);
}

static gint
cmp_entry (ShukEntry *a,
           ShukEntry *b,
           gpointer user_data)
{
  gboolean a_is_runtime = FALSE;
  gboolean b_is_runtime = FALSE;
  gboolean a_is_addon   = FALSE;
  gboolean b_is_addon   = FALSE;

  a_is_runtime = shuk_entry_is_of_kinds (a, SHUK_ENTRY_KIND_RUNTIME);
  b_is_runtime = shuk_entry_is_of_kinds (b, SHUK_ENTRY_KIND_RUNTIME);
  if (a_is_runtime && !b_is_runtime)
    return -1;
  if (!a_is_runtime && b_is_runtime)
    return 1;

  a_is_addon = shuk_entry_is_of_kinds (a, SHUK_ENTRY_KIND_ADDON);
  b_is_addon = shuk_entry_is_of_kinds (b, SHUK_ENTRY_KIND_ADDON);
  if (a_is_addon && !b_is_addon)
    return -1;
  if (!a_is_addon && b_is_addon)
    return 1;

  return 0;
}

static gboolean
validate_group_for_ui (ShukApplication *self,
                       ShukEntryGroup  *group)
{
  const char *id               = NULL;
  int         allowed_priority = G_MAXINT;
  int         blocked_priority = G_MAXINT;

  if (shuk_state_info_get_hide_eol (self->state) &&
      shuk_entry_group_get_eol (group) != NULL)
    return FALSE;
  if (shuk_state_info_get_show_only_foss (self->state) &&
      !shuk_entry_group_get_is_floss (group))
    return FALSE;
  if (shuk_state_info_get_show_only_flathub (self->state) &&
      !shuk_entry_group_get_is_flathub (group))
    return FALSE;

  id = shuk_entry_group_get_id (group);
  for (guint i = 0; i < self->txt_blocked_id_sets->len; i++)
    {
      GHashTable *set = NULL;

      set = g_ptr_array_index (self->txt_blocked_id_sets, i);
      if (g_hash_table_contains (set, id))
        return FALSE;
    }

  for (guint i = 0; i < self->blocklist_regexes->len; i++)
    {
      GPtrArray *regex_datas = NULL;

      regex_datas = g_ptr_array_index (self->blocklist_regexes, i);
      for (guint j = 0; j < regex_datas->len; j++)
        {
          BlocklistRegexData *data = NULL;

          data = g_ptr_array_index (regex_datas, j);

          if (data->allow != NULL &&
              data->priority < allowed_priority &&
              g_regex_match (data->allow, id, G_REGEX_MATCH_DEFAULT, NULL))
            allowed_priority = data->priority;
          if (data->block != NULL &&
              data->priority < blocked_priority &&
              g_regex_match (data->block, id, G_REGEX_MATCH_DEFAULT, NULL))
            blocked_priority = data->priority;
        }
    }
  return allowed_priority <= blocked_priority;
}

static DexFuture *
make_sync_future (ShukApplication *self)
{
  g_autoptr (GError) local_error         = NULL;
  g_autoptr (GSubprocess) refresh_worker = NULL;
  g_autoptr (DexFuture) backend_future   = NULL;
  g_autoptr (DexFuture) flathub_future   = NULL;
  g_autoptr (DexFuture) ret_future       = NULL;

  shuk_state_info_set_syncing (self->state, TRUE);
  finish_with_background_task_label (self);

  /* Backport of upstream bazaar commits b9a7650 (PR #1438) and
     617da43: pull remote repo content in a subprocess of the main
     binary so the libxmlb-heavy allocations of a refresh are reaped
     when the worker exits. */
  refresh_worker = g_subprocess_new (
      G_SUBPROCESS_FLAGS_NONE,
      &local_error,
      SHUK_BIN_NAME,
      REFRESH_WORKER_CLI_OPTION,
      NULL);
  if (refresh_worker == NULL)
    g_critical ("FATAL!!! The refresh worker could not be spawned: %s",
                local_error->message);
  g_assert (refresh_worker != NULL);

  backend_future = dex_subprocess_wait_check (refresh_worker);
  backend_future = dex_future_finally (
      backend_future,
      (DexFutureCallback) backend_sync_finally,
      shuk_track_weak (self), shuk_weak_release);

  g_clear_object (&self->tmp_flathub);
  self->tmp_flathub = shuk_flathub_state_new ();
  flathub_future    = shuk_flathub_state_update_to_today (self->tmp_flathub);
  flathub_future    = dex_future_finally (
      flathub_future,
      (DexFutureCallback) flathub_update_finally,
      shuk_track_weak (self), shuk_weak_release);

  ret_future = dex_future_all (
      dex_ref (backend_future),
      dex_ref (flathub_future),
      NULL);
  ret_future = dex_future_finally (
      ret_future,
      (DexFutureCallback) sync_finally,
      shuk_track_weak (self), shuk_weak_release);
  return g_steal_pointer (&ret_future);
}

static void
finish_with_background_task_label (ShukApplication *self)
{
  if (self->n_notifications_incoming > 0)
    {
      g_autofree char *label = NULL;

      label = g_strdup_printf (_ ("Receiving %d entries..."), self->n_notifications_incoming);
      shuk_state_info_set_background_task_label (self->state, label);
    }
  else if (shuk_state_info_get_syncing (self->state))
    shuk_state_info_set_background_task_label (self->state, _ ("Refreshing..."));
  else if (shuk_state_info_get_busy (self->state))
    shuk_state_info_set_background_task_label (self->state, _ ("Writing to cache..."));
  else
    shuk_state_info_set_background_task_label (self->state, NULL);
}
