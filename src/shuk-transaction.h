/* bz-transaction.h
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

#include "shuk-entry.h"
#include "shuk-transaction-entry-tracker.h"
#include "shuk-transaction-task.h"

G_BEGIN_DECLS

#define SHUK_TYPE_TRANSACTION (shuk_transaction_get_type ())
G_DECLARE_DERIVABLE_TYPE (ShukTransaction, shuk_transaction, SHUK, TRANSACTION, GObject)

struct _ShukTransactionClass
{
  GObjectClass parent_class;
};

ShukTransaction *
shuk_transaction_new_full (ShukEntry **installs,
                         guint     n_installs,
                         ShukEntry **updates,
                         guint     n_updates,
                         ShukEntry **removals,
                         guint     n_removals);

ShukTransaction *
shuk_transaction_new_merged (ShukTransaction **transactions,
                           guint           n_transactions);

GListModel *
shuk_transaction_get_installs (ShukTransaction *self);

GListModel *
shuk_transaction_get_updates (ShukTransaction *self);

GListModel *
shuk_transaction_get_removals (ShukTransaction *self);

void
shuk_transaction_hold (ShukTransaction *self);

void
shuk_transaction_release (ShukTransaction *self);

void
shuk_transaction_add_task (ShukTransaction                 *self,
                         ShukBackendTransactionOpPayload *payload);

void
shuk_transaction_update_task (ShukTransaction                         *self,
                            ShukBackendTransactionOpProgressPayload *payload);

void
shuk_transaction_finish_task (ShukTransaction                 *self,
                            ShukBackendTransactionOpPayload *payload);

void
shuk_transaction_error_out_task (ShukTransaction                 *self,
                               ShukBackendTransactionOpPayload *payload,
                               const char                    *message);

G_END_DECLS
