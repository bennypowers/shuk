/* bz-developer-badge.h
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

#include "shuk-entry.h"
#include <adwaita.h>

G_BEGIN_DECLS

#define SHUK_TYPE_DEVELOPER_BADGE (shuk_developer_badge_get_type ())

G_DECLARE_FINAL_TYPE (ShukDeveloperBadge, shuk_developer_badge, SHUK, DEVELOPER_BADGE, GtkButton)

GtkWidget *shuk_developer_badge_new (void);

ShukEntry *shuk_developer_badge_get_entry (ShukDeveloperBadge *self);
void     shuk_developer_badge_set_entry (ShukDeveloperBadge *self,
                                       ShukEntry          *entry);

G_END_DECLS
