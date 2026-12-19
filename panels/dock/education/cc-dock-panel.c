/* cc-dock-panel.c (Édition Arrera Éducation)
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "cc-dock-panel.h"
#include "cc-dock-common.h"
#include "cc-dock-extensions.h"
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

static const gchar * const position_values[] = {
  "bottom",
  "top",
  "left",
  "right",
};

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

  active = cc_dock_extension_is_enabled (self->shell_settings, GPASTE_UUID);

  self->updating_gpaste_row = TRUE;
  if (adw_switch_row_get_active (self->gpaste_row) != active)
    adw_switch_row_set_active (self->gpaste_row, active);
  self->updating_gpaste_row = FALSE;
}

static void
on_gpaste_row_active_changed (CcDockPanel *self)
{
  if (self->updating_gpaste_row || !self->gpaste_row || !self->shell_settings)
    return;

  cc_dock_extensions_set_gpaste (self->shell_settings,
                                 adw_switch_row_get_active (self->gpaste_row));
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

  self->shell_settings = cc_dock_load_settings_safely ("org.gnome.shell", NULL);
  self->desktop_settings = cc_dock_load_settings_safely ("org.gnome.shell.extensions.arrera-desktop", desktop_ext_dirs);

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
                                          cc_dock_theme_get_mapping,
                                          cc_dock_theme_set_mapping,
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

  cc_dock_extensions_ensure (self->shell_settings);

  if (self->shell_settings)
    {
      g_signal_connect_object (self->shell_settings, "changed::enabled-extensions", G_CALLBACK (sync_gpaste_row), self, G_CONNECT_SWAPPED);
      g_signal_connect_object (self->shell_settings, "changed::disabled-extensions", G_CALLBACK (sync_gpaste_row), self, G_CONNECT_SWAPPED);
    }

  sync_position_row (self);
  sync_gpaste_row (self);
}
