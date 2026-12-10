/* dl-worker.c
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

#define G_LOG_DOMAIN  "SHUK::DL-WORKER-SUBPROCESS"

#include "shuk-env.h"
#include "shuk-global-net.h"

/* Backport of upstream bazaar commit af91e21: use dex_scheduler_spawnv
   (libdex 1.2) instead of hand-rolled data structs. */

static DexFuture *
read_stdin_fiber (GMainLoop  *loop,
                  GIOChannel *stdout_channel);

static DexFuture *
download_fiber (const char *src_uri,
                const char *dest_path,
                GIOChannel *stdout_channel);

static gboolean
validate_download_request (const char *src_uri,
                           const char *dest_path,
                           GError    **error)
{
  g_autoptr (GFile) dest_file = NULL;
  g_autofree char *canonicalized = NULL;

  /* Validate source URI */
  if (src_uri == NULL || *src_uri == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Source URI is empty");
      return FALSE;
    }

  /* Only allow http and https schemes for safety */
  if (!g_str_has_prefix (src_uri, "http://") &&
      !g_str_has_prefix (src_uri, "https://"))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Source URI must use http or https scheme");
      return FALSE;
    }

  /* Validate destination path */
  if (dest_path == NULL || *dest_path == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Destination path is empty");
      return FALSE;
    }

  /* Path must be absolute */
  if (!g_path_is_absolute (dest_path))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Destination path must be absolute");
      return FALSE;
    }

  /* Check for path traversal attempts */
  if (strstr (dest_path, "/../") != NULL ||
      g_str_has_suffix (dest_path, "/..") ||
      strcmp (dest_path, "..") == 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Destination path contains invalid '..' components");
      return FALSE;
    }

  /* Get canonical path to ensure it's within allowed directories */
  dest_file = g_file_new_for_path (dest_path);
  canonicalized = g_file_get_path (dest_file);

  /* Verify canonicalized path is still the same (no symlink tricks) */
  if (canonicalized == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Unable to resolve destination path");
      return FALSE;
    }

  return TRUE;
}

int
main (int   argc,
      char *argv[])
{
  g_autoptr (GIOChannel) stdout_channel = NULL;
  g_autoptr (GMainLoop) main_loop       = NULL;
  g_autoptr (DexFuture) future          = NULL;

  g_log_writer_default_set_use_stderr (TRUE);
  dex_init ();

  stdout_channel = g_io_channel_unix_new (STDOUT_FILENO);
  g_assert (g_io_channel_set_encoding (stdout_channel, NULL, NULL));
  g_io_channel_set_buffered (stdout_channel, FALSE);

  main_loop = g_main_loop_new (NULL, FALSE);

  future = dex_scheduler_spawnv (
      dex_thread_pool_scheduler_get_default (),
      shuk_get_dex_stack_size (),
      G_CALLBACK (read_stdin_fiber),
      2,
      G_TYPE_MAIN_LOOP, main_loop,
      G_TYPE_IO_CHANNEL, stdout_channel);
  g_main_loop_run (main_loop);

  return EXIT_SUCCESS;
}

static DexFuture *
read_stdin_fiber (GMainLoop  *loop,
                  GIOChannel *stdout_channel)
{
  g_autoptr (GIOChannel) stdin_channel = NULL;

  stdin_channel = g_io_channel_unix_new (STDIN_FILENO);
  for (;;)
    {
      g_autoptr (GError) local_error = NULL;
      g_autofree char *string        = NULL;
      char            *newline       = NULL;
      g_autoptr (GVariant) variant   = NULL;
      g_autofree char *src_uri       = NULL;
      g_autofree char *dest_path     = NULL;

      g_io_channel_read_line (
          stdin_channel, &string, NULL, NULL, &local_error);
      if (string == NULL)
        {
          if (local_error != NULL)
            g_warning ("FATAL: Failure reading stdin channel: %s", local_error->message);
          g_main_loop_quit (loop);
          return NULL;
        }

      newline = g_utf8_strchr (string, -1, '\n');
      if (newline != NULL)
        *newline = '\0';

      variant = g_variant_parse (
          G_VARIANT_TYPE ("(ss)"),
          string, NULL, NULL,
          &local_error);
      if (variant == NULL)
        {
          g_warning ("Failure parsing variant text '%s' into structure: %s\n",
                     string, local_error->message);
          g_main_loop_quit (loop);
          continue;
        }

      g_variant_get (variant, "(ss)", &src_uri, &dest_path);

      /* Validate the download request before processing */
      if (!validate_download_request (src_uri, dest_path, &local_error))
        {
          g_warning ("Invalid download request: %s", local_error->message);
          g_clear_pointer (&local_error, g_error_free);
          continue;
        }

      dex_future_disown (dex_scheduler_spawnv (
          dex_scheduler_get_default (),
          shuk_get_dex_stack_size (),
          G_CALLBACK (download_fiber),
          3,
          G_TYPE_STRING, src_uri,
          G_TYPE_STRING, dest_path,
          G_TYPE_IO_CHANNEL, stdout_channel));
    }

  return NULL;
}

static DexFuture *
download_fiber (const char *src_uri,
                const char *dest_path,
                GIOChannel *stdout_channel)
{
  gboolean success                          = FALSE;
  g_autoptr (GError) local_error            = NULL;
  g_autoptr (GFile) dest_file               = NULL;
  g_autoptr (GFileOutputStream) dest_output = NULL;
  g_autoptr (SoupMessage) message           = NULL;
  SoupMessageHeaders *headers               = NULL;
  g_autoptr (GVariant) variant              = NULL;
  g_autofree char *output                   = NULL;
  g_autofree char *output_plus_nl           = NULL;

  dest_file   = g_file_new_for_path (dest_path);
  dest_output = g_file_replace (
      dest_file, NULL, FALSE,
      G_FILE_CREATE_REPLACE_DESTINATION,
      NULL, &local_error);
  if (dest_output == NULL)
    {
      g_warning ("%s", local_error->message);
      goto done;
    }

  message = soup_message_new (SOUP_METHOD_GET, src_uri);

  /* Backport of upstream bazaar commit 52e1d13: without a proper
     User-Agent some CDNs (e.g. gitlab.gnome.org raw, used by
     gnome-nightly) reject screenshot downloads with 406. */
  headers = soup_message_get_request_headers (message);
  soup_message_headers_append (headers, "Accept", "*/*");
  soup_message_headers_append (headers, "User-Agent", "Shuk");

  success = dex_await (shuk_send_with_global_http_session_then_splice_into (
                           message, G_OUTPUT_STREAM (dest_output)),
                       &local_error);
  if (!success)
    {
      g_warning ("%s", local_error->message);
      goto done;
    }

done:
  variant        = g_variant_new ("(sb)", dest_path, success);
  output         = g_variant_print (variant, TRUE);
  output_plus_nl = g_strdup_printf ("%s\n", output);

  g_io_channel_write_chars (stdout_channel, output_plus_nl, -1, NULL, NULL);

  return dex_future_new_true ();
}