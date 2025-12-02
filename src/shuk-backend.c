/* bz-backend.c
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

#include "config.h"

#include "shuk-backend.h"
#include "shuk-transaction.h"

G_DEFINE_INTERFACE (ShukBackend, shuk_backend, G_TYPE_OBJECT)

static DexChannel *
shuk_backend_real_create_notification_channel (ShukBackend *self)
{
  return NULL;
}

static DexFuture *
shuk_backend_real_load_local_package (ShukBackend    *self,
                                    GFile        *file,
                                    GCancellable *cancellable)
{
  return dex_future_new_reject (G_IO_ERROR, G_IO_ERROR_UNKNOWN, "Unimplemented");
}

static DexFuture *
shuk_backend_real_retrieve_remote_entries (ShukBackend    *self,
                                         GCancellable *cancellable)
{
  return dex_future_new_reject (G_IO_ERROR, G_IO_ERROR_UNKNOWN, "Unimplemented");
}

static DexFuture *
shuk_backend_real_retrieve_install_ids (ShukBackend    *self,
                                      GCancellable *cancellable)
{
  return dex_future_new_reject (G_IO_ERROR, G_IO_ERROR_UNKNOWN, "Unimplemented");
}

static DexFuture *
shuk_backend_real_retrieve_update_ids (ShukBackend    *self,
                                     GCancellable *cancellable)
{
  return dex_future_new_reject (G_IO_ERROR, G_IO_ERROR_UNKNOWN, "Unimplemented");
}

static DexFuture *
shuk_backend_real_schedule_transaction (ShukBackend    *self,
                                      ShukEntry     **installs,
                                      guint         n_installs,
                                      ShukEntry     **updates,
                                      guint         n_updates,
                                      ShukEntry     **removals,
                                      guint         n_removals,
                                      DexChannel   *channel,
                                      GCancellable *cancellable)
{
  return dex_future_new_reject (G_IO_ERROR, G_IO_ERROR_UNKNOWN, "Unimplemented");
}

static void
shuk_backend_default_init (ShukBackendInterface *iface)
{
  iface->create_notification_channel = shuk_backend_real_create_notification_channel;
  iface->load_local_package          = shuk_backend_real_load_local_package;
  iface->retrieve_remote_entries     = shuk_backend_real_retrieve_remote_entries;
  iface->retrieve_install_ids        = shuk_backend_real_retrieve_install_ids;
  iface->retrieve_update_ids         = shuk_backend_real_retrieve_update_ids;
  iface->schedule_transaction        = shuk_backend_real_schedule_transaction;
}

DexChannel *
shuk_backend_create_notification_channel (ShukBackend *self)
{
  g_return_val_if_fail (SHUK_IS_BACKEND (self), NULL);

  return SHUK_BACKEND_GET_IFACE (self)->create_notification_channel (self);
}

DexFuture *
shuk_backend_load_local_package (ShukBackend    *self,
                               GFile        *file,
                               GCancellable *cancellable)
{
  dex_return_error_if_fail (SHUK_IS_BACKEND (self));
  dex_return_error_if_fail (G_IS_FILE (file));
  dex_return_error_if_fail (cancellable == NULL || G_IS_CANCELLABLE (self));

  return SHUK_BACKEND_GET_IFACE (self)->load_local_package (self, file, cancellable);
}

DexFuture *
shuk_backend_retrieve_remote_entries (ShukBackend    *self,
                                    GCancellable *cancellable)
{
  dex_return_error_if_fail (SHUK_IS_BACKEND (self));
  dex_return_error_if_fail (cancellable == NULL || G_IS_CANCELLABLE (self));

  return SHUK_BACKEND_GET_IFACE (self)->retrieve_remote_entries (self, cancellable);
}

DexFuture *
shuk_backend_retrieve_install_ids (ShukBackend    *self,
                                 GCancellable *cancellable)
{
  dex_return_error_if_fail (SHUK_IS_BACKEND (self));
  return SHUK_BACKEND_GET_IFACE (self)->retrieve_install_ids (self, cancellable);
}

DexFuture *
shuk_backend_retrieve_update_ids (ShukBackend    *self,
                                GCancellable *cancellable)
{
  dex_return_error_if_fail (SHUK_IS_BACKEND (self));
  return SHUK_BACKEND_GET_IFACE (self)->retrieve_update_ids (self, cancellable);
}

DexFuture *
shuk_backend_schedule_transaction (ShukBackend    *self,
                                 ShukEntry     **installs,
                                 guint         n_installs,
                                 ShukEntry     **updates,
                                 guint         n_updates,
                                 ShukEntry     **removals,
                                 guint         n_removals,
                                 DexChannel   *channel,
                                 GCancellable *cancellable)
{
  dex_return_error_if_fail (SHUK_IS_BACKEND (self));
  dex_return_error_if_fail ((installs != NULL && n_installs > 0) ||
                            (updates != NULL && n_updates > 0) ||
                            (removals != NULL && n_removals));
  if (installs != NULL)
    {
      for (guint i = 0; i < n_installs; i++)
        dex_return_error_if_fail (SHUK_IS_ENTRY (installs[i]));
    }
  if (updates != NULL)
    {
      for (guint i = 0; i < n_updates; i++)
        dex_return_error_if_fail (SHUK_IS_ENTRY (updates[i]));
    }
  if (removals != NULL)
    {
      for (guint i = 0; i < n_removals; i++)
        dex_return_error_if_fail (SHUK_IS_ENTRY (removals[i]));
    }

  return SHUK_BACKEND_GET_IFACE (self)->schedule_transaction (
      self,
      installs,
      n_installs,
      updates,
      n_updates,
      removals,
      n_removals,
      channel,
      cancellable);
}

DexFuture *
shuk_backend_merge_and_schedule_transactions (ShukBackend    *self,
                                            GListModel   *transactions,
                                            DexChannel   *channel,
                                            GCancellable *cancellable)
{
  guint n_items                     = 0;
  g_autoptr (GPtrArray) installs_pa = NULL;
  g_autoptr (GPtrArray) updates_pa  = NULL;
  g_autoptr (GPtrArray) removals_pa = NULL;

  dex_return_error_if_fail (G_IS_LIST_MODEL (transactions));

  n_items = g_list_model_get_n_items (transactions);
  dex_return_error_if_fail (n_items > 0);

  installs_pa = g_ptr_array_new_with_free_func (g_object_unref);
  updates_pa  = g_ptr_array_new_with_free_func (g_object_unref);
  removals_pa = g_ptr_array_new_with_free_func (g_object_unref);

  for (guint i = 0; i < n_items; i++)
    {
      g_autoptr (ShukTransaction) transaction = NULL;
      GListModel *installs                  = NULL;
      GListModel *updates                   = NULL;
      GListModel *removals                  = NULL;
      guint       n_installs                = 0;
      guint       n_updates                 = 0;
      guint       n_removals                = 0;

      transaction = g_list_model_get_item (transactions, i);
      installs    = shuk_transaction_get_installs (transaction);
      updates     = shuk_transaction_get_updates (transaction);
      removals    = shuk_transaction_get_removals (transaction);

      if (installs != NULL)
        n_installs = g_list_model_get_n_items (installs);
      if (updates != NULL)
        n_updates = g_list_model_get_n_items (updates);
      if (removals != NULL)
        n_removals = g_list_model_get_n_items (removals);

      for (guint j = 0; j < n_installs; j++)
        g_ptr_array_add (installs_pa, g_list_model_get_item (installs, j));
      for (guint j = 0; j < n_updates; j++)
        g_ptr_array_add (updates_pa, g_list_model_get_item (updates, j));
      for (guint j = 0; j < n_removals; j++)
        g_ptr_array_add (removals_pa, g_list_model_get_item (removals, j));
    }

  return shuk_backend_schedule_transaction (
      self,
      (ShukEntry **) installs_pa->pdata,
      installs_pa->len,
      (ShukEntry **) updates_pa->pdata,
      updates_pa->len,
      (ShukEntry **) removals_pa->pdata,
      removals_pa->len,
      channel,
      cancellable);
}
