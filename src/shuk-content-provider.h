/* bz-content-provider.h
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

#include "shuk-parser.h"

G_BEGIN_DECLS

#define SHUK_TYPE_CONTENT_PROVIDER (shuk_content_provider_get_type ())
G_DECLARE_FINAL_TYPE (ShukContentProvider, shuk_content_provider, SHUK, CONTENT_PROVIDER, GObject)

ShukContentProvider *
shuk_content_provider_new (void);

void
shuk_content_provider_set_input_files (ShukContentProvider *self,
                                     GListModel        *input_files);

GListModel *
shuk_content_provider_get_input_files (ShukContentProvider *self);

void
shuk_content_provider_set_parser (ShukContentProvider *self,
                                ShukParser          *parser);

ShukParser *
shuk_content_provider_get_parser (ShukContentProvider *self);

gboolean
shuk_content_provider_get_has_inputs (ShukContentProvider *self);

G_END_DECLS
