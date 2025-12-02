/* bz-tag-list.h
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

#include "shuk-flathub-state.h"
#include <adwaita.h>

G_BEGIN_DECLS

#define SHUK_TYPE_TAG_LIST (shuk_tag_list_get_type ())

G_DECLARE_FINAL_TYPE (ShukTagList, shuk_tag_list, SHUK, TAG_LIST, GtkBox)

GtkWidget *shuk_tag_list_new (void);

GListModel *shuk_tag_list_get_model (ShukTagList *self);

void shuk_tag_list_set_model (ShukTagList  *self,
                            GListModel *model);

GtkWidget *shuk_tag_list_get_prefix (ShukTagList *self);

void shuk_tag_list_set_prefix (ShukTagList *self,
                             GtkWidget *prefix);

ShukFlathubState *shuk_tag_list_get_flathub_state (ShukTagList *self);

void shuk_tag_list_set_flathub_state (ShukTagList      *self,
                                    ShukFlathubState *flathub_state);

G_END_DECLS
