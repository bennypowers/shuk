/* bz-transaction-entry-tracker.h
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

#include "shuk-entry.h"

G_BEGIN_DECLS

typedef enum
{
  SHUK_TRANSACTION_ENTRY_TYPE_INSTALL,
  SHUK_TRANSACTION_ENTRY_TYPE_UPDATE,
  SHUK_TRANSACTION_ENTRY_TYPE_REMOVAL
} ShukTransactionEntryType;

GType shuk_transaction_entry_type_get_type (void);
#define SHUK_TYPE_TRANSACTION_ENTRY_TYPE (shuk_transaction_entry_type_get_type ())

#define SHUK_TYPE_TRANSACTION_ENTRY_TRACKER (shuk_transaction_entry_tracker_get_type ())
G_DECLARE_FINAL_TYPE (ShukTransactionEntryTracker, shuk_transaction_entry_tracker, SHUK, TRANSACTION_ENTRY_TRACKER, GObject)

ShukTransactionEntryTracker *
shuk_transaction_entry_tracker_new (void);

ShukEntry *
shuk_transaction_entry_tracker_get_entry (ShukTransactionEntryTracker *self);

GListModel *
shuk_transaction_entry_tracker_get_current_ops (ShukTransactionEntryTracker *self);

GListModel *
shuk_transaction_entry_tracker_get_finished_ops (ShukTransactionEntryTracker *self);

ShukTransactionEntryType
shuk_transaction_entry_tracker_get_type_enum (ShukTransactionEntryTracker *self);

void
shuk_transaction_entry_tracker_set_entry (ShukTransactionEntryTracker *self,
                                        ShukEntry                   *entry);

void
shuk_transaction_entry_tracker_set_current_ops (ShukTransactionEntryTracker *self,
                                              GListModel                *current_ops);

void
shuk_transaction_entry_tracker_set_finished_ops (ShukTransactionEntryTracker *self,
                                               GListModel                *finished_ops);

void
shuk_transaction_entry_tracker_set_type_enum (ShukTransactionEntryTracker *self,
                                            ShukTransactionEntryType     type);

G_END_DECLS
/* End of bz-transaction-entry-tracker.h */
