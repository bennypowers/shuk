/* shuk-article.h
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
#pragma once

#include <adwaita.h>

#include "shuk-curated-article.h"

G_BEGIN_DECLS

#define SHUK_TYPE_ARTICLE (shuk_article_get_type ())
G_DECLARE_FINAL_TYPE (ShukArticle, shuk_article, SHUK, ARTICLE, AdwNavigationPage)

AdwNavigationPage *
shuk_article_new (ShukCuratedArticle *article);

G_END_DECLS
