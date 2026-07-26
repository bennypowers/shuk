/* bz-zoom.h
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

#define SHUK_TYPE_ZOOM (shuk_zoom_get_type ())

G_DECLARE_FINAL_TYPE (ShukZoom, shuk_zoom, SHUK, ZOOM, GtkWidget)

GtkWidget *shuk_zoom_new (void);

GtkWidget *shuk_zoom_get_child (ShukZoom *self);
void       shuk_zoom_set_child (ShukZoom    *self,
                              GtkWidget *child);

double shuk_zoom_get_zoom_level (ShukZoom *self);
void   shuk_zoom_set_zoom_level (ShukZoom *self,
                               double  zoom_level);

double shuk_zoom_get_min_zoom (ShukZoom *self);
void   shuk_zoom_set_min_zoom (ShukZoom *self,
                             double  min_zoom);

double shuk_zoom_get_max_zoom (ShukZoom *self);
void   shuk_zoom_set_max_zoom (ShukZoom *self,
                             double  max_zoom);

void shuk_zoom_zoom_in (ShukZoom *self);
void shuk_zoom_zoom_out (ShukZoom *self);
void shuk_zoom_reset (ShukZoom *self);
void shuk_zoom_fit_to_window (ShukZoom *self);
gboolean shuk_zoom_is_transformed (ShukZoom *self);

G_END_DECLS
