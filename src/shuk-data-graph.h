/* bz-data-graph.h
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

#define SHUK_TYPE_DATA_GRAPH (shuk_data_graph_get_type ())
G_DECLARE_FINAL_TYPE (ShukDataGraph, shuk_data_graph, SHUK, DATA_GRAPH, GtkWidget)

GtkWidget *
shuk_data_graph_new (void);

GListModel *
shuk_data_graph_get_model (ShukDataGraph *self);

const char *
shuk_data_graph_get_independent_axis_label (ShukDataGraph *self);

const char *
shuk_data_graph_get_dependent_axis_label (ShukDataGraph *self);

int
shuk_data_graph_get_independent_decimals (ShukDataGraph *self);

int
shuk_data_graph_get_dependent_decimals (ShukDataGraph *self);

double
shuk_data_graph_get_transition_progress (ShukDataGraph *self);

void
shuk_data_graph_set_model (ShukDataGraph *self,
                         GListModel  *model);

void
shuk_data_graph_set_independent_axis_label (ShukDataGraph *self,
                                          const char  *independent_axis_label);

void
shuk_data_graph_set_dependent_axis_label (ShukDataGraph *self,
                                        const char  *dependent_axis_label);

void
shuk_data_graph_set_independent_decimals (ShukDataGraph *self,
                                        int          independent_decimals);

void
shuk_data_graph_set_dependent_decimals (ShukDataGraph *self,
                                      int          dependent_decimals);

const char *shuk_data_graph_get_tooltip_prefix (ShukDataGraph *self);

void shuk_data_graph_set_tooltip_prefix (ShukDataGraph *self,
                                       const char *tooltip_prefix);

void
shuk_data_graph_set_transition_progress (ShukDataGraph *self,
                                       double       transition_progress);

void
shuk_data_graph_animate_open (ShukDataGraph *self);

G_END_DECLS

