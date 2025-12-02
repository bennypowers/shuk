/* bz-entry-cache-manager.h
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

#include "shuk-entry.h"

G_BEGIN_DECLS

#define SHUK_ENTRY_CACHE_ERROR (shuk_entry_cache_error_quark ())
GQuark shuk_entry_cache_error_quark (void);

typedef enum
{
  SHUK_ENTRY_CACHE_ERROR_CACHE_FAILED = 0,
  SHUK_ENTRY_CACHE_ERROR_DECACHE_FAILED,
  SHUK_ENTRY_CACHE_ERROR_ENUMERATE_FAILED,
} ShukEntry_CacheError;

#define SHUK_TYPE_ENTRY_CACHE_MANAGER (shuk_entry_cache_manager_get_type ())
G_DECLARE_FINAL_TYPE (ShukEntryCacheManager, shuk_entry_cache_manager, SHUK, ENTRY_CACHE_MANAGER, GObject)

ShukEntryCacheManager *
shuk_entry_cache_manager_new (void);

guint64
shuk_entry_cache_manager_get_max_memory_usage (ShukEntryCacheManager *self);

void
shuk_entry_cache_manager_set_max_memory_usage (ShukEntryCacheManager *self,
                                             guint64              max_memory_usage);

DexFuture *
shuk_entry_cache_manager_add (ShukEntryCacheManager *self,
                            ShukEntry             *entry);

DexFuture *
shuk_entry_cache_manager_get (ShukEntryCacheManager *self,
                            const char          *unique_id);

DexFuture *
shuk_entry_cache_manager_get_by_checksum (ShukEntryCacheManager *self,
                                        const char          *unique_id_checksum);

DexFuture *
shuk_entry_cache_manager_enumerate_disk (ShukEntryCacheManager *self);

G_END_DECLS

/* End of bz-entry-cache-manager.h */
