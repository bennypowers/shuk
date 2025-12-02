/* bz-apps-page.h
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

#include <adwaita.h>

#include "shuk-flathub-category.h"

G_BEGIN_DECLS

#define SHUK_TYPE_APPS_PAGE (shuk_apps_page_get_type ())

G_DECLARE_FINAL_TYPE (ShukAppsPage, shuk_apps_page, SHUK, APPS_PAGE, AdwNavigationPage)

AdwNavigationPage *
shuk_apps_page_new (const char *title,
                  GListModel *applications);

AdwNavigationPage *
shuk_apps_page_new_with_carousel (const char *title,
                                GListModel *applications,
                                GListModel *carousel_applications);

AdwNavigationPage *
shuk_apps_page_new_from_category (ShukFlathubCategory *category);

void
shuk_apps_page_set_subtitle (ShukAppsPage *self,
                           const char *subtitle);

G_END_DECLS
