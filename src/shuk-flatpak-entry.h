/* bz-flatpak-entry.h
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

#include "shuk-entry.h"
#include "shuk-flatpak-instance.h"

G_BEGIN_DECLS

#define SHUK_TYPE_FLATPAK_ENTRY (shuk_flatpak_entry_get_type ())
G_DECLARE_FINAL_TYPE (ShukFlatpakEntry, shuk_flatpak_entry, SHUK, FLATPAK_ENTRY, ShukEntry)

char *
shuk_flatpak_id_format_unique (const char *flatpak_id,
                             gboolean    user);

gboolean
shuk_flatpak_entry_is_user (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_flatpak_name (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_flatpak_id (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_flatpak_version (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_application_name (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_application_runtime (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_runtime_name (ShukFlatpakEntry *self);

const char *
shuk_flatpak_entry_get_addon_extension_of_ref (ShukFlatpakEntry *self);

gboolean
shuk_flatpak_entry_launch (ShukFlatpakEntry    *self,
                         ShukFlatpakInstance *flatpak,
                         GError           **error);

G_END_DECLS
