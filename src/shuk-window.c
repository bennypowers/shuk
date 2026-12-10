/* bz-window.c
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

// This file is an utter mess

#include <glib/gi18n.h>

#include "shuk-comet-overlay.h"
#include "shuk-curated-view.h"
#include "shuk-entry-group.h"
#include "shuk-entry-inspector.h"
#include "shuk-error.h"
#include "shuk-flathub-page.h"
#include "shuk-full-view.h"
#include "shuk-global-progress.h"
#include "shuk-installed-page.h"
#include "shuk-progress-bar.h"
#include "shuk-search-bar.h"
#include "shuk-search-page.h"
#include "shuk-transaction-manager.h"
#include "shuk-update-dialog.h"
#include "shuk-util.h"
#include "shuk-window.h"

struct _ShukWindow
{
  AdwApplicationWindow parent_instance;

  ShukStateInfo *state;

  GtkEventController *key_controller;

  gboolean breakpoint_applied;

  DexFuture *transact_future;

  /* Template widgets */
  ShukCometOverlay      *comet_overlay;
  AdwOverlaySplitView *split_view;
  AdwViewStack        *transactions_stack;
  AdwNavigationView   *navigation_view;
  GtkToggleButton     *toggle_transactions;
  GtkToggleButton     *toggle_transactions_sidebar;
  ShukSearchPage      *search_widget;
  GtkButton           *update_button;
  GtkToggleButton     *transactions_pause;
  GtkButton           *transactions_stop;
  GtkButton           *transactions_clear;
  AdwToastOverlay     *toasts;
  AdwViewStack        *main_view_stack;
  GtkStack            *main_stack;
  GtkLabel            *debug_id_label;
};

G_DEFINE_FINAL_TYPE (ShukWindow, shuk_window, ADW_TYPE_APPLICATION_WINDOW)

enum
{
  PROP_0,

