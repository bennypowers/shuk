/* bz-global-progress.h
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

G_BEGIN_DECLS

#define SHUK_TYPE_GLOBAL_PROGRESS (shuk_global_progress_get_type ())
G_DECLARE_FINAL_TYPE (ShukGlobalProgress, shuk_global_progress, SHUK, GLOBAL_PROGRESS, GtkWidget)

GtkWidget *
shuk_global_progress_new (void);

GtkWidget *
shuk_global_progress_get_child (ShukGlobalProgress *self);

void
shuk_global_progress_set_child (ShukGlobalProgress *self,
                              GtkWidget        *child);

void
shuk_global_progress_set_active (ShukGlobalProgress *self,
                               gboolean          active);

gboolean
shuk_global_progress_get_active (ShukGlobalProgress *self);

void
shuk_global_progress_set_pending (ShukGlobalProgress *self,
                                gboolean          pending);

gboolean
shuk_global_progress_get_pending (ShukGlobalProgress *self);

void
shuk_global_progress_set_fraction (ShukGlobalProgress *self,
                                 double            fraction);

double
shuk_global_progress_get_fraction (ShukGlobalProgress *self);

void
shuk_global_progress_set_actual_fraction (ShukGlobalProgress *self,
                                        double            fraction);

double
shuk_global_progress_get_actual_fraction (ShukGlobalProgress *self);

void
shuk_global_progress_set_transition_progress (ShukGlobalProgress *self,
                                            double            progress);

double
shuk_global_progress_get_transition_progress (ShukGlobalProgress *self);

void
shuk_global_progress_set_pending_progress (ShukGlobalProgress *self,
                                         double            progress);

double
shuk_global_progress_get_pending_progress (ShukGlobalProgress *self);

void
shuk_global_progress_set_expand_size (ShukGlobalProgress *self,
                                    int               expand_size);

int
shuk_global_progress_get_expand_size (ShukGlobalProgress *self);

G_END_DECLS
