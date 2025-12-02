/* bz-entry-group.c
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

#define G_LOG_DOMAIN  "SHUK::ENTRY-GROUP"
#define SHUK_MODULE "entry-group"

#include "shuk-entry-group.h"
#include "shuk-async-texture.h"
#include "shuk-env.h"

struct _ShukEntryGroup
{
  GObject parent_instance;

  ShukApplicationMapFactory *factory;

  GtkStringList *unique_ids;
  char          *id;
  char          *title;
  char          *developer;
  char          *description;
  GdkPaintable  *icon_paintable;
  GIcon         *mini_icon;
  gboolean       is_floss;
  char          *light_accent_color;
  char          *dark_accent_color;
  gboolean       is_flathub;
  gboolean       is_verified;
  char          *search_tokens;
  char          *remote_repos_string;
  char          *eol;
  guint64        size;
  int            n_addons;
  char          *donation_url;

  int      max_usefulness;
  gboolean has_non_eol;

  int installable;
  int updatable;
  int removable;
  int installable_available;
  int updatable_available;
  int removable_available;

  GWeakRef ui_entry;

  GMutex mutex;
};

G_DEFINE_FINAL_TYPE (ShukEntryGroup, shuk_entry_group, G_TYPE_OBJECT)

enum
{
  PROP_0,

  PROP_MODEL,
  PROP_ID,
  PROP_TITLE,
  PROP_DEVELOPER,
  PROP_DESCRIPTION,
  PROP_ICON_PAINTABLE,
  PROP_MINI_ICON,
  PROP_IS_FLOSS,
  PROP_LIGHT_ACCENT_COLOR,
  PROP_DARK_ACCENT_COLOR,
  PROP_IS_FLATHUB,
  PROP_IS_VERIFIED,
  PROP_SEARCH_TOKENS,
  PROP_UI_ENTRY,
  PROP_REMOTE_REPOS_STRING,
  PROP_EOL,
  PROP_SIZE,
  PROP_N_ADDONS,
  PROP_DONATION_URL,
  PROP_INSTALLABLE,
  PROP_UPDATABLE,
  PROP_REMOVABLE,
  PROP_INSTALLABLE_AND_AVAILABLE,
  PROP_UPDATABLE_AND_AVAILABLE,
  PROP_REMOVABLE_AND_AVAILABLE,

  LAST_PROP
};
static GParamSpec *props[LAST_PROP] = { 0 };

static void
installed_changed (ShukEntryGroup *self,
                   GParamSpec   *pspec,
                   ShukEntry      *entry);

static void
holding_changed (ShukEntryGroup *self,
                 GParamSpec   *pspec,
                 ShukEntry      *entry);

static DexFuture *
dup_all_into_model_fiber (ShukEntryGroup *self);

static void
shuk_entry_group_dispose (GObject *object)
{
  ShukEntryGroup *self = SHUK_ENTRY_GROUP (object);

  g_clear_object (&self->factory);
  g_clear_object (&self->unique_ids);
  g_clear_pointer (&self->id, g_free);
  g_clear_pointer (&self->title, g_free);
  g_clear_pointer (&self->developer, g_free);
  g_clear_pointer (&self->description, g_free);
  g_clear_pointer (&self->light_accent_color, g_free);
  g_clear_pointer (&self->dark_accent_color, g_free);
  g_clear_object (&self->icon_paintable);
  g_clear_object (&self->mini_icon);
  g_clear_pointer (&self->search_tokens, g_free);
  g_clear_pointer (&self->remote_repos_string, g_free);
  g_clear_pointer (&self->eol, g_free);
  g_clear_pointer (&self->donation_url, g_free);

  g_weak_ref_clear (&self->ui_entry);
  g_mutex_clear (&self->mutex);

  G_OBJECT_CLASS (shuk_entry_group_parent_class)->dispose (object);
}

static void
shuk_entry_group_get_property (GObject    *object,
                             guint       prop_id,
                             GValue     *value,
                             GParamSpec *pspec)
{
  ShukEntryGroup *self = SHUK_ENTRY_GROUP (object);

  switch (prop_id)
    {
    case PROP_MODEL:
      g_value_set_object (value, shuk_entry_group_get_model (self));
      break;
    case PROP_ID:
      g_value_set_string (value, shuk_entry_group_get_id (self));
      break;
    case PROP_TITLE:
      g_value_set_string (value, shuk_entry_group_get_title (self));
      break;
    case PROP_DEVELOPER:
      g_value_set_string (value, shuk_entry_group_get_developer (self));
      break;
    case PROP_DESCRIPTION:
      g_value_set_string (value, shuk_entry_group_get_description (self));
      break;
    case PROP_ICON_PAINTABLE:
      g_value_set_object (value, shuk_entry_group_get_icon_paintable (self));
      break;
    case PROP_MINI_ICON:
      g_value_set_object (value, shuk_entry_group_get_mini_icon (self));
      break;
    case PROP_IS_FLOSS:
      g_value_set_boolean (value, shuk_entry_group_get_is_floss (self));
      break;
    case PROP_LIGHT_ACCENT_COLOR:
      g_value_set_string (value, shuk_entry_group_get_light_accent_color (self));
      break;
    case PROP_DARK_ACCENT_COLOR:
      g_value_set_string (value, shuk_entry_group_get_dark_accent_color (self));
      break;
    case PROP_IS_FLATHUB:
      g_value_set_boolean (value, shuk_entry_group_get_is_flathub (self));
      break;
    case PROP_IS_VERIFIED:
      g_value_set_boolean (value, shuk_entry_group_get_is_verified (self));
      break;
    case PROP_SEARCH_TOKENS:
      g_value_set_boxed (value, shuk_entry_group_get_search_tokens (self));
      break;
    case PROP_EOL:
      g_value_set_string (value, shuk_entry_group_get_eol (self));
      break;
    case PROP_SIZE:
      g_value_set_uint64 (value, shuk_entry_group_get_size (self));
      break;
    case PROP_N_ADDONS:
      g_value_set_int (value, shuk_entry_group_get_n_addons (self));
      break;
    case PROP_DONATION_URL:
      g_value_set_string (value, shuk_entry_group_get_donation_url (self));
      break;
    case PROP_UI_ENTRY:
      g_value_take_object (value, shuk_entry_group_dup_ui_entry (self));
      break;
    case PROP_REMOTE_REPOS_STRING:
      g_value_set_string (value, self->remote_repos_string);
      break;
    case PROP_INSTALLABLE:
      g_value_set_int (value, shuk_entry_group_get_installable (self));
      break;
    case PROP_UPDATABLE:
      g_value_set_int (value, shuk_entry_group_get_updatable (self));
      break;
    case PROP_REMOVABLE:
      g_value_set_int (value, shuk_entry_group_get_removable (self));
      break;
    case PROP_INSTALLABLE_AND_AVAILABLE:
      g_value_set_int (value, shuk_entry_group_get_installable_and_available (self));
      break;
    case PROP_UPDATABLE_AND_AVAILABLE:
      g_value_set_int (value, shuk_entry_group_get_updatable_and_available (self));
      break;
    case PROP_REMOVABLE_AND_AVAILABLE:
      g_value_set_int (value, shuk_entry_group_get_removable_and_available (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_entry_group_set_property (GObject      *object,
                             guint         prop_id,
                             const GValue *value,
                             GParamSpec   *pspec)
{
  // ShukEntryGroup *self = SHUK_ENTRY_GROUP (object);

  switch (prop_id)
    {
    case PROP_MODEL:
    case PROP_ID:
    case PROP_TITLE:
    case PROP_DEVELOPER:
    case PROP_DESCRIPTION:
    case PROP_ICON_PAINTABLE:
    case PROP_MINI_ICON:
    case PROP_IS_FLOSS:
    case PROP_LIGHT_ACCENT_COLOR:
    case PROP_DARK_ACCENT_COLOR:
    case PROP_IS_FLATHUB:
    case PROP_IS_VERIFIED:
    case PROP_SEARCH_TOKENS:
    case PROP_EOL:
    case PROP_UI_ENTRY:
    case PROP_REMOTE_REPOS_STRING:
    case PROP_INSTALLABLE:
    case PROP_UPDATABLE:
    case PROP_REMOVABLE:
    case PROP_INSTALLABLE_AND_AVAILABLE:
    case PROP_UPDATABLE_AND_AVAILABLE:
    case PROP_REMOVABLE_AND_AVAILABLE:
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
shuk_entry_group_class_init (ShukEntryGroupClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = shuk_entry_group_set_property;
  object_class->get_property = shuk_entry_group_get_property;
  object_class->dispose      = shuk_entry_group_dispose;

  props[PROP_MODEL] =
      g_param_spec_object (
          "model",
          NULL, NULL,
          G_TYPE_LIST_MODEL,
          G_PARAM_READABLE);

  props[PROP_ID] =
      g_param_spec_string (
          "id",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_TITLE] =
      g_param_spec_string (
          "title",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_DEVELOPER] =
      g_param_spec_string (
          "developer",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_DESCRIPTION] =
      g_param_spec_string (
          "description",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_ICON_PAINTABLE] =
      g_param_spec_object (
          "icon-paintable",
          NULL, NULL,
          GDK_TYPE_PAINTABLE,
          G_PARAM_READABLE);

  props[PROP_MINI_ICON] =
      g_param_spec_object (
          "mini-icon",
          NULL, NULL,
          G_TYPE_ICON,
          G_PARAM_READABLE);

  props[PROP_IS_FLOSS] =
      g_param_spec_boolean (
          "is-floss",
          NULL, NULL, FALSE,
          G_PARAM_READABLE);

  props[PROP_LIGHT_ACCENT_COLOR] =
      g_param_spec_string (
          "light-accent-color",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_DARK_ACCENT_COLOR] =
      g_param_spec_string (
          "dark-accent-color",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_IS_FLATHUB] =
      g_param_spec_boolean (
          "is-flathub",
          NULL, NULL, FALSE,
          G_PARAM_READABLE);

  props[PROP_IS_VERIFIED] =
    g_param_spec_boolean (
        "is-verified",
        NULL, NULL, FALSE,
        G_PARAM_READABLE);

  props[PROP_SEARCH_TOKENS] =
      g_param_spec_string (
          "search-tokens",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_EOL] =
      g_param_spec_string (
          "eol",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_SIZE] =
      g_param_spec_uint64 (
          "size",
          NULL, NULL,
          0, G_MAXUINT64, 0,
          G_PARAM_READABLE);

  props[PROP_N_ADDONS] =
      g_param_spec_int (
          "n-addons",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  props[PROP_DONATION_URL] =
      g_param_spec_string (
          "donation-url",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_UI_ENTRY] =
      g_param_spec_object (
          "ui-entry",
          NULL, NULL,
          SHUK_TYPE_RESULT,
          G_PARAM_READABLE);

  props[PROP_REMOTE_REPOS_STRING] =
      g_param_spec_string (
          "remote-repos-string",
          NULL, NULL, NULL,
          G_PARAM_READABLE);

  props[PROP_INSTALLABLE] =
      g_param_spec_int (
          "installable",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  props[PROP_UPDATABLE] =
      g_param_spec_int (
          "updatable",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  props[PROP_REMOVABLE] =
      g_param_spec_int (
          "removable",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  props[PROP_INSTALLABLE_AND_AVAILABLE] =
      g_param_spec_int (
          "installable-and-available",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  props[PROP_UPDATABLE_AND_AVAILABLE] =
      g_param_spec_int (
          "updatable-and-available",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  props[PROP_REMOVABLE_AND_AVAILABLE] =
      g_param_spec_int (
          "removable-and-available",
          NULL, NULL,
          0, G_MAXINT, 0,
          G_PARAM_READABLE);

  g_object_class_install_properties (object_class, LAST_PROP, props);
}

static void
shuk_entry_group_init (ShukEntryGroup *self)
{
  self->unique_ids     = gtk_string_list_new (NULL);
  self->max_usefulness = -1;
  g_weak_ref_init (&self->ui_entry, NULL);
  g_mutex_init (&self->mutex);
}

ShukEntryGroup *
shuk_entry_group_new (ShukApplicationMapFactory *factory)
{
  ShukEntryGroup *group = NULL;

  g_return_val_if_fail (SHUK_IS_APPLICATION_MAP_FACTORY (factory), NULL);

  group          = g_object_new (SHUK_TYPE_ENTRY_GROUP, NULL);
  group->factory = g_object_ref (factory);

  return group;
}

GMutexLocker *
shuk_entry_group_lock (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return g_mutex_locker_new (&self->mutex);
}

GListModel *
shuk_entry_group_get_model (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return G_LIST_MODEL (self->unique_ids);
}

const char *
shuk_entry_group_get_id (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->id;
}

const char *
shuk_entry_group_get_title (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->title;
}

const char *
shuk_entry_group_get_developer (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->developer;
}

const char *
shuk_entry_group_get_description (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->description;
}

GdkPaintable *
shuk_entry_group_get_icon_paintable (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->icon_paintable;
}

GIcon *
shuk_entry_group_get_mini_icon (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->mini_icon;
}

gboolean
shuk_entry_group_get_is_floss (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), FALSE);
  return self->is_floss;
}

const char *
shuk_entry_group_get_light_accent_color (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->light_accent_color;
}

const char *
shuk_entry_group_get_dark_accent_color (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->dark_accent_color;
}

gboolean
shuk_entry_group_get_is_flathub (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), FALSE);
  return self->is_flathub;
}

gboolean
shuk_entry_group_get_is_verified (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), FALSE);
  return self->is_verified;
}

const char *
shuk_entry_group_get_search_tokens (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->search_tokens;
}

const char *
shuk_entry_group_get_eol (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->eol;
}

guint64
shuk_entry_group_get_size (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->size;
}

int
shuk_entry_group_get_n_addons (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->n_addons;
}

const char *
shuk_entry_group_get_donation_url (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);
  return self->donation_url;
}

ShukResult *
shuk_entry_group_dup_ui_entry (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);

  if (g_list_model_get_n_items (G_LIST_MODEL (self->unique_ids)) > 0)
    {
      g_autoptr (ShukResult) result = NULL;

      result = g_weak_ref_get (&self->ui_entry);
      if (result == NULL)
        {
          g_autoptr (GtkStringObject) id = NULL;
          const char *unique_id_str = NULL;

          id     = g_list_model_get_item (G_LIST_MODEL (self->unique_ids), 0);
          unique_id_str = gtk_string_object_get_string (id);

          g_debug ("shuk_entry_group_dup_ui_entry: Looking up unique_id='%s' for group id='%s', n_unique_ids=%u",
                   unique_id_str,
                   self->id,
                   g_list_model_get_n_items (G_LIST_MODEL (self->unique_ids)));

          result = shuk_application_map_factory_convert_one (self->factory, g_object_ref (id));
          if (result == NULL)
            {
              g_warning ("shuk_entry_group_dup_ui_entry: Factory returned NULL for unique_id='%s', group id='%s'",
                         unique_id_str,
                         self->id);
              return NULL;
            }

          g_weak_ref_set (&self->ui_entry, result);
        }
      return g_steal_pointer (&result);
    }
  else
    {
      g_debug ("shuk_entry_group_dup_ui_entry: No items in unique_ids for group id='%s'",
               self->id);
      return NULL;
    }
}

char *
shuk_entry_group_dup_ui_entry_id (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);

  if (g_list_model_get_n_items (G_LIST_MODEL (self->unique_ids)) > 0)
    {
      g_autoptr (GtkStringObject) id = NULL;

      id = g_list_model_get_item (G_LIST_MODEL (self->unique_ids), 0);
      return g_strdup (gtk_string_object_get_string (id));
    }
  else
    return NULL;
}

int
shuk_entry_group_get_installable (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->installable;
}

int
shuk_entry_group_get_updatable (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->updatable;
}

int
shuk_entry_group_get_removable (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->removable;
}

int
shuk_entry_group_get_installable_and_available (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->installable_available;
}

int
shuk_entry_group_get_updatable_and_available (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->updatable_available;
}

int
shuk_entry_group_get_removable_and_available (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), 0);
  return self->removable_available;
}

void
shuk_entry_group_add (ShukEntryGroup *self,
                    ShukEntry      *entry,
                    ShukEntry      *runtime)
{
  g_autoptr (GMutexLocker) locker  = NULL;
  const char   *unique_id          = NULL;
  gint          usefulness         = 0;
  const char   *title              = NULL;
  const char   *developer          = NULL;
  const char   *description        = NULL;
  GdkPaintable *icon_paintable     = NULL;
  GIcon        *mini_icon          = NULL;
  const char   *search_tokens      = NULL;
  gboolean      is_floss           = FALSE;
  const char   *light_accent_color = NULL;
  const char   *dark_accent_color  = NULL;
  gboolean      is_flathub         = FALSE;
  gboolean      is_verified        = FALSE;
  guint64       size               = 0;
  GListModel   *addons             = NULL;
  int           n_addons           = 0;
  const char   *donation_url       = NULL;
  guint         existing           = 0;

  g_return_if_fail (SHUK_IS_ENTRY_GROUP (self));
  g_return_if_fail (SHUK_IS_ENTRY (entry));
  g_return_if_fail (runtime == NULL || SHUK_IS_ENTRY (runtime));

  locker = g_mutex_locker_new (&self->mutex);

  if (self->id == NULL)
    {
      self->id = g_strdup (shuk_entry_get_id (entry));
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_ID]);
    }
  unique_id = shuk_entry_get_unique_id (entry);

  if (!self->has_non_eol)
    {
      const char *eol = NULL;

      eol = shuk_entry_get_eol (entry);
      if (eol == NULL && runtime != NULL)
        eol = shuk_entry_get_eol (runtime);

      g_clear_pointer (&self->eol, g_free);
      if (eol != NULL)
        self->eol = g_strdup (eol);
      else
        self->has_non_eol = TRUE;

      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_EOL]);
    }

  title              = shuk_entry_get_title (entry);
  developer          = shuk_entry_get_developer (entry);
  description        = shuk_entry_get_description (entry);
  icon_paintable     = shuk_entry_get_icon_paintable (entry);
  mini_icon          = shuk_entry_get_mini_icon (entry);
  search_tokens      = shuk_entry_get_search_tokens (entry);
  is_floss           = shuk_entry_get_is_foss (entry);
  light_accent_color = shuk_entry_get_light_accent_color (entry);
  dark_accent_color  = shuk_entry_get_dark_accent_color (entry);
  is_flathub         = shuk_entry_get_is_flathub (entry);
  is_verified        = shuk_entry_is_verified (entry);
  size               = shuk_entry_get_size (entry);
  donation_url       = shuk_entry_get_donation_url (entry);

  addons = shuk_entry_get_addons (entry);
  if (addons != NULL)
    n_addons = g_list_model_get_n_items (addons);

  usefulness = shuk_entry_calc_usefulness (entry);
  existing   = gtk_string_list_find (self->unique_ids, unique_id);

  if (usefulness >= self->max_usefulness)
    {
      if (existing != G_MAXUINT)
        gtk_string_list_remove (self->unique_ids, existing);
      gtk_string_list_splice (self->unique_ids, 0, 0, (const char *const[]) { unique_id, NULL });

      if (title != NULL)
        {
          g_clear_pointer (&self->title, g_free);
          self->title = g_strdup (title);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_TITLE]);
        }
      if (developer != NULL)
        {
          g_clear_pointer (&self->developer, g_free);
          self->developer = g_strdup (developer);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DEVELOPER]);
        }
      if (description != NULL)
        {
          g_clear_pointer (&self->description, g_free);
          self->description = g_strdup (description);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DESCRIPTION]);
        }
      /* only grab icon paintable if we don't have it already to reduce
         flickering in UI */
      if (icon_paintable != NULL &&
          (self->icon_paintable == NULL ||
           (SHUK_IS_ASYNC_TEXTURE (self->icon_paintable) &&
            !shuk_async_texture_get_loaded (SHUK_ASYNC_TEXTURE (self->icon_paintable)) &&
            !shuk_async_texture_is_loading (SHUK_ASYNC_TEXTURE (self->icon_paintable)))))
        {
          g_clear_object (&self->icon_paintable);
          self->icon_paintable = g_object_ref (icon_paintable);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_ICON_PAINTABLE]);
        }
      if (mini_icon != NULL)
        {
          g_clear_object (&self->mini_icon);
          self->mini_icon = g_object_ref (mini_icon);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MINI_ICON]);
        }
      if (search_tokens != NULL)
        {
          g_clear_pointer (&self->search_tokens, g_free);
          self->search_tokens = g_strdup (search_tokens);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_SEARCH_TOKENS]);
        }
      if (!!is_floss != !!self->is_floss)
        {
          self->is_floss = is_floss;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_IS_FLOSS]);
        }
      if (light_accent_color != NULL)
        {
          g_clear_pointer (&self->light_accent_color, g_free);
          self->light_accent_color = g_strdup (light_accent_color);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_LIGHT_ACCENT_COLOR]);
        }
      if (dark_accent_color != NULL)
        {
          g_clear_pointer (&self->dark_accent_color, g_free);
          self->dark_accent_color = g_strdup (dark_accent_color);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DARK_ACCENT_COLOR]);
        }
      if (!!is_flathub != !!self->is_flathub)
        {
          self->is_flathub = is_flathub;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_IS_FLATHUB]);
        }
      if (!!is_verified != !!self->is_verified)
        {
          self->is_verified = is_verified;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_IS_VERIFIED]);
        }
      if (size != self->size)
        {
          self->size = size;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_SIZE]);
        }
      if (n_addons != self->n_addons)
        {
          self->n_addons = n_addons;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_N_ADDONS]);
        }
      if (donation_url != NULL)
        {
          g_clear_pointer (&self->donation_url, g_free);
          self->donation_url = g_strdup (donation_url);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DONATION_URL]);
        }

      self->max_usefulness = usefulness;
    }
  else
    {
      if (existing == G_MAXUINT)
        gtk_string_list_append (self->unique_ids, unique_id);

      if (title != NULL && self->title == NULL)
        {
          self->title = g_strdup (title);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_TITLE]);
        }
      if (developer != NULL && self->developer == NULL)
        {
          self->developer = g_strdup (developer);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DEVELOPER]);
        }
      if (description != NULL && self->description == NULL)
        {
          self->description = g_strdup (description);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DESCRIPTION]);
        }
      if (icon_paintable != NULL && self->icon_paintable == NULL)
        {
          self->icon_paintable = g_object_ref (icon_paintable);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_ICON_PAINTABLE]);
        }
      if (mini_icon != NULL && self->mini_icon == NULL)
        {
          self->mini_icon = g_object_ref (mini_icon);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MINI_ICON]);
        }
      if (search_tokens != NULL && self->search_tokens == NULL)
        {
          self->search_tokens = g_strdup (search_tokens);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_SEARCH_TOKENS]);
        }
      if (light_accent_color != NULL && self->light_accent_color == NULL)
        {
          self->light_accent_color = g_strdup (light_accent_color);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_LIGHT_ACCENT_COLOR]);
        }
      if (dark_accent_color != NULL && self->dark_accent_color == NULL)
        {
          self->dark_accent_color = g_strdup (dark_accent_color);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DARK_ACCENT_COLOR]);
        }
      if (size > 0 && self->size == 0)
        {
          self->size = size;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_SIZE]);
        }
      if (donation_url != NULL && self->donation_url == NULL)
        {
          self->donation_url = g_strdup (donation_url);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_DONATION_URL]);
        }
    }

  if (existing == G_MAXUINT)
    {
      const char *remote_repo = NULL;

      remote_repo = shuk_entry_get_remote_repo_name (entry);
      if (remote_repo != NULL)
        {
          g_autofree char *capitalized_repo = NULL;

          if (remote_repo[0] != '\0')
            {
              capitalized_repo    = g_strdup (remote_repo);
              capitalized_repo[0] = g_ascii_toupper (capitalized_repo[0]);
            }
          else
            {
              capitalized_repo = g_strdup (remote_repo);
            }

          if (self->remote_repos_string != NULL)
            {
              g_autofree char *old_string = NULL;
              if (strstr (self->remote_repos_string, capitalized_repo) == NULL)
                {
                  old_string                = g_steal_pointer (&self->remote_repos_string);
                  self->remote_repos_string = g_strdup_printf ("%s • %s", old_string, capitalized_repo);
                }
            }
          else
            {
              self->remote_repos_string = g_strdup (capitalized_repo);
            }
        }

      if (shuk_entry_is_installed (entry))
        {
          self->removable++;
          if (!shuk_entry_is_holding (entry))
            {
              self->removable_available++;
              g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE_AND_AVAILABLE]);
            }
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE]);
        }
      else
        {
          self->installable++;
          if (!shuk_entry_is_holding (entry))
            {
              self->installable_available++;
              g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE_AND_AVAILABLE]);
            }
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE]);
        }
    }
}

