/* cc-dock-panel.c (Édition Arrera Éducation)
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "cc-dock-panel.h"
#include "cc-dock-resources.h"
#include <adwaita.h>
#include <glib/gi18n.h>

struct _CcDockPanel
{
  CcPanel             parent_instance;

  GSettings          *shell_settings;
  GSettings          *desktop_settings;

  gboolean            updating_position_row;
  gboolean            updating_gpaste_row;

  AdwToastOverlay    *toast_overlay;
  AdwPreferencesPage *preferences_page;

  AdwComboRow        *dock_theme_row;
  AdwComboRow        *position_row;
  AdwSwitchRow       *desktop_icons_row;

  AdwSwitchRow       *spot_row;
  AdwSwitchRow       *gpaste_row;
  AdwSwitchRow       *forge_row;
  AdwSwitchRow       *shake_screenshot_row;
};

CC_PANEL_REGISTER (CcDockPanel, cc_dock_panel)

typedef struct
{
  const gchar *uuid;
  gboolean     enable;
} ExtensionConfig;

static const gchar * const position_values[] = {
  "bottom",
  "top",
  "left",
  "right",
};

static gboolean
is_extension_enabled (GSettings *shell_settings, const gchar *uuid)
{
  g_auto(GStrv) enabled = NULL;

  if (!shell_settings)
    return FALSE;

  enabled = g_settings_get_strv (shell_settings, "enabled-extensions");
  if (!enabled)
    return FALSE;

  for (guint i = 0; enabled[i]; i++)
    {
      if (g_strcmp0 (enabled[i], uuid) == 0)
        return TRUE;
    }

  return FALSE;
}

static void
apply_extensions_config (GSettings *shell_settings, const ExtensionConfig *configs, gsize n_configs)
{
  g_auto(GStrv) enabled_list = NULL;
  g_auto(GStrv) disabled_list = NULL;
  GHashTable *enabled_map;
  GHashTable *disabled_map;
  GPtrArray *new_enabled;
  GPtrArray *new_disabled;
  GHashTableIter iter;
  gpointer key;

  if (!shell_settings)
    return;

  enabled_map = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  disabled_map = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);

  enabled_list = g_settings_get_strv (shell_settings, "enabled-extensions");
  disabled_list = g_settings_get_strv (shell_settings, "disabled-extensions");

  for (guint i = 0; enabled_list && enabled_list[i]; i++)
    g_hash_table_add (enabled_map, g_strdup (enabled_list[i]));

  for (guint i = 0; disabled_list && disabled_list[i]; i++)
    g_hash_table_add (disabled_map, g_strdup (disabled_list[i]));

  for (gsize i = 0; i < n_configs; i++)
    {
      const gchar *uuid = configs[i].uuid;
      if (configs[i].enable)
        {
          g_hash_table_add (enabled_map, g_strdup (uuid));
          g_hash_table_remove (disabled_map, (gpointer) uuid);
        }
      else
        {
          g_hash_table_remove (enabled_map, (gpointer) uuid);
          g_hash_table_add (disabled_map, g_strdup (uuid));
        }
    }

  new_enabled = g_ptr_array_new_with_free_func (g_free);
  new_disabled = g_ptr_array_new_with_free_func (g_free);

  g_hash_table_iter_init (&iter, enabled_map);
  while (g_hash_table_iter_next (&iter, &key, NULL))
    g_ptr_array_add (new_enabled, g_strdup ((const gchar *) key));
  g_ptr_array_add (new_enabled, NULL);

  g_hash_table_iter_init (&iter, disabled_map);
  while (g_hash_table_iter_next (&iter, &key, NULL))
    g_ptr_array_add (new_disabled, g_strdup ((const gchar *) key));
  g_ptr_array_add (new_disabled, NULL);

  g_settings_set_strv (shell_settings, "enabled-extensions", (const gchar * const *) new_enabled->pdata);
  g_settings_set_strv (shell_settings, "disabled-extensions", (const gchar * const *) new_disabled->pdata);

  g_hash_table_destroy (enabled_map);
  g_hash_table_destroy (disabled_map);
  g_ptr_array_free (new_enabled, TRUE);
  g_ptr_array_free (new_disabled, TRUE);
}

static void
sync_position_row (CcDockPanel *self)
{
  g_autofree gchar *current_pos = NULL;
  guint target_index = 0; /* En bas par défaut */

  if (!self->position_row || !self->desktop_settings)
    return;

  GSettingsSchema *schema = NULL;
  g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
  if (schema)
    {
      if (g_settings_schema_has_key (schema, "position"))
        current_pos = g_settings_get_string (self->desktop_settings, "position");
      g_settings_schema_unref (schema);
    }

  if (current_pos)
    {
      for (gsize i = 0; i < G_N_ELEMENTS (position_values); i++)
        {
          if (g_strcmp0 (current_pos, position_values[i]) == 0)
            {
              target_index = (guint) i;
              break;
            }
        }
    }

  self->updating_position_row = TRUE;
  if (adw_combo_row_get_selected (self->position_row) != target_index)
    adw_combo_row_set_selected (self->position_row, target_index);
  self->updating_position_row = FALSE;
}

