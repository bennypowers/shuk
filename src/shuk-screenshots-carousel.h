/* bz-screenshots-carousel.h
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

#define SHUK_TYPE_SCREENSHOTS_CAROUSEL (shuk_screenshots_carousel_get_type ())

G_DECLARE_FINAL_TYPE (ShukScreenshotsCarousel, shuk_screenshots_carousel, SHUK, SCREENSHOTS_CAROUSEL, GtkWidget)

GtkWidget *
shuk_screenshots_carousel_new (void);

void
shuk_screenshots_carousel_set_model (ShukScreenshotsCarousel *self,
                                   GListModel            *model);

GListModel *
shuk_screenshots_carousel_get_model (ShukScreenshotsCarousel *self);

void
shuk_screenshots_carousel_set_compact (ShukScreenshotsCarousel *self,
                                     gboolean               compact);
gboolean
shuk_screenshots_carousel_get_compact (ShukScreenshotsCarousel *self);

G_END_DECLS
