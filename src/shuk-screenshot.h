/* bz-screenshot.h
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

G_BEGIN_DECLS

#define SHUK_TYPE_SCREENSHOT (shuk_screenshot_get_type ())
G_DECLARE_FINAL_TYPE (ShukScreenshot, shuk_screenshot, SHUK, SCREENSHOT, GtkWidget)

GtkWidget *
shuk_screenshot_new (void);

void
shuk_screenshot_set_paintable (ShukScreenshot *self,
                             GdkPaintable *paintable);

GdkPaintable *
shuk_screenshot_get_paintable (ShukScreenshot *self);

void
shuk_screenshot_set_focus_x (ShukScreenshot *self,
                           double        focus_x);

double
shuk_screenshot_get_focus_x (ShukScreenshot *self);

void
shuk_screenshot_set_focus_y (ShukScreenshot *self,
                           double        focus_y);

double
shuk_screenshot_get_focus_y (ShukScreenshot *self);

void
shuk_screenshot_set_rounded_corners (ShukScreenshot *self,
                                   gboolean      rounded_corners);
gboolean
shuk_screenshot_get_rounded_corners (ShukScreenshot *self);

void
shuk_screenshot_set_top_half (ShukScreenshot *self,
                            gboolean      top_half);

gboolean
shuk_screenshot_get_top_half (ShukScreenshot *self);

void
shuk_screenshot_set_filter (ShukScreenshot    *self,
                          GskScalingFilter filter);

GskScalingFilter
shuk_screenshot_get_filter (ShukScreenshot *self);

G_END_DECLS
