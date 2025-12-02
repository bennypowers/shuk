/* bz-appstream-description-render.h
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

G_BEGIN_DECLS

#define SHUK_TYPE_APPSTREAM_DESCRIPTION_RENDER (shuk_appstream_description_render_get_type ())
G_DECLARE_FINAL_TYPE (ShukAppstreamDescriptionRender, shuk_appstream_description_render, SHUK, APPSTREAM_DESCRIPTION_RENDER, AdwBin)

ShukAppstreamDescriptionRender *
shuk_appstream_description_render_new (void);

const char *
shuk_appstream_description_render_get_appstream_description (ShukAppstreamDescriptionRender *self);

gboolean
shuk_appstream_description_render_get_selectable (ShukAppstreamDescriptionRender *self);

void
shuk_appstream_description_render_set_appstream_description (ShukAppstreamDescriptionRender *self,
                                                           const char                   *appstream_description);

void
shuk_appstream_description_render_set_selectable (ShukAppstreamDescriptionRender *self,
                                                gboolean                      selectable);

G_END_DECLS

/* End of bz-appstream-description-render.h */