  PROP_STATE,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

SHUK_DEFINE_DATA (
    transact,
    Transact,
    {
      ShukWindow     *self;
      ShukEntryGroup *group;
      gboolean      remove;
      gboolean      auto_confirm;
      GtkWidget    *source;
    },
    SHUK_RELEASE_DATA (group, g_object_unref);
    SHUK_RELEASE_DATA (source, g_object_unref))

static void
install_confirmation_response (AdwAlertDialog *alert,
                               gchar          *response,
                               ShukWindow       *self);

static void
update_dialog_response (ShukUpdateDialog *dialog,
                        const char     *response,
                        ShukWindow       *self);

static void
transact (ShukWindow  *self,
          ShukEntry   *entry,
          gboolean   remove,
          GtkWidget *source);

static void
try_transact (ShukWindow     *self,
              ShukEntry      *entry,
              ShukEntryGroup *group,
              gboolean      remove,
              gboolean      auto_confirm,
              GtkWidget    *source);

static DexFuture *
ready_to_transact (DexFuture    *future,
                   TransactData *data);

static void
update (ShukWindow *self,
        ShukEntry **updates,
        guint     n_updates);

static void
search (ShukWindow   *self,
        const char *text);

static void
check_transactions (ShukWindow *self);

static void
set_page (ShukWindow *self);

static ShukFullView *
get_current_full_view (ShukWindow *self);

static ShukFullView *
create_full_view (ShukWindow  *self,
                  ShukEntryGroup *group);

static void
full_view_page_shown_cb (AdwNavigationPage *page,
                         ShukWindow        *self);

static void
full_view_page_hidden_cb (AdwNavigationPage *page,
                          ShukWindow        *self);

static GMenuModel *
create_primary_menu (void);

static void
shuk_window_dispose (GObject *object)
{
  ShukWindow *self = SHUK_WINDOW (object);

  dex_clear (&self->transact_future);
  g_clear_object (&self->state);

  G_OBJECT_CLASS (shuk_window_parent_class)->dispose (object);
}

static void
shuk_window_get_property (GObject    *object,
                        guint       prop_id,
                        GValue     *value,
                        GParamSpec *pspec)
{
  ShukWindow *self = SHUK_WINDOW (object);

  switch (prop_id)
    {
    case PROP_STATE:
      g_value_set_object (value, self->state);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_window_set_property (GObject      *object,
                        guint         prop_id,
                        const GValue *value,
                        GParamSpec   *pspec)
{
  // ShukWindow *self = SHUK_WINDOW (object);

  switch (prop_id)
    {
    case PROP_STATE:
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static gboolean
invert_boolean (gpointer object,
                gboolean value)
{
  return !value;
}

static gboolean
is_double_zero (gpointer object,
                double   value)
{
  return value == 0.0;
}

static gboolean
is_null (gpointer object,
         GObject *value)
{
  return value == NULL;
}

static gboolean
logical_and (gpointer object,
             gboolean value1,
             gboolean value2)
{
  return value1 && value2;
}

static gboolean
logical_or (gpointer object,
            gboolean value1,
            gboolean value2)
{
  return value1 || value2;
}

static void
browser_group_selected_cb (ShukWindow     *self,
                           ShukEntryGroup *group,
                           gpointer      browser)
{
  shuk_window_show_group (self, group);
}

static void
browser_group_install_cb (ShukWindow     *self,
                          ShukEntryGroup *group,
                          gpointer      browser)
{
  int      installable = 0;
  int      removable   = 0;
  gboolean remove      = FALSE;

  g_object_get (
      group,
      "installable", &installable,
      "removable", &removable,
      NULL);

  remove = removable > 0;
  try_transact (self, NULL, group, remove, FALSE, NULL);
}

static void
search_widget_select_cb (ShukWindow       *self,
                         ShukEntryGroup   *group,
                         gboolean        should_install,
                         ShukSearchPage *search)
{
  if (should_install)
    {
      int      installable = 0;
      int      removable   = 0;
      gboolean remove      = FALSE;

      g_object_get (
          group,
          "installable", &installable,
          "removable", &removable,
          NULL);

      remove = removable > 0;
      try_transact (self, NULL, group, remove, FALSE, NULL);
    }
  else
    {
      shuk_window_show_group (self, group);
    }
}

static void
full_view_install_cb (ShukWindow   *self,
                      GtkWidget  *source,
                      ShukFullView *view)
{
  try_transact (self, NULL, shuk_full_view_get_entry_group (view), FALSE, TRUE, source);
}

static void
full_view_remove_cb (ShukWindow   *self,
                     GtkWidget  *source,
                     ShukFullView *view)
{
  try_transact (self, NULL, shuk_full_view_get_entry_group (view), TRUE, FALSE, source);
}

static void
install_addon_cb (ShukWindow   *self,
                  ShukEntry    *entry,
                  ShukFullView *view)
{
  try_transact (self, entry, NULL, FALSE, TRUE, NULL);
}

static void
remove_addon_cb (ShukWindow   *self,
                 ShukEntry    *entry,
                 ShukFullView *view)
{
  try_transact (self, entry, NULL, TRUE, TRUE, NULL);
}

static void
remove_installed_cb (ShukWindow   *self,
                     ShukEntry    *entry,
                     ShukFullView *view)
{
  try_transact (self, entry, NULL, TRUE, FALSE, NULL);
}

static void
installed_page_show_cb (ShukWindow   *self,
                        ShukEntry    *entry,
                        ShukFullView *view)
{
  g_autoptr (ShukEntryGroup) group = NULL;
  const char *entry_id = NULL;

  entry_id = shuk_entry_get_id (entry);
  g_debug ("installed_page_show_cb: entry_id=%s, unique_id=%s, installed=%d",
           entry_id,
           shuk_entry_get_unique_id (entry),
           shuk_entry_is_installed (entry));

  group = shuk_application_map_factory_convert_one (
      shuk_state_info_get_application_factory (self->state),
      gtk_string_object_new (entry_id));

  if (group != NULL)
    {
      GListModel *model = shuk_entry_group_get_model (group);
      g_debug ("installed_page_show_cb: group=%p, n_items=%u",
               group, model ? g_list_model_get_n_items (model) : 0);
      shuk_window_show_group (self, group);
    }
  else
    {
      g_debug ("installed_page_show_cb: group is NULL!");
    }
}

static void
page_toggled_cb (ShukWindow       *self,
                 GParamSpec     *pspec,
                 AdwToggleGroup *toggles)
{
  set_page (self);
}

static void
update_flathub_style (ShukWindow *self)
{
  AdwNavigationPage *visible_page = NULL;
  const char        *page_tag     = NULL;
  const char        *stack_page   = NULL;

  visible_page = adw_navigation_view_get_visible_page (self->navigation_view);

  if (visible_page != NULL)
    {
      page_tag = adw_navigation_page_get_tag (visible_page);

      if (page_tag != NULL && strstr (page_tag, "flathub") != NULL)
        {
          gtk_widget_add_css_class (GTK_WIDGET (self), "flathub");
          return;
        }

      if (g_strcmp0 (page_tag, "main") == 0)
        {
          stack_page = adw_view_stack_get_visible_child_name (self->main_view_stack);
          if (g_strcmp0 (stack_page, "flathub") == 0)
            {
              gtk_widget_add_css_class (GTK_WIDGET (self), "flathub");
              return;
            }
        }
    }

  gtk_widget_remove_css_class (GTK_WIDGET (self), "flathub");
}

static void
visible_page_changed_cb (ShukWindow          *self,
                         GParamSpec        *pspec,
                         AdwNavigationView *navigation_view)
{
  update_flathub_style (self);
}

static void
main_view_stack_changed_cb (ShukWindow     *self,
                            GParamSpec   *pspec,
                            AdwViewStack *stack)
{
  update_flathub_style (self);
}

static void
browse_flathub_cb (ShukWindow      *self,
                   ShukCuratedView *widget)
{
  adw_view_stack_set_visible_child_name (self->main_view_stack, "flathub");
}

static void
open_search_cb (ShukWindow       *self,
                ShukSearchPage *widget)
{
  adw_view_stack_set_visible_child_name (self->main_view_stack, "search");
}

static void
breakpoint_apply_cb (ShukWindow      *self,
                     AdwBreakpoint *breakpoint)
{
  self->breakpoint_applied = TRUE;

  gtk_widget_add_css_class (GTK_WIDGET (self), "narrow");
}

static void
breakpoint_unapply_cb (ShukWindow      *self,
                       AdwBreakpoint *breakpoint)
{
  self->breakpoint_applied = FALSE;

  gtk_widget_remove_css_class (GTK_WIDGET (self), "narrow");
}

static void
pause_transactions_cb (ShukWindow        *self,
                       GtkToggleButton *toggle)
{
  gboolean paused = FALSE;

  paused = gtk_toggle_button_get_active (toggle);
  shuk_transaction_manager_set_paused (
      shuk_state_info_get_transaction_manager (self->state), paused);
  check_transactions (self);
}

static void
stop_transactions_cb (ShukWindow  *self,
                      GtkButton *button)
{
  shuk_transaction_manager_set_paused (shuk_state_info_get_transaction_manager (self->state), TRUE);
  shuk_transaction_manager_cancel_current (shuk_state_info_get_transaction_manager (self->state));
}

static void
sync_cb (ShukWindow  *self,
         GtkButton *button)
{
  g_action_group_activate_action (
      G_ACTION_GROUP (g_application_get_default ()),
      "sync-remotes", NULL);
}

static void
update_cb (ShukWindow  *self,
           GtkButton *button)
{
  /* if the button is clickable, there have to be updates */
  shuk_window_push_update_dialog (self);
}

static void
transactions_clear_cb (ShukWindow  *self,
                       GtkButton *button)
{
  shuk_transaction_manager_clear_finished (
      shuk_state_info_get_transaction_manager (self->state));
}

static void
action_escape (GtkWidget  *widget,
               const char *action_name,
               GVariant   *parameter)
{
  ShukWindow   *self    = SHUK_WINDOW (widget);
  GListModel *stack   = NULL;
  guint       n_pages = 0;

  stack   = adw_navigation_view_get_navigation_stack (self->navigation_view);
  n_pages = g_list_model_get_n_items (stack);

  adw_navigation_view_pop (self->navigation_view);
  if (n_pages <= 2)
    {
      gtk_toggle_button_set_active (self->toggle_transactions, FALSE);
      set_page (self);
    }
}

static char *
format_progress (gpointer object,
                 double   value)
{
  return g_strdup_printf ("%.0f%%", 100.0 * value);
}

static void
debug_id_inspect_cb (ShukWindow  *self,
                     GtkButton *button)
{
  ShukEntryGroup    *group             = NULL;
  g_autofree char *unique_id         = NULL;
  g_autoptr (GtkStringObject) string = NULL;
  g_autoptr (ShukResult) result        = NULL;

  group = shuk_full_view_get_entry_group (get_current_full_view (self));
  if (group == NULL)
    return;
  unique_id = shuk_entry_group_dup_ui_entry_id (group);

  result = shuk_application_map_factory_convert_one (
      shuk_state_info_get_entry_factory (self->state),
      gtk_string_object_new (unique_id));
  if (result != NULL)
    {
      ShukEntryInspector *inspector = NULL;

      inspector = shuk_entry_inspector_new ();
      shuk_entry_inspector_set_result (inspector, result);

      gtk_window_present (GTK_WINDOW (inspector));
    }
}

static void
shuk_window_class_init (ShukWindowClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_window_dispose;
  object_class->get_property = shuk_window_get_property;
  object_class->set_property = shuk_window_set_property;

  props[PROP_STATE] =
      g_param_spec_object (
          "state",
          NULL, NULL,
          SHUK_TYPE_STATE_INFO,
          G_PARAM_READABLE);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  g_type_ensure (SHUK_TYPE_COMET_OVERLAY);
  g_type_ensure (SHUK_TYPE_SEARCH_BAR);
  g_type_ensure (SHUK_TYPE_SEARCH_PAGE);
  g_type_ensure (SHUK_TYPE_GLOBAL_PROGRESS);
  g_type_ensure (SHUK_TYPE_PROGRESS_BAR);
  g_type_ensure (SHUK_TYPE_CURATED_VIEW);
  g_type_ensure (SHUK_TYPE_FULL_VIEW);
  g_type_ensure (SHUK_TYPE_INSTALLED_PAGE);
  g_type_ensure (SHUK_TYPE_FLATHUB_PAGE);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-window.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, comet_overlay);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, split_view);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, transactions_stack);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, navigation_view);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, toasts);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, toggle_transactions);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, toggle_transactions_sidebar);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, search_widget);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, update_button);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, transactions_pause);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, transactions_stop);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, transactions_clear);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, main_view_stack);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, main_stack);
  gtk_widget_class_bind_template_child (widget_class, ShukWindow, debug_id_label);
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_double_zero);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, logical_and);
  gtk_widget_class_bind_template_callback (widget_class, logical_or);
  gtk_widget_class_bind_template_callback (widget_class, browser_group_selected_cb);
  gtk_widget_class_bind_template_callback (widget_class, browser_group_install_cb);
  gtk_widget_class_bind_template_callback (widget_class, search_widget_select_cb);
  gtk_widget_class_bind_template_callback (widget_class, install_addon_cb);
  gtk_widget_class_bind_template_callback (widget_class, remove_addon_cb);
  gtk_widget_class_bind_template_callback (widget_class, remove_installed_cb);
  gtk_widget_class_bind_template_callback (widget_class, installed_page_show_cb);
  gtk_widget_class_bind_template_callback (widget_class, page_toggled_cb);
  gtk_widget_class_bind_template_callback (widget_class, breakpoint_apply_cb);
  gtk_widget_class_bind_template_callback (widget_class, breakpoint_unapply_cb);
  gtk_widget_class_bind_template_callback (widget_class, pause_transactions_cb);
  gtk_widget_class_bind_template_callback (widget_class, stop_transactions_cb);
  gtk_widget_class_bind_template_callback (widget_class, sync_cb);
  gtk_widget_class_bind_template_callback (widget_class, update_cb);
  gtk_widget_class_bind_template_callback (widget_class, transactions_clear_cb);
  gtk_widget_class_bind_template_callback (widget_class, visible_page_changed_cb);
  gtk_widget_class_bind_template_callback (widget_class, main_view_stack_changed_cb);
  gtk_widget_class_bind_template_callback (widget_class, browse_flathub_cb);
  gtk_widget_class_bind_template_callback (widget_class, open_search_cb);
  gtk_widget_class_bind_template_callback (widget_class, format_progress);
  gtk_widget_class_bind_template_callback (widget_class, debug_id_inspect_cb);

  gtk_widget_class_install_action (widget_class, "escape", NULL, action_escape);
}

