/* bz-themed-entry-group-rect.h
 *
 * Copyright 2025 Eva M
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

#include "shuk-entry-group.h"

G_BEGIN_DECLS

#define SHUK_TYPE_THEMED_ENTRY_GROUP_RECT (shuk_themed_entry_group_rect_get_type ())
G_DECLARE_FINAL_TYPE (ShukThemedEntryGroupRect, shuk_themed_entry_group_rect, SHUK, THEMED_ENTRY_GROUP_RECT, GtkWidget)

GtkWidget *
shuk_themed_entry_group_rect_new (void);

ShukEntryGroup *
shuk_themed_entry_group_rect_get_group (ShukThemedEntryGroupRect *self);

void
shuk_themed_entry_group_rect_set_group (ShukThemedEntryGroupRect *self,
                                      ShukEntryGroup           *group);

GtkWidget *
shuk_themed_entry_group_rect_get_child (ShukThemedEntryGroupRect *self);

void
shuk_themed_entry_group_rect_set_child (ShukThemedEntryGroupRect *self,
                                      GtkWidget              *child);

G_END_DECLS

/* End of bz-themed-entry-group-rect.h */
