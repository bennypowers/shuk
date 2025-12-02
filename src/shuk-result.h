/* bz-result.h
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

#include <libdex.h>

G_BEGIN_DECLS

#define SHUK_TYPE_RESULT (shuk_result_get_type ())
G_DECLARE_FINAL_TYPE (ShukResult, shuk_result, SHUK, RESULT, GObject)

ShukResult *
shuk_result_new (DexFuture *future);

gboolean
shuk_result_get_pending (ShukResult *self);

gboolean
shuk_result_get_resolved (ShukResult *self);

gboolean
shuk_result_get_rejected (ShukResult *self);

gpointer
shuk_result_get_object (ShukResult *self);

const char *
shuk_result_get_message (ShukResult *self);

DexFuture *
shuk_result_dup_future (ShukResult *self);

G_END_DECLS

/* End of bz-result.h */