static gboolean
key_pressed (ShukWindow              *self,
             guint                  keyval,
             guint                  keycode,
             GdkModifierType        state,
             GtkEventControllerKey *controller)
{
  gunichar unichar = 0;
  char     buf[32] = { 0 };

  /* Ignore if this is a modifier-shortcut of some sort */
  if (state & ~(GDK_NO_MODIFIER_MASK | GDK_SHIFT_MASK))
    return FALSE;

  unichar = gdk_keyval_to_unicode (keyval);
  if (unichar == 0 || !g_unichar_isgraph (unichar))
    return FALSE;
  g_unichar_to_utf8 (unichar, buf);

  adw_view_stack_set_visible_child_name (self->main_view_stack, "search");
  return shuk_search_page_ensure_active (self->search_widget, buf);
}

static void
shuk_window_init (ShukWindow *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));

  adw_view_stack_set_visible_child_name (self->main_view_stack, "flathub");

  self->key_controller = gtk_event_controller_key_new ();
  g_signal_connect_swapped (self->key_controller, "key-pressed", G_CALLBACK (key_pressed), self);
  gtk_widget_add_controller (GTK_WIDGET (self), self->key_controller);
}

static void
app_busy_changed (ShukWindow    *self,
                  GParamSpec  *pspec,
                  ShukStateInfo *info)
{
  shuk_search_page_refresh (self->search_widget);
  set_page (self);
}

static void
transactions_active_changed (ShukWindow             *self,
                             GParamSpec           *pspec,
                             ShukTransactionManager *manager)
{
  check_transactions (self);
}

static void
has_transactions_changed (ShukWindow             *self,
                          GParamSpec           *pspec,
                          ShukTransactionManager *manager)
{
  check_transactions (self);
}

static void
has_inputs_changed (ShukWindow          *self,
                    GParamSpec        *pspec,
                    ShukContentProvider *provider)
{
  if (!shuk_content_provider_get_has_inputs (provider))
    adw_view_stack_set_visible_child_name (self->main_view_stack, "flathub");
}

