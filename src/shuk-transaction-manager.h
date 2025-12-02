/* bz-transaction-manager.h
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

#include "shuk-backend.h"
#include "shuk-main-config.h"
#include "shuk-transaction.h"

G_BEGIN_DECLS

#define SHUK_TRANSACTION_MGR_ERROR (shuk_transaction_mgr_error_quark ())
GQuark shuk_transaction_mgr_error_quark (void);

typedef enum
{
  SHUK_TRANSACTION_MGR_ERROR_CANCELLED_BY_HOOK = 0,
} ShukTransaction_MgrError;

#define SHUK_TYPE_TRANSACTION_MANAGER (shuk_transaction_manager_get_type ())
G_DECLARE_FINAL_TYPE (ShukTransactionManager, shuk_transaction_manager, SHUK, TRANSACTION_MANAGER, GObject)

ShukTransactionManager *
shuk_transaction_manager_new (void);

void
shuk_transaction_manager_set_config (ShukTransactionManager *self,
                                   ShukMainConfig         *config);

ShukMainConfig *
shuk_transaction_manager_get_config (ShukTransactionManager *self);

void
shuk_transaction_manager_set_backend (ShukTransactionManager *self,
                                    ShukBackend            *backend);

ShukBackend *
shuk_transaction_manager_get_backend (ShukTransactionManager *self);

void
shuk_transaction_manager_set_paused (ShukTransactionManager *self,
                                   gboolean              paused);

gboolean
shuk_transaction_manager_get_paused (ShukTransactionManager *self);

gboolean
shuk_transaction_manager_get_active (ShukTransactionManager *self);

gboolean
shuk_transaction_manager_get_pending (ShukTransactionManager *self);

gboolean
shuk_transaction_manager_get_has_transactions (ShukTransactionManager *self);

void
shuk_transaction_manager_add (ShukTransactionManager *self,
                            ShukTransaction        *transaction);

void
shuk_transaction_manager_cancel_current (ShukTransactionManager *self);

void
shuk_transaction_manager_clear_finished (ShukTransactionManager *self);

G_END_DECLS
