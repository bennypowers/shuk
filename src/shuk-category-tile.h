/* bz-category-tile.h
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

#include <gtk/gtk.h>
#include "shuk-flathub-category.h"

G_BEGIN_DECLS

#define SHUK_TYPE_CATEGORY_TILE (shuk_category_tile_get_type ())

G_DECLARE_FINAL_TYPE (ShukCategoryTile, shuk_category_tile, SHUK, CATEGORY_TILE, GtkButton)

GtkWidget *
shuk_category_tile_new (void);

ShukFlathubCategory *
shuk_category_tile_get_category (ShukCategoryTile *self);

void
shuk_category_tile_set_category (ShukCategoryTile    *self,
                               ShukFlathubCategory *category);

G_END_DECLS