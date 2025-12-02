/* bz-flathub-category.h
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

G_BEGIN_DECLS

#define SHUK_TYPE_FLATHUB_CATEGORY (shuk_flathub_category_get_type ())
G_DECLARE_FINAL_TYPE (ShukFlathubCategory, shuk_flathub_category, SHUK, FLATHUB_CATEGORY, GObject)

ShukFlathubCategory *
shuk_flathub_category_new (void);

ShukApplicationMapFactory *
shuk_flathub_category_get_map_factory (ShukFlathubCategory *self);

const char *
shuk_flathub_category_get_name (ShukFlathubCategory *self);

GListModel *
shuk_flathub_category_dup_applications (ShukFlathubCategory *self);

GListModel *
shuk_flathub_category_dup_quality_applications (ShukFlathubCategory *self);

void
shuk_flathub_category_set_map_factory (ShukFlathubCategory       *self,
                                     ShukApplicationMapFactory *map_factory);

void
shuk_flathub_category_set_name (ShukFlathubCategory *self,
                              const char        *name);

void
shuk_flathub_category_set_applications (ShukFlathubCategory *self,
                                      GListModel        *applications);

void
shuk_flathub_category_set_quality_applications (ShukFlathubCategory *self,
                                              GListModel        *applications);

const char *
shuk_flathub_category_get_display_name (ShukFlathubCategory *self);

const char *
shuk_flathub_category_get_short_name (ShukFlathubCategory *self);

const char *
shuk_flathub_category_get_more_of_name (ShukFlathubCategory *self);

const char *
shuk_flathub_category_get_icon_name (ShukFlathubCategory *self);

int
shuk_flathub_category_get_total_entries (ShukFlathubCategory *self);

void
shuk_flathub_category_set_total_entries (ShukFlathubCategory *self,
                                       int                total_entries);

gboolean
shuk_flathub_category_get_is_spotlight (ShukFlathubCategory *self);

void
shuk_flathub_category_set_is_spotlight (ShukFlathubCategory *self,
                                      gboolean           is_spotlight);

G_END_DECLS

/* End of bz-flathub-category.h */
