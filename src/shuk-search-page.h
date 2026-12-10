/* shuk-search-page.h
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

#include "shuk-state-info.h"

G_BEGIN_DECLS

#define SHUK_TYPE_SEARCH_PAGE (shuk_search_page_get_type ())
G_DECLARE_FINAL_TYPE (ShukSearchPage, shuk_search_page, SHUK, SEARCH_PAGE, AdwBin)

GtkWidget *
shuk_search_page_new (GListModel *model,
                      const char *initial);

void
shuk_search_page_set_state (ShukSearchPage *self,
                            ShukStateInfo    *state);

ShukStateInfo *
shuk_search_page_get_state (ShukSearchPage *self);


void
shuk_search_page_set_text (ShukSearchPage *self,
                           const char     *text);

const char *
shuk_search_page_get_text (ShukSearchPage *self);

ShukEntryGroup *
shuk_search_page_get_selected (ShukSearchPage *self,
                               gboolean       *remove);

ShukEntryGroup *
shuk_search_page_get_previewing (ShukSearchPage *self);

void
shuk_search_page_refresh (ShukSearchPage *self);

gboolean
shuk_search_page_ensure_active (ShukSearchPage *self,
                                const char     *initial);

G_END_DECLS