static void
checking_for_updates_changed (ShukWindow    *self,
                              GParamSpec  *pspec,
                              ShukStateInfo *info)
{
  gboolean busy                 = FALSE;
  gboolean checking_for_updates = FALSE;
  gboolean has_updates          = FALSE;

  busy                 = shuk_state_info_get_busy (info);
  checking_for_updates = shuk_state_info_get_checking_for_updates (info);
  has_updates          = shuk_state_info_get_available_updates (info) != NULL;

  if (!busy && !checking_for_updates)
    {
      if (has_updates)
        {
          shuk_comet_overlay_set_pulse_color (self->comet_overlay, NULL);
          shuk_comet_overlay_pulse_child (
              self->comet_overlay,
              GTK_WIDGET (self->update_button));
        }
      /* TODO: this can be intrusive when idling checking for updates */
      // else
      //   adw_toast_overlay_add_toast (
      //       self->toasts,
      //       adw_toast_new_format (_ ("Up to date!")));
    }
}

static void
install_confirmation_response (AdwAlertDialog *alert,
                               gchar          *response,
                               ShukWindow       *self)
{
  gboolean should_install               = FALSE;
  gboolean should_remove                = FALSE;
  g_autoptr (GtkWidget) cb_source       = NULL;
  g_autoptr (ShukEntry) cb_entry          = NULL;
  g_autoptr (ShukEntryGroup) cb_group     = NULL;
  g_autoptr (GListModel) cb_group_model = NULL;

  should_install = g_strcmp0 (response, "install") == 0;
  should_remove  = g_strcmp0 (response, "remove") == 0;

  cb_source      = g_object_steal_data (G_OBJECT (alert), "source");
  cb_entry       = g_object_steal_data (G_OBJECT (alert), "entry");
  cb_group       = g_object_steal_data (G_OBJECT (alert), "group");
  cb_group_model = g_object_steal_data (G_OBJECT (alert), "model");

  if (should_install || should_remove)
    {
      if (cb_group != NULL)
        {
          GPtrArray *checks = NULL;

          checks = g_object_get_data (G_OBJECT (alert), "checks");
          if (checks != NULL)
            {
              guint n_entries           = 0;
              g_autoptr (ShukEntry) entry = NULL;

              n_entries = g_list_model_get_n_items (cb_group_model);
              for (guint i = 0; i < n_entries; i++)
                {
                  GtkCheckButton *check = NULL;

                  check = g_ptr_array_index (checks, i);
                  if (check != NULL && gtk_check_button_get_active (check))
                    {
                      entry = g_list_model_get_item (cb_group_model, i);
                      break;
                    }
                }

              if (entry != NULL)
                transact (self, entry, should_remove, cb_source);
            }
        }
      else if (cb_entry != NULL)
        transact (self, cb_entry, should_remove, cb_source);
    }
}

static void
update_dialog_response (ShukUpdateDialog *dialog,
                        const char     *response,
                        ShukWindow       *self)
{
  g_autoptr (GListModel) accepted_model = NULL;

  accepted_model = shuk_update_dialog_was_accepted (dialog);
  if (accepted_model != NULL)
    {
      GListModel          *updates     = NULL;
      guint                n_updates   = 0;
      g_autofree ShukEntry **updates_buf = NULL;

      updates     = shuk_state_info_get_available_updates (self->state);
      n_updates   = g_list_model_get_n_items (updates);
      updates_buf = g_malloc_n (n_updates, sizeof (*updates_buf));

      for (guint i = 0; i < n_updates; i++)
        updates_buf[i] = g_list_model_get_item (updates, i);
      update (self, updates_buf, n_updates);

      for (guint i = 0; i < n_updates; i++)
        g_object_unref (updates_buf[i]);
      shuk_state_info_set_available_updates (
          self->state, NULL);
    }
}

ShukWindow *
shuk_window_new (ShukStateInfo *state)
{
  ShukWindow     *window = NULL;
  ShukMainConfig *config = NULL;

  g_return_val_if_fail (SHUK_IS_STATE_INFO (state), NULL);

  window        = g_object_new (SHUK_TYPE_WINDOW, NULL);
  window->state = g_object_ref (state);

  /* upstream 18e35a0 + f628b7e: vendors can opt into starting on the
     curated page; skip it when the curated provider is empty */
  config = shuk_state_info_get_main_config (state);
  if (config != NULL && shuk_main_config_get_start_on_curated (config))
    {
      ShukContentProvider *curated_provider = NULL;

      curated_provider = shuk_state_info_get_curated_provider (state);
      if (curated_provider != NULL &&
          g_list_model_get_n_items (G_LIST_MODEL (curated_provider)) > 0)
        adw_view_stack_set_visible_child_name (window->main_view_stack, "browse");
    }

  g_signal_connect_object (state,
                           "notify::busy",
                           G_CALLBACK (app_busy_changed),
                           window, G_CONNECT_SWAPPED);
  g_signal_connect_object (state,
                           "notify::checking-for-updates",
                           G_CALLBACK (checking_for_updates_changed),
                           window, G_CONNECT_SWAPPED);

  /* these seem unsafe but ShukApplication never
   * changes the objects we are connecting to
   */
  g_signal_connect_object (shuk_state_info_get_transaction_manager (state),
                           "notify::active",
                           G_CALLBACK (transactions_active_changed),
                           window, G_CONNECT_SWAPPED);
  g_signal_connect_object (shuk_state_info_get_transaction_manager (state),
                           "notify::has-transactions",
                           G_CALLBACK (has_transactions_changed),
                           window, G_CONNECT_SWAPPED);
  g_signal_connect_object (shuk_state_info_get_curated_provider (state),
                           "notify::has-inputs",
                           G_CALLBACK (has_inputs_changed),
                           window, G_CONNECT_SWAPPED);

  g_object_notify_by_pspec (G_OBJECT (window), props[PROP_STATE]);

  set_page (window);
  check_transactions (window);
  return window;
}

void
shuk_window_search (ShukWindow   *self,
                  const char *text)
{
  g_return_if_fail (SHUK_IS_WINDOW (self));
  search (self, text);
}

