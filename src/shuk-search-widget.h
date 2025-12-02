/* bz-search-widget.h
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

#include "shuk-state-info.h"

G_BEGIN_DECLS

#define SHUK_TYPE_SEARCH_WIDGET (shuk_search_widget_get_type ())
G_DECLARE_FINAL_TYPE (ShukSearchWidget, shuk_search_widget, SHUK, SEARCH_WIDGET, AdwBin)

GtkWidget *
shuk_search_widget_new (GListModel *model,
                      const char *initial);

void
shuk_search_widget_set_state (ShukSearchWidget *self,
                            ShukStateInfo    *state);

ShukStateInfo *
shuk_search_widget_get_state (ShukSearchWidget *self);


void
shuk_search_widget_set_text (ShukSearchWidget *self,
                           const char     *text);

const char *
shuk_search_widget_get_text (ShukSearchWidget *self);

ShukEntryGroup *
shuk_search_widget_get_selected (ShukSearchWidget *self,
                               gboolean       *remove);

ShukEntryGroup *
shuk_search_widget_get_previewing (ShukSearchWidget *self);

void
shuk_search_widget_refresh (ShukSearchWidget *self);

gboolean
shuk_search_widget_ensure_active (ShukSearchWidget *self,
                                const char     *initial);

G_END_DECLS
