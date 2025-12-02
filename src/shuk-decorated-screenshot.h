/* bz-decorated-screenshot.h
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
#include "shuk-async-texture.h"
#include <adwaita.h>

G_BEGIN_DECLS

#define SHUK_TYPE_DECORATED_SCREENSHOT (shuk_decorated_screenshot_get_type ())
G_DECLARE_FINAL_TYPE (ShukDecoratedScreenshot, shuk_decorated_screenshot, SHUK, DECORATED_SCREENSHOT, GtkButton)

ShukDecoratedScreenshot *
shuk_decorated_screenshot_new (void);

ShukAsyncTexture *
shuk_decorated_screenshot_get_async_texture (ShukDecoratedScreenshot *self);

void
shuk_decorated_screenshot_set_async_texture (ShukDecoratedScreenshot *self,
                                           ShukAsyncTexture        *async_texture);

G_END_DECLS

/* End of bz-decorated-screenshot.h */