void
shuk_window_toggle_transactions (ShukWindow *self)
{
  g_return_if_fail (SHUK_IS_WINDOW (self));
  gtk_toggle_button_set_active (
      self->toggle_transactions,
      !gtk_toggle_button_get_active (
          self->toggle_transactions));
}

void
shuk_window_push_update_dialog (ShukWindow *self)
{
  GListModel *available_updates = NULL;
  AdwDialog  *update_dialog     = NULL;

  g_return_if_fail (SHUK_IS_WINDOW (self));

  available_updates = shuk_state_info_get_available_updates (self->state);
  g_return_if_fail (available_updates != NULL);

  update_dialog = shuk_update_dialog_new (available_updates);
  adw_dialog_set_content_width (update_dialog, 750);
  g_signal_connect (update_dialog, "response", G_CALLBACK (update_dialog_response), self);

  adw_dialog_present (update_dialog, GTK_WIDGET (self));
}

void
shuk_window_show_entry (ShukWindow *self,
                      ShukEntry  *entry)
{
  /* TODO: IMPLEMENT ME! */
  shuk_show_error_for_widget (
      GTK_WIDGET (self),
      _ ("The ability to inspect and install local .flatpak bundle files is coming soon! "
         "In the meantime, try running\n\n"
         "flatpak install --bundle your-bundle.flatpak\n\n"
         "on the command line."));
}

void
shuk_window_show_group (ShukWindow     *self,
                      ShukEntryGroup *group)
{
  ShukFullView        *full_view = NULL;
  AdwNavigationPage   *page      = NULL;
  const char          *title     = NULL;

  g_return_if_fail (SHUK_IS_WINDOW (self));
  g_return_if_fail (SHUK_IS_ENTRY_GROUP (group));

  full_view = create_full_view (self, group);

  title = shuk_entry_group_get_title (group);
  page  = adw_navigation_page_new (GTK_WIDGET (full_view), title != NULL ? title : "");

  g_object_set_data_full (
      G_OBJECT (page), "shuk-entry-group",
      g_object_ref (group), g_object_unref);

  g_signal_connect_object (page, "showing", G_CALLBACK (full_view_page_shown_cb), self, 0);
  g_signal_connect_object (page, "hidden", G_CALLBACK (full_view_page_hidden_cb), self, 0);

  adw_navigation_view_push (self->navigation_view, page);

  if (self->debug_id_label != NULL)
    gtk_label_set_text (self->debug_id_label, shuk_entry_group_get_id (group));
}

void
shuk_window_add_toast (ShukWindow *self,
                     AdwToast *toast)
{
  g_return_if_fail (SHUK_IS_WINDOW (self));
  g_return_if_fail (ADW_IS_TOAST (toast));

  adw_toast_overlay_add_toast (self->toasts, toast);
}

ShukStateInfo *
shuk_window_get_state_info (ShukWindow *self)
{
  g_return_val_if_fail (SHUK_IS_WINDOW (self), NULL);
  return self->state;
}

/* fork: minimal stand-in for upstream bz_window_bulk_install, which is
   built on the upstream transaction-dialog chain the fork does not have.
   Collects every entry of the given groups and queues a single install
   transaction behind a confirmation dialog. */

typedef struct
{
  ShukWindow *self;
  GPtrArray  *entries;
} BulkInstallData;

static void
bulk_install_data_free (gpointer ptr)
{
  BulkInstallData *data = ptr;

  if (data == NULL)
    return;

  if (data->entries != NULL)
    g_ptr_array_unref (data->entries);

  g_free (data);
}

static void
bulk_install_response_cb (AdwAlertDialog *alert,
                          const char     *response,
                          gpointer        user_data)
{
  BulkInstallData *data = user_data;

  if (g_strcmp0 (response, "install") != 0)
    return;

  shuk_transaction_manager_add (
      shuk_state_info_get_transaction_manager (data->self->state),
      shuk_transaction_new_full (
          (ShukEntry **) data->entries->pdata,
          data->entries->len,
          NULL, 0,
          NULL, 0));
}

void
shuk_window_bulk_install (ShukWindow *self,
                          GListModel *groups)
{
  g_autoptr (AdwDialog) alert       = NULL;
  g_autofree char      *heading     = NULL;
  g_autofree char      *body        = NULL;
  BulkInstallData      *data        = NULL;
  guint                 n_entries   = 0;
  guint                 n_groups    = 0;

  g_return_if_fail (SHUK_IS_WINDOW (self));
  g_return_if_fail (G_IS_LIST_MODEL (groups));

  data          = g_new0 (BulkInstallData, 1);
  data->self    = self;
  data->entries = g_ptr_array_new_with_free_func (g_object_unref);

  n_groups = g_list_model_get_n_items (groups);
  for (guint i = 0; i < n_groups; i++)
    {
      g_autoptr (ShukEntryGroup) group = NULL;
      g_autoptr (GListModel)     model = NULL;
      guint                      n;

      group = g_list_model_get_item (groups, i);
      if (group == NULL)
        continue;

      model = shuk_entry_group_get_model (group);
      if (model == NULL)
        continue;

      n = g_list_model_get_n_items (model);
      for (guint j = 0; j < n; j++)
        {
          g_autoptr (ShukEntry) entry = NULL;

          entry = g_list_model_get_item (model, j);
          if (entry == NULL)
            continue;

          g_ptr_array_add (data->entries, g_steal_pointer (&entry));
          n_entries++;
        }
    }

  if (n_entries == 0)
    {
      bulk_install_data_free (data);
      return;
    }

  heading = g_strdup_printf (_ ("Install %u applications?"), n_entries);
  body    = g_strdup_printf (_ (
      "This will install %u applications. "
      "May install additional shared components."),
      n_entries);

  alert = adw_alert_dialog_new (NULL, NULL);

  adw_alert_dialog_set_heading (ADW_ALERT_DIALOG (alert), heading);
  adw_alert_dialog_set_body (ADW_ALERT_DIALOG (alert), body);

  adw_alert_dialog_add_responses (ADW_ALERT_DIALOG (alert),
                                  "cancel", _ ("Cancel"),
                                  "install", _ ("Install"),
                                  NULL);

  adw_alert_dialog_set_response_appearance (ADW_ALERT_DIALOG (alert), "install", ADW_RESPONSE_SUGGESTED);
  adw_alert_dialog_set_default_response (ADW_ALERT_DIALOG (alert), "install");
  adw_alert_dialog_set_close_response (ADW_ALERT_DIALOG (alert), "cancel");

  g_object_set_data_full (
      G_OBJECT (alert), "bulk-install-data",
      data,
      (GDestroyNotify) bulk_install_data_free);

  g_signal_connect_object (
      alert, "response", G_CALLBACK (bulk_install_response_cb),
      data, 0);

  adw_dialog_present (alert, GTK_WIDGET (self));
}

