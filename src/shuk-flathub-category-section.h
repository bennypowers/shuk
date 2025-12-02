/* bz-flathub-category-section.h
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

#include "shuk-flathub-category.h"
#include <adwaita.h>

G_BEGIN_DECLS

#define SHUK_TYPE_FLATHUB_CATEGORY_SECTION (shuk_flathub_category_section_get_type ())

G_DECLARE_FINAL_TYPE (ShukFlathubCategorySection, shuk_flathub_category_section, SHUK, FLATHUB_CATEGORY_SECTION, GtkBox)

GtkWidget *shuk_flathub_category_section_new (void);

void shuk_flathub_category_section_set_category (ShukFlathubCategorySection *self,
                                               ShukFlathubCategory        *category);

ShukFlathubCategory *shuk_flathub_category_section_get_category (ShukFlathubCategorySection *self);

void shuk_flathub_category_section_set_compact (ShukFlathubCategorySection *self,
                                              gboolean                  compact);

gboolean shuk_flathub_category_section_get_compact (ShukFlathubCategorySection *self);

void shuk_flathub_category_section_set_min_items (ShukFlathubCategorySection *self,
                                                guint                     min_items);

guint shuk_flathub_category_section_get_min_items (ShukFlathubCategorySection *self);

G_END_DECLS
