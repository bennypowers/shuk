/* bz-flathub-category-section.c
 *
 * Copyright 2025 Alexander Vanhee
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
#include "shuk-entry-group.h"
#include "shuk-flathub-category-section.h"
#include "shuk-flathub-category.h"
#include "shuk-flathub-page.h"

struct _ShukFlathubCategorySection
{
  GtkBox parent_instance;

  GtkLabel  *section_title;
  GtkWidget *section_list;
  GtkButton *more_button;

  ShukFlathubCategory *category;
  gboolean           compact;
  guint              min_items;
  GtkSliceListModel *slice_model;
};

G_DEFINE_FINAL_TYPE (ShukFlathubCategorySection, shuk_flathub_category_section, GTK_TYPE_BOX)

enum
{
  PROP_0,
  PROP_CATEGORY,
  PROP_COMPACT,
  PROP_MIN_ITEMS,
  LAST_PROP
};

static GParamSpec *props[LAST_PROP] = { 0 };

enum
{
  SIGNAL_GROUP_SELECTED,
  LAST_SIGNAL,
};

static guint signals[LAST_SIGNAL];

static void
apps_page_select_cb_forwarding (ShukFlathubPage *flathub_page,
                                ShukEntryGroup  *group,
                                ShukAppsPage    *page)
{
  g_signal_emit_by_name (flathub_page, "group-selected", group);
}

static void
tile_clicked (ShukEntryGroup *group,
              GtkButton    *button)
{
  ShukFlathubCategorySection *self = NULL;

  self = SHUK_FLATHUB_CATEGORY_SECTION (gtk_widget_get_ancestor (GTK_WIDGET (button), SHUK_TYPE_FLATHUB_CATEGORY_SECTION));

  if (self != NULL)
    g_signal_emit (self, signals[SIGNAL_GROUP_SELECTED], 0, group);
}

static void
on_more_button_clicked (GtkButton                *button,
                        ShukFlathubCategorySection *self)
{
  GtkWidget         *flathub_page = NULL;
  GtkWidget         *nav_view     = NULL;
  AdwNavigationPage *apps_page    = NULL;

  if (self->category == NULL)
    return;

  flathub_page = gtk_widget_get_ancestor (GTK_WIDGET (self), SHUK_TYPE_FLATHUB_PAGE);
  if (flathub_page == NULL)
    return;

  nav_view = gtk_widget_get_ancestor (GTK_WIDGET (self), ADW_TYPE_NAVIGATION_VIEW);
  if (nav_view == NULL)
    return;

  apps_page = shuk_apps_page_new_from_category (self->category);
  if (apps_page == NULL)
    return;

  g_signal_connect_swapped (
      apps_page, "select",
      G_CALLBACK (apps_page_select_cb_forwarding), flathub_page);

  adw_navigation_view_push (ADW_NAVIGATION_VIEW (nav_view), apps_page);
}

static void
bind_widget_cb (ShukFlathubCategorySection *self,
                GtkWidget                *tile,
                ShukEntryGroup             *group,
                GtkWidget                *view)
{
  g_signal_connect_swapped (tile, "clicked", G_CALLBACK (tile_clicked), group);
}

static void
unbind_widget_cb (ShukFlathubCategorySection *self,
                  GtkWidget                *tile,
                  ShukEntryGroup             *group,
                  GtkWidget                *view)
{
  g_signal_handlers_disconnect_by_func (tile, G_CALLBACK (tile_clicked), group);
}

static int
get_spacing (gpointer object,
             gboolean compact)
{
  return compact ? 3 : 5;
}

static void
update_model (ShukFlathubCategorySection *self)
{
  GtkExpression *expression;
  guint          max_items;

  if (self->category == NULL)
    return;

  max_items = self->compact ? 6 : 12;
  max_items = MAX (max_items, self->min_items);

  if (self->slice_model != NULL)
    {
      gtk_slice_list_model_set_size (self->slice_model, max_items);
      return;
    }

  expression        = gtk_property_expression_new (SHUK_TYPE_FLATHUB_CATEGORY, NULL, "applications");
  self->slice_model = gtk_slice_list_model_new (NULL, 0, max_items);

  gtk_expression_bind (expression, self->slice_model, "model", self->category);

  g_object_set (self->section_list, "model", self->slice_model, NULL);
}

static void
shuk_flathub_category_section_dispose (GObject *object)
{
  ShukFlathubCategorySection *self = SHUK_FLATHUB_CATEGORY_SECTION (object);

  g_clear_object (&self->category);
  g_clear_object (&self->slice_model);

  G_OBJECT_CLASS (shuk_flathub_category_section_parent_class)->dispose (object);
}

static void
shuk_flathub_category_section_get_property (GObject    *object,
                                          guint       prop_id,
                                          GValue     *value,
                                          GParamSpec *pspec)
{
  ShukFlathubCategorySection *self = SHUK_FLATHUB_CATEGORY_SECTION (object);

  switch (prop_id)
    {
    case PROP_CATEGORY:
      g_value_set_object (value, shuk_flathub_category_section_get_category (self));
      break;
    case PROP_COMPACT:
      g_value_set_boolean (value, shuk_flathub_category_section_get_compact (self));
      break;
    case PROP_MIN_ITEMS:
      g_value_set_uint (value, shuk_flathub_category_section_get_min_items (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_flathub_category_section_set_property (GObject      *object,
                                          guint         prop_id,
                                          const GValue *value,
                                          GParamSpec   *pspec)
{
  ShukFlathubCategorySection *self = SHUK_FLATHUB_CATEGORY_SECTION (object);

  switch (prop_id)
    {
    case PROP_CATEGORY:
      shuk_flathub_category_section_set_category (self, g_value_get_object (value));
      break;
    case PROP_COMPACT:
      shuk_flathub_category_section_set_compact (self, g_value_get_boolean (value));
      break;
    case PROP_MIN_ITEMS:
      shuk_flathub_category_section_set_min_items (self, g_value_get_uint (value));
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

static void
shuk_flathub_category_section_class_init (ShukFlathubCategorySectionClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_flathub_category_section_dispose;
  object_class->get_property = shuk_flathub_category_section_get_property;
  object_class->set_property = shuk_flathub_category_section_set_property;

  props[PROP_CATEGORY] =
      g_param_spec_object (
          "category",
          NULL, NULL,
          SHUK_TYPE_FLATHUB_CATEGORY,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  props[PROP_COMPACT] =
      g_param_spec_boolean (
          "compact",
          NULL, NULL, FALSE,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  props[PROP_MIN_ITEMS] =
      g_param_spec_uint (
          "min-items",
          NULL, NULL,
          0, G_MAXUINT, 0,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  signals[SIGNAL_GROUP_SELECTED] =
      g_signal_new (
          "group-selected",
          G_OBJECT_CLASS_TYPE (klass),
          G_SIGNAL_RUN_FIRST,
          0,
          NULL, NULL,
          g_cclosure_marshal_VOID__OBJECT,
          G_TYPE_NONE, 1,
          SHUK_TYPE_ENTRY_GROUP);
  g_signal_set_va_marshaller (
      signals[SIGNAL_GROUP_SELECTED],
      G_TYPE_FROM_CLASS (klass),
      g_cclosure_marshal_VOID__OBJECTv);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-flathub-category-section.ui");

  gtk_widget_class_bind_template_child (widget_class, ShukFlathubCategorySection, section_title);
  gtk_widget_class_bind_template_child (widget_class, ShukFlathubCategorySection, section_list);
  gtk_widget_class_bind_template_child (widget_class, ShukFlathubCategorySection, more_button);

  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, on_more_button_clicked);
  gtk_widget_class_bind_template_callback (widget_class, bind_widget_cb);
  gtk_widget_class_bind_template_callback (widget_class, unbind_widget_cb);
  gtk_widget_class_bind_template_callback (widget_class, get_spacing);
}

static void
shuk_flathub_category_section_init (ShukFlathubCategorySection *self)
{
  self->compact   = FALSE;
  self->min_items = 0;

  gtk_widget_init_template (GTK_WIDGET (self));
}

GtkWidget *
shuk_flathub_category_section_new (void)
{
  return g_object_new (SHUK_TYPE_FLATHUB_CATEGORY_SECTION, NULL);
}

void
shuk_flathub_category_section_set_category (ShukFlathubCategorySection *self,
                                          ShukFlathubCategory        *category)
{
  const char      *display_name;
  g_autofree char *more_label = NULL;

  g_return_if_fail (SHUK_IS_FLATHUB_CATEGORY_SECTION (self));
  g_return_if_fail (category == NULL || SHUK_IS_FLATHUB_CATEGORY (category));

  if (self->category == category)
    return;

  g_clear_object (&self->category);
  g_clear_object (&self->slice_model);

  if (category != NULL)
    {
      self->category = g_object_ref (category);

      display_name = shuk_flathub_category_get_display_name (category);
      gtk_label_set_text (self->section_title, display_name);

      more_label = g_strdup (shuk_flathub_category_get_more_of_name (category));
      gtk_button_set_label (self->more_button, more_label);

      update_model (self);
    }

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_CATEGORY]);
}

ShukFlathubCategory *
shuk_flathub_category_section_get_category (ShukFlathubCategorySection *self)
{
  g_return_val_if_fail (SHUK_IS_FLATHUB_CATEGORY_SECTION (self), NULL);
  return self->category;
}

void
shuk_flathub_category_section_set_compact (ShukFlathubCategorySection *self,
                                         gboolean                  compact)
{
  g_return_if_fail (SHUK_IS_FLATHUB_CATEGORY_SECTION (self));

  if (self->compact == compact)
    return;

  self->compact = compact;

  update_model (self);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_COMPACT]);
}

gboolean
shuk_flathub_category_section_get_compact (ShukFlathubCategorySection *self)
{
  g_return_val_if_fail (SHUK_IS_FLATHUB_CATEGORY_SECTION (self), FALSE);
  return self->compact;
}

void
shuk_flathub_category_section_set_min_items (ShukFlathubCategorySection *self,
                                           guint                     min_items)
{
  g_return_if_fail (SHUK_IS_FLATHUB_CATEGORY_SECTION (self));

  if (self->min_items == min_items)
    return;

  self->min_items = min_items;

  update_model (self);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MIN_ITEMS]);
}

guint
shuk_flathub_category_section_get_min_items (ShukFlathubCategorySection *self)
{
  g_return_val_if_fail (SHUK_IS_FLATHUB_CATEGORY_SECTION (self), 0);
  return self->min_items;
}
