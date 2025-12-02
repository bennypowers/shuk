/* bz-comet-overlay.h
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

#include "shuk-comet.h"

G_BEGIN_DECLS

#define SHUK_TYPE_COMET_OVERLAY (shuk_comet_overlay_get_type ())
G_DECLARE_FINAL_TYPE (ShukCometOverlay, shuk_comet_overlay, SHUK, COMET_OVERLAY, GtkWidget)

GtkWidget *
shuk_comet_overlay_new (void);

void
shuk_comet_overlay_set_child (ShukCometOverlay *self,
                            GtkWidget      *child);

GtkWidget *
shuk_comet_overlay_get_child (ShukCometOverlay *self);

void
shuk_comet_overlay_set_pulse_color (ShukCometOverlay *self,
                                  GdkRGBA        *color);
GdkRGBA *
shuk_comet_overlay_get_pulse_color (ShukCometOverlay *self);

void
shuk_comet_overlay_spawn (ShukCometOverlay *self,
                        ShukComet        *comet);

void
shuk_comet_overlay_pulse_child (ShukCometOverlay *self,
                              GtkWidget      *child);

G_END_DECLS
