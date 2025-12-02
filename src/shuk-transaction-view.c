/* bz-transaction-view.c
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

#include "shuk-application-map-factory.h"
#include "shuk-entry-group.h"
#include "shuk-entry.h"
#include "shuk-flatpak-entry.h"
#include "shuk-state-info.h"
#include "shuk-transaction-view.h"
#include "shuk-window.h"

struct _ShukTransactionView
{
  AdwBin parent_instance;

  ShukTransaction *transaction;
};

G_DEFINE_FINAL_TYPE (ShukTransactionView, shuk_transaction_view, ADW_TYPE_BIN);

enum
{
  PROP_0,

  PROP_TRANSACTION,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

static ShukEntryGroup *
resolve_group_from_entry (ShukEntry  *entry,
                          ShukWindow *window);

static void
shuk_transaction_view_dispose (GObject *object)
{
  ShukTransactionView *self = SHUK_TRANSACTION_VIEW (object);

  g_clear_pointer (&self->transaction, g_object_unref);

  G_OBJECT_CLASS (shuk_transaction_view_parent_class)->dispose (object);
}

static void
shuk_transaction_view_get_property (GObject    *object,
                                  guint       prop_id,
                                  GValue     *value,
                                  GParamSpec *pspec)
{
  ShukTransactionView *self = SHUK_TRANSACTION_VIEW (object);

  switch (prop_id)
    {
    case PROP_TRANSACTION:
      g_value_set_object (value, shuk_transaction_view_get_transaction (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_transaction_view_set_property (GObject      *object,
                                  guint         prop_id,
                                  const GValue *value,
                                  GParamSpec   *pspec)
{
  ShukTransactionView *self = SHUK_TRANSACTION_VIEW (object);

  switch (prop_id)
    {
    case PROP_TRANSACTION:
      shuk_transaction_view_set_transaction (self, g_value_get_object (value));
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

static char *
format_download_size (gpointer object,
                      guint64  value)
{
  g_autofree char *size = NULL;

  return g_format_size (value);
}

static char *
format_installed_size (gpointer object,
                       guint64  value)
{
  g_autofree char *size = NULL;

  return g_format_size (value);
}

static char *
format_bytes_transferred (gpointer object,
                          guint64  value)
{
  g_autofree char *size = NULL;

  size = g_format_size (value);
  return g_strdup_printf (_ ("Transferred %s so far"), size);
}

static char *
format_download_progress (gpointer object,
                          double   progress,
                          guint64  total_size)
{
  guint64          downloaded     = (guint64) (progress * total_size);
  g_autofree char *downloaded_str = g_format_size (downloaded);
  g_autofree char *total_str      = g_format_size (total_size);

  return g_strdup_printf ("%s / %s", downloaded_str, total_str);
}

static gboolean
filter_finished_ops_by_app_id (gpointer item,
                               gpointer user_data)
{
  ShukTransactionTask             *task     = SHUK_TRANSACTION_TASK (item);
  ShukTransactionEntryTracker     *tracker  = SHUK_TRANSACTION_ENTRY_TRACKER (user_data);
  ShukEntry                       *entry    = NULL;
  const char                    *entry_id = NULL;
  ShukBackendTransactionOpPayload *op       = NULL;
  const char                    *op_name  = NULL;
  const char                    *error    = NULL;

  if (task == NULL || tracker == NULL)
    return TRUE;

  error = shuk_transaction_task_get_error (task);
  if (error != NULL)
    return TRUE;

  entry = shuk_transaction_entry_tracker_get_entry (tracker);
  if (entry == NULL)
    return TRUE;

  entry_id = shuk_entry_get_id (entry);
  if (entry_id == NULL)
    return TRUE;

  op = shuk_transaction_task_get_op (task);
  if (op == NULL)
    return TRUE;

  op_name = shuk_backend_transaction_op_payload_get_name (op);
  if (op_name == NULL)
    return TRUE;

  return strstr (op_name, entry_id) == NULL;
}

static GtkFilter *
create_app_id_filter (gpointer                   object,
                      ShukTransactionEntryTracker *tracker)
{
  GtkCustomFilter *filter = NULL;

  if (tracker == NULL)
    return NULL;

  filter = gtk_custom_filter_new (filter_finished_ops_by_app_id,
                                  g_object_ref (tracker),
                                  g_object_unref);

  return GTK_FILTER (filter);
}

static gboolean
is_transaction_type (gpointer                   object,
                     ShukTransactionEntryTracker *tracker,
                     int                        type)
{
  if (tracker == NULL)
    return FALSE;

  return shuk_transaction_entry_tracker_get_type_enum (tracker) == type;
}

static gboolean
list_has_items (gpointer    object,
                GListModel *model)
{
  if (model == NULL)
    return FALSE;

  return g_list_model_get_n_items (model) > 0;
}

static gboolean
is_both (gpointer object,
         gboolean first,
         gboolean second)
{
  return first && second;
}

static GdkPaintable *
get_main_icon (GtkListItem               *list_item,
               ShukTransactionEntryTracker *tracker)
{
  ShukEntry      *entry          = NULL;
  GdkPaintable *icon_paintable = NULL;

  if (tracker == NULL)
    goto return_generic;

  entry = shuk_transaction_entry_tracker_get_entry (tracker);
  if (entry == NULL)
    goto return_generic;

  icon_paintable = shuk_entry_get_icon_paintable (entry);
  if (icon_paintable != NULL)
    return g_object_ref (icon_paintable);
  else if (SHUK_IS_FLATPAK_ENTRY (entry))
    {
      ShukWindow *window               = NULL;
      g_autoptr (ShukEntryGroup) group = NULL;

      window = (ShukWindow *) gtk_widget_get_ancestor (gtk_list_item_get_child (list_item), SHUK_TYPE_WINDOW);
      if (window == NULL)
        goto return_generic;

      group = resolve_group_from_entry (entry, window);
      if (group == NULL)
        goto return_generic;

      icon_paintable = shuk_entry_group_get_icon_paintable (group);
      if (icon_paintable != NULL)
        return g_object_ref (icon_paintable);
    }

return_generic:
  return (GdkPaintable *) gtk_icon_theme_lookup_icon (
      gtk_icon_theme_get_for_display (gdk_display_get_default ()),
      "application-x-executable",
      NULL,
      64,
      1,
      gtk_widget_get_default_direction (),
      GTK_ICON_LOOKUP_NONE);
}

static gboolean
is_entry_kind (gpointer                   object,
               ShukTransactionEntryTracker *tracker,
               int                        kind)
{
  ShukEntry *entry = NULL;

  if (tracker == NULL)
    return FALSE;

  entry = shuk_transaction_entry_tracker_get_entry (tracker);
  if (entry == NULL)
    return FALSE;

  return shuk_entry_is_of_kinds (entry, kind);
}

static void
entry_clicked (GtkListItem *list_item,
               GtkButton   *button)
{
  ShukTransactionEntryTracker *tracker = NULL;
  ShukEntry                   *entry   = NULL;
  ShukWindow                  *window  = NULL;
  g_autoptr (ShukEntryGroup) group     = NULL;

  tracker = gtk_list_item_get_item (list_item);
  entry   = shuk_transaction_entry_tracker_get_entry (tracker);

  window = (ShukWindow *) gtk_widget_get_ancestor (gtk_list_item_get_child (list_item), SHUK_TYPE_WINDOW);
  if (window == NULL)
    return;

  group = resolve_group_from_entry (entry, window);
  if (group == NULL)
    return;

  shuk_window_show_group (window, group);
}

static void
shuk_transaction_view_class_init (ShukTransactionViewClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->set_property = shuk_transaction_view_set_property;
  object_class->get_property = shuk_transaction_view_get_property;
  object_class->dispose      = shuk_transaction_view_dispose;

  props[PROP_TRANSACTION] =
      g_param_spec_object (
          "transaction",
          NULL, NULL,
          SHUK_TYPE_TRANSACTION,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-transaction-view.ui");
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, format_download_size);
  gtk_widget_class_bind_template_callback (widget_class, format_installed_size);
  gtk_widget_class_bind_template_callback (widget_class, format_bytes_transferred);
  gtk_widget_class_bind_template_callback (widget_class, format_download_progress);
  gtk_widget_class_bind_template_callback (widget_class, get_main_icon);
  gtk_widget_class_bind_template_callback (widget_class, is_entry_kind);
  gtk_widget_class_bind_template_callback (widget_class, entry_clicked);
  gtk_widget_class_bind_template_callback (widget_class, create_app_id_filter);
  gtk_widget_class_bind_template_callback (widget_class, is_transaction_type);
  gtk_widget_class_bind_template_callback (widget_class, list_has_items);
  gtk_widget_class_bind_template_callback (widget_class, is_both);
}

static void
shuk_transaction_view_init (ShukTransactionView *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

ShukTransactionView *
shuk_transaction_view_new (void)
{
  return g_object_new (SHUK_TYPE_TRANSACTION_VIEW, NULL);
}

ShukTransaction *
shuk_transaction_view_get_transaction (ShukTransactionView *self)
{
  g_return_val_if_fail (SHUK_IS_TRANSACTION_VIEW (self), NULL);
  return self->transaction;
}

void
shuk_transaction_view_set_transaction (ShukTransactionView *self,
                                     ShukTransaction     *transaction)
{
  g_return_if_fail (SHUK_IS_TRANSACTION_VIEW (self));

  g_clear_pointer (&self->transaction, g_object_unref);
  if (transaction != NULL)
    self->transaction = g_object_ref (transaction);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_TRANSACTION]);
}

static ShukEntryGroup *
resolve_group_from_entry (ShukEntry  *entry,
                          ShukWindow *window)
{
  ShukStateInfo     *info                 = NULL;
  const char      *extension_of_ref     = NULL;
  g_autofree char *extension_of_ref_dup = NULL;
  char            *generic_id           = NULL;
  char            *generic_id_term      = NULL;
  g_autoptr (ShukEntryGroup) group        = NULL;

  info = shuk_window_get_state_info (window);
  if (info == NULL)
    return NULL;

  if (shuk_entry_is_of_kinds (entry, SHUK_ENTRY_KIND_APPLICATION))
    {
      const char *id = NULL;

      id    = shuk_entry_get_id (entry);
      group = shuk_application_map_factory_convert_one (
          shuk_state_info_get_application_factory (info),
          gtk_string_object_new (id));
      if (group != NULL)
        return g_steal_pointer (&group);
    }

  extension_of_ref = shuk_flatpak_entry_get_addon_extension_of_ref (SHUK_FLATPAK_ENTRY (entry));
  if (extension_of_ref == NULL)
    return NULL;

  extension_of_ref_dup = g_strdup (extension_of_ref);
  generic_id           = strchr (extension_of_ref_dup, '/');
  if (generic_id == NULL)
    return NULL;

  generic_id++;
  generic_id_term = strchr (generic_id, '/');
  if (generic_id_term != NULL)
    *generic_id_term = '\0';

  group = shuk_application_map_factory_convert_one (
      shuk_state_info_get_application_factory (info),
      gtk_string_object_new (generic_id));
  if (group == NULL)
    return NULL;

  return g_steal_pointer (&group);
}

/* End of bz-transaction-view.c */
