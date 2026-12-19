/* cc-dock-common.c
 *
 * Réglages communs aux deux éditions du panneau Arrera Desktop.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "cc-dock-common.h"

GSettings *
cc_dock_load_settings_safely (const gchar *schema_id, const gchar * const *fallback_dirs)
{
  GSettingsSchemaSource *source = g_settings_schema_source_get_default ();
  g_autoptr(GSettingsSchema) schema = NULL;

  if (source)
    schema = g_settings_schema_source_lookup (source, schema_id, TRUE);

  /* Recherche dans ~/.local/share/glib-2.0/schemas */
  if (!schema)
    {
      const gchar *data_dir = g_get_user_data_dir ();
      g_autofree gchar *user_schemas = g_build_filename (data_dir, "glib-2.0", "schemas", NULL);
      if (g_file_test (user_schemas, G_FILE_TEST_IS_DIR))
        {
          g_autoptr(GSettingsSchemaSource) ext_source =
            g_settings_schema_source_new_from_directory (user_schemas, source, FALSE, NULL);
          if (ext_source)
            schema = g_settings_schema_source_lookup (ext_source, schema_id, TRUE);
        }
    }

  /* Recherche dans les dossiers d'extensions utilisateur et système */
  if (!schema && fallback_dirs)
    {
      const gchar *data_dir = g_get_user_data_dir ();
      for (guint i = 0; fallback_dirs[i] && !schema; i++)
        {
          g_autofree gchar *u_dir = g_build_filename (data_dir, "gnome-shell", "extensions", fallback_dirs[i], "schemas", NULL);
          if (g_file_test (u_dir, G_FILE_TEST_IS_DIR))
            {
              g_autoptr(GSettingsSchemaSource) ext_source =
                g_settings_schema_source_new_from_directory (u_dir, source, FALSE, NULL);
              if (ext_source)
                schema = g_settings_schema_source_lookup (ext_source, schema_id, TRUE);
            }

          if (!schema)
            {
              g_autofree gchar *s_dir = g_build_filename ("/usr/share/gnome-shell/extensions", fallback_dirs[i], "schemas", NULL);
              if (g_file_test (s_dir, G_FILE_TEST_IS_DIR))
                {
                  g_autoptr(GSettingsSchemaSource) ext_source =
                    g_settings_schema_source_new_from_directory (s_dir, source, FALSE, NULL);
                  if (ext_source)
                    schema = g_settings_schema_source_lookup (ext_source, schema_id, TRUE);
                }
            }
        }
    }

  if (schema)
    return g_settings_new_full (schema, NULL, NULL);

  return NULL;
}

gboolean
cc_dock_theme_get_mapping (GValue   *value,
                           GVariant *variant,
                           gpointer  user_data)
{
  const gchar *str = g_variant_get_string (variant, NULL);
  guint index = 0; /* default material-expressive */

  if (g_strcmp0 (str, "material-expressive") == 0)
    index = 0;
  else if (g_strcmp0 (str, "vanilla-gnome") == 0)
    index = 1;
  else if (g_strcmp0 (str, "black") == 0)
    index = 2;
  else if (g_strcmp0 (str, "white") == 0)
    index = 3;

  g_value_set_uint (value, index);
  return TRUE;
}

GVariant *
cc_dock_theme_set_mapping (const GValue       *value,
                           const GVariantType *expected_type,
                           gpointer            user_data)
{
  guint index = g_value_get_uint (value);
  const gchar *str = "material-expressive";

  switch (index)
    {
    case 0:
      str = "material-expressive";
      break;
    case 1:
      str = "vanilla-gnome";
      break;
    case 2:
      str = "black";
      break;
    case 3:
      str = "white";
      break;
    default:
      break;
    }

  return g_variant_new_string (str);
}
