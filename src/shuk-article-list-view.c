/* shuk-article-list-view.c
 *
 * Copyright 2026 Alexander Vanhee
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

#include <libdex.h>

#include "shuk-article-list-view.h"
#include "shuk-article-tile.h"
#include "shuk-curated-article.h"
#include "shuk-curated-articles-info.h"
#include "shuk-dynamic-list-view.h"
#include "shuk-env.h"
#include "shuk-global-net.h"
#include "shuk-parser.h"
#include "shuk-yaml-parser.h"

struct _ShukArticleListView
{
  AdwBin parent_instance;

  ShukCuratedArticlesInfo *articles;
  GtkWidget             *list_view;
};

G_DEFINE_FINAL_TYPE (ShukArticleListView, shuk_article_list_view, ADW_TYPE_BIN)

enum
{
  PROP_0,

  PROP_ARTICLES,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

static DexFuture *
load_articles_fiber (ShukCuratedArticlesInfo *info);

static void
load_articles_then (DexFuture         *future,
                    ShukArticleListView *self);

static void
shuk_article_list_view_dispose (GObject *object)
{
  ShukArticleListView *self = SHUK_ARTICLE_LIST_VIEW (object);

  g_clear_object (&self->articles);

  G_OBJECT_CLASS (shuk_article_list_view_parent_class)->dispose (object);
}

static void
shuk_article_list_view_get_property (GObject    *object,
                                   guint       prop_id,
                                   GValue     *value,
                                   GParamSpec *pspec)
{
  ShukArticleListView *self = SHUK_ARTICLE_LIST_VIEW (object);

  switch (prop_id)
    {
    case PROP_ARTICLES:
      g_value_set_object (value, shuk_article_list_view_get_articles (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_article_list_view_set_property (GObject      *object,
                                   guint         prop_id,
                                   const GValue *value,
                                   GParamSpec   *pspec)
{
  ShukArticleListView *self = SHUK_ARTICLE_LIST_VIEW (object);

  switch (prop_id)
    {
    case PROP_ARTICLES:
      shuk_article_list_view_set_articles (self, g_value_get_object (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
on_bind_widget (ShukDynamicListView *list_view,
                GtkWidget         *widget,
                GObject           *object,
                ShukArticleListView *self)
{
  if (!SHUK_IS_ARTICLE_TILE (widget) || self->articles == NULL)
    return;

  g_object_bind_property (self->articles, "aspect-ratio",
                          SHUK_ARTICLE_TILE (widget), "aspect-ratio",
                          G_BINDING_SYNC_CREATE);
}

static void
shuk_article_list_view_class_init (ShukArticleListViewClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->dispose      = shuk_article_list_view_dispose;
  object_class->get_property = shuk_article_list_view_get_property;
  object_class->set_property = shuk_article_list_view_set_property;

  props[PROP_ARTICLES] =
      g_param_spec_object (
          "articles",
          NULL, NULL,
          SHUK_TYPE_CURATED_ARTICLES_INFO,
          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (object_class, LAST_PROP, props);

  g_type_ensure (SHUK_TYPE_DYNAMIC_LIST_VIEW);
  g_type_ensure (SHUK_TYPE_ARTICLE_TILE);
}

static void
shuk_article_list_view_init (ShukArticleListView *self)
{
  self->list_view = g_object_new (
      SHUK_TYPE_DYNAMIC_LIST_VIEW,
      "hexpand", TRUE,
      "scroll", FALSE,
      "noscroll-kind", SHUK_DYNAMIC_LIST_VIEW_KIND_FLOW_BOX,
      "child-type", "ShukArticleTile",
      "child-prop", "article",
      "margin-top", 12,
      NULL);

  g_signal_connect (self->list_view, "bind-widget",
                    G_CALLBACK (on_bind_widget), self);

  adw_bin_set_child (ADW_BIN (self), self->list_view);
}

GtkWidget *
shuk_article_list_view_new (ShukCuratedArticlesInfo *articles)
{
  return g_object_new (
      SHUK_TYPE_ARTICLE_LIST_VIEW,
      "articles", articles,
      NULL);
}

void
shuk_article_list_view_set_articles (ShukArticleListView     *self,
                                   ShukCuratedArticlesInfo *articles)
{
  g_autoptr (DexFuture) future = NULL;

  g_return_if_fail (SHUK_IS_ARTICLE_LIST_VIEW (self));
  g_return_if_fail (articles == NULL || SHUK_IS_CURATED_ARTICLES_INFO (articles));

  g_clear_object (&self->articles);

  if (articles != NULL)
    self->articles = g_object_ref (articles);

  g_object_set (self->list_view, "model", NULL, NULL);
  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_ARTICLES]);

  if (articles == NULL)
    return;

  future = dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) load_articles_fiber,
      g_object_ref (articles),
      g_object_unref);
  future = dex_future_then (
      future,
      (DexFutureCallback) load_articles_then,
      g_object_ref (self), g_object_unref);
  dex_future_disown (g_steal_pointer (&future));
}

ShukCuratedArticlesInfo *
shuk_article_list_view_get_articles (ShukArticleListView *self)
{
  g_return_val_if_fail (SHUK_IS_ARTICLE_LIST_VIEW (self), NULL);
  return self->articles;
}

static DexFuture *
load_articles_fiber (ShukCuratedArticlesInfo *info)
{
  g_autoptr (GError) local_error  = NULL;
  g_autoptr (GBytes) bytes        = NULL;
  g_autoptr (ShukYamlParser) parser = NULL;
  g_autoptr (GHashTable) results  = NULL;
  g_autoptr (GListStore) store    = NULL;
  const char *uri                 = NULL;
  GListModel *fallback            = NULL;
  GValue     *value               = NULL;
  GPtrArray  *list                = NULL;

  uri      = shuk_curated_articles_info_get_uri (info);
  fallback = shuk_curated_articles_info_get_list (info);

  if (uri == NULL)
    goto use_fallback;

  bytes = dex_await_boxed (shuk_fetch_uri_contents (uri), &local_error);
  if (bytes == NULL)
    {
      g_warning ("Failed to fetch articles from %s: %s", uri, local_error->message);
      goto use_fallback;
    }

  g_type_ensure (SHUK_TYPE_CURATED_ARTICLE);
  parser = shuk_yaml_parser_new_for_resource_schema (
      "/dev/bennypowers/Shuk/article-list-schema.xml");
  results = shuk_parser_process_bytes (SHUK_PARSER (parser), bytes, &local_error);
  if (results == NULL)
    {
      g_warning ("Failed to parse articles yaml: %s", local_error->message);
      goto use_fallback;
    }

  value = g_hash_table_lookup (results, "/");
  list  = g_value_get_boxed (value);
  store = g_list_store_new (SHUK_TYPE_CURATED_ARTICLE);

  for (guint i = 0; i < list->len; i++)
    {
      GHashTable       *item    = g_value_get_boxed (g_ptr_array_index (list, i));
      GValue           *v       = g_hash_table_lookup (item, "/");
      ShukCuratedArticle *article = g_value_get_object (v);

      g_list_store_append (store, article);
    }

  return dex_future_new_take_object (g_steal_pointer (&store));

use_fallback:
  return dex_future_new_take_object (
      fallback != NULL
          ? g_object_ref (fallback)
          : (GListModel *) g_list_store_new (SHUK_TYPE_CURATED_ARTICLE));
}

static void
load_articles_then (DexFuture         *future,
                    ShukArticleListView *self)
{
  g_autoptr (GError) local_error = NULL;
  const GValue *value            = NULL;
  GListModel   *model            = NULL;

  value = dex_future_get_value (future, &local_error);
  if (value == NULL)
    {
      g_warning ("Failed to load articles: %s", local_error->message);
      return;
    }

  model = g_value_get_object (value);
  g_object_set (self->list_view, "model", model, NULL);
}
