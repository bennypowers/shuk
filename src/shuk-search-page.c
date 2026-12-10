/* shuk-search-page.c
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

#include <glib/gi18n.h>

#include "shuk-apps-page.h"
#include "shuk-async-texture.h"
#include "shuk-category-tile.h"
#include "shuk-dynamic-list-view.h"
#include "shuk-group-tile-css-watcher.h"
#include "shuk-rich-app-tile.h"
#include "shuk-screenshot.h"
#include "shuk-search-bar.h"
#include "shuk-search-result.h"
#include "shuk-search-page.h"
#include "shuk-util.h"

struct _ShukSearchPage
{
  AdwBin parent_instance;

  ShukStateInfo  *state;
  ShukEntryGroup *selected;
  gboolean      remove;
  gboolean      search_in_progress;

  ShukContentProvider *blocklists_provider;
  ShukContentProvider *txt_blocklists_provider;
  GListStore        *search_model;
  GtkSelectionModel *selection_model;
  guint              search_update_timeout;
  DexFuture         *search_query;

  /* Template widgets */
  ShukSearchBar *search_bar;
  GtkBox        *content_box;
  GtkStack      *search_stack;
  GtkGridView   *grid_view;
};

G_DEFINE_FINAL_TYPE (ShukSearchPage, shuk_search_page, ADW_TYPE_BIN)

enum
{
  PROP_0,

  PROP_STATE,
  PROP_TEXT,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

enum
{
  SIGNAL_SELECT,