static void
transact (ShukWindow  *self,
          ShukEntry   *entry,
          gboolean   remove,
          GtkWidget *source)
{
  g_autoptr (ShukTransaction) transaction = NULL;
  GdkPaintable *icon                    = NULL;
  GtkWidget    *transaction_target      = NULL;

  if (remove)
    transaction = shuk_transaction_new_full (
        NULL, 0,
        NULL, 0,
        &entry, 1);
  else
    transaction = shuk_transaction_new_full (
        &entry, 1,
        NULL, 0,
        NULL, 0);

  shuk_transaction_manager_add (
      shuk_state_info_get_transaction_manager (self->state),
      transaction);

  if (source == NULL)
    source = GTK_WIDGET (self->navigation_view);

  if (adw_overlay_split_view_get_show_sidebar (self->split_view))
    transaction_target = GTK_WIDGET (self->toggle_transactions_sidebar);
  else
    transaction_target = GTK_WIDGET (self->toggle_transactions);

  icon = shuk_entry_get_icon_paintable (entry);
  if (icon != NULL)
    {
      g_autoptr (ShukComet) comet = NULL;

      if (remove)
        {
          AdwStyleManager *style_manager = adw_style_manager_get_default ();
          gboolean         is_dark       = adw_style_manager_get_dark (style_manager);
          GdkRGBA          destructive_color;

          if (is_dark)
            destructive_color = (GdkRGBA) { 0.3, 0.2, 0.21, 0.6 };
          else
            destructive_color = (GdkRGBA) { 0.95, 0.84, 0.84, 0.6 };

          shuk_comet_overlay_set_pulse_color (self->comet_overlay, &destructive_color);
        }
      else
        shuk_comet_overlay_set_pulse_color (self->comet_overlay, NULL);

      comet = g_object_new (
          SHUK_TYPE_COMET,
          "from", remove ? transaction_target : source,
          "to", remove ? source : transaction_target,
          "paintable", icon,
          NULL);
      shuk_comet_overlay_spawn (self->comet_overlay, comet);
    }
}

static void
try_transact (ShukWindow     *self,
              ShukEntry      *entry,
              ShukEntryGroup *group,
              gboolean      remove,
              gboolean      auto_confirm,
              GtkWidget    *source)
{
  g_autoptr (DexFuture) base_future = NULL;
  g_autoptr (TransactData) data     = NULL;

  g_return_if_fail (entry != NULL || group != NULL);

  if (shuk_state_info_get_busy (self->state))
    {
      adw_toast_overlay_add_toast (
          self->toasts,
          adw_toast_new_format (_ ("Can't do that right now!")));
      return;
    }

  if (group != NULL)
    base_future = shuk_entry_group_dup_all_into_model (group);
  else if (entry != NULL)
    base_future = dex_future_new_for_object (entry);

  data               = transact_data_new ();
  data->self         = self;
  data->group        = shuk_object_maybe_ref (group);
  data->remove       = remove;
  data->auto_confirm = auto_confirm;
  data->source       = shuk_object_maybe_ref (source);

  dex_clear (&self->transact_future);
  self->transact_future = dex_future_finally (
      g_steal_pointer (&base_future),
      (DexFutureCallback) ready_to_transact,
      transact_data_ref (data), transact_data_unref);
}

static gboolean
should_skip_entry (ShukEntry *entry,
                   gboolean remove)
{
  gboolean is_installed;

  if (shuk_entry_is_holding (entry))
    return TRUE;

  is_installed = shuk_entry_is_installed (entry);

  return (!remove && is_installed) || (remove && !is_installed);
}

static GtkWidget *
create_entry_radio_button (ShukEntry    *entry,
                           GtkWidget **out_radio)
{
  GtkWidget       *row;
  GtkWidget       *radio;
  g_autofree char *label;

  label = g_strdup (shuk_entry_get_unique_id (entry));

  row = adw_action_row_new ();
  adw_preferences_row_set_title (ADW_PREFERENCES_ROW (row), label);

  radio = gtk_check_button_new ();
  adw_action_row_add_prefix (ADW_ACTION_ROW (row), radio);
  adw_action_row_set_activatable_widget (ADW_ACTION_ROW (row), radio);

  if (out_radio != NULL)
    *out_radio = radio;

  return row;
}

static int
create_entry_radio_buttons (AdwAlertDialog *alert,
                            GListModel     *model,
                            gboolean        remove)
{
  GtkWidget *listbox                = NULL;
  g_autoptr (GPtrArray) radios      = NULL;
  GtkCheckButton *first_valid_radio = NULL;
  guint           n_entries         = 0;
  int             n_valid_radios    = 0;

  listbox = gtk_list_box_new ();
  gtk_list_box_set_selection_mode (GTK_LIST_BOX (listbox), GTK_SELECTION_NONE);
  gtk_widget_add_css_class (listbox, "boxed-list");

  radios            = g_ptr_array_new ();
  first_valid_radio = NULL;

  if (model != NULL)
    n_entries = g_list_model_get_n_items (model);
  n_valid_radios = 0;

  for (guint i = 0; i < n_entries; i++)
    {
      g_autoptr (ShukEntry) entry_variant = NULL;
      GtkWidget *row                    = NULL;
      GtkWidget *radio                  = NULL;

      entry_variant = g_list_model_get_item (model, i);

      if (should_skip_entry (entry_variant, remove))
        {
          g_ptr_array_add (radios, NULL);
          continue;
        }

      row = create_entry_radio_button (entry_variant, &radio);
      g_ptr_array_add (radios, radio);

      if (first_valid_radio != NULL)
        gtk_check_button_set_group (GTK_CHECK_BUTTON (radio), first_valid_radio);
      else
        {
          gtk_check_button_set_active (GTK_CHECK_BUTTON (radio), TRUE);
          first_valid_radio = GTK_CHECK_BUTTON (radio);
        }

      gtk_list_box_append (GTK_LIST_BOX (listbox), row);
      n_valid_radios++;
    }

  g_object_set_data_full (
      G_OBJECT (alert), "checks",
      g_steal_pointer (&radios),
      (GDestroyNotify) g_ptr_array_unref);

  if (n_valid_radios > 1)
    adw_alert_dialog_set_extra_child (alert, listbox);

  return n_valid_radios;
}

