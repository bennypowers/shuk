/* bz-row-view.h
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

#include "shuk-curated-row.h"

G_BEGIN_DECLS

#define SHUK_TYPE_ROW_VIEW (shuk_row_view_get_type ())
G_DECLARE_FINAL_TYPE (ShukRowView, shuk_row_view, SHUK, ROW_VIEW, AdwBin)

GtkWidget *
shuk_row_view_new (ShukCuratedRow *row);

void
shuk_row_view_set_row (ShukRowView    *self,
                             ShukCuratedRow *row);

ShukCuratedRow *
shuk_row_view_get_row (ShukRowView *self);

G_END_DECLS
