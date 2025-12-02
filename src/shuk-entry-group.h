/* bz-entry-group.h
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

#include "shuk-application-map-factory.h"
#include "shuk-entry.h"
#include "shuk-result.h"

G_BEGIN_DECLS

#define SHUK_TYPE_ENTRY_GROUP (shuk_entry_group_get_type ())
G_DECLARE_FINAL_TYPE (ShukEntryGroup, shuk_entry_group, SHUK, ENTRY_GROUP, GObject)

ShukEntryGroup *
shuk_entry_group_new (ShukApplicationMapFactory *factory);

/* Only necessary if reading props from another thread, writing is always
   prohibited */
GMutexLocker *
shuk_entry_group_lock (ShukEntryGroup *self);

GListModel *
shuk_entry_group_get_model (ShukEntryGroup *self);

const char *
shuk_entry_group_get_id (ShukEntryGroup *self);

const char *
shuk_entry_group_get_title (ShukEntryGroup *self);

const char *
shuk_entry_group_get_developer (ShukEntryGroup *self);

const char *
shuk_entry_group_get_description (ShukEntryGroup *self);

GdkPaintable *
shuk_entry_group_get_icon_paintable (ShukEntryGroup *self);

GIcon *
shuk_entry_group_get_mini_icon (ShukEntryGroup *self);

gboolean
shuk_entry_group_get_is_floss (ShukEntryGroup *self);

const char *
shuk_entry_group_get_light_accent_color (ShukEntryGroup *self);

const char *
shuk_entry_group_get_dark_accent_color (ShukEntryGroup *self);

gboolean
shuk_entry_group_get_is_flathub (ShukEntryGroup *self);

gboolean
shuk_entry_group_get_is_verified (ShukEntryGroup *self);

const char *
shuk_entry_group_get_search_tokens (ShukEntryGroup *self);

const char *
shuk_entry_group_get_eol (ShukEntryGroup *self);

guint64
shuk_entry_group_get_size (ShukEntryGroup *self);

int
shuk_entry_group_get_n_addons (ShukEntryGroup *self);

const char *
shuk_entry_group_get_donation_url (ShukEntryGroup *self);

ShukResult *
shuk_entry_group_dup_ui_entry (ShukEntryGroup *self);

char *
shuk_entry_group_dup_ui_entry_id (ShukEntryGroup *self);

int
shuk_entry_group_get_installable (ShukEntryGroup *self);

int
shuk_entry_group_get_updatable (ShukEntryGroup *self);

int
shuk_entry_group_get_removable (ShukEntryGroup *self);

int
shuk_entry_group_get_installable_and_available (ShukEntryGroup *self);

int
shuk_entry_group_get_updatable_and_available (ShukEntryGroup *self);

int
shuk_entry_group_get_removable_and_available (ShukEntryGroup *self);

void
shuk_entry_group_add (ShukEntryGroup *self,
                    ShukEntry      *entry,
                    ShukEntry      *runtime);

void
shuk_entry_group_connect_living (ShukEntryGroup *self,
                               ShukEntry      *entry);

DexFuture *
shuk_entry_group_dup_all_into_model (ShukEntryGroup *self);

G_END_DECLS
