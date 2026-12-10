/* bz-screenshot-page.c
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

#include "shuk-screenshot-page.h"
#include "shuk-screenshot.h"
#include "shuk-zoom.h"
#include <glib/gi18n.h>

struct _ShukScreenshotPage
{
  AdwNavigationPage parent_instance;

  AdwCarousel     *carousel;
  AdwToastOverlay *toast_overlay;

  GListModel *screenshots;
  guint       current_index;
  guint       initial_index;

  gboolean is_zoomed;
};

G_DEFINE_FINAL_TYPE (ShukScreenshotPage, shuk_screenshot_page, ADW_TYPE_NAVIGATION_PAGE)

static void on_zoom_level_changed (ShukZoom           *zoom,
                                   GParamSpec       *pspec,
                                   ShukScreenshotPage *self);

static ShukZoom *get_current_zoom (ShukScreenshotPage   *self,
                                   GtkScrolledWindow **scrolled_window);

enum
{
  PROP_0,

  PROP_SCREENSHOTS,
  PROP_CURRENT_INDEX,
  PROP_IS_ZOOMED,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

static void
shuk_screenshot_page_map (GtkWidget *widget);

static void
shuk_screenshot_page_dispose (GObject *object)
{
  ShukScreenshotPage *self = SHUK_SCREENSHOT_PAGE (object);

  g_clear_object (&self->screenshots);

  G_OBJECT_CLASS (shuk_screenshot_page_parent_class)->dispose (object);
}

static void
shuk_screenshot_page_get_property (GObject    *object,
                                 guint       prop_id,
                                 GValue     *value,
                                 GParamSpec *pspec)
{
  ShukScreenshotPage *self = SHUK_SCREENSHOT_PAGE (object);

  switch (prop_id)
    {
    case PROP_SCREENSHOTS:
      g_value_set_object (value, self->screenshots);
      break;
    case PROP_CURRENT_INDEX:
      g_value_set_uint (value, self->current_index);
      break;
    case PROP_IS_ZOOMED:
      g_value_set_boolean (value, self->is_zoomed);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
populate_carousel (ShukScreenshotPage *self)
{
  guint n_items = 0;
  guint i       = 0;

  if (self->screenshots == NULL)
    return;

  n_items = g_list_model_get_n_items (self->screenshots);
  if (n_items == 0)
    return;

  for (guint offset = 0; offset < n_items; offset++)
    {
      g_autoptr (ShukAsyncTexture) async_texture = NULL;
      GtkWidget *scrolled_window               = NULL;
      GtkWidget *zoom_widget                   = NULL;
      GtkWidget *screenshot                    = NULL;

      i = (self->initial_index + offset) % n_items;

      async_texture = g_list_model_get_item (self->screenshots, i);
      if (async_texture == NULL)
        continue;

      screenshot = shuk_screenshot_new ();
      shuk_screenshot_set_paintable (SHUK_SCREENSHOT (screenshot), GDK_PAINTABLE (async_texture));
      shuk_screenshot_set_rounded_corners (SHUK_SCREENSHOT (screenshot), FALSE);
      gtk_widget_set_margin_top (screenshot, 25);
      gtk_widget_set_margin_bottom (screenshot, 25);
      gtk_widget_set_margin_start (screenshot, 25);
      gtk_widget_set_margin_end (screenshot, 25);

      zoom_widget = shuk_zoom_new ();
      shuk_zoom_set_child (SHUK_ZOOM (zoom_widget), screenshot);

      scrolled_window = gtk_scrolled_window_new ();
      gtk_widget_set_hexpand (scrolled_window, TRUE);
      gtk_widget_set_vexpand (scrolled_window, TRUE);
      gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window), GTK_POLICY_NEVER, GTK_POLICY_NEVER);
      gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled_window), zoom_widget);

      adw_carousel_append (self->carousel, scrolled_window);
    }
}

static ShukZoom *
get_current_zoom (ShukScreenshotPage   *self,
                  GtkScrolledWindow **scrolled_window)
{
  guint      n_pages = 0;
  GtkWidget *page    = NULL;
  GtkWidget *zoom    = NULL;

  n_pages = adw_carousel_get_n_pages (self->carousel);
  if (self->current_index >= n_pages)
    return NULL;

  page = adw_carousel_get_nth_page (self->carousel, self->current_index);
  if (page == NULL)
    return NULL;

  zoom = gtk_scrolled_window_get_child (GTK_SCROLLED_WINDOW (page));

  if (zoom != NULL)
    {
      if (scrolled_window != NULL)
        *scrolled_window = (GtkScrolledWindow *) page;
      return SHUK_ZOOM (zoom);
    }
  else
    return NULL;
}

static void
update_is_zoomed (ShukScreenshotPage *self)
{
  GtkWidget         *screenshot      = NULL;
  ShukZoom          *zoom            = NULL;
  GtkScrolledWindow *scrolled_window = NULL;
  double             zoom_level      = 1.0;
  gboolean           was_zoomed      = self->is_zoomed;

  zoom = get_current_zoom (self, &scrolled_window);

  if (zoom != NULL)
    {
      g_object_get (zoom, "zoom-level", &zoom_level, NULL);

      screenshot = shuk_zoom_get_child (zoom);
      if (screenshot != NULL)
        shuk_screenshot_set_filter (
            SHUK_SCREENSHOT (screenshot),
            zoom_level <= 4.5
                ? GSK_SCALING_FILTER_TRILINEAR
                : GSK_SCALING_FILTER_NEAREST);
    }

  self->is_zoomed = zoom != NULL && shuk_zoom_is_transformed (zoom);

  if (was_zoomed != self->is_zoomed)
    {
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_IS_ZOOMED]);
      if (scrolled_window != NULL)
        {
          if (self->is_zoomed)
            gtk_scrolled_window_set_policy (scrolled_window, GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
          else
            gtk_scrolled_window_set_policy (scrolled_window, GTK_POLICY_NEVER, GTK_POLICY_NEVER);
        }
    }
}

static void
on_zoom_level_changed (ShukZoom           *zoom,
                       GParamSpec       *pspec,
                       ShukScreenshotPage *self)
{
  update_is_zoomed (self);
}

static void
shuk_screenshot_page_constructed (GObject *object)
{
  ShukScreenshotPage *self       = SHUK_SCREENSHOT_PAGE (object);
  ShukZoom           *first_zoom = NULL;

  G_OBJECT_CLASS (shuk_screenshot_page_parent_class)->constructed (object);

  populate_carousel (self);

  self->current_index = 0;

  first_zoom = get_current_zoom (self, NULL);
  if (first_zoom != NULL)
    g_signal_connect (first_zoom, "notify::zoom-level",
                      G_CALLBACK (on_zoom_level_changed), self);

  update_is_zoomed (self);
}

static void
shuk_screenshot_page_set_property (GObject      *object,
                                 guint         prop_id,
                                 const GValue *value,
                                 GParamSpec   *pspec)
{
  ShukScreenshotPage *self = SHUK_SCREENSHOT_PAGE (object);

  switch (prop_id)
    {
    case PROP_SCREENSHOTS:
      g_set_object (&self->screenshots, g_value_get_object (value));
      break;
    case PROP_CURRENT_INDEX:
      self->initial_index = g_value_get_uint (value);
      break;
    case PROP_IS_ZOOMED:
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
zoom_in_clicked (GtkWidget  *widget,
                 const char *action_name,
                 GVariant   *parameter)
{
  ShukScreenshotPage *self = SHUK_SCREENSHOT_PAGE (widget);
  ShukZoom           *zoom = NULL;

  zoom = get_current_zoom (self, NULL);
  if (zoom != NULL)
    shuk_zoom_zoom_in (zoom);
}

static void
zoom_out_clicked (GtkWidget  *widget,
                  const char *action_name,
                  GVariant   *parameter)
{
  ShukScreenshotPage *self = SHUK_SCREENSHOT_PAGE (widget);
  ShukZoom           *zoom = NULL;

  zoom = get_current_zoom (self, NULL);
  if (zoom != NULL)
    shuk_zoom_zoom_out (zoom);
}

static void
reset_zoom_clicked (GtkWidget  *widget,
                    const char *action_name,
                    GVariant   *parameter)
{
  ShukScreenshotPage *self = SHUK_SCREENSHOT_PAGE (widget);
  ShukZoom           *zoom = NULL;

  zoom = get_current_zoom (self, NULL);
  if (zoom != NULL)
    shuk_zoom_reset (zoom);
}

static void
previous_clicked (GtkWidget  *widget,
                  const char *action_name,
                  GVariant   *parameter)
{
  ShukScreenshotPage *self    = SHUK_SCREENSHOT_PAGE (widget);
  guint               n_pages = 0;
  GtkWidget          *page    = NULL;

  n_pages = adw_carousel_get_n_pages (self->carousel);
  if (n_pages == 0)
    return;

  if (self->current_index > 0)
    page = adw_carousel_get_nth_page (self->carousel, self->current_index - 1);
  else
    page = adw_carousel_get_nth_page (self->carousel, n_pages - 1);

  if (page != NULL)
    adw_carousel_scroll_to (self->carousel, page, TRUE);
}

static void
next_clicked (GtkWidget  *widget,
              const char *action_name,
              GVariant   *parameter)
{
  ShukScreenshotPage *self    = SHUK_SCREENSHOT_PAGE (widget);
  guint               n_pages = 0;
  GtkWidget          *page    = NULL;

  n_pages = adw_carousel_get_n_pages (self->carousel);
  if (n_pages == 0)
    return;

  if (self->current_index < n_pages - 1)
    page = adw_carousel_get_nth_page (self->carousel, self->current_index + 1);
  else
    page = adw_carousel_get_nth_page (self->carousel, 0);

  if (page != NULL)
    adw_carousel_scroll_to (self->carousel, page, TRUE);
}

static void
on_carousel_position_changed (AdwCarousel      *carousel,
                              GParamSpec       *pspec,
                              ShukScreenshotPage *self)
{
  GtkScrolledWindow *old_scrolled_window = NULL;
  ShukZoom          *old_zoom            = NULL;
  ShukZoom          *new_zoom            = NULL;
  guint              new_index           = 0;
  guint              n_pages             = 0;

  new_index = (guint) round (adw_carousel_get_position (carousel));
  n_pages   = adw_carousel_get_n_pages (carousel);

  if (new_index == self->current_index || new_index >= n_pages)
    return;

  old_zoom = get_current_zoom (self, &old_scrolled_window);
  if (old_zoom != NULL)
    {
      g_signal_handlers_disconnect_by_func (old_zoom, on_zoom_level_changed, self);
      shuk_zoom_reset (old_zoom);
      gtk_scrolled_window_set_policy (old_scrolled_window, GTK_POLICY_NEVER, GTK_POLICY_NEVER);
    }

  self->current_index = new_index;

  new_zoom = get_current_zoom (self, NULL);
  g_assert (new_zoom != NULL);
  g_signal_connect (new_zoom, "notify::zoom-level",
                    G_CALLBACK (on_zoom_level_changed), self);

  update_is_zoomed (self);
  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_CURRENT_INDEX]);
}

static void
copy_clicked (GtkWidget  *widget,
              const char *action_name,
              GVariant   *parameter)
{
  ShukScreenshotPage       *self            = SHUK_SCREENSHOT_PAGE (widget);
  g_autoptr (ShukAsyncTexture) async_texture = NULL;
  g_autoptr (GdkTexture) texture           = NULL;
  GdkClipboard *clipboard;
  AdwToast     *toast        = NULL;
  guint         n_items      = 0;
  guint         actual_index = 0;

  if (self->screenshots == NULL)
    return;

  n_items = g_list_model_get_n_items (self->screenshots);
  if (n_items == 0)
    return;

  actual_index = (self->initial_index + self->current_index) % n_items;

  async_texture = g_list_model_get_item (self->screenshots, actual_index);
  if (async_texture == NULL)
    return;

  texture = shuk_async_texture_dup_texture (async_texture);
  if (texture == NULL)
    return;

  clipboard = gdk_display_get_clipboard (gdk_display_get_default ());
  gdk_clipboard_set_texture (clipboard, texture);

  toast = adw_toast_new (_ ("Copied!"));
  adw_toast_set_timeout (toast, 1);
  adw_toast_overlay_add_toast (self->toast_overlay, toast);
}

static gboolean
has_multiple_screenshots (GObject    *object,
                          GListModel *screenshots,
                          gpointer    user_data)
{
  if (screenshots == NULL)
    return FALSE;
  return g_list_model_get_n_items (screenshots) > 1;
}

static gboolean
invert_boolean (gpointer object,
                gboolean value)
{
  return !value;
}

static void
shuk_screenshot_page_class_init (ShukScreenshotPageClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_screenshot_page_dispose;
  object_class->constructed  = shuk_screenshot_page_constructed;
  object_class->get_property = shuk_screenshot_page_get_property;
  object_class->set_property = shuk_screenshot_page_set_property;

  GTK_WIDGET_CLASS (klass)->map = shuk_screenshot_page_map;

  props[PROP_SCREENSHOTS] =
      g_param_spec_object (
          "screenshots",
          NULL, NULL,
          G_TYPE_LIST_MODEL,
          G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);

  props[PROP_CURRENT_INDEX] =
      g_param_spec_uint (
          "current-index",
          NULL, NULL,
          0, G_MAXUINT, 0,
          G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);

  props[PROP_IS_ZOOMED] =
      g_param_spec_boolean (
          "is-zoomed",
          NULL, NULL,
          FALSE,
          G_PARAM_READABLE | G_PARAM_STATIC_STRINGS | G_PARAM_EXPLICIT_NOTIFY);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  g_type_ensure (SHUK_TYPE_ZOOM);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-screenshot-page.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotPage, carousel);
  gtk_widget_class_bind_template_child (widget_class, ShukScreenshotPage, toast_overlay);
  gtk_widget_class_bind_template_callback (widget_class, on_carousel_position_changed);
  gtk_widget_class_bind_template_callback (widget_class, has_multiple_screenshots);
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);

  gtk_widget_class_install_action (widget_class, "screenshot.previous", NULL, previous_clicked);
  gtk_widget_class_install_action (widget_class, "screenshot.next", NULL, next_clicked);
  gtk_widget_class_install_action (widget_class, "screenshot.zoom-in", NULL, zoom_in_clicked);
  gtk_widget_class_install_action (widget_class, "screenshot.zoom-out", NULL, zoom_out_clicked);
  gtk_widget_class_install_action (widget_class, "screenshot.zoom-reset", NULL, reset_zoom_clicked);
  gtk_widget_class_install_action (widget_class, "screenshot.copy", NULL, copy_clicked);
}

static void
shuk_screenshot_page_map (GtkWidget *widget)
{
  GTK_WIDGET_CLASS (shuk_screenshot_page_parent_class)->map (widget);

  gtk_widget_child_focus (widget, GTK_DIR_TAB_FORWARD);
}

static void
shuk_screenshot_page_init (ShukScreenshotPage *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

AdwNavigationPage *
shuk_screenshot_page_new (GListModel *screenshots,
                        guint       initial_index)
{
  return g_object_new (
      SHUK_TYPE_SCREENSHOT_PAGE,
      "screenshots", screenshots,
      "current-index", initial_index,
      NULL);
}
