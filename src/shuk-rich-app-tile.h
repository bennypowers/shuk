/* bz-rich-app-tile.h
 *
 * Copyright 2025 Adam Masciola, Alexander Vanhee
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

#include "adwaita.h"
#include <gtk/gtk.h>

#include "shuk-entry-group.h"
#include "shuk-list-tile.h"

G_BEGIN_DECLS

#define SHUK_TYPE_RICH_APP_TILE (shuk_rich_app_tile_get_type ())

G_DECLARE_FINAL_TYPE (ShukRichAppTile, shuk_rich_app_tile, SHUK, RICH_APP_TILE, ShukListTile)

GtkWidget *
shuk_rich_app_tile_new (void);

ShukEntryGroup *
shuk_rich_app_tile_get_group (ShukRichAppTile *self);

void
shuk_rich_app_tile_set_group (ShukRichAppTile *self,
                            ShukEntryGroup  *group);

G_END_DECLS
/* End of bz-rich-app-tile.h */