static void
on_position_row_selected (CcDockPanel *self)
{
  guint idx;
  GSettingsSchema *schema = NULL;

  if (self->updating_position_row || !self->desktop_settings || !self->position_row)
    return;

  idx = adw_combo_row_get_selected (self->position_row);
  if (idx >= G_N_ELEMENTS (position_values))
    return;

  g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
  if (!schema)
    return;

  if (g_settings_schema_has_key (schema, "position"))
    {
      g_autoptr(GSettingsSchemaKey) key = g_settings_schema_get_key (schema, "position");
      g_autoptr(GVariant) variant = g_variant_ref_sink (g_variant_new_string (position_values[idx]));

      if (g_settings_schema_key_range_check (key, variant))
        {
          g_settings_set_string (self->desktop_settings, "position", position_values[idx]);
        }
      else
        {
          sync_position_row (self);
          if (self->toast_overlay)
            {
              adw_toast_overlay_add_toast (
                self->toast_overlay,
                adw_toast_new (_("Cette position n'est pas encore supportée par le schéma arrera-desktop."))
              );
            }
        }
    }

  g_settings_schema_unref (schema);
}

static void
sync_gpaste_row (CcDockPanel *self)
{
  gboolean active;

  if (!self->gpaste_row || !self->shell_settings)
    return;

  active = is_extension_enabled (self->shell_settings, "GPaste@gnome-shell-extensions.gnome.org") ||
           is_extension_enabled (self->shell_settings, "gpaste@gnome-shell-extensions.gnome.org");

  self->updating_gpaste_row = TRUE;
  if (adw_switch_row_get_active (self->gpaste_row) != active)
    adw_switch_row_set_active (self->gpaste_row, active);
  self->updating_gpaste_row = FALSE;
}

static void
on_gpaste_row_active_changed (CcDockPanel *self)
{
  gboolean active;

  if (self->updating_gpaste_row || !self->gpaste_row || !self->shell_settings)
    return;

  active = adw_switch_row_get_active (self->gpaste_row);

  const ExtensionConfig gpaste_configs[] = {
    { "GPaste@gnome-shell-extensions.gnome.org", active },
    { "gpaste@gnome-shell-extensions.gnome.org", active },
  };
  apply_extensions_config (self->shell_settings, gpaste_configs, G_N_ELEMENTS (gpaste_configs));

  if (active)
    {
      g_spawn_command_line_async (
        "/usr/bin/bash -c '"
        "systemctl --user start org.gnome.GPaste.service 2>/dev/null || true; "
        "gnome-extensions enable GPaste@gnome-shell-extensions.gnome.org 2>/dev/null || true; "
        "gnome-extensions enable gpaste@gnome-shell-extensions.gnome.org 2>/dev/null || true;'",
        NULL
      );
    }
  else
    {
      g_spawn_command_line_async (
        "/usr/bin/bash -c '"
        "gnome-extensions disable GPaste@gnome-shell-extensions.gnome.org 2>/dev/null || true; "
        "gnome-extensions disable gpaste@gnome-shell-extensions.gnome.org 2>/dev/null || true;'",
        NULL
      );
    }
}

