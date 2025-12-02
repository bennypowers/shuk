/* bz-flathub-page.c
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

#include "shuk-app-tile.h"
#include "shuk-apps-page.h"
#include "shuk-detailed-app-tile.h"
#include "shuk-dynamic-list-view.h"
#include "shuk-entry-group.h"
#include "shuk-featured-carousel.h"
#include "shuk-flathub-category-section.h"
#include "shuk-flathub-category.h"
#include "shuk-flathub-page.h"
#include "shuk-inhibited-scrollable.h"
#include "shuk-section-view.h"

struct _ShukFlathubPage
{
  AdwBin parent_instance;

  ShukStateInfo *state;

  /* Template widgets */
  AdwViewStack *stack;
};

G_DEFINE_FINAL_TYPE (ShukFlathubPage, shuk_flathub_page, ADW_TYPE_BIN)

enum
{
  PROP_0,

  PROP_STATE,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

enum
{
  SIGNAL_GROUP_SELECTED,
  SIGNAL_OPEN_SEARCH,

  LAST_SIGNAL,
};
static guint signals[LAST_SIGNAL];

static ShukFlathubCategory *
get_category_by_name (GListModel *categories,
                      const char *name);

static void
invalidating_state_changed (ShukFlathubPage *self,
                            GParamSpec    *pspec,
                            ShukStateInfo   *info);

static void
check_online (ShukFlathubPage *self);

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
tile_clicked (ShukEntryGroup *group,
              GtkButton    *button);

static void
show_more_clicked (ShukFlathubPage *self,
                   GtkButton     *button,
                   const char    *category_name);

static void
apps_page_select_cb (ShukFlathubPage *self,
                     ShukEntryGroup  *group,
                     ShukAppsPage    *page);

static void
category_section_group_selected_cb (ShukFlathubPage            *self,
                                    ShukEntryGroup             *group,
                                    ShukFlathubCategorySection *section);

static void
featured_carousel_group_clicked_cb (ShukFlathubPage      *self,
                                    ShukEntryGroup       *group,
                                    ShukFeaturedCarousel *carousel)
{
  g_signal_emit (self, signals[SIGNAL_GROUP_SELECTED], 0, group);
}

static void
shuk_flathub_page_dispose (GObject *object)
{
  ShukFlathubPage *self = SHUK_FLATHUB_PAGE (object);

  if (self->state != NULL)
    g_signal_handlers_disconnect_by_func (self->state, invalidating_state_changed, self);
  g_clear_object (&self->state);

  G_OBJECT_CLASS (shuk_flathub_page_parent_class)->dispose (object);
}

static void
shuk_flathub_page_get_property (GObject    *object,
                              guint       prop_id,
                              GValue     *value,
                              GParamSpec *pspec)
{
  ShukFlathubPage *self = SHUK_FLATHUB_PAGE (object);

  switch (prop_id)
    {
    case PROP_STATE:
      g_value_set_object (value, shuk_flathub_page_get_state (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_flathub_page_set_property (GObject      *object,
                              guint         prop_id,
                              const GValue *value,
                              GParamSpec   *pspec)
{
  ShukFlathubPage *self = SHUK_FLATHUB_PAGE (object);

  switch (prop_id)
    {
    case PROP_STATE:
      shuk_flathub_page_set_state (self, g_value_get_object (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bind_widget_cb (ShukFlathubPage     *self,
                ShukAppTile         *tile,
                ShukEntryGroup      *group,
                ShukDynamicListView *view)
{
  g_signal_connect_swapped (tile, "clicked", G_CALLBACK (tile_clicked), group);
}

static void
unbind_widget_cb (ShukFlathubPage     *self,
                  ShukAppTile         *tile,
                  ShukEntryGroup      *group,
                  ShukDynamicListView *view)
{
  g_signal_handlers_disconnect_by_func (tile, G_CALLBACK (tile_clicked), group);
}

static void
show_more_mobile_cb (ShukFlathubPage *self,
                     GtkButton     *button)
{
  show_more_clicked (self, button, "mobile");
}

static void
show_more_gaming_cb (ShukFlathubPage *self,
                     GtkButton     *button)
{
  show_more_clicked (self, button, "game");
}

static ShukFlathubCategory *
get_category_by_name (GListModel *categories,
                      const char *name)
{
  guint n_items;
  guint i;

  if (categories == NULL)
    return NULL;

  n_items = g_list_model_get_n_items (categories);

  for (i = 0; i < n_items; i++)
    {
      g_autoptr (ShukFlathubCategory) category = g_list_model_get_item (categories, i);
      const char *category_name;

      category_name = shuk_flathub_category_get_name (category);

      if (g_strcmp0 (category_name, name) == 0)
        return g_object_ref (category);
    }

  return NULL;
}

static gpointer
get_category_by_name_cb (gpointer    object,
                         gpointer    categories_obj,
                         const char *name)
{
  return get_category_by_name (G_LIST_MODEL (categories_obj), name);
}

static void
open_search_cb (ShukFlathubPage *self,
                GtkButton     *button)
{
  g_signal_emit (self, signals[SIGNAL_OPEN_SEARCH], 0);
}

static void
shuk_flathub_page_class_init (ShukFlathubPageClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_flathub_page_dispose;
  object_class->get_property = shuk_flathub_page_get_property;
  object_class->set_property = shuk_flathub_page_set_property;

  props[PROP_STATE] =
      g_param_spec_object (
          "state",
          NULL, NULL,
          SHUK_TYPE_STATE_INFO,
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

  signals[SIGNAL_OPEN_SEARCH] =
      g_signal_new (
          "open-search",
          G_OBJECT_CLASS_TYPE (klass),
          G_SIGNAL_RUN_FIRST,
          0,
          NULL, NULL,
          g_cclosure_marshal_VOID__VOID,
          G_TYPE_NONE, 0);

  g_type_ensure (SHUK_TYPE_SECTION_VIEW);
  g_type_ensure (SHUK_TYPE_FLATHUB_CATEGORY_SECTION);
  g_type_ensure (SHUK_TYPE_FLATHUB_CATEGORY);
  g_type_ensure (SHUK_TYPE_DETAILED_APP_TILE);
  g_type_ensure (SHUK_TYPE_INHIBITED_SCROLLABLE);
  g_type_ensure (SHUK_TYPE_DYNAMIC_LIST_VIEW);
  g_type_ensure (SHUK_TYPE_APP_TILE);
  g_type_ensure (SHUK_TYPE_FEATURED_CAROUSEL);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-flathub-page.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukFlathubPage, stack);
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, bind_widget_cb);
  gtk_widget_class_bind_template_callback (widget_class, unbind_widget_cb);
  gtk_widget_class_bind_template_callback (widget_class, category_section_group_selected_cb);
  gtk_widget_class_bind_template_callback (widget_class, get_category_by_name_cb);
  gtk_widget_class_bind_template_callback (widget_class, show_more_mobile_cb);
  gtk_widget_class_bind_template_callback (widget_class, show_more_gaming_cb);
  gtk_widget_class_bind_template_callback (widget_class, featured_carousel_group_clicked_cb);
  gtk_widget_class_bind_template_callback (widget_class, open_search_cb);
}

static void
shuk_flathub_page_init (ShukFlathubPage *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

GtkWidget *
shuk_flathub_page_new (void)
{
  return g_object_new (SHUK_TYPE_FLATHUB_PAGE, NULL);
}

void
shuk_flathub_page_set_state (ShukFlathubPage *self,
                           ShukStateInfo   *state)
{
  g_return_if_fail (SHUK_IS_FLATHUB_PAGE (self));
  g_return_if_fail (state == NULL || SHUK_IS_STATE_INFO (state));

  if (self->state != NULL)
    g_signal_handlers_disconnect_by_func (self->state, invalidating_state_changed, self);

  g_clear_object (&self->state);
  if (state != NULL)
    {
      self->state = g_object_ref (state);
      g_signal_connect_swapped (
          state,
          "notify::flathub",
          G_CALLBACK (invalidating_state_changed),
          self);
      g_signal_connect_swapped (
          state,
          "notify::online",
          G_CALLBACK (invalidating_state_changed),
          self);
    }

  check_online (self);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_STATE]);
}

ShukStateInfo *
shuk_flathub_page_get_state (ShukFlathubPage *self)
{
  g_return_val_if_fail (SHUK_IS_FLATHUB_PAGE (self), NULL);
  return self->state;
}

static void
tile_clicked (ShukEntryGroup *group,
              GtkButton    *button)
{
  GtkWidget *self = NULL;

  self = gtk_widget_get_ancestor (GTK_WIDGET (button), SHUK_TYPE_FLATHUB_PAGE);
  g_signal_emit (self, signals[SIGNAL_GROUP_SELECTED], 0, group);
}

static void
show_more_clicked (ShukFlathubPage *self,
                   GtkButton     *button,
                   const char    *category_name)
{
  g_autoptr (ShukFlathubCategory) category = NULL;
  GtkWidget         *nav_view            = NULL;
  AdwNavigationPage *apps_page           = NULL;

  category = get_category_by_name (
      shuk_flathub_state_get_categories (
          shuk_state_info_get_flathub (self->state)),
      category_name);
  if (category == NULL)
    return;

  apps_page = shuk_apps_page_new_from_category (category);

  nav_view = gtk_widget_get_ancestor (GTK_WIDGET (self), ADW_TYPE_NAVIGATION_VIEW);
  g_assert (nav_view != NULL);

  g_signal_connect_swapped (
      apps_page, "select",
      G_CALLBACK (apps_page_select_cb), self);

  adw_navigation_view_push (ADW_NAVIGATION_VIEW (nav_view), apps_page);
}

static void
apps_page_select_cb (ShukFlathubPage *self,
                     ShukEntryGroup  *group,
                     ShukAppsPage    *page)
{
  g_signal_emit (self, signals[SIGNAL_GROUP_SELECTED], 0, group);
}

static void
category_section_group_selected_cb (ShukFlathubPage            *self,
                                    ShukEntryGroup             *group,
                                    ShukFlathubCategorySection *section)
{
  g_signal_emit (self, signals[SIGNAL_GROUP_SELECTED], 0, group);
}

static void
invalidating_state_changed (ShukFlathubPage *self,
                            GParamSpec    *pspec,
                            ShukStateInfo   *info)
{
  check_online (self);
}

static void
check_online (ShukFlathubPage *self)
{
  ShukFlathubState *flathub = NULL;
  const char     *page    = NULL;

  if (self->state != NULL)
    flathub = shuk_state_info_get_flathub (self->state);
  if (flathub != NULL)
    page = "content";
  else
    page = "offline";

  adw_view_stack_set_visible_child_name (self->stack, page);
}
