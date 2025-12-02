/* bz-entry.h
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

#include <appstream.h>
#include <gtk/gtk.h>
#include <libdex.h>

G_BEGIN_DECLS

typedef enum
{
  SHUK_ENTRY_KIND_APPLICATION = 1 << 0,
  SHUK_ENTRY_KIND_RUNTIME     = 1 << 1,
  SHUK_ENTRY_KIND_ADDON       = 1 << 2,
} ShukEntryKind;

GType shuk_entry_kind_get_type (void);
#define SHUK_TYPE_ENTRY_KIND (shuk_entry_kind_get_type ())

typedef enum
{
  SHUK_CONTROL_NONE      = 0,
  SHUK_CONTROL_POINTING  = 1 << 0,
  SHUK_CONTROL_KEYBOARD  = 1 << 1,
  SHUK_CONTROL_CONSOLE   = 1 << 2,
  SHUK_CONTROL_TABLET    = 1 << 3,
  SHUK_CONTROL_TOUCH     = 1 << 4,
  SHUK_CONTROL_GAMEPAD   = 1 << 5,
  SHUK_CONTROL_TV_REMOTE = 1 << 6,
  SHUK_CONTROL_VOICE     = 1 << 7,
  SHUK_CONTROL_VISION    = 1 << 8,
} ShukControlType;

GType shuk_control_type_get_type (void);
#define SHUK_TYPE_CONTROL_TYPE (shuk_control_type_get_type ())

typedef enum
{
  SHUK_RELATION_REQUIRES,
  SHUK_RELATION_RECOMMENDS,
  SHUK_RELATION_SUPPORTS,
} ShukRelationType;

GType shuk_relation_type_get_type (void);
#define SHUK_TYPE_RELATION_TYPE (shuk_relation_type_get_type ())

#define SHUK_TYPE_ENTRY (shuk_entry_get_type ())
G_DECLARE_DERIVABLE_TYPE (ShukEntry, shuk_entry, SHUK, ENTRY, GObject)

struct _ShukEntryClass
{
  GObjectClass parent_class;
};

void
shuk_entry_hold (ShukEntry *self);

void
shuk_entry_release (ShukEntry *self);

gboolean
shuk_entry_is_holding (ShukEntry *self);

gboolean
shuk_entry_is_installed (ShukEntry *self);

void
shuk_entry_set_installed (ShukEntry *self,
                        gboolean installed);

gboolean
shuk_entry_is_of_kinds (ShukEntry *self,
                      guint    kinds);

void
shuk_entry_append_addon (ShukEntry    *self,
                       const char *id);

GListModel *
shuk_entry_get_addons (ShukEntry *self);

const char *
shuk_entry_get_id (ShukEntry *self);

const char *
shuk_entry_get_unique_id (ShukEntry *self);

const char *
shuk_entry_get_unique_id_checksum (ShukEntry *self);

const char *
shuk_entry_get_title (ShukEntry *self);

const char *
shuk_entry_get_developer (ShukEntry *self);

GList *
shuk_entry_get_developer_apps (ShukEntry *self);

const char *
shuk_entry_get_eol (ShukEntry *self);

const char *
shuk_entry_get_description (ShukEntry *self);

gboolean shuk_entry_is_verified (ShukEntry *self);

const char *
shuk_entry_get_long_description (ShukEntry *self);

const char *
shuk_entry_get_remote_repo_name (ShukEntry *self);

guint64
shuk_entry_get_size (ShukEntry *self);

GdkPaintable *
shuk_entry_get_icon_paintable (ShukEntry *self);

GListModel *
shuk_entry_get_screenshot_paintables (ShukEntry *self);

GIcon *
shuk_entry_get_mini_icon (ShukEntry *self);

const char *
shuk_entry_get_search_tokens (ShukEntry *self);

GListModel *
shuk_entry_get_share_urls (ShukEntry *self);

const char *
shuk_entry_get_url (ShukEntry *self);

const char *
shuk_entry_get_donation_url (ShukEntry *self);

const char *
shuk_entry_get_forge_url (ShukEntry *self);

gboolean
shuk_entry_get_is_foss (ShukEntry *self);

const char *
shuk_entry_get_light_accent_color (ShukEntry *self);

const char *
shuk_entry_get_dark_accent_color (ShukEntry *self);

gboolean
shuk_entry_get_is_flathub (ShukEntry *self);

gboolean
shuk_entry_get_is_mobile_friendly (ShukEntry *self);

guint
shuk_entry_get_required_controls (ShukEntry *self);

guint
shuk_entry_get_recommended_controls (ShukEntry *self);

guint
shuk_entry_get_supported_controls (ShukEntry *self);

gboolean
shuk_entry_has_control (ShukEntry       *self,
                      ShukControlType  control,
                      ShukRelationType relation);

gint
shuk_entry_get_min_display_length (ShukEntry *self);

gint
shuk_entry_get_max_display_length (ShukEntry *self);

gboolean
shuk_entry_supports_form_factor (ShukEntry *self,
                               guint    available_controls,
                               gint     display_length);

gint
shuk_entry_get_age_rating (ShukEntry *self);

AsContentRating *
shuk_entry_get_content_rating (ShukEntry *self);

DexFuture *
shuk_entry_load_mini_icon (ShukEntry *self);

gint
shuk_entry_calc_usefulness (ShukEntry *self);

void
shuk_entry_serialize (ShukEntry         *self,
                    GVariantBuilder *builder);

gboolean
shuk_entry_deserialize (ShukEntry  *self,
                      GVariant *import,
                      GError  **error);

GIcon *
shuk_load_mini_icon_sync (const char *unique_id_checksum,
                        const char *path);

G_END_DECLS