static gboolean
dock_theme_get_mapping (GValue   *value,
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

static GVariant *
dock_theme_set_mapping (const GValue       *value,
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

static void
cc_dock_panel_finalize (GObject *object)
{
  CcDockPanel *self = CC_DOCK_PANEL (object);

  g_clear_object (&self->shell_settings);
  g_clear_object (&self->desktop_settings);

  G_OBJECT_CLASS (cc_dock_panel_parent_class)->finalize (object);
}

static void
cc_dock_panel_class_init (CcDockPanelClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->finalize = cc_dock_panel_finalize;

  gtk_widget_class_set_template_from_resource (widget_class, "/org/gnome/control-center/dock/cc-dock-panel.ui");

  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, toast_overlay);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, preferences_page);

  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, dock_theme_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, position_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, desktop_icons_row);

  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, spot_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, gpaste_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, forge_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, shake_screenshot_row);
}

static GSettings *
load_settings_safely (const gchar *schema_id, const gchar * const *fallback_dirs)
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

static void
cc_dock_panel_init (CcDockPanel *self)
{
  static const gchar * const desktop_ext_dirs[] = {
    "arrera-desktop@linux.arrera-software.fr",
    "arrera-desktop",
    NULL
  };

  g_resources_register (cc_dock_get_resource ());
  gtk_widget_init_template (GTK_WIDGET (self));

  self->shell_settings = load_settings_safely ("org.gnome.shell", NULL);
  self->desktop_settings = load_settings_safely ("org.gnome.shell.extensions.arrera-desktop", desktop_ext_dirs);

  if (self->desktop_settings)
    {
      GSettingsSchema *schema = NULL;
      g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
      if (schema)
        {
          if (g_settings_schema_has_key (schema, "theme-mode"))
            g_settings_bind_with_mapping (self->desktop_settings, "theme-mode",
                                          self->dock_theme_row, "selected",
                                          G_SETTINGS_BIND_DEFAULT,
                                          dock_theme_get_mapping,
                                          dock_theme_set_mapping,
                                          NULL, NULL);

          if (self->desktop_icons_row && g_settings_schema_has_key (schema, "enable-desktop-icons"))
            g_settings_bind (self->desktop_settings, "enable-desktop-icons",
                             self->desktop_icons_row, "active",
                             G_SETTINGS_BIND_DEFAULT);

          if (self->spot_row && g_settings_schema_has_key (schema, "enable-arrera-spot"))
            g_settings_bind (self->desktop_settings, "enable-arrera-spot",
                             self->spot_row, "active",
                             G_SETTINGS_BIND_DEFAULT);

          if (self->forge_row && g_settings_schema_has_key (schema, "enable-forge"))
            g_settings_bind (self->desktop_settings, "enable-forge",
                             self->forge_row, "active",
                             G_SETTINGS_BIND_DEFAULT);

          if (self->shake_screenshot_row && g_settings_schema_has_key (schema, "enable-shake-to-screenshot"))
            g_settings_bind (self->desktop_settings, "enable-shake-to-screenshot",
                             self->shake_screenshot_row, "active",
                             G_SETTINGS_BIND_DEFAULT);

          g_settings_schema_unref (schema);
        }

      if (self->position_row)
        g_signal_connect_swapped (self->position_row, "notify::selected",
                                  G_CALLBACK (on_position_row_selected), self);

      g_signal_connect_swapped (self->desktop_settings, "changed::position",
                                G_CALLBACK (sync_position_row), self);
    }

  if (self->gpaste_row)
    g_signal_connect_swapped (self->gpaste_row, "notify::active",
                              G_CALLBACK (on_gpaste_row_active_changed), self);

  if (self->shell_settings)
    g_signal_connect_swapped (self->shell_settings, "changed::enabled-extensions",
                              G_CALLBACK (sync_gpaste_row), self);

  sync_position_row (self);
  sync_gpaste_row (self);
}