void
shuk_entry_group_connect_living (ShukEntryGroup *self,
                               ShukEntry      *entry)
{
  g_autoptr (GMutexLocker) locker = NULL;

  g_return_if_fail (SHUK_IS_ENTRY_GROUP (self));
  g_return_if_fail (SHUK_IS_ENTRY (entry));

  locker = g_mutex_locker_new (&self->mutex);

  g_signal_handlers_disconnect_by_func (entry, installed_changed, self);
  g_signal_handlers_disconnect_by_func (entry, holding_changed, self);
  g_signal_connect_object (entry, "notify::installed", G_CALLBACK (installed_changed), self, G_CONNECT_SWAPPED);
  g_signal_connect_object (entry, "notify::holding", G_CALLBACK (holding_changed), self, G_CONNECT_SWAPPED);
}

DexFuture *
shuk_entry_group_dup_all_into_model (ShukEntryGroup *self)
{
  g_return_val_if_fail (SHUK_IS_ENTRY_GROUP (self), NULL);

  /* _must_ be the main scheduler since invokations
   * of ShukApplicationMapFactory functions expect this
   */
  return dex_scheduler_spawn (
      dex_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      (DexFiberFunc) dup_all_into_model_fiber,
      g_object_ref (self),
      g_object_unref);
}

