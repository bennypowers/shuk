/* bz-dynamic-list-view.h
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

#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

typedef enum
{
  SHUK_DYNAMIC_LIST_VIEW_KIND_HBOX,
  SHUK_DYNAMIC_LIST_VIEW_KIND_VBOX,
  SHUK_DYNAMIC_LIST_VIEW_KIND_LIST_BOX,
  SHUK_DYNAMIC_LIST_VIEW_KIND_FLOW_BOX,
  SHUK_DYNAMIC_LIST_VIEW_KIND_CAROUSEL,

  /*< private >*/
  SHUK_DYNAMIC_LIST_VIEW_N_KINDS,
} ShukDynamicListViewKind;

GType shuk_dynamic_list_view_kind_get_type (void);
#define SHUK_TYPE_DYNAMIC_LIST_VIEW_KIND (shuk_dynamic_list_view_kind_get_type ())

#define SHUK_TYPE_DYNAMIC_LIST_VIEW (shuk_dynamic_list_view_get_type ())
G_DECLARE_FINAL_TYPE (ShukDynamicListView, shuk_dynamic_list_view, SHUK, DYNAMIC_LIST_VIEW, AdwBin)

ShukDynamicListView *
shuk_dynamic_list_view_new (void);

GListModel *
shuk_dynamic_list_view_get_model (ShukDynamicListView *self);

gboolean
shuk_dynamic_list_view_get_scroll (ShukDynamicListView *self);

ShukDynamicListViewKind
shuk_dynamic_list_view_get_noscroll_kind (ShukDynamicListView *self);

const char *
shuk_dynamic_list_view_get_child_type (ShukDynamicListView *self);

const char *
shuk_dynamic_list_view_get_child_prop (ShukDynamicListView *self);

const char *
shuk_dynamic_list_view_get_object_prop (ShukDynamicListView *self);

void
shuk_dynamic_list_view_set_model (ShukDynamicListView *self,
                                GListModel        *model);

void
shuk_dynamic_list_view_set_scroll (ShukDynamicListView *self,
                                 gboolean           scroll);

void
shuk_dynamic_list_view_set_noscroll_kind (ShukDynamicListView    *self,
                                        ShukDynamicListViewKind noscroll_kind);

void
shuk_dynamic_list_view_set_child_type (ShukDynamicListView *self,
                                     const char        *child_type);

void
shuk_dynamic_list_view_set_child_prop (ShukDynamicListView *self,
                                     const char        *child_prop);

void
shuk_dynamic_list_view_set_object_prop (ShukDynamicListView *self,
                                      const char        *object_prop);

guint
shuk_dynamic_list_view_get_max_children_per_line (ShukDynamicListView *self);

void
shuk_dynamic_list_view_set_max_children_per_line (ShukDynamicListView *self,
                                                guint              max_children);

guint
shuk_dynamic_list_view_get_row_spacing (ShukDynamicListView *self);

void
shuk_dynamic_list_view_set_row_spacing (ShukDynamicListView *self,
                                      guint              row_spacing);

guint
shuk_dynamic_list_view_get_column_spacing (ShukDynamicListView *self);

void
shuk_dynamic_list_view_set_column_spacing (ShukDynamicListView *self,
                                         guint              column_spacing);

GtkAdjustment *shuk_dynamic_list_view_get_vadjustment (ShukDynamicListView *self);

G_END_DECLS

/* End of bz-dynamic-list-view.h */
