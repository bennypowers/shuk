/* bz-flathub-state.h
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

#include <gtk/gtk.h>

#include "shuk-application-map-factory.h"
#include "shuk-entry-group.h"

G_BEGIN_DECLS

#define SHUK_TYPE_FLATHUB_STATE (shuk_flathub_state_get_type ())
G_DECLARE_FINAL_TYPE (ShukFlathubState, shuk_flathub_state, SHUK, FLATHUB_STATE, GObject)

ShukFlathubState *
shuk_flathub_state_new (void);

DexFuture *
shuk_flathub_state_set_for_day (ShukFlathubState *self,
                              const char     *for_day);

void
shuk_flathub_state_set_map_factory (ShukFlathubState          *self,
                                  ShukApplicationMapFactory *map_factory);

const char *
shuk_flathub_state_get_for_day (ShukFlathubState *self);

ShukApplicationMapFactory *
shuk_flathub_state_get_map_factory (ShukFlathubState *self);

const char *
shuk_flathub_state_get_app_of_the_day (ShukFlathubState *self);

ShukEntryGroup *
shuk_flathub_state_dup_app_of_the_day_group (ShukFlathubState *self);

GListModel *
shuk_flathub_state_dup_apps_of_the_week (ShukFlathubState *self);

GListModel *
shuk_flathub_state_get_categories (ShukFlathubState *self);

gboolean
shuk_flathub_state_get_has_connection_error (ShukFlathubState *self);

DexFuture *
shuk_flathub_state_update_to_today (ShukFlathubState *self);

DexFuture *
shuk_flathub_state_search_keyword (ShukFlathubState *self,
                                 const char     *keyword);

G_END_DECLS

/* End of bz-flathub-state.h */
