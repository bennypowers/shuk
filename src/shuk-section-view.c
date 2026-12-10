/* shuk-section-view.c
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

#include <bge.h>

#include "shuk-application.h"
#include "shuk-apps-page.h"
#include "shuk-curated-section.h"
#include "shuk-curated-view.h"
#include "shuk-dynamic-list-view.h"
#include "shuk-entry-group.h"
#include "shuk-rich-app-tile.h"
#include "shuk-section-view.h"
#include "shuk-window.h"

struct _ShukSectionView
{
  AdwBin parent_instance;

  ShukCuratedSection *section;

  /* Template widgets */
  BgeMarkdownRender *subtitle;
};

G_DEFINE_FINAL_TYPE (ShukSectionView, shuk_section_view, ADW_TYPE_BIN)

enum
{
  PROP_0,

  PROP_SECTION,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

static void
shuk_section_view_dispose (GObject *object)
{
  ShukSectionView *self = SHUK_SECTION_VIEW (object);

  g_clear_object (&self->section);

  G_OBJECT_CLASS (shuk_section_view_parent_class)->dispose (object);
}

static void
shuk_section_view_get_property (GObject    *object,
                              guint       prop_id,
                              GValue     *value,
                              GParamSpec *pspec)
{
  ShukSectionView *self = SHUK_SECTION_VIEW (object);

  switch (prop_id)
    {
    case PROP_SECTION:
      g_value_set_object (value, shuk_section_view_get_section (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_section_view_set_property (GObject      *object,
                              guint         prop_id,
                              const GValue *value,
                              GParamSpec   *pspec)
{
  ShukSectionView *self = SHUK_SECTION_VIEW (object);

  switch (prop_id)
    {
    case PROP_SECTION:
      shuk_section_view_set_section (self, g_value_get_object (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

/* fork: the post-rework upstream tiles activate window.show-group /
   window.install-group GActions the fork does not have. Relay tile
   interactions up to the curated view instead (its group-selected /
   group-install signals are wired in shuk-window). */

static void
emit_group_selected (ShukEntryGroup *group,
                     GtkWidget      *tile)
{
  GtkWidget *view = gtk_widget_get_ancestor (tile, SHUK_TYPE_CURATED_VIEW);

  if (view != NULL)
    g_signal_emit_by_name (view, "group-selected", group);
}

static void
emit_group_install (ShukEntryGroup *group,
                    GtkWidget      *tile)
{
  GtkWidget *view = gtk_widget_get_ancestor (tile, SHUK_TYPE_CURATED_VIEW);

  if (view != NULL)
    g_signal_emit_by_name (view, "group-install", group);
}

static void
bind_widget_cb (ShukSectionView     *self,
                GtkWidget          *tile,
                ShukEntryGroup      *group,
                ShukDynamicListView *view)
{
  g_signal_connect_swapped (tile, "clicked", G_CALLBACK (emit_group_selected), group);

  if (SHUK_IS_RICH_APP_TILE (tile))
    g_signal_connect_swapped (tile, "install-clicked", G_CALLBACK (emit_group_install), group);
}

static void
unbind_widget_cb (ShukSectionView     *self,
                  GtkWidget          *tile,
                  ShukEntryGroup      *group,
                  ShukDynamicListView *view)
{
  g_signal_handlers_disconnect_by_func (tile, G_CALLBACK (emit_group_selected), group);
  g_signal_handlers_disconnect_by_func (tile, G_CALLBACK (emit_group_install), group);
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
is_null_string (gpointer    object,
                const char *value)
{
  return value == NULL;
}

static char *
get_child_type (gpointer    object,
                const char *list_type)
{
  if (list_type != NULL && g_strcmp0 (list_type, "rich") == 0)
    return g_strdup ("ShukRichAppTile");
  return g_strdup ("ShukAppTile");
}

static guint
get_slice_length (gpointer object,
                  guint    overflow_count,
                  gboolean install_all_visible)
{
  if (overflow_count == 0 || install_all_visible)
    return 20;

  return MIN (overflow_count, 20);
}

static gboolean
show_more_visible (gpointer    object,
                   gboolean    enable_bulk_install,
                   GListModel *full_model,
                   guint       overflow_count)
{
  if (enable_bulk_install || full_model == NULL)
    return FALSE;

  return g_list_model_get_n_items (full_model) >
         (overflow_count == 0 ? 20 : MIN (overflow_count, 20));
}

static GListModel *
convert_to_groups (gpointer    object,
                   GListModel *value)
{
  ShukStateInfo             *info    = NULL;
  ShukApplicationMapFactory *factory = NULL;

  info    = shuk_state_info_get_default ();
  factory = shuk_state_info_get_application_factory (info);

  return shuk_application_map_factory_generate (factory, value);
}

static void
install_all_clicked (ShukSectionView *self,
                     GtkButton     *button)
{
  GtkWidget               *window   = NULL;
  ShukCuratedAppidsInfo     *appids   = NULL;
  GListModel              *list     = NULL;
  guint                    n_appids = 0;
  ShukStateInfo             *info     = NULL;
  ShukApplicationMapFactory *factory  = NULL;
  g_autoptr (GListModel) groups     = NULL;

  window = gtk_widget_get_ancestor (GTK_WIDGET (self), SHUK_TYPE_WINDOW);
  if (window == NULL)
    return;

  /* If the button is visible and the user clicked it, this must be non-null */
  appids = shuk_curated_section_get_appids (self->section);
  list   = shuk_curated_appids_info_get_list (appids);
  if (list == NULL)
    return;
  n_appids = g_list_model_get_n_items (list);
  if (n_appids == 0)
    return;

  /* TODO: bind state via object properties */
  info    = shuk_state_info_get_default ();
  factory = shuk_state_info_get_application_factory (info);

  groups = shuk_application_map_factory_generate (factory, list);
  /* TODO: use signals to chain up the blueprints; it is cleaner, but more
     work... :( */
  shuk_window_bulk_install (SHUK_WINDOW (window), groups);
}

static void
show_more_clicked (ShukSectionView *self,
                   GtkButton     *button)
{
  ShukCuratedAppidsInfo *appids        = NULL;
  GListModel          *list          = NULL;
  g_autoptr (GListModel) groups      = NULL;
  ShukStateInfo             *info      = NULL;
  ShukApplicationMapFactory *factory   = NULL;
  AdwNavigationPage       *apps_page = NULL;
  GtkWidget               *nav_view  = NULL;
  const char              *title     = NULL;

  if (self->section == NULL)
    return;

  appids = shuk_curated_section_get_appids (self->section);
  list   = shuk_curated_appids_info_get_list (appids);
  if (list == NULL)
    return;

  info    = shuk_state_info_get_default ();
  factory = shuk_state_info_get_application_factory (info);
  groups  = shuk_application_map_factory_generate (factory, list);

  title     = shuk_curated_section_get_title (self->section);
  apps_page = shuk_apps_page_new (title, groups);

  nav_view = gtk_widget_get_ancestor (GTK_WIDGET (self), ADW_TYPE_NAVIGATION_VIEW);
  if (nav_view != NULL)
    adw_navigation_view_push (ADW_NAVIGATION_VIEW (nav_view), apps_page);
}

static void
shuk_section_view_class_init (ShukSectionViewClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_section_view_dispose;
  object_class->get_property = shuk_section_view_get_property;
  object_class->set_property = shuk_section_view_set_property;

  props[PROP_SECTION] =
      g_param_spec_object (
          "section",
          NULL, NULL,
          SHUK_TYPE_CURATED_SECTION,
          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  g_type_ensure (SHUK_TYPE_DYNAMIC_LIST_VIEW);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-section-view.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukSectionView, subtitle);
  gtk_widget_class_bind_template_callback (widget_class, invert_boolean);
  gtk_widget_class_bind_template_callback (widget_class, is_null);
  gtk_widget_class_bind_template_callback (widget_class, is_null_string);
  gtk_widget_class_bind_template_callback (widget_class, get_child_type);
  gtk_widget_class_bind_template_callback (widget_class, convert_to_groups);
  gtk_widget_class_bind_template_callback (widget_class, bind_widget_cb);
  gtk_widget_class_bind_template_callback (widget_class, unbind_widget_cb);
  gtk_widget_class_bind_template_callback (widget_class, install_all_clicked);
  gtk_widget_class_bind_template_callback (widget_class, show_more_clicked);
  gtk_widget_class_bind_template_callback (widget_class, get_slice_length);
  gtk_widget_class_bind_template_callback (widget_class, show_more_visible);
}

static void
shuk_section_view_init (ShukSectionView *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

GtkWidget *
shuk_section_view_new (ShukCuratedSection *section)
{
  return g_object_new (
      SHUK_TYPE_SECTION_VIEW,
      "section", section,
      NULL);
}

void
shuk_section_view_set_section (ShukSectionView    *self,
                             ShukCuratedSection *section)
{
  g_return_if_fail (SHUK_IS_SECTION_VIEW (self));
  g_return_if_fail (section == NULL || SHUK_IS_CURATED_SECTION (section));

  g_clear_object (&self->section);

  if (section != NULL)
    self->section = g_object_ref (section);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_SECTION]);
}

ShukCuratedSection *
shuk_section_view_get_section (ShukSectionView *self)
{
  g_return_val_if_fail (SHUK_IS_SECTION_VIEW (self), NULL);
  return self->section;
}
