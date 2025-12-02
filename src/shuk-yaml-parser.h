/* bz-yaml-parser.h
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

#include <gio/gio.h>

G_BEGIN_DECLS

#define SHUK_YAML_ERROR (shuk_yaml_error_quark ())
GQuark shuk_yaml_error_quark (void);

typedef enum
{
  SHUK_YAML_ERROR_INVALID_YAML = 0,
  SHUK_YAML_ERROR_DOES_NOT_CONFORM,
  SHUK_YAML_ERROR_BAD_SCALAR,
} ShukYamlError;

#define SHUK_TYPE_YAML_PARSER (shuk_yaml_parser_get_type ())
G_DECLARE_FINAL_TYPE (ShukYamlParser, shuk_yaml_parser, SHUK, YAML_PARSER, GObject)

ShukYamlParser *
shuk_yaml_parser_new_for_resource_schema (const char *path);

G_END_DECLS
