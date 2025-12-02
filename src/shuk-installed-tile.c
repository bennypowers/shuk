/* bz-installed-tile.c
 *
 * Copyright 2025 Adam Masciola, Alexander Vanhee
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

#include "shuk-addons-dialog.h"
#include "shuk-entry-group.h"
#include "shuk-env.h"
#include "shuk-error.h"
#include "shuk-installed-page.h"
#include "shuk-installed-tile.h"
#include "shuk-state-info.h"

struct _ShukInstalledTile
{
  ShukListTile parent_instance;

  ShukEntryGroup *group;

  GtkPicture *icon_picture;
  GtkImage   *fallback_icon;
  GtkLabel   *title_label;
  GtkButton  *support_button;
  GtkButton  *addons_button;
  GtkButton  *remove_button;
};

G_DEFINE_FINAL_TYPE (ShukInstalledTile, shuk_installed_tile, SHUK_TYPE_LIST_TILE)

enum
{
  PROP_0,
  PROP_GROUP,
  LAST_PROP
};

static GParamSpec *props[LAST_PROP] = { 0 };

static ShukEntry *
find_entry_in_group (ShukEntryGroup *group,
                     gboolean (*test) (ShukEntry *entry),
                     GtkWidget *window,
                     GError   **error);

static gboolean
test_is_support (ShukEntry *entry);

static gboolean
test_has_addons (ShukEntry *entry);

static void
shuk_installed_tile_dispose (GObject *object)
{
  ShukInstalledTile *self = SHUK_INSTALLED_TILE (object);

  g_clear_object (&self->group);

  G_OBJECT_CLASS (shuk_installed_tile_parent_class)->dispose (object);
}

static void
shuk_installed_tile_get_property (GObject    *object,
                                guint       prop_id,
                                GValue     *value,
                                GParamSpec *pspec)
{
  ShukInstalledTile *self = SHUK_INSTALLED_TILE (object);

  switch (prop_id)
    {
    case PROP_GROUP:
      g_value_set_object (value, shuk_installed_tile_get_group (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_installed_tile_set_property (GObject      *object,
                                guint         prop_id,
                                const GValue *value,
                                GParamSpec   *pspec)
{
  ShukInstalledTile *self = SHUK_INSTALLED_TILE (object);

  switch (prop_id)
    {
    case PROP_GROUP:
      shuk_installed_tile_set_group (self, g_value_get_object (value));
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
is_null (gpointer object,
         GObject *value)
{
  return value == NULL;
}

static gboolean
is_zero (gpointer object,
         int      value)
{
  return value == 0;
}

static char *
format_size (gpointer object, guint64 value)
{
  return g_format_size (value);
}

static void
addon_transact_cb (ShukInstalledTile *self,
                   ShukEntry         *entry,
                   ShukAddonsDialog  *dialog)
{
  ShukInstalledPage *page      = NULL;
  gboolean         installed = FALSE;

  page = SHUK_INSTALLED_PAGE (gtk_widget_get_ancestor (GTK_WIDGET (self), SHUK_TYPE_INSTALLED_PAGE));
  g_assert (page != NULL);

  g_object_get (entry, "installed", &installed, NULL);

  if (installed)
    g_signal_emit_by_name (page, "remove-addon", entry);
  else
    g_signal_emit_by_name (page, "install-addon", entry);
}

static DexFuture *
support_fiber (ShukInstalledTile *tile)
{
  g_autoptr (GError) local_error = NULL;
  GtkWidget *window              = NULL;
  g_autoptr (ShukEntry) entry      = NULL;
  const char *url                = NULL;

  window = gtk_widget_get_ancestor (GTK_WIDGET (tile), GTK_TYPE_WINDOW);
  g_assert (window != NULL);

  entry = find_entry_in_group (tile->group, test_is_support, window, &local_error);
  if (entry == NULL)
    goto err;

  url = shuk_entry_get_donation_url (entry);
  g_app_info_launch_default_for_uri (url, NULL, NULL);

  return NULL;

err:
  if (local_error != NULL)
    shuk_show_error_for_widget (window, local_error->message);
  return NULL;
}

static void
support_cb (ShukInstalledTile *self,
            GtkButton       *button)
{
  dex_future_disown (dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) support_fiber,
      g_object_ref (self),
      g_object_unref));
}

static DexFuture *
install_addons_fiber (ShukInstalledTile *tile)
{
  g_autoptr (GError) local_error = NULL;
  ShukInstalledPage *page          = NULL;
  ShukStateInfo     *state         = NULL;
  GtkWidget       *window        = NULL;
  g_autoptr (ShukEntry) entry      = NULL;
  g_autoptr (GListModel) model   = NULL;
  AdwDialog *addons_dialog       = NULL;

  page = SHUK_INSTALLED_PAGE (gtk_widget_get_ancestor (GTK_WIDGET (tile), SHUK_TYPE_INSTALLED_PAGE));
  g_assert (page != NULL);

  window = gtk_widget_get_ancestor (GTK_WIDGET (tile), GTK_TYPE_WINDOW);
  g_assert (window != NULL);

  g_object_get (page, "state", &state, NULL);
  g_assert (state != NULL);

  entry = find_entry_in_group (tile->group, test_has_addons, window, &local_error);
  if (entry == NULL)
    goto err;

  model = shuk_application_map_factory_generate (
      shuk_state_info_get_entry_factory (state),
      shuk_entry_get_addons (entry));

  addons_dialog = shuk_addons_dialog_new (entry, model);
  gtk_widget_set_size_request (GTK_WIDGET (addons_dialog), 350, -1);
  g_signal_connect_swapped (addons_dialog, "transact", G_CALLBACK (addon_transact_cb), tile);

  adw_dialog_present (addons_dialog, GTK_WIDGET (tile));

  g_clear_object (&state);
  return NULL;

err:
  if (local_error != NULL)
    shuk_show_error_for_widget (window, local_error->message);
  g_clear_object (&state);
  return NULL;
}

static void
install_addons_cb (ShukInstalledTile *self,
                   GtkButton       *button)
{
  dex_future_disown (dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) install_addons_fiber,
      g_object_ref (self),
      g_object_unref));
}

static DexFuture *
remove_fiber (ShukInstalledTile *tile)
{
  g_autoptr (GError) local_error = NULL;
  ShukInstalledPage *page          = NULL;
  GtkWidget       *window        = NULL;
  g_autoptr (ShukEntry) entry      = NULL;

  page = SHUK_INSTALLED_PAGE (gtk_widget_get_ancestor (GTK_WIDGET (tile), SHUK_TYPE_INSTALLED_PAGE));
  g_assert (page != NULL);

  window = gtk_widget_get_ancestor (GTK_WIDGET (tile), GTK_TYPE_WINDOW);
  g_assert (window != NULL);

  entry = find_entry_in_group (tile->group, NULL, window, &local_error);
  if (entry == NULL)
    goto err;

  g_signal_emit_by_name (page, "remove", entry);

  return NULL;

err:
  if (local_error != NULL)
    shuk_show_error_for_widget (window, local_error->message);
  return NULL;
}

static void
remove_cb (ShukInstalledTile *self,
           GtkButton       *button)
{
  dex_future_disown (dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) remove_fiber,
      g_object_ref (self),
      g_object_unref));
}

static void
shuk_installed_tile_class_init (ShukInstalledTileClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_installed_tile_dispose;
  object_class->get_property = shuk_installed_tile_get_property;
  object_class->set_property = shuk_installed_tile_set_property;

  props[PROP_GROUP] =
      g_param_spec_object (
          "group",
          NULL, NULL,
          SHUK_TYPE_ENTRY_GROUP,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  g_type_ensure (SHUK_TYPE_LIST_TILE);
  g_type_ensure (SHUK_TYPE_ENTRY_GROUP);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-installed-tile.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukInstalledTile, icon_picture);
  gtk_widget_class_bind_template_child (widget_class, ShukInstalledTile, fallback_icon);
  gtk_widget_class_bind_template_child (widget_class, ShukInstalledTile, title_label);
  gtk_widget_class_bind_template_child (widget_class, ShukInstalledTile, support_button);
  gtk_widget_class_bind_template_child (widget_class, ShukInstalledTile, addons_button);
  gtk_widget_class_bind_template_child (widget_class, ShukInstalledTile, remove_button);
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, is_zero);
  gtk_widget_class_bind_template_callback (widget_class, format_size);
  gtk_widget_class_bind_template_callback (widget_class, support_cb);
  gtk_widget_class_bind_template_callback (widget_class, install_addons_cb);
  gtk_widget_class_bind_template_callback (widget_class, remove_cb);
  
  gtk_widget_class_set_accessible_role (widget_class, GTK_ACCESSIBLE_ROLE_BUTTON);
}

static void
shuk_installed_tile_init (ShukInstalledTile *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

GtkWidget *
shuk_installed_tile_new (void)
{
  return g_object_new (SHUK_TYPE_INSTALLED_TILE, NULL);
}

void
shuk_installed_tile_set_group (ShukInstalledTile *self,
                             ShukEntryGroup    *group)
{
  g_return_if_fail (SHUK_IS_INSTALLED_TILE (self));
  g_return_if_fail (group == NULL || SHUK_IS_ENTRY_GROUP (group));

  g_clear_object (&self->group);
  if (group != NULL)
    self->group = g_object_ref (group);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_GROUP]);
}

ShukEntryGroup *
shuk_installed_tile_get_group (ShukInstalledTile *self)
{
  g_return_val_if_fail (SHUK_IS_INSTALLED_TILE (self), NULL);
  return self->group;
}

static ShukEntry *
find_entry_in_group (ShukEntryGroup *group,
                     gboolean (*test) (ShukEntry *entry),
                     GtkWidget *window,
                     GError   **error)
{
  g_autoptr (GListModel) model     = NULL;
  guint n_items                    = 0;
  g_autoptr (GPtrArray) candidates = NULL;

  model = dex_await_object (shuk_entry_group_dup_all_into_model (group), error);
  if (model == NULL)
    return NULL;
  n_items = g_list_model_get_n_items (model);

  candidates = g_ptr_array_new_with_free_func (g_object_unref);
  for (guint i = 0; i < n_items; i++)
    {
      g_autoptr (ShukEntry) entry = NULL;

      entry = g_list_model_get_item (model, i);

      if (shuk_entry_is_installed (entry) &&
          (test == NULL || test (entry)))
        g_ptr_array_add (candidates, g_steal_pointer (&entry));
    }

  if (candidates->len == 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_UNKNOWN,
                   "BUG: No entry candidates satisfied this test condition");
      return NULL;
    }
  else if (candidates->len == 1)
    return g_ptr_array_steal_index_fast (candidates, 0);
  else if (window != NULL)
    {
      AdwDialog       *alert    = NULL;
      g_autofree char *response = NULL;

      alert = adw_alert_dialog_new (NULL, NULL);
      adw_alert_dialog_set_prefer_wide_layout (ADW_ALERT_DIALOG (alert), TRUE);
      adw_alert_dialog_format_heading (
          ADW_ALERT_DIALOG (alert),
          _ ("Choose an Installation"));
      adw_alert_dialog_format_body (
          ADW_ALERT_DIALOG (alert),
          _ ("You have multiple versions of this app installed. Which "
             "one would you like to proceed with? "));
      adw_alert_dialog_add_responses (
          ADW_ALERT_DIALOG (alert),
          "cancel", _ ("Cancel"),
          NULL);
      adw_alert_dialog_set_close_response (ADW_ALERT_DIALOG (alert), "cancel");
      adw_alert_dialog_set_response_appearance (
          ADW_ALERT_DIALOG (alert), "cancel", ADW_RESPONSE_DESTRUCTIVE);

      for (guint i = 0; i < candidates->len; i++)
        {
          ShukEntry    *entry     = NULL;
          const char *unique_id = NULL;

          entry     = g_ptr_array_index (candidates, i);
          unique_id = shuk_entry_get_unique_id (entry);

          adw_alert_dialog_add_responses (
              ADW_ALERT_DIALOG (alert),
              unique_id, unique_id,
              NULL);
          if (i == 0)
            adw_alert_dialog_set_default_response (ADW_ALERT_DIALOG (alert), unique_id);
        }

      adw_dialog_present (alert, GTK_WIDGET (window));
      response = dex_await_string (
          shuk_make_alert_dialog_future (ADW_ALERT_DIALOG (alert)),
          NULL);

      if (response != NULL)
        {
          for (guint i = 0; i < candidates->len; i++)
            {
              ShukEntry    *entry     = NULL;
              const char *unique_id = NULL;

              entry     = g_ptr_array_index (candidates, i);
              unique_id = shuk_entry_get_unique_id (entry);

              if (g_strcmp0 (unique_id, response) == 0)
                return g_object_ref (entry);
            }
        }
    }

  return NULL;
}

static gboolean
test_is_support (ShukEntry *entry)
{
  return shuk_entry_get_donation_url (entry) != NULL;
}

static gboolean
test_has_addons (ShukEntry *entry)
{
  GListModel *model = NULL;

  model = shuk_entry_get_addons (entry);
  return model != NULL && g_list_model_get_n_items (model) > 0;
}
