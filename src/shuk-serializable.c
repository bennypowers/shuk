/* bz-serializable.c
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

#include "shuk-serializable.h"

G_DEFINE_INTERFACE (ShukSerializable, shuk_serializable, G_TYPE_OBJECT)

static void
shuk_serializable_real_serialize (ShukSerializable  *self,
                                GVariantBuilder *builder)
{
  return;
}

static gboolean
shuk_serializable_real_deserialize (ShukSerializable *self,
                                  GVariant       *import,
                                  GError        **error)
{
  return TRUE;
}

static void
shuk_serializable_default_init (ShukSerializableInterface *iface)
{
  iface->serialize   = shuk_serializable_real_serialize;
  iface->deserialize = shuk_serializable_real_deserialize;
}

void
shuk_serializable_serialize (ShukSerializable  *self,
                           GVariantBuilder *builder)
{
  g_return_if_fail (SHUK_IS_SERIALIZABLE (self));
  g_return_if_fail (builder != NULL);

  SHUK_SERIALIZABLE_GET_IFACE (self)->serialize (
      self,
      builder);
}

gboolean
shuk_serializable_deserialize (ShukSerializable *self,
                             GVariant       *import,
                             GError        **error)
{
  g_return_val_if_fail (SHUK_IS_SERIALIZABLE (self), FALSE);
  g_return_val_if_fail (import != NULL, FALSE);

  return SHUK_SERIALIZABLE_GET_IFACE (self)->deserialize (
      self,
      import,
      error);
}
