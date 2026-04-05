/* bz-screenshots-carousel.c
 *
 * Copyright 2025 Alexander Vanhee
 *
 * Adapted from gs-screenshot-carousel.c
 *
 * Copyright (C) 2013-2016 Richard Hughes <richard@hughsie.com>
 * Copyright (C) 2013 Matthias Clasen <mclasen@redhat.com>
 * Copyright (C) 2015-2019 Kalev Lember <klember@redhat.com>
 * Copyright (C) 2019 Joaquim Rocha <jrocha@endlessm.com>
 * Copyright (C) 2021 Adrien Plazas <adrien.plazas@puri.sm>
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

#include "shuk-screenshots-carousel.h"
#include "shuk-decorated-screenshot.h"
#include <adwaita.h>

struct _ShukScreenshotsCarousel
{
  GtkWidget parent_instance;

  AdwCarousel *carousel;
  GtkWidget   *carousel_indicator;
  GtkButton   *prev_button;
  GtkWidget   *prev_button_revealer;
  GtkButton   *next_button;
  GtkWidget   *next_button_revealer;

  GListModel *model;
  gboolean    compact;
  gulong      items_changed_id;
};

G_DEFINE_FINAL_TYPE (ShukScreenshotsCarousel, shuk_screenshots_carousel, GTK_TYPE_WIDGET)

enum
{
  PROP_0,
  PROP_MODEL,
  PROP_COMPACT,
  N_PROPS
};

static GParamSpec *properties[N_PROPS];

enum
{
  SIGNAL_CLICKED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

static void
update_button_visibility (ShukScreenshotsCarousel *self)
{
  gdouble position;
  guint   n_pages;

  if (!self->carousel)
    return;

  position = adw_carousel_get_position (self->carousel);
  n_pages  = adw_carousel_get_n_pages (self->carousel);

  gtk_widget_set_opacity (self->carousel_indicator, n_pages > 1);
  gtk_revealer_set_reveal_child (GTK_REVEALER (self->prev_button_revealer), position >= 0.5);
  gtk_revealer_set_reveal_child (GTK_REVEALER (self->next_button_revealer), position < n_pages - 1.5);
}

static void
carousel_navigate (AdwCarousel           *carousel,
                   AdwNavigationDirection direction)
{
  g_autolist (GtkWidget) children = NULL;
  gdouble    position             = 0.0;
  guint      n_children           = 0;
  GtkWidget *nth_child            = NULL;

  for (GtkWidget *child = gtk_widget_get_first_child (GTK_WIDGET (carousel));
       child != NULL;
       child = gtk_widget_get_next_sibling (child))
    {
      children = g_list_prepend (children, g_object_ref (child));
      n_children++;
    }
  children = g_list_reverse (children);

  position = adw_carousel_get_position (carousel);
  position += (direction == ADW_NAVIGATION_DIRECTION_BACK) ? -1 : 1;
  position = round (position);
  position = MIN (position, n_children - 1);
  position = MAX (0, position);

  nth_child = g_list_nth_data (children, position);
  if (nth_child != NULL)
    adw_carousel_scroll_to (carousel, nth_child, TRUE);
}

static void
on_prev_clicked (ShukScreenshotsCarousel *self)
{
  if (!self->carousel)
    return;

  carousel_navigate (self->carousel, ADW_NAVIGATION_DIRECTION_BACK);
}

static void
on_next_clicked (ShukScreenshotsCarousel *self)
{
  if (!self->carousel)
    return;

  carousel_navigate (self->carousel, ADW_NAVIGATION_DIRECTION_FORWARD);
}

static void
on_notify_position (ShukScreenshotsCarousel *self)
{
  update_button_visibility (self);
}

static void
on_notify_n_pages (ShukScreenshotsCarousel *self)
{
  update_button_visibility (self);
}

static void
open_screenshot_at_index (ShukScreenshotsCarousel *self, guint index)
{
  guint n_items;

  if (!self->model)
    return;

  n_items = g_list_model_get_n_items (self->model);
  if (index >= n_items)
    return;

  g_signal_emit (self, signals[SIGNAL_CLICKED], 0, index);
}

static void
on_screenshot_clicked (ShukDecoratedScreenshot *screenshot, ShukScreenshotsCarousel *self)
{
  ShukAsyncTexture *async_texture = NULL;
  guint           index         = 0;
  guint           n_items       = 0;

  if (!self->model)
    return;

  async_texture = shuk_decorated_screenshot_get_async_texture (screenshot);
  if (async_texture == NULL)
    return;

  n_items = g_list_model_get_n_items (self->model);
  for (guint i = 0; i < n_items; i++)
    {
      g_autoptr (ShukAsyncTexture) item = NULL;

      item = g_list_model_get_item (self->model, i);
      if (item == async_texture)
        {
          index = i;
          break;
        }
    }

  open_screenshot_at_index (self, index);
}

static void
on_expand_clicked (ShukScreenshotsCarousel *self)
{
  gdouble position;
  guint   index;
  guint   n_pages;

  if (!self->carousel || !self->model)
    return;

  n_pages = adw_carousel_get_n_pages (self->carousel);
  if (n_pages == 0)
    return;

  position = adw_carousel_get_position (self->carousel);
  index    = (guint) round (position);
  index    = MIN (index, n_pages - 1);

  open_screenshot_at_index (self, index);
}

static int
get_carousel_height (ShukScreenshotsCarousel *self)
{
  return self->compact ? 250 : 450;
}

static void
clear_carousel (ShukScreenshotsCarousel *self)
{
  GtkWidget *child;

  if (!self->carousel)
    return;

  while ((child = gtk_widget_get_first_child (GTK_WIDGET (self->carousel))) != NULL)
    adw_carousel_remove (self->carousel, child);
}

static void
populate_carousel (ShukScreenshotsCarousel *self)
{
  guint i;
  guint n_items;

  clear_carousel (self);

  if (!self->carousel || self->model == NULL)
    return;

  n_items = g_list_model_get_n_items (self->model);

  for (i = 0; i < n_items; i++)
    {
      g_autoptr (GdkPaintable) paintable = NULL;
      GtkWidget *screenshot;

      paintable = g_list_model_get_item (self->model, i);

      screenshot = g_object_new (SHUK_TYPE_DECORATED_SCREENSHOT,
                                 "async-texture", paintable,
                                 NULL);

      g_signal_connect (screenshot, "clicked",
                        G_CALLBACK (on_screenshot_clicked), self);

      adw_carousel_append (self->carousel, screenshot);
      gtk_widget_set_visible (screenshot, TRUE);
    }

  update_button_visibility (self);
}

static void
on_model_items_changed (GListModel            *model,
                        guint                  position,
                        guint                  removed,
                        guint                  added,
                        ShukScreenshotsCarousel *self)
{
  populate_carousel (self);
}

static void
shuk_screenshots_carousel_dispose (GObject *object)
{
  ShukScreenshotsCarousel *self       = SHUK_SCREENSHOTS_CAROUSEL (object);
  GtkWidget             *root_child = gtk_widget_get_first_child (GTK_WIDGET (self));

  if (self->model && self->items_changed_id)
    {
      g_signal_handler_disconnect (self->model, self->items_changed_id);
      self->items_changed_id = 0;
    }

  g_clear_object (&self->model);

  if (root_child != NULL)
    gtk_widget_unparent (root_child);

  gtk_widget_dispose_template (GTK_WIDGET (self), SHUK_TYPE_SCREENSHOTS_CAROUSEL);

  G_OBJECT_CLASS (shuk_screenshots_carousel_parent_class)->dispose (object);
}

static void
shuk_screenshots_carousel_get_property (GObject    *object,
                                      guint       prop_id,
                                      GValue     *value,
                                      GParamSpec *pspec)
{
  ShukScreenshotsCarousel *self = SHUK_SCREENSHOTS_CAROUSEL (object);

  switch (prop_id)
    {
    case PROP_MODEL:
      g_value_set_object (value, self->model);
      break;
    case PROP_COMPACT:
      g_value_set_boolean (value, self->compact);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_screenshots_carousel_set_property (GObject      *object,
                                      guint         prop_id,
                                      const GValue *value,
                                      GParamSpec   *pspec)
{
  ShukScreenshotsCarousel *self = SHUK_SCREENSHOTS_CAROUSEL (object);

  switch (prop_id)
    {
    case PROP_MODEL:
      shuk_screenshots_carousel_set_model (self, g_value_get_object (value));
      break;
    case PROP_COMPACT:
      shuk_screenshots_carousel_set_compact (self, g_value_get_boolean (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_screenshots_carousel_class_init (ShukScreenshotsCarouselClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_screenshots_carousel_dispose;
  object_class->get_property = shuk_screenshots_carousel_get_property;
  object_class->set_property = shuk_screenshots_carousel_set_property;

  properties[PROP_MODEL] =
      g_param_spec_object ("model",
                           NULL,
                           NULL,
                           G_TYPE_LIST_MODEL,
                           G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);

  properties[PROP_COMPACT] =
      g_param_spec_boolean ("compact",
                            NULL,
                            NULL,
                            FALSE,
                            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (object_class, N_PROPS, properties);

  signals[SIGNAL_CLICKED] =
      g_signal_new ("clicked",
                    G_TYPE_FROM_CLASS (klass),
                    G_SIGNAL_RUN_LAST,
                    0,
                    NULL, NULL,
                    NULL,
                    G_TYPE_NONE,
                    1,
                    G_TYPE_UINT);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-screenshots-carousel.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotsCarousel, carousel);
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotsCarousel, carousel_indicator);
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotsCarousel, prev_button);
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotsCarousel, prev_button_revealer);
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotsCarousel, next_button);
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotsCarousel, next_button_revealer);
  gtk_widget_class_bind_template_callback (widget_class, on_prev_clicked);
  gtk_widget_class_bind_template_callback (widget_class, on_next_clicked);
  gtk_widget_class_bind_template_callback (widget_class, on_notify_position);
  gtk_widget_class_bind_template_callback (widget_class, on_notify_n_pages);
  gtk_widget_class_bind_template_callback (widget_class, on_expand_clicked);
  gtk_widget_class_bind_template_callback (widget_class, get_carousel_height);

  gtk_widget_class_set_layout_manager_type (widget_class, GTK_TYPE_BIN_LAYOUT);
  gtk_widget_class_set_css_name (widget_class, "screenshot-carousel");
}

static void
shuk_screenshots_carousel_init (ShukScreenshotsCarousel *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));

  if (self->carousel)
    adw_carousel_set_allow_scroll_wheel (self->carousel, FALSE);
}

GtkWidget *
shuk_screenshots_carousel_new (void)
{
  return g_object_new (SHUK_TYPE_SCREENSHOTS_CAROUSEL, NULL);
}

void
shuk_screenshots_carousel_set_model (ShukScreenshotsCarousel *self, GListModel *model)
{
  g_return_if_fail (SHUK_IS_SCREENSHOTS_CAROUSEL (self));
  g_return_if_fail (model == NULL || G_IS_LIST_MODEL (model));

  if (self->model == model)
    return;

  if (self->model && self->items_changed_id)
    {
      g_signal_handler_disconnect (self->model, self->items_changed_id);
      self->items_changed_id = 0;
    }

  g_clear_object (&self->model);

  if (model)
    {
      self->model            = g_object_ref (model);
      self->items_changed_id = g_signal_connect (self->model, "items-changed",
                                                 G_CALLBACK (on_model_items_changed), self);
    }

  populate_carousel (self);
  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_MODEL]);
}

GListModel *
shuk_screenshots_carousel_get_model (ShukScreenshotsCarousel *self)
{
  g_return_val_if_fail (SHUK_IS_SCREENSHOTS_CAROUSEL (self), NULL);
  return self->model;
}

void
shuk_screenshots_carousel_set_compact (ShukScreenshotsCarousel *self, gboolean compact)
{
  g_return_if_fail (SHUK_IS_SCREENSHOTS_CAROUSEL (self));
  if (self->compact == compact)
    return;
  self->compact = compact;
  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_COMPACT]);
}

gboolean
shuk_screenshots_carousel_get_compact (ShukScreenshotsCarousel *self)
{
  g_return_val_if_fail (SHUK_IS_SCREENSHOTS_CAROUSEL (self), FALSE);
  return self->compact;
}
