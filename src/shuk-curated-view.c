/* shuk-curated-view.c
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

#include "config.h"

#include "shuk-curated-row.h"
#include "shuk-curated-view.h"
#include "shuk-dynamic-list-view.h"
#include "shuk-entry-group.h"
#include "shuk-root-curated-config.h"
#include "shuk-row-view.h"

struct _ShukCuratedView
{
  AdwBin parent_instance;

  ShukStateInfo *state;

  ShukContentProvider *curated_provider;
  GPtrArray         *css_providers;

  /* Template widgets */
  AdwViewStack *stack;
};

G_DEFINE_FINAL_TYPE (ShukCuratedView, shuk_curated_view, ADW_TYPE_BIN)

enum
{
  PROP_0,

  PROP_STATE,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

enum
{
  SIGNAL_BROWSE_FLATHUB,

  /* fork: curated page group interactions (the fork has no
     window.show-group / window.install-group GActions the upstream
     post-rework tiles rely on) */
  SIGNAL_GROUP_SELECTED,
  SIGNAL_GROUP_INSTALL,

  LAST_SIGNAL,
};
static guint signals[LAST_SIGNAL];

static void
items_changed (ShukCuratedView *self,
               guint          position,
               guint          removed,
               guint          added,
               GListModel    *model);

static void
online_changed (ShukCuratedView *self,
                GParamSpec    *pspec,
                ShukStateInfo   *info);

static void
set_page (ShukCuratedView *self);

static void
release_css_provider (gpointer ptr);

static void
shuk_curated_view_dispose (GObject *object)
{
  ShukCuratedView *self = SHUK_CURATED_VIEW (object);

  if (self->state != NULL)
    g_signal_handlers_disconnect_by_func (
        self->state, online_changed, self);
  if (self->curated_provider != NULL)
    g_signal_handlers_disconnect_by_func (
        self->curated_provider, items_changed, self);

  g_clear_object (&self->state);

  g_clear_object (&self->curated_provider);
  g_clear_pointer (&self->css_providers, g_ptr_array_unref);

  G_OBJECT_CLASS (shuk_curated_view_parent_class)->dispose (object);
}

static void
shuk_curated_view_get_property (GObject    *object,
                              guint       prop_id,
                              GValue     *value,
                              GParamSpec *pspec)
{
  ShukCuratedView *self = SHUK_CURATED_VIEW (object);

  switch (prop_id)
    {
    case PROP_STATE:
      g_value_set_object (value, shuk_curated_view_get_state (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_curated_view_set_property (GObject      *object,
                              guint         prop_id,
                              const GValue *value,
                              GParamSpec   *pspec)
{
  ShukCuratedView *self = SHUK_CURATED_VIEW (object);

  switch (prop_id)
    {
    case PROP_STATE:
      shuk_curated_view_set_state (self, g_value_get_object (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
browse_flathub_cb (ShukCuratedView *self,
                   GtkButton     *button)
{
  g_signal_emit (self, signals[SIGNAL_BROWSE_FLATHUB], 0);
}

static void
bind_cb (ShukCuratedView     *self,
         ShukDynamicListView  *widget,
         GObject            *object,
         ShukDynamicListView  *list_view)
{
  shuk_dynamic_list_view_set_noscroll_kind (widget, SHUK_DYNAMIC_LIST_VIEW_KIND_VBOX);
  shuk_dynamic_list_view_set_child_type (widget, "ShukRowView");
  shuk_dynamic_list_view_set_child_prop (widget, "row");
}

static void
unbind_cb (ShukCuratedView     *self,
           ShukDynamicListView  *widget,
           GObject            *object,
           ShukDynamicListView  *list_view)
{
  shuk_dynamic_list_view_set_model (widget, NULL);
}

static void
shuk_curated_view_class_init (ShukCuratedViewClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose      = shuk_curated_view_dispose;
  object_class->get_property = shuk_curated_view_get_property;
  object_class->set_property = shuk_curated_view_set_property;

  props[PROP_STATE] =
      g_param_spec_object (
          "state",
          NULL, NULL,
          SHUK_TYPE_STATE_INFO,
          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  signals[SIGNAL_BROWSE_FLATHUB] =
      g_signal_new (
          "browse-flathub",
          G_OBJECT_CLASS_TYPE (klass),
          G_SIGNAL_RUN_FIRST,
          0,
          NULL, NULL,
          g_cclosure_marshal_VOID__VOID,
          G_TYPE_NONE, 0);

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

  signals[SIGNAL_GROUP_INSTALL] =
      g_signal_new (
          "group-install",
          G_OBJECT_CLASS_TYPE (klass),
          G_SIGNAL_RUN_FIRST,
          0,
          NULL, NULL,
          g_cclosure_marshal_VOID__OBJECT,
          G_TYPE_NONE, 1,
          SHUK_TYPE_ENTRY_GROUP);
  g_signal_set_va_marshaller (
      signals[SIGNAL_GROUP_INSTALL],
      G_TYPE_FROM_CLASS (klass),
      g_cclosure_marshal_VOID__OBJECTv);

  g_type_ensure (SHUK_TYPE_ROW_VIEW);
  g_type_ensure (SHUK_TYPE_ROOT_CURATED_CONFIG);
  g_type_ensure (SHUK_TYPE_CURATED_ROW);
  g_type_ensure (SHUK_TYPE_DYNAMIC_LIST_VIEW);

  gtk_widget_class_set_template_from_resource (widget_class, "/dev/bennypowers/Shuk/shuk-curated-view.ui");
  gtk_widget_class_bind_template_child (widget_class, ShukCuratedView, stack);
  gtk_widget_class_bind_template_callback (widget_class, browse_flathub_cb);
  gtk_widget_class_bind_template_callback (widget_class, bind_cb);
  gtk_widget_class_bind_template_callback (widget_class, unbind_cb);
}

static void
shuk_curated_view_init (ShukCuratedView *self)
{
  self->css_providers = g_ptr_array_new_with_free_func (release_css_provider);
  gtk_widget_init_template (GTK_WIDGET (self));
}

GtkWidget *
shuk_curated_view_new (void)
{
  return g_object_new (SHUK_TYPE_CURATED_VIEW, NULL);
}

void
shuk_curated_view_set_state (ShukCuratedView *self,
                           ShukStateInfo   *state)
{
  g_return_if_fail (SHUK_IS_CURATED_VIEW (self));
  g_return_if_fail (state == NULL || SHUK_IS_STATE_INFO (state));

  if (self->state != NULL)
    g_signal_handlers_disconnect_by_func (
        self->state, online_changed, self);
  if (self->curated_provider != NULL)
    {
      g_signal_handlers_disconnect_by_func (
          self->curated_provider, items_changed, self);
      items_changed (
          self,
          0,
          g_list_model_get_n_items (G_LIST_MODEL (self->curated_provider)),
          0,
          G_LIST_MODEL (self->curated_provider));
    }
  g_clear_object (&self->state);
  g_clear_object (&self->curated_provider);

  if (state != NULL)
    {
      self->state = g_object_ref (state);
      g_signal_connect_swapped (
          state,
          "notify::online",
          G_CALLBACK (online_changed),
          self);

      g_object_get (
          state,
          "curated-provider", &self->curated_provider,
          NULL);
      if (self->curated_provider != NULL)
        {
          items_changed (
              self,
              0,
              0,
              g_list_model_get_n_items (G_LIST_MODEL (self->curated_provider)),
              G_LIST_MODEL (self->curated_provider));
          g_signal_connect_swapped (
              self->curated_provider, "items-changed",
              G_CALLBACK (items_changed), self);
        }
    }
  else
    set_page (self);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_STATE]);
}

ShukStateInfo *
shuk_curated_view_get_state (ShukCuratedView *self)
{
  g_return_val_if_fail (SHUK_IS_CURATED_VIEW (self), NULL);
  return self->state;
}

static void
items_changed (ShukCuratedView *self,
               guint          position,
               guint          removed,
               guint          added,
               GListModel    *model)
{
  set_page (self);
}

static void
online_changed (ShukCuratedView *self,
                GParamSpec    *pspec,
                ShukStateInfo   *info)
{
  set_page (self);
}

static void
set_page (ShukCuratedView *self)
{
  const char *page = NULL;

  if (self->state != NULL &&
      !shuk_state_info_get_online (self->state))
    page = "offline";
  else if (self->curated_provider != NULL &&
           g_list_model_get_n_items (G_LIST_MODEL (self->curated_provider)) > 0)
    page = "content";
  else
    page = "empty";

  adw_view_stack_set_visible_child_name (self->stack, page);
}

static void
release_css_provider (gpointer ptr)
{
  GtkCssProvider *provider = ptr;

  gtk_style_context_remove_provider_for_display (
      gdk_display_get_default (),
      GTK_STYLE_PROVIDER (provider));
  g_object_unref (provider);
}
