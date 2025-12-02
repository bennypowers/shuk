/* bz-backend.h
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

#define SHUK_TYPE_BACKEND (shuk_backend_get_type ())
G_DECLARE_INTERFACE (ShukBackend, shuk_backend, SHUK, BACKEND, GObject)

struct _ShukBackendInterface
{
  GTypeInterface parent_iface;

  DexChannel *(*create_notification_channel) (ShukBackend *self);

  /* DexFuture* -> char*|ShukEntry* */
  DexFuture *(*load_local_package) (ShukBackend    *self,
                                    GFile        *file,
                                    GCancellable *cancellable);

  /* DexFuture* -> gboolean */
  DexFuture *(*retrieve_remote_entries) (ShukBackend    *self,
                                         GCancellable *cancellable);

  /* DexFuture* -> GHashTable* */
  DexFuture *(*retrieve_install_ids) (ShukBackend    *self,
                                      GCancellable *cancellable);

  /* DexFuture* -> GPtrArray* -> char* */
  DexFuture *(*retrieve_update_ids) (ShukBackend    *self,
                                     GCancellable *cancellable);

  /* DexFuture* -> gboolean */
  DexFuture *(*schedule_transaction) (ShukBackend    *self,
                                      ShukEntry     **installs,
                                      guint         n_installs,
                                      ShukEntry     **updates,
                                      guint         n_updates,
                                      ShukEntry     **removals,
                                      guint         n_removals,
                                      DexChannel   *channel,
                                      GCancellable *cancellable);
};

DexChannel *
shuk_backend_create_notification_channel (ShukBackend *self);

DexFuture *
shuk_backend_load_local_package (ShukBackend    *self,
                               GFile        *file,
                               GCancellable *cancellable);

DexFuture *
shuk_backend_retrieve_remote_entries (ShukBackend    *self,
                                    GCancellable *cancellable);

DexFuture *
shuk_backend_retrieve_install_ids (ShukBackend    *self,
                                 GCancellable *cancellable);

DexFuture *
shuk_backend_retrieve_update_ids (ShukBackend    *self,
                                GCancellable *cancellable);

DexFuture *
shuk_backend_schedule_transaction (ShukBackend    *self,
                                 ShukEntry     **installs,
                                 guint         n_installs,
                                 ShukEntry     **updates,
                                 guint         n_updates,
                                 ShukEntry     **removals,
                                 guint         n_removals,
                                 DexChannel   *channel,
                                 GCancellable *cancellable);

DexFuture *
shuk_backend_merge_and_schedule_transactions (ShukBackend    *self,
                                            GListModel   *transactions,
                                            DexChannel   *channel,
                                            GCancellable *cancellable);

G_END_DECLS
