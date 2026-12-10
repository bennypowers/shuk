/* bz-window.h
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

#define SHUK_TYPE_WINDOW (shuk_window_get_type ())
G_DECLARE_FINAL_TYPE (ShukWindow, shuk_window, SHUK, WINDOW, AdwApplicationWindow)

ShukWindow *
shuk_window_new (ShukStateInfo *state);

void
shuk_window_search (ShukWindow   *self,
                  const char *text);

void
shuk_window_toggle_transactions (ShukWindow *self);

void
shuk_window_push_update_dialog (ShukWindow *self);

void
shuk_window_show_entry (ShukWindow *self,
                      ShukEntry  *entry);

void
shuk_window_show_group (ShukWindow     *self,
                      ShukEntryGroup *group);

void
shuk_window_add_toast (ShukWindow *self,
                     AdwToast *toast);

ShukStateInfo *
shuk_window_get_state_info (ShukWindow *self);

void
shuk_window_bulk_install (ShukWindow *self,
                          GListModel *groups);

G_END_DECLS
