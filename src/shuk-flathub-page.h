/* bz-flathub-page.h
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

#include <adwaita.h>

#include "shuk-state-info.h"

G_BEGIN_DECLS

#define SHUK_TYPE_FLATHUB_PAGE (shuk_flathub_page_get_type ())
G_DECLARE_FINAL_TYPE (ShukFlathubPage, shuk_flathub_page, SHUK, FLATHUB_PAGE, AdwBin)

GtkWidget *
shuk_flathub_page_new (void);

void
shuk_flathub_page_set_state (ShukFlathubPage *self,
                           ShukStateInfo   *state);

ShukStateInfo *
shuk_flathub_page_get_state (ShukFlathubPage *self);

G_END_DECLS
