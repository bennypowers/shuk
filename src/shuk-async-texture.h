/* bz-async-texture.h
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
#include <libdex.h>

G_BEGIN_DECLS

#define SHUK_TYPE_ASYNC_TEXTURE (shuk_async_texture_get_type ())
G_DECLARE_FINAL_TYPE (ShukAsyncTexture, shuk_async_texture, SHUK, ASYNC_TEXTURE, GObject)

ShukAsyncTexture *
shuk_async_texture_new (GFile *source,
                      GFile *cache_into);

ShukAsyncTexture *
shuk_async_texture_new_with_size (GFile *source,
                                 GFile *cache_into,
                                 int    width,
                                 int    height);

ShukAsyncTexture *
shuk_async_texture_new_lazy (GFile *source,
                           GFile *cache_into);

ShukAsyncTexture *
shuk_async_texture_new_lazy_with_size (GFile   *source,
                                      GFile   *cache_into,
                                      int      width,
                                      int      height);

GFile *
shuk_async_texture_get_source (ShukAsyncTexture *self);

const char *
shuk_async_texture_get_source_uri (ShukAsyncTexture *self);

GFile *
shuk_async_texture_get_cache_into (ShukAsyncTexture *self);

const char *
shuk_async_texture_get_cache_into_path (ShukAsyncTexture *self);

int
shuk_async_texture_get_width (ShukAsyncTexture *self);

int
shuk_async_texture_get_height (ShukAsyncTexture *self);

gboolean
shuk_async_texture_get_loaded (ShukAsyncTexture *self);

GdkTexture *
shuk_async_texture_dup_texture (ShukAsyncTexture *self);

DexFuture *
shuk_async_texture_dup_future (ShukAsyncTexture *self);

void
shuk_async_texture_ensure (ShukAsyncTexture *self);

void
shuk_async_texture_cancel (ShukAsyncTexture *self);

gboolean
shuk_async_texture_is_loading (ShukAsyncTexture *self);

G_END_DECLS