static void
installed_changed (ShukEntryGroup *self,
                   GParamSpec   *pspec,
                   ShukEntry      *entry)
{
  g_autoptr (GMutexLocker) locker = NULL;

  locker = g_mutex_locker_new (&self->mutex);

  if (shuk_entry_is_installed (entry))
    {
      self->installable--;
      self->removable++;
      if (!shuk_entry_is_holding (entry))
        {
          self->installable_available--;
          self->removable_available++;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE_AND_AVAILABLE]);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE_AND_AVAILABLE]);
        }
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE]);
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE]);
    }
  else
    {
      self->removable--;
      self->installable++;
      if (!shuk_entry_is_holding (entry))
        {
          self->removable_available--;
          self->installable_available++;
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE_AND_AVAILABLE]);
          g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE_AND_AVAILABLE]);
        }
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE]);
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE]);
    }
}

static void
holding_changed (ShukEntryGroup *self,
                 GParamSpec   *pspec,
                 ShukEntry      *entry)
{
  g_autoptr (GMutexLocker) locker = NULL;

  locker = g_mutex_locker_new (&self->mutex);

  if (shuk_entry_is_holding (entry))
    {
      if (shuk_entry_is_installed (entry))
        self->removable_available--;
      else
        self->installable_available--;
    }
  else
    {
      if (shuk_entry_is_installed (entry))
        self->removable_available++;
      else
        self->installable_available++;
    }

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_REMOVABLE_AND_AVAILABLE]);
  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_INSTALLABLE_AND_AVAILABLE]);
}