static void
configure_install_dialog (AdwAlertDialog *alert,
                          const char     *title,
                          const char     *id)
{
  g_autofree char *heading = NULL;

  heading = g_strdup_printf (_ ("Install %s?"), title);

  adw_alert_dialog_set_heading (alert, heading);
  adw_alert_dialog_set_body (alert, _ ("May install additional shared components"));

  adw_alert_dialog_add_responses (alert,
                                  "cancel", _ ("Cancel"),
                                  "install", _ ("Install"),
                                  NULL);

  adw_alert_dialog_set_response_appearance (alert, "install", ADW_RESPONSE_SUGGESTED);
  adw_alert_dialog_set_default_response (alert, "install");
  adw_alert_dialog_set_close_response (alert, "cancel");
}

static void
configure_remove_dialog (AdwAlertDialog *alert,
                         const char     *title,
                         const char     *id)
{
  g_autofree char *heading = NULL;

  heading = g_strdup_printf (_ ("Remove %s?"), title);

  adw_alert_dialog_set_heading (alert, heading);
  adw_alert_dialog_set_body (
      alert, g_strdup_printf (_ ("It will not be possible to use %s after it is uninstalled.\n\nSettings and user data will be kept."), title));

  adw_alert_dialog_add_responses (alert,
                                  "cancel", _ ("Cancel"),
                                  "remove", _ ("Remove"),
                                  NULL);

  adw_alert_dialog_set_response_appearance (alert, "remove", ADW_RESPONSE_DESTRUCTIVE);
  adw_alert_dialog_set_default_response (alert, "remove");
  adw_alert_dialog_set_close_response (alert, "cancel");
}

static AdwDialog *
create_confirmation_dialog (ShukWindow     *self,
                            ShukEntryGroup *group,
                            GListModel   *model,
                            ShukEntry      *entry,
                            GtkWidget    *source,
                            gboolean      remove,
                            int          *out_n_valid_radios)
{
  AdwDialog  *alert          = NULL;
  const char *title          = NULL;
  const char *id             = NULL;
  int         n_valid_radios = 0;

  alert          = adw_alert_dialog_new (NULL, NULL);
  title          = NULL;
  id             = NULL;
  n_valid_radios = 0;

  if (source != NULL)
    g_object_set_data_full (G_OBJECT (alert), "source",
                            g_object_ref (source), g_object_unref);

  if (model != NULL)
    {
      g_object_set_data_full (G_OBJECT (alert), "group",
                              g_object_ref (group), g_object_unref);
      g_object_set_data_full (G_OBJECT (alert), "model",
                              g_object_ref (model), g_object_unref);
      title = shuk_entry_group_get_title (group);
      id    = shuk_entry_group_get_id (group);
    }
  else
    {
      g_object_set_data_full (G_OBJECT (alert), "entry",
                              g_object_ref (entry), g_object_unref);
      title = shuk_entry_get_title (entry);
      id    = shuk_entry_get_id (entry);
    }

  if (remove)
    configure_remove_dialog (ADW_ALERT_DIALOG (alert), title, id);
  else
    configure_install_dialog (ADW_ALERT_DIALOG (alert), title, id);

  n_valid_radios = create_entry_radio_buttons (ADW_ALERT_DIALOG (alert), model, remove);

  if (out_n_valid_radios != NULL)
    *out_n_valid_radios = n_valid_radios;

  return alert;
}

static DexFuture *
ready_to_transact (DexFuture    *future,
                   TransactData *data)
{
  ShukWindow     *self             = data->self;
  ShukEntryGroup *group            = data->group;
  gboolean      remove           = data->remove;
  gboolean      auto_confirm     = data->auto_confirm;
  GtkWidget    *source           = data->source;
  g_autoptr (GError) local_error = NULL;
  const GValue *value            = NULL;
  g_autoptr (GListModel) model   = NULL;
  g_autoptr (ShukEntry) entry      = NULL;
  AdwDialog *alert               = NULL;
  int        n_valid_radios      = 0;

  value = dex_future_get_value (future, &local_error);
  if (value != NULL)
    {
      if (G_VALUE_HOLDS (value, G_TYPE_LIST_MODEL))
        model = g_value_dup_object (value);
      else
        entry = g_value_dup_object (value);

      alert = create_confirmation_dialog (self, group, model, entry, source, remove, &n_valid_radios);

      if (auto_confirm && n_valid_radios <= 1)
        {
          const char *response_id = remove ? "remove" : "install";
          g_object_ref_sink (alert);
          install_confirmation_response (ADW_ALERT_DIALOG (alert), (gchar *) response_id, self);
          g_object_unref (alert);
        }
      else
        {
          g_signal_connect (alert, "response",
                            G_CALLBACK (install_confirmation_response), self);
          adw_dialog_present (alert, GTK_WIDGET (self));
        }
    }
  else
    {
      shuk_show_error_for_widget (GTK_WIDGET (self), local_error->message);
    }

  dex_clear (&self->transact_future);
  return NULL;
}

static void
update (ShukWindow *self,
        ShukEntry **updates,
        guint     n_updates)
{
  g_autoptr (ShukTransaction) transaction = NULL;

  transaction = shuk_transaction_new_full (
      NULL, 0,
      updates, n_updates,
      NULL, 0);
  shuk_transaction_manager_add (
      shuk_state_info_get_transaction_manager (self->state),
      transaction);
}

static void
search (ShukWindow   *self,
        const char *initial)
{
  if (initial != NULL && *initial != '\0')
    {
      shuk_search_page_set_text (self->search_widget, initial);
    }

  adw_view_stack_set_visible_child_name (self->main_view_stack, "search");
  adw_navigation_view_pop_to_tag (self->navigation_view, "main");
  gtk_widget_grab_focus (GTK_WIDGET (self->search_widget));
}

