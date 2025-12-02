/* bz-featured-tile.h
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

#pragma once

#include "shuk-entry-group.h"
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define SHUK_TYPE_FEATURED_TILE (shuk_featured_tile_get_type ())

G_DECLARE_FINAL_TYPE (ShukFeaturedTile, shuk_featured_tile, SHUK, FEATURED_TILE, GtkButton)

ShukFeaturedTile *shuk_featured_tile_new (ShukEntryGroup *group);

ShukEntryGroup *shuk_featured_tile_get_group (ShukFeaturedTile *self);

void shuk_featured_tile_set_group (ShukFeaturedTile *self,
                                 ShukEntryGroup   *group);

gboolean shuk_featured_tile_get_is_aotd (ShukFeaturedTile *self);

void shuk_featured_tile_set_is_aotd (ShukFeaturedTile *self,
                                   gboolean        is_aotd);

G_END_DECLS