  LAST_SIGNAL,
};
static guint signals[LAST_SIGNAL];

static void
search_changed (ShukSearchPage *self,
                GtkEditable    *editable);

static void
search_activate (ShukSearchPage *self,
                 ShukSearchBar  *search_bar);

static void
grid_activate (GtkGridView    *grid_view,
               guint           position,
               ShukSearchPage *self);

static void
invalidating_state_prop_changed (ShukSearchPage *self,
                                 GParamSpec     *pspec,
                                 ShukStateInfo    *info);

static void
blocklists_items_changed (ShukSearchPage *self,
                          guint           position,
                          guint           removed,
                          guint           added,
                          GListModel     *model);

static DexFuture *
search_query_then (DexFuture *future,
                   GWeakRef  *wr);

static void
update_filter (ShukSearchPage *self);

static void
emit_idx (ShukSearchPage *self,
          GListModel     *model,
          guint           selected_idx);

static gboolean
shuk_search_page_grab_focus (GtkWidget *widget)
{
  ShukSearchPage *self = SHUK_SEARCH_PAGE (widget);

  return gtk_widget_grab_focus (GTK_WIDGET (self->search_bar));
}

static void
shuk_search_page_dispose (GObject *object)
{
  ShukSearchPage *self = SHUK_SEARCH_PAGE (object);

  if (self->state != NULL)
    g_signal_handlers_disconnect_by_func (self->state, invalidating_state_prop_changed, self);
  if (self->blocklists_provider != NULL)
    g_signal_handlers_disconnect_by_func (self->blocklists_provider, blocklists_items_changed, self);
  if (self->txt_blocklists_provider != NULL)
    g_signal_handlers_disconnect_by_func (self->txt_blocklists_provider, blocklists_items_changed, self);

  g_clear_handle_id (&self->search_update_timeout, g_source_remove);
  dex_clear (&self->search_query);

  g_clear_object (&self->state);
  g_clear_object (&self->selected);
  g_clear_object (&self->blocklists_provider);
  g_clear_object (&self->txt_blocklists_provider);
  g_clear_object (&self->search_model);
  g_clear_object (&self->selection_model);

  G_OBJECT_CLASS (shuk_search_page_parent_class)->dispose (object);
}

static void
shuk_search_page_get_property (GObject    *object,
                               guint       prop_id,
                               GValue     *value,
                               GParamSpec *pspec)
{
  ShukSearchPage *self = SHUK_SEARCH_PAGE (object);

  switch (prop_id)
    {
    case PROP_STATE:
      g_value_set_object (value, shuk_search_page_get_state (self));
      break;
    case PROP_TEXT:
      g_value_set_string (value, shuk_search_page_get_text (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_search_page_set_property (GObject      *object,
                               guint         prop_id,
                               const GValue *value,
                               GParamSpec   *pspec)
{
  ShukSearchPage *self = SHUK_SEARCH_PAGE (object);

  switch (prop_id)
    {
    case PROP_STATE:
      shuk_search_page_set_state (self, g_value_get_object (value));
      break;
    case PROP_TEXT:
      shuk_search_page_set_text (self, g_value_get_string (value));
      break;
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
is_zero (gpointer object,
         int      value)
{
  return value == 0;
}

static gboolean
is_null (gpointer object,
         GObject *value)
{
  return value == NULL;
}

static gboolean
is_empty (gpointer    object,
          GListModel *model)
{
  if (model == NULL)
    return TRUE;
  return g_list_model_get_n_items (model) == 0;
}

static char *
idx_to_string (gpointer object,
               guint    value)
{
  return g_strdup_printf ("%d", value + 1);
}

static char *
score_to_string (gpointer object,
                 double   value)
{
  return g_strdup_printf ("%0.1f", value);
}

static char *
no_results_found_subtitle (gpointer    object,
                           const char *search_text)
{
  if (search_text == NULL || *search_text == '\0')
    return g_strdup ("");

  return g_strdup_printf (_ ("No results found for \"%s\" in Flathub"), search_text);
}

static void
action_move (GtkWidget  *widget,
             const char *action_name,
             GVariant   *parameter)
{
  ShukSearchPage    *self     = SHUK_SEARCH_PAGE (widget);
  GtkSelectionModel *model    = NULL;
  guint              selected = 0;
  guint              n_items  = 0;

  model   = gtk_grid_view_get_model (self->grid_view);
  n_items = g_list_model_get_n_items (G_LIST_MODEL (model));

  if (n_items == 0)
    return;

  selected = gtk_single_selection_get_selected (GTK_SINGLE_SELECTION (model));

  if (selected == GTK_INVALID_LIST_POSITION)
    selected = 0;
  else
    {
      int offset = 0;

      offset = g_variant_get_int32 (parameter);
      if (offset < 0 && ABS (offset) > selected)
        selected = n_items + (offset % -(int) n_items);
      else
        selected = (selected + offset) % n_items;
    }

  gtk_widget_activate_action (GTK_WIDGET (self->grid_view), "list.scroll-to-item", "u", selected);
}

static void
apps_page_select_cb (ShukSearchPage *self,
                     ShukEntryGroup   *group,
                     ShukAppsPage     *page)
{
  g_signal_emit (self, signals[SIGNAL_SELECT], 0, group, FALSE);
}

static void
category_clicked (ShukFlathubCategory *category,
                  GtkButton         *button)
{
  GtkWidget         *self      = NULL;
  GtkWidget         *nav_view  = NULL;
  AdwNavigationPage *apps_page = NULL;

  self = gtk_widget_get_ancestor (GTK_WIDGET (button), SHUK_TYPE_SEARCH_PAGE);
  g_assert (self != NULL);

  nav_view = gtk_widget_get_ancestor (GTK_WIDGET (self), ADW_TYPE_NAVIGATION_VIEW);
  g_assert (nav_view != NULL);

  apps_page = shuk_apps_page_new_from_category (category);

  g_signal_connect_swapped (
      apps_page, "select",
      G_CALLBACK (apps_page_select_cb), self);

  adw_navigation_view_push (ADW_NAVIGATION_VIEW (nav_view), apps_page);
}

static void
bind_category_tile_cb (ShukSearchPage    *self,
                       ShukCategoryTile    *tile,
                       ShukFlathubCategory *category,
                       ShukDynamicListView *view)
{
  g_signal_connect_swapped (tile, "clicked", G_CALLBACK (category_clicked), category);
}

static void
unbind_category_tile_cb (ShukSearchPage    *self,
                         ShukCategoryTile    *tile,
                         ShukFlathubCategory *category,
                         ShukDynamicListView *view)
{
  g_signal_handlers_disconnect_by_func (tile, category_clicked, category);
}

static void
tile_activated_cb (GtkListItem   *list_item,
                   ShukRichAppTile *tile)
{
  ShukSearchPage *self   = NULL;
  ShukSearchResult *result = NULL;
  ShukEntryGroup   *group  = NULL;

  g_assert (GTK_IS_LIST_ITEM (list_item));
  g_assert (SHUK_IS_RICH_APP_TILE (tile));

  self = SHUK_SEARCH_PAGE (gtk_widget_get_ancestor (GTK_WIDGET (tile),
                                                    SHUK_TYPE_SEARCH_PAGE));

  result = gtk_list_item_get_item (list_item);
  group  = shuk_search_result_get_group (result);

  g_signal_emit (self, signals[SIGNAL_SELECT], 0, group, FALSE);
}

static void
tile_install_clicked_cb (GtkListItem   *list_item,
                         ShukRichAppTile *tile)
{
  ShukSearchPage *self   = NULL;
  ShukSearchResult *result = NULL;
  ShukEntryGroup   *group  = NULL;

  self = SHUK_SEARCH_PAGE (gtk_widget_get_ancestor (GTK_WIDGET (tile), SHUK_TYPE_SEARCH_PAGE));
  g_assert (self != NULL);

  result = gtk_list_item_get_item (list_item);
  group  = shuk_search_result_get_group (result);

  g_signal_emit (self, signals[SIGNAL_SELECT], 0, group, TRUE);
}

static void
shuk_search_page_class_init (ShukSearchPageClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_search_page_dispose;
  object_class->get_property = shuk_search_page_get_property;
  object_class->set_property = shuk_search_page_set_property;

  widget_class->grab_focus = shuk_search_page_grab_focus;

  props[PROP_STATE] =
      g_param_spec_object (
          "state",
          NULL, NULL,
          SHUK_TYPE_STATE_INFO,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  props[PROP_TEXT] =
      g_param_spec_string (
          "text",
          NULL, NULL, NULL,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);
  g_object_class_install_properties (object_class, LAST_PROP, props);

  signals[SIGNAL_SELECT] =
      g_signal_new (
          "select",
          G_OBJECT_CLASS_TYPE (klass),
          G_SIGNAL_RUN_FIRST,
          0,
          NULL, NULL,
          NULL,
          G_TYPE_NONE, 2,
          SHUK_TYPE_ENTRY_GROUP,
          G_TYPE_BOOLEAN);

  g_type_ensure (SHUK_TYPE_ASYNC_TEXTURE);
  g_type_ensure (SHUK_TYPE_CATEGORY_TILE);
  g_type_ensure (SHUK_TYPE_DYNAMIC_LIST_VIEW);
  g_type_ensure (SHUK_TYPE_GROUP_TILE_CSS_WATCHER);
  g_type_ensure (SHUK_TYPE_RICH_APP_TILE);
  g_type_ensure (SHUK_TYPE_SCREENSHOT);
  g_type_ensure (SHUK_TYPE_SEARCH_RESULT);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-search-page.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukSearchPage, search_bar);
  gtk_widget_class_bind_template_child (widget_class, ShukSearchPage, content_box);
  gtk_widget_class_bind_template_child (widget_class, ShukSearchPage, search_stack);
  gtk_widget_class_bind_template_child (widget_class, ShukSearchPage, grid_view);
  gtk_widget_class_bind_template_callback (widget_class, bind_category_tile_cb);
  gtk_widget_class_bind_template_callback (widget_class, unbind_category_tile_cb);
  gtk_widget_class_bind_template_callback (widget_class, tile_install_clicked_cb);
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_zero);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, is_empty);
  gtk_widget_class_bind_template_callback (widget_class, idx_to_string);
  gtk_widget_class_bind_template_callback (widget_class, score_to_string);
  gtk_widget_class_bind_template_callback (widget_class, no_results_found_subtitle);
  gtk_widget_class_bind_template_callback (widget_class, tile_activated_cb);
  gtk_widget_class_bind_template_callback (widget_class, search_activate);
  gtk_widget_class_bind_template_callback (widget_class, search_changed);

  gtk_widget_class_install_action (widget_class, "move", "i", action_move);
}

static void
shuk_search_page_init (ShukSearchPage *self)
{
  self->search_model = g_list_store_new (SHUK_TYPE_SEARCH_RESULT);

  gtk_widget_init_template (GTK_WIDGET (self));

  /* TODO: move all this to blueprint */

  self->selection_model = GTK_SELECTION_MODEL (gtk_no_selection_new (NULL));
  gtk_no_selection_set_model (GTK_NO_SELECTION (self->selection_model), G_LIST_MODEL (self->search_model));
  gtk_grid_view_set_model (self->grid_view, self->selection_model);

  g_signal_connect (self->grid_view, "activate", G_CALLBACK (grid_activate), self);
}

GtkWidget *
shuk_search_page_new (GListModel *model,
                      const char *initial)
{
  ShukSearchPage *self = NULL;

  self = g_object_new (
      SHUK_TYPE_SEARCH_PAGE,
      "model", model,
      NULL);

  if (initial != NULL)
    gtk_editable_set_text (GTK_EDITABLE (self->search_bar), initial);

  return GTK_WIDGET (self);
}

ShukEntryGroup *
shuk_search_page_get_selected (ShukSearchPage *self,
                               gboolean       *remove)
{
  g_return_val_if_fail (SHUK_IS_SEARCH_PAGE (self), NULL);

  if (remove != NULL)
    *remove = self->remove;
  return self->selected;
}

void
shuk_search_page_set_state (ShukSearchPage *self,
                            ShukStateInfo    *state)
{
  g_return_if_fail (SHUK_IS_SEARCH_PAGE (self));

  if (self->state != NULL)
    g_signal_handlers_disconnect_by_func (self->state, invalidating_state_prop_changed, self);
  g_clear_object (&self->state);

  if (self->blocklists_provider != NULL)
    g_signal_handlers_disconnect_by_func (self->blocklists_provider, blocklists_items_changed, self);
  g_clear_object (&self->blocklists_provider);

  if (self->txt_blocklists_provider != NULL)
    g_signal_handlers_disconnect_by_func (self->txt_blocklists_provider, blocklists_items_changed, self);
  g_clear_object (&self->txt_blocklists_provider);

  if (state != NULL)
    {
      self->state = g_object_ref (state);
      g_signal_connect_swapped (
          state,
          "notify::hide-eol",
          G_CALLBACK (invalidating_state_prop_changed),
          self);
      g_signal_connect_swapped (
          state,
          "notify::show-only-foss",
          G_CALLBACK (invalidating_state_prop_changed),
          self);
      g_signal_connect_swapped (
          state,
          "notify::show-only-flathub",
          G_CALLBACK (invalidating_state_prop_changed),
          self);

      g_object_get (
          state,
          "blocklists-provider", &self->blocklists_provider,
          "txt-blocklists-provider", &self->txt_blocklists_provider,
          NULL);
      if (self->blocklists_provider != NULL)
        g_signal_connect_data (
            self->blocklists_provider,
            "items-changed",
            G_CALLBACK (blocklists_items_changed),
            self, NULL,
            G_CONNECT_SWAPPED | G_CONNECT_AFTER);
      if (self->txt_blocklists_provider != NULL)
        g_signal_connect_data (
            self->txt_blocklists_provider,
            "items-changed",
            G_CALLBACK (blocklists_items_changed),
            self, NULL,
            G_CONNECT_SWAPPED | G_CONNECT_AFTER);
    }

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_STATE]);
}

ShukStateInfo *
shuk_search_page_get_state (ShukSearchPage *self)
{
  g_return_val_if_fail (SHUK_IS_SEARCH_PAGE (self), NULL);
  return self->state;
}

void
shuk_search_page_set_text (ShukSearchPage *self,
                           const char     *text)
{
  g_return_if_fail (SHUK_IS_SEARCH_PAGE (self));

  gtk_editable_set_text (GTK_EDITABLE (self->search_bar), text);
  if (text != NULL)
    gtk_editable_set_position (GTK_EDITABLE (self->search_bar), g_utf8_strlen (text, -1));

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_TEXT]);
}

const char *
shuk_search_page_get_text (ShukSearchPage *self)
{
  g_return_val_if_fail (SHUK_IS_SEARCH_PAGE (self), NULL);
  return gtk_editable_get_text (GTK_EDITABLE (self->search_bar));
}

void
shuk_search_page_refresh (ShukSearchPage *self)
{
  g_return_if_fail (SHUK_IS_SEARCH_PAGE (self));
  update_filter (self);
}

gboolean
shuk_search_page_ensure_active (ShukSearchPage *self,
                                const char     *initial)
{
  gboolean result = FALSE;

  g_return_val_if_fail (SHUK_IS_SEARCH_PAGE (self), FALSE);

  result = gtk_widget_grab_focus (GTK_WIDGET (self));
  shuk_search_page_set_text (self, initial);

  return result;
}

static void
search_changed (ShukSearchPage *self,
                GtkEditable    *editable)
{
  GSettings   *settings = NULL;
  const char  *text     = NULL;

  text = gtk_editable_get_text (editable);

  g_clear_handle_id (&self->search_update_timeout, g_source_remove);

  settings = shuk_state_info_get_settings (self->state);
  if (text != NULL && *text != '\0' &&
      settings != NULL &&
      g_settings_get_boolean (settings, "search-debounce"))
    {
      self->search_update_timeout = g_timeout_add_once (
          300, (GSourceOnceFunc) update_filter, self);
      shuk_search_bar_set_busy (SHUK_SEARCH_BAR (editable), TRUE);
    }
  else
    update_filter (self);
}

static void
search_activate (ShukSearchPage *self,
                 ShukSearchBar  *search_bar)
{
  GtkSelectionModel *model          = NULL;
  guint              n_items        = 0;
  g_autoptr (ShukSearchResult) result = NULL;
  ShukEntryGroup *group               = NULL;

  g_clear_object (&self->selected);

  model   = gtk_grid_view_get_model (self->grid_view);
  n_items = g_list_model_get_n_items (G_LIST_MODEL (model));

  if (n_items > 0)
    {
      result = g_list_model_get_item (G_LIST_MODEL (model), 0);
      group  = shuk_search_result_get_group (result);

      if (shuk_entry_group_get_installable_and_available (group) > 0 ||
          shuk_entry_group_get_removable_and_available (group) > 0)
        {
          g_signal_emit (self, signals[SIGNAL_SELECT], 0, group, TRUE);
        }
    }
}

static void
grid_activate (GtkGridView    *grid_view,
               guint           position,
               ShukSearchPage *self)
{
  GtkSelectionModel *model = NULL;

  model = gtk_grid_view_get_model (self->grid_view);
  emit_idx (self, G_LIST_MODEL (model), position);
}

static void
invalidating_state_prop_changed (ShukSearchPage *self,
                                 GParamSpec     *pspec,
                                 ShukStateInfo    *info)
{
  update_filter (self);
}

static void
blocklists_items_changed (ShukSearchPage *self,
                          guint           position,
                          guint           removed,
                          guint           added,
                          GListModel     *model)
{
  update_filter (self);
}

static DexFuture *
search_query_then (DexFuture *future,
                   GWeakRef  *wr)
{
  g_autoptr (ShukSearchPage) self = NULL;
  GPtrArray    *results             = NULL;
  guint        old_length          = 0;
  const char  *page_name           = NULL;
  const char  *search_text         = NULL;

  shuk_weak_get_or_return_reject (self, wr);

  results     = g_value_get_boxed (dex_future_get_value (future, NULL));
  old_length  = g_list_model_get_n_items (G_LIST_MODEL (self->search_model));
  search_text = gtk_editable_get_text (GTK_EDITABLE (self->search_bar));

  g_list_store_splice (
      self->search_model,
      0, old_length,
      (gpointer *) results->pdata, results->len);
  shuk_search_bar_set_busy (self->search_bar, FALSE);

  if (results->len > 0)
    {
      page_name = "results";
      gtk_widget_activate_action (GTK_WIDGET (self->grid_view), "list.scroll-to-item", "u", 0);
    }
  else
    {
      page_name = (search_text && *search_text) ? "no-results" : "empty";
    }

  if (search_text != NULL && *search_text != '\0')
    {
      g_autofree char *message = NULL;

      message = results->len == 0
        ? g_strdup (_("No applications found"))
        : g_strdup_printf (ngettext ("One application found",
                                     "%u applications found",
                                     results->len),
                           results->len);

      gtk_accessible_announce (GTK_ACCESSIBLE (self), message,
                               GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_MEDIUM);
    }

  gtk_stack_set_visible_child_name (self->search_stack, page_name);

  dex_clear (&self->search_query);
  return NULL;
}

static void
update_filter (ShukSearchPage *self)
{
  ShukSearchEngine *engine           = NULL;
  const char     *search_text      = NULL;
  g_autoptr (GStrvBuilder) builder = NULL;
  guint n_terms                    = 0;
  g_auto (GStrv) terms             = NULL;
  g_autoptr (DexFuture) future     = NULL;
  g_autofree gchar **tokens        = NULL;

  g_clear_handle_id (&self->search_update_timeout, g_source_remove);
  dex_clear (&self->search_query);

  shuk_search_bar_set_busy (self->search_bar, FALSE);

  if (self->state == NULL)
    return;
  engine = shuk_state_info_get_search_engine (self->state);
  if (engine == NULL)
    return;

  search_text = gtk_editable_get_text (GTK_EDITABLE (self->search_bar));

  if (search_text == NULL || *search_text == '\0')
    {
      g_list_store_remove_all (self->search_model);
      gtk_stack_set_visible_child_name (self->search_stack, "empty");
      return;
    }

  builder = g_strv_builder_new ();

  tokens = g_strsplit_set (search_text, " \t\n", -1);
  for (gchar **token = tokens; *token != NULL; token++)
    {
      if (**token != '\0')
        {
          g_strv_builder_take (builder, *token);
          n_terms++;
        }
      else
        g_free (*token);
    }

  if (n_terms == 0)
    {
      g_list_store_remove_all (self->search_model);
      gtk_stack_set_visible_child_name (self->search_stack, "empty");
      return;
    }

  terms = g_strv_builder_end (builder);

  self->search_in_progress = TRUE;

  future = shuk_search_engine_query (
      engine,
      (const char *const *) terms);
  shuk_search_bar_set_busy (self->search_bar, dex_future_is_pending (future));

  future = dex_future_then (
      future,
      (DexFutureCallback) search_query_then,
      shuk_track_weak (self), shuk_weak_release);
  self->search_query = g_steal_pointer (&future);
}

static void
emit_idx (ShukSearchPage *self,
          GListModel     *model,
          guint           selected_idx)
{
  g_autoptr (ShukSearchResult) result = NULL;
  ShukEntryGroup *group               = NULL;

  result = g_list_model_get_item (G_LIST_MODEL (model), selected_idx);
  group  = shuk_search_result_get_group (result);

  g_signal_emit (self, signals[SIGNAL_SELECT], 0, group, FALSE);
}
