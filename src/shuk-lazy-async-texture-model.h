/* bz-lazy-async-texture-model.h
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

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define SHUK_TYPE_LAZY_ASYNC_TEXTURE_MODEL (shuk_lazy_async_texture_model_get_type ())
G_DECLARE_FINAL_TYPE (ShukLazyAsyncTextureModel, shuk_lazy_async_texture_model, SHUK, LAZY_ASYNC_TEXTURE_MODEL, GObject)

ShukLazyAsyncTextureModel *
shuk_lazy_async_texture_model_new (void);

GListModel *
shuk_lazy_async_texture_model_get_model (ShukLazyAsyncTextureModel *self);

void
shuk_lazy_async_texture_model_set_model (ShukLazyAsyncTextureModel *self,
                                       GListModel              *model);

G_END_DECLS

/* End of bz-lazy-async-texture-model.h */