static void
check_transactions (ShukWindow *self)
{
  gboolean has_transactions = FALSE;
  gboolean paused           = FALSE;
  gboolean active           = FALSE;

  has_transactions = shuk_transaction_manager_get_has_transactions (
      shuk_state_info_get_transaction_manager (self->state));
  adw_view_stack_set_visible_child_name (
      self->transactions_stack,
      has_transactions
          ? "content"
          : "empty");

  paused = gtk_toggle_button_get_active (self->transactions_pause);
  active = shuk_transaction_manager_get_active (
      shuk_state_info_get_transaction_manager (self->state));
  if (paused)
    {
      gtk_button_set_icon_name (GTK_BUTTON (self->transactions_pause), "media-playback-start-symbolic");
      gtk_widget_set_tooltip_text (GTK_WIDGET (self->transactions_pause), _ ("Resume Current Tasks"));
      gtk_widget_add_css_class (GTK_WIDGET (self->transactions_pause), "suggested-action");
    }
  else
    {
      gtk_button_set_icon_name (GTK_BUTTON (self->transactions_pause), "media-playback-pause-symbolic");
      gtk_widget_set_tooltip_text (GTK_WIDGET (self->transactions_pause), _ ("Pause Current Tasks"));
      gtk_widget_remove_css_class (GTK_WIDGET (self->transactions_pause), "suggested-action");
    }

  if (active)
    gtk_widget_add_css_class (GTK_WIDGET (self->transactions_stop), "destructive-action");
  else
    gtk_widget_remove_css_class (GTK_WIDGET (self->transactions_stop), "destructive-action");
}

static void
set_page (ShukWindow *self)
{
  if (self->state == NULL)
    return;

  if (shuk_state_info_get_busy (self->state))
    {
      gtk_stack_set_visible_child_name (self->main_stack, "loading");
      adw_navigation_view_pop_to_tag (self->navigation_view, "main");
    }
  else
    {
      gtk_stack_set_visible_child_name (self->main_stack, "main");
    }
}

/* Backport of upstream bazaar commit b26a141 (PR #1847): recreate the
   full view on each navigation so its entry/exit animations play
   correctly, instead of reusing a single static instance. */

static ShukFullView *
get_current_full_view (ShukWindow *self)
{
  AdwNavigationPage *page  = NULL;
  GtkWidget         *child = NULL;

  page  = adw_navigation_view_get_visible_page (self->navigation_view);
  if (page == NULL)
    return NULL;

  child = adw_navigation_page_get_child (page);
  if (SHUK_IS_FULL_VIEW (child))
    return SHUK_FULL_VIEW (child);

  return NULL;
}

static void
full_view_page_hidden_cb (AdwNavigationPage *page,
                          ShukWindow        *self)
{
  adw_navigation_page_set_child (page, NULL);
}

static void
full_view_page_shown_cb (AdwNavigationPage *page,
                         ShukWindow        *self)
{
  ShukEntryGroup *group     = NULL;
  GtkWidget      *existing  = NULL;
  ShukFullView   *full_view = NULL;

  existing = adw_navigation_page_get_child (page);
  if (SHUK_IS_FULL_VIEW (existing))
    return;

  group = SHUK_ENTRY_GROUP (g_object_get_data (G_OBJECT (page), "shuk-entry-group"));
  if (group == NULL)
    return;

  full_view = create_full_view (self, group);
  adw_navigation_page_set_child (page, GTK_WIDGET (full_view));
}

static GMenuModel *
create_primary_menu (void)
{
  /* Mirrors the primary_menu declared in shuk-window.blp; the full view
     renders its own hamburger menu from this model. Keep in sync. */
  GMenu *menu    = g_menu_new ();
  GMenu *section = g_menu_new ();

  g_menu_append (section, _ ("_Preferences"), "app.preferences");
  g_menu_append (section, _ ("_Keyboard Shortcuts"), "app.shortcuts");
  g_menu_append (section, _ ("_About Shuk"), "app.about");
  g_menu_append_section (menu, NULL, G_MENU_MODEL (section));

  section = g_menu_new ();
  g_menu_append (section, _ ("_Quit Shuk"), "app.quit");
  g_menu_append_section (menu, NULL, G_MENU_MODEL (section));

  return G_MENU_MODEL (menu);
}

/* Trampolines keeping the (window, source, view) callback convention that
   the former template signal bindings used. */

static void
full_view_install_trampoline (ShukWindow *self,
                              ShukFullView *view)
{
  full_view_install_cb (self, NULL, view);
}

static void
full_view_remove_trampoline (ShukWindow *self,
                             ShukFullView *view)
{
  full_view_remove_cb (self, NULL, view);
}

static void
install_addon_trampoline (ShukWindow *self,
                          ShukFullView *view,
                          ShukEntry *entry)
{
  install_addon_cb (self, entry, view);
}

static void
remove_addon_trampoline (ShukWindow *self,
                         ShukFullView *view,
                         ShukEntry *entry)
{
  remove_addon_cb (self, entry, view);
}

static ShukFullView *
create_full_view (ShukWindow      *self,
                  ShukEntryGroup *group)
{
  ShukFullView *full_view = NULL;

  full_view = SHUK_FULL_VIEW (g_object_new (SHUK_TYPE_FULL_VIEW, NULL));

  g_object_set (
      full_view,
      "state", self->state,
      "transaction-manager", shuk_state_info_get_transaction_manager (self->state),
      "main-menu", create_primary_menu (),
      NULL);

  g_object_bind_property (
      self->split_view, "show-sidebar",
      full_view, "show-sidebar",
      G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE);

  g_signal_connect_data (full_view, "install", G_CALLBACK (full_view_install_trampoline), self, NULL, G_CONNECT_SWAPPED);
  g_signal_connect_data (full_view, "remove", G_CALLBACK (full_view_remove_trampoline), self, NULL, G_CONNECT_SWAPPED);
  g_signal_connect_data (full_view, "install-addon", G_CALLBACK (install_addon_trampoline), self, NULL, G_CONNECT_SWAPPED);
  g_signal_connect_data (full_view, "remove-addon", G_CALLBACK (remove_addon_trampoline), self, NULL, G_CONNECT_SWAPPED);

  shuk_full_view_set_entry_group (full_view, group);

  return full_view;
}
