/* bz-context-tile.h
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

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define SHUK_TYPE_CONTEXT_TILE (shuk_context_tile_get_type ())

G_DECLARE_FINAL_TYPE (ShukContextTile, shuk_context_tile, SHUK, CONTEXT_TILE, GtkButton)

ShukContextTile *shuk_context_tile_new (void);

GtkWidget *shuk_context_tile_get_lozenge_child (ShukContextTile *self);
void       shuk_context_tile_set_lozenge_child (ShukContextTile *self,
                                              GtkWidget     *child);

const char *shuk_context_tile_get_label (ShukContextTile *self);
void        shuk_context_tile_set_label (ShukContextTile *self,
                                       const char    *label);

const char *shuk_context_tile_get_lozenge_style (ShukContextTile *self);
void        shuk_context_tile_set_lozenge_style (ShukContextTile *self,
                                               const char    *style);

G_END_DECLS
