/* bz-addons-dialog.c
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

#include "shuk-addons-dialog.h"
#include "shuk-entry.h"
#include "shuk-flatpak-entry.h"
#include "shuk-result.h"

struct _ShukAddonsDialog
{
  AdwDialog parent_instance;

  ShukResult   *entry;
  GListModel *model;

  /* Template widgets */
  AdwPreferencesGroup *addons_group;
};

G_DEFINE_FINAL_TYPE (ShukAddonsDialog, shuk_addons_dialog, ADW_TYPE_DIALOG)

enum
{
  PROP_0,

  PROP_ENTRY,
  PROP_MODEL,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

enum
{
  SIGNAL_TRANSACT,

  LAST_SIGNAL,
};
static guint signals[LAST_SIGNAL];

static void
transact_cb (ShukAddonsDialog *self,
             GtkButton      *button)
{
  ShukEntry *entry = NULL;

  entry = g_object_get_data (G_OBJECT (button), "entry");
  if (entry == NULL)
    return;

  g_signal_emit (self, signals[SIGNAL_TRANSACT], 0, entry);
}

static void
update_button_for_entry (GtkButton *button,
                         ShukEntry   *entry)
{
  gboolean    installed = FALSE;
  gboolean    holding   = FALSE;
  const char *icon_name;
  const char *tooltip_text;

  g_object_get (entry,
                "installed", &installed,
                "holding", &holding,
                NULL);

  if (installed)
    {
      icon_name    = "user-trash-symbolic";
      tooltip_text = _ ("Remove");
    }
  else
    {
      icon_name    = "folder-download-symbolic";
      tooltip_text = _ ("Install");
    }

  gtk_button_set_icon_name (button, icon_name);
  gtk_widget_set_tooltip_text (GTK_WIDGET (button), tooltip_text);
  gtk_widget_set_sensitive (GTK_WIDGET (button), !holding);
}

static void
entry_notify_cb (ShukEntry      *entry,
                 GParamSpec   *pspec,
                 AdwActionRow *action_row)
{
  g_autofree char *title       = NULL;
  g_autofree char *description = NULL;
  GtkButton       *action_button;

  action_button = g_object_get_data (G_OBJECT (action_row), "button");
  if (action_button == NULL)
    return;

  g_object_get (entry,
                "title", &title,
                "description", &description,
                NULL);

  adw_preferences_row_set_title (ADW_PREFERENCES_ROW (action_row), title);
  adw_action_row_set_subtitle (action_row, description);

  update_button_for_entry (action_button, entry);
}

static void
update_action_row_from_result (AdwActionRow   *action_row,
                               ShukResult       *result,
                               ShukAddonsDialog *self)
{
  ShukEntry         *entry           = NULL;
  const char      *flatpak_version = NULL;
  const char      *title           = NULL;
  const char      *description     = NULL;
  g_autofree char *title_text      = NULL;
  GtkButton       *action_button   = NULL;

  entry = shuk_result_get_object (result);
  if (entry == NULL)
    return;

  flatpak_version = shuk_flatpak_entry_get_flatpak_version (SHUK_FLATPAK_ENTRY (entry));
  title           = shuk_entry_get_title (entry);
  description     = shuk_entry_get_description (entry);

  title_text = g_strdup_printf ("<b>%s</b> <small><tt>%s</tt></small>", title, flatpak_version);
  adw_preferences_row_set_title (ADW_PREFERENCES_ROW (action_row), title_text);
  adw_preferences_row_set_use_markup (ADW_PREFERENCES_ROW (action_row), TRUE);

  adw_action_row_set_subtitle (action_row, description);

  action_button = GTK_BUTTON (gtk_button_new ());
  gtk_widget_set_valign (GTK_WIDGET (action_button), GTK_ALIGN_CENTER);
  g_object_set_data_full (G_OBJECT (action_button), "entry", g_object_ref (entry), g_object_unref);
  g_signal_connect_swapped (action_button, "clicked",
                            G_CALLBACK (transact_cb), self);

  update_button_for_entry (action_button, entry);

  g_object_set_data (G_OBJECT (action_row), "button", action_button);

  adw_action_row_add_suffix (action_row, GTK_WIDGET (action_button));
  adw_action_row_set_activatable_widget (action_row, GTK_WIDGET (action_button));

  g_signal_connect_object (entry, "notify::installed",
                           G_CALLBACK (entry_notify_cb),
                           action_row, 0);
  g_signal_connect_object (entry, "notify::holding",
                           G_CALLBACK (entry_notify_cb),
                           action_row, 0);
}

static void
result_resolved_cb (ShukResult   *result,
                    GParamSpec *pspec,
                    gpointer    user_data)
{
  AdwActionRow   *action_row;
  ShukAddonsDialog *self;

  if (!shuk_result_get_resolved (result))
    return;

  action_row = g_object_get_data (G_OBJECT (result), "action-row");
  self       = g_object_get_data (G_OBJECT (result), "dialog");

  if (action_row == NULL || self == NULL)
    return;

  update_action_row_from_result (action_row, result, self);
}

static AdwActionRow *
create_addon_action_row (ShukAddonsDialog *self,
                         ShukResult       *result)
{
  AdwActionRow *action_row;

  action_row = ADW_ACTION_ROW (adw_action_row_new ());
  adw_preferences_row_set_use_markup (ADW_PREFERENCES_ROW (action_row), FALSE);

  if (shuk_result_get_resolved (result))
    {
      update_action_row_from_result (action_row, result, self);
    }
  else
    {
      g_object_set_data (G_OBJECT (result), "action-row", action_row);
      g_object_set_data (G_OBJECT (result), "dialog", self);
      g_signal_connect (result, "notify::resolved",
                        G_CALLBACK (result_resolved_cb),
                        NULL);
    }

  return action_row;
}

static void
populate_addons (ShukAddonsDialog *self)
{
  guint n_items = 0;

  if (!self->model)
    return;

  if (!self->addons_group)
    return;

  n_items = g_list_model_get_n_items (self->model);

  for (guint i = 0; i < n_items; i++)
    {
      g_autoptr (ShukResult) result = NULL;
      AdwActionRow *action_row;

      result = g_list_model_get_item (self->model, i);
      if (!result)
        continue;

      action_row = create_addon_action_row (self, result);
      if (action_row)
        adw_preferences_group_add (self->addons_group, GTK_WIDGET (action_row));
    }
}

static void
shuk_addons_dialog_dispose (GObject *object)
{
  ShukAddonsDialog *self = SHUK_ADDONS_DIALOG (object);

  g_clear_object (&self->entry);
  g_clear_object (&self->model);

  G_OBJECT_CLASS (shuk_addons_dialog_parent_class)->dispose (object);
}

static void
shuk_addons_dialog_get_property (GObject    *object,
                               guint       prop_id,
                               GValue     *value,
                               GParamSpec *pspec)
{
  ShukAddonsDialog *self = SHUK_ADDONS_DIALOG (object);

  switch (prop_id)
    {
    case PROP_ENTRY:
      g_value_set_object (value, self->entry);
      break;
    case PROP_MODEL:
      g_value_set_object (value, self->model);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_addons_dialog_set_property (GObject      *object,
                               guint         prop_id,
                               const GValue *value,
                               GParamSpec   *pspec)
{
  ShukAddonsDialog *self = SHUK_ADDONS_DIALOG (object);

  switch (prop_id)
    {
    case PROP_ENTRY:
      g_clear_object (&self->entry);
      self->entry = g_value_dup_object (value);
      break;
    case PROP_MODEL:
      g_clear_object (&self->model);
      self->model = g_value_dup_object (value);
      populate_addons (self);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_addons_dialog_constructed (GObject *object)
{
  ShukAddonsDialog *self = SHUK_ADDONS_DIALOG (object);

  G_OBJECT_CLASS (shuk_addons_dialog_parent_class)->constructed (object);

  if (self->model && self->addons_group)
    populate_addons (self);
}

static void
shuk_addons_dialog_class_init (ShukAddonsDialogClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_addons_dialog_dispose;
  object_class->constructed  = shuk_addons_dialog_constructed;
  object_class->get_property = shuk_addons_dialog_get_property;
  object_class->set_property = shuk_addons_dialog_set_property;

  props[PROP_ENTRY] =
      g_param_spec_object (
          "entry",
          NULL, NULL,
          SHUK_TYPE_ENTRY,
          G_PARAM_READWRITE);

  props[PROP_MODEL] =
      g_param_spec_object (
          "model",
          NULL, NULL,
          G_TYPE_LIST_MODEL,
          G_PARAM_READWRITE);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  signals[SIGNAL_TRANSACT] =
      g_signal_new (
          "transact",
          G_OBJECT_CLASS_TYPE (klass),
          G_SIGNAL_RUN_FIRST,
          0,
          NULL, NULL,
          g_cclosure_marshal_VOID__OBJECT,
          G_TYPE_NONE, 1,
          SHUK_TYPE_ENTRY);
  g_signal_set_va_marshaller (
      signals[SIGNAL_TRANSACT],
      G_TYPE_FROM_CLASS (klass),
      g_cclosure_marshal_VOID__OBJECTv);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-addons-dialog.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukAddonsDialog, addons_group);
}

static void
shuk_addons_dialog_init (ShukAddonsDialog *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

AdwDialog *
shuk_addons_dialog_new (ShukEntry    *entry,
                      GListModel *model)
{
  ShukAddonsDialog *addons_dialog = NULL;

  addons_dialog = g_object_new (
      SHUK_TYPE_ADDONS_DIALOG,
      "entry", entry,
      "model", model,
      NULL);

  return ADW_DIALOG (addons_dialog);
}