static DexFuture *
dup_all_into_model_fiber (ShukEntryGroup *self)
{
  g_autoptr (GPtrArray) futures = NULL;
  guint n_items                 = 0;
  g_autoptr (GListStore) store  = NULL;
  guint n_resolved              = 0;

  futures = g_ptr_array_new_with_free_func (dex_unref);

  n_items = g_list_model_get_n_items (G_LIST_MODEL (self->unique_ids));
  for (guint i = 0; i < n_items; i++)
    {
      g_autoptr (GtkStringObject) string = NULL;
      g_autoptr (ShukResult) result        = NULL;

      string = g_list_model_get_item (G_LIST_MODEL (self->unique_ids), i);
      result = shuk_application_map_factory_convert_one (self->factory, g_steal_pointer (&string));

      g_ptr_array_add (futures, shuk_result_dup_future (result));
    }

  dex_await (dex_future_allv (
                 (DexFuture *const *) futures->pdata, futures->len),
             NULL);

  store = g_list_store_new (SHUK_TYPE_ENTRY);
  for (guint i = 0; i < futures->len; i++)
    {
      DexFuture *future = NULL;

      future = g_ptr_array_index (futures, i);
      if (dex_future_is_resolved (future))
        {
          ShukEntry *entry = NULL;

          entry = g_value_get_object (dex_future_get_value (future, NULL));
          shuk_entry_group_connect_living (self, entry);
          g_list_store_append (store, entry);
        }
    }

  n_resolved = g_list_model_get_n_items (G_LIST_MODEL (store));
  if (n_resolved == 0)
    {
      g_warning ("No entries for %s were able to be resolved", self->id);
      return dex_future_new_reject (
          G_IO_ERROR,
          G_IO_ERROR_UNKNOWN,
          "No entries for %s were able to be resolved",
          self->id);
    }
  if (n_resolved != n_items)
    g_warning ("Some entries for %s failed to resolve", self->id);

  return dex_future_new_for_object (store);
}
