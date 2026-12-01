/* cc-dock-panel.c
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "cc-dock-panel.h"
#include "cc-dock-resources.h"
#include <adwaita.h>
#include <glib/gi18n.h>

typedef enum
{
  FLAVOR_UNKNOWN = 0,
  FLAVOR_DEFAULT,
  FLAVOR_WINDOWS,
  FLAVOR_NEXTSTEP
} FlavorId;

struct _CcDockPanel
{
  CcPanel             parent_instance;

  GSettings          *shell_settings;
  GSettings          *desktop_settings;

  FlavorId            current_flavor;
  FlavorId            position_model_flavor;
  gboolean            updating_position_row;
  gboolean            updating_gpaste_row;

  AdwToastOverlay    *toast_overlay;
  AdwPreferencesPage *preferences_page;

  GtkWidget          *card_default;
  GtkWidget          *card_windows;
  GtkWidget          *card_nextstep;

  AdwSwitchRow       *autohide_row;
  AdwComboRow        *icon_size_row;
  AdwComboRow        *position_row;
  AdwComboRow        *dock_theme_row;

  AdwComboRow        *topbar_theme_row;
  AdwComboRow        *app_menu_mode_row;
  AdwSwitchRow       *desktop_icons_row;
  AdwSwitchRow       *disable_overview_row;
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

/* Configuration des extensions GNOME Shell requises par Arrera Blue
 * (Forge et Desktop Icone sont gérées par arrera-desktop via enable-forge / enable-desktop-icons)
 */
static const ExtensionConfig flavor_default_extensions[] = {
  { "arrera-desktop@linux.arrera-software.fr", TRUE },
  { "arrera-desktop", TRUE },
  { "GPaste@gnome-shell-extensions.gnome.org", TRUE },
  { "gpaste@gnome-shell-extensions.gnome.org", TRUE },
  { "appindicatorsupport@rgcjonas.gmail.com", TRUE },
  { "nightthemeswitcher@romainvigier.fr", TRUE },
  { "background-logo@fedorahosted.org", TRUE },
  { "org.gnome.shell.extensions.spot", FALSE },
  { "dash-to-dock@micxgx.gmail.com", FALSE },
  { "restartto@tiagoporsch.github.io", FALSE },
  { "apps-menu@gnome-shell-extensions.gcampax.github.com", FALSE },
  { "gsconnect@andyholmes.github.io", FALSE },
  { "launch-new-instance@gnome-shell-extensions.gcampax.github.com", FALSE },
  { "places-menu@gnome-shell-extensions.gcampax.github.com", FALSE },
  { "window-list@gnome-shell-extensions.gcampax.github.com", FALSE },
  /* Anciennes extensions désactivées proprement */
  { "dock@linux.arrera-software.fr", FALSE },
  { "top-bar@linux.arrera-software.fr", FALSE },
  { "app-menu@linux.arrera-software.fr", FALSE },
  { "arrera-dock", FALSE },
};

static void
set_bool_if_valid (GSettings *settings, const gchar *key, gboolean val)
{
  GSettingsSchema *schema = NULL;

  if (!settings)
    return;

  g_object_get (settings, "settings-schema", &schema, NULL);
  if (schema)
    {
      if (g_settings_schema_has_key (schema, key))
        g_settings_set_boolean (settings, key, val);
      g_settings_schema_unref (schema);
    }
}

static void
set_string_if_valid (GSettings *settings, const gchar *key, const gchar *val)
{
  GSettingsSchema *schema = NULL;

  if (!settings)
    return;

  g_object_get (settings, "settings-schema", &schema, NULL);
  if (schema)
    {
      if (g_settings_schema_has_key (schema, key))
        g_settings_set_string (settings, key, val);
      g_settings_schema_unref (schema);
    }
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

/* Réinitialise proprement les extensions GNOME Shell pour appliquer la nouvelle disposition */
static void
reload_extensions_async (void)
{
  g_autofree gchar *cmd = g_strdup (
    "/usr/bin/bash -c '"
    "gnome-extensions disable dock@linux.arrera-software.fr 2>/dev/null || true; "
    "gnome-extensions disable top-bar@linux.arrera-software.fr 2>/dev/null || true; "
    "gnome-extensions disable app-menu@linux.arrera-software.fr 2>/dev/null || true; "
    "gnome-extensions disable appindicatorsupport@rgcjonas.gmail.com 2>/dev/null || true; "
    "gnome-extensions disable GPaste@gnome-shell-extensions.gnome.org 2>/dev/null || true; "
    "gnome-extensions disable gpaste@gnome-shell-extensions.gnome.org 2>/dev/null || true; "
    "sleep 0.25; "
    "gnome-extensions enable arrera-desktop@linux.arrera-software.fr 2>/dev/null || true; "
    "gnome-extensions enable arrera-desktop 2>/dev/null || true; "
    "sleep 0.25; "
    "systemctl --user start org.gnome.GPaste.service 2>/dev/null || true; "
    "gnome-extensions enable appindicatorsupport@rgcjonas.gmail.com 2>/dev/null || true; "
    "gnome-extensions enable GPaste@gnome-shell-extensions.gnome.org 2>/dev/null || true; "
    "gnome-extensions enable gpaste@gnome-shell-extensions.gnome.org 2>/dev/null || true;'"
  );
  g_spawn_command_line_async (cmd, NULL);
}

/* Saveur 1 : Default (synchronisé avec saveur/default_saveur.txt) */
static void
apply_default_settings (CcDockPanel *self)
{
  if (!self->desktop_settings)
    return;

  /* [general] */
  set_string_if_valid (self->desktop_settings, "theme-mode", "material-expressive");
  set_string_if_valid (self->desktop_settings, "logo-color", "colored");
  set_bool_if_valid (self->desktop_settings, "launch-custom-app", FALSE);
  set_string_if_valid (self->desktop_settings, "custom-app-id", "");

  /* [top-bar] */
  set_string_if_valid (self->desktop_settings, "topbar-theme", "vanilla");
  set_string_if_valid (self->desktop_settings, "invisible-elements-color", "auto");
  set_bool_if_valid (self->desktop_settings, "hide-top-bar", FALSE);
  set_bool_if_valid (self->desktop_settings, "keep-activities-button", FALSE);

  /* [dock] */
  set_string_if_valid (self->desktop_settings, "position", "bottom");
  set_bool_if_valid (self->desktop_settings, "autohide", FALSE);
  set_bool_if_valid (self->desktop_settings, "extend-on-maximize", TRUE);
  set_bool_if_valid (self->desktop_settings, "always-bar-mode", FALSE);
  set_string_if_valid (self->desktop_settings, "bar-icons-alignment", "center");
  set_string_if_valid (self->desktop_settings, "icon-size", "medium");
  set_bool_if_valid (self->desktop_settings, "island-mode", FALSE);
  set_string_if_valid (self->desktop_settings, "vertical-alignment", "center");
  set_bool_if_valid (self->desktop_settings, "show-activities-button", FALSE);
  set_bool_if_valid (self->desktop_settings, "show-date-menu", FALSE);
  set_bool_if_valid (self->desktop_settings, "show-quick-settings", FALSE);
  set_string_if_valid (self->desktop_settings, "clock-position", "bottom");
  set_string_if_valid (self->desktop_settings, "date-format", "default");
  set_bool_if_valid (self->desktop_settings, "disable-overview-at-startup", FALSE);

  /* [app-launcher] */
  set_string_if_valid (self->desktop_settings, "app-menu-mode", "normal");
  set_bool_if_valid (self->desktop_settings, "super-key-opens-launcher", TRUE);

  /* [arrera-spot] */
  set_bool_if_valid (self->desktop_settings, "enable-arrera-spot", TRUE);

  /* [gestures] */
  set_bool_if_valid (self->desktop_settings, "enable-shake-to-screenshot", FALSE);
  set_bool_if_valid (self->desktop_settings, "enable-forge", TRUE);
  set_bool_if_valid (self->desktop_settings, "enable-desktop-icons", FALSE);
}

/* Saveur 2 : Windows (synchronisé avec saveur/windows_saveur.txt) */
static void
apply_windows_settings (CcDockPanel *self)
{
  if (!self->desktop_settings)
    return;

  /* [general] */
  set_string_if_valid (self->desktop_settings, "theme-mode", "material-expressive");
  set_string_if_valid (self->desktop_settings, "logo-color", "colored");
  set_bool_if_valid (self->desktop_settings, "launch-custom-app", FALSE);
  set_string_if_valid (self->desktop_settings, "custom-app-id", "");

  /* [top-bar] */
  set_string_if_valid (self->desktop_settings, "topbar-theme", "vanilla");
  set_string_if_valid (self->desktop_settings, "invisible-elements-color", "auto");
  set_bool_if_valid (self->desktop_settings, "hide-top-bar", TRUE);
  set_bool_if_valid (self->desktop_settings, "keep-activities-button", FALSE);

  /* [dock] */
  set_string_if_valid (self->desktop_settings, "position", "bottom");
  set_bool_if_valid (self->desktop_settings, "autohide", FALSE);
  set_bool_if_valid (self->desktop_settings, "extend-on-maximize", FALSE);
  set_bool_if_valid (self->desktop_settings, "always-bar-mode", TRUE);
  set_string_if_valid (self->desktop_settings, "bar-icons-alignment", "left");
  set_string_if_valid (self->desktop_settings, "icon-size", "small");
  set_bool_if_valid (self->desktop_settings, "island-mode", FALSE);
  set_string_if_valid (self->desktop_settings, "vertical-alignment", "center");
  set_bool_if_valid (self->desktop_settings, "show-activities-button", FALSE);
  set_bool_if_valid (self->desktop_settings, "show-date-menu", TRUE);
  set_bool_if_valid (self->desktop_settings, "show-quick-settings", TRUE);
  set_string_if_valid (self->desktop_settings, "clock-position", "bottom");
  set_string_if_valid (self->desktop_settings, "date-format", "default");
  set_bool_if_valid (self->desktop_settings, "disable-overview-at-startup", TRUE);

  /* [app-launcher] */
  set_string_if_valid (self->desktop_settings, "app-menu-mode", "windows");
  set_bool_if_valid (self->desktop_settings, "super-key-opens-launcher", TRUE);

  /* [arrera-spot] */
  set_bool_if_valid (self->desktop_settings, "enable-arrera-spot", FALSE);

  /* [gestures] */
  set_bool_if_valid (self->desktop_settings, "enable-shake-to-screenshot", FALSE);
  set_bool_if_valid (self->desktop_settings, "enable-forge", TRUE);
  set_bool_if_valid (self->desktop_settings, "enable-desktop-icons", TRUE);
}

/* Saveur 3 : NeXTStep (synchronisé avec saveur/nextstep_saveur.txt) */
static void
apply_nextstep_settings (CcDockPanel *self)
{
  if (!self->desktop_settings)
    return;

  /* [general] */
  set_string_if_valid (self->desktop_settings, "theme-mode", "material-expressive");
  set_string_if_valid (self->desktop_settings, "logo-color", "colored");
  set_bool_if_valid (self->desktop_settings, "launch-custom-app", FALSE);
  set_string_if_valid (self->desktop_settings, "custom-app-id", "");

  /* [top-bar] */
  set_string_if_valid (self->desktop_settings, "topbar-theme", "vanilla");
  set_string_if_valid (self->desktop_settings, "invisible-elements-color", "auto");
  set_bool_if_valid (self->desktop_settings, "hide-top-bar", TRUE);
  set_bool_if_valid (self->desktop_settings, "keep-activities-button", FALSE);

  /* [dock] */
  set_string_if_valid (self->desktop_settings, "position", "right");
  set_bool_if_valid (self->desktop_settings, "autohide", FALSE);
  set_bool_if_valid (self->desktop_settings, "extend-on-maximize", FALSE);
  set_bool_if_valid (self->desktop_settings, "always-bar-mode", TRUE);
  set_string_if_valid (self->desktop_settings, "bar-icons-alignment", "left");
  set_string_if_valid (self->desktop_settings, "icon-size", "medium");
  set_bool_if_valid (self->desktop_settings, "island-mode", TRUE);
  set_string_if_valid (self->desktop_settings, "vertical-alignment", "top");
  set_bool_if_valid (self->desktop_settings, "show-activities-button", TRUE);
  set_bool_if_valid (self->desktop_settings, "show-date-menu", TRUE);
  set_bool_if_valid (self->desktop_settings, "show-quick-settings", TRUE);
  set_string_if_valid (self->desktop_settings, "clock-position", "bottom");
  set_string_if_valid (self->desktop_settings, "date-format", "default");
  set_bool_if_valid (self->desktop_settings, "disable-overview-at-startup", FALSE);

  /* [app-launcher] */
  set_string_if_valid (self->desktop_settings, "app-menu-mode", "normal");
  set_bool_if_valid (self->desktop_settings, "super-key-opens-launcher", TRUE);

  /* [arrera-spot] */
  set_bool_if_valid (self->desktop_settings, "enable-arrera-spot", FALSE);

  /* [gestures] */
  set_bool_if_valid (self->desktop_settings, "enable-shake-to-screenshot", FALSE);
  set_bool_if_valid (self->desktop_settings, "enable-forge", TRUE);
  set_bool_if_valid (self->desktop_settings, "enable-desktop-icons", FALSE);
}

static void
load_custom_css (void)
{
  static gboolean loaded = FALSE;
  GtkCssProvider *provider;
  GdkDisplay *display;

  if (loaded)
    return;

  provider = gtk_css_provider_new ();
  gtk_css_provider_load_from_string (
    provider,
    ".flavor-card {\n"
    "  border-radius: 12px;\n"
    "  border: 2px solid transparent;\n"
    "  transition: border-color 200ms ease, box-shadow 200ms ease;\n"
    "}\n"
    ".flavor-card:hover:not(.flavor-selected) {\n"
    "  border-color: alpha(@accent_color, 0.35);\n"
    "}\n"
    ".flavor-card.flavor-selected {\n"
    "  border-color: @accent_color;\n"
    "  box-shadow: 0 0 0 1px @accent_color, 0 0 16px alpha(@accent_color, 0.45);\n"
    "}\n"
  );

  display = gdk_display_get_default ();
  if (display)
    gtk_style_context_add_provider_for_display (
      display,
      GTK_STYLE_PROVIDER (provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );

  g_object_unref (provider);
  loaded = TRUE;
}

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

static FlavorId
detect_current_flavor (CcDockPanel *self)
{
  gboolean island_mode = FALSE;
  gboolean hide_top_bar = FALSE;
  gboolean always_bar_mode = FALSE;

  if (self->desktop_settings)
    {
      GSettingsSchema *schema = NULL;
      g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
      if (schema)
        {
          if (g_settings_schema_has_key (schema, "island-mode"))
            island_mode = g_settings_get_boolean (self->desktop_settings, "island-mode");
          if (g_settings_schema_has_key (schema, "always-bar-mode"))
            always_bar_mode = g_settings_get_boolean (self->desktop_settings, "always-bar-mode");
          if (g_settings_schema_has_key (schema, "hide-top-bar"))
            hide_top_bar = g_settings_get_boolean (self->desktop_settings, "hide-top-bar");
          g_settings_schema_unref (schema);
        }
    }

  if (island_mode)
    return FLAVOR_NEXTSTEP;

  if (hide_top_bar || always_bar_mode)
    return FLAVOR_WINDOWS;

  return FLAVOR_DEFAULT;
}

static const gchar * const *
get_position_values_for_flavor (FlavorId flavor, gsize *out_count)
{
  static const gchar * const default_vals[] = { "bottom", "left", "right", NULL };
  static const gchar * const windows_vals[] = { "top", "bottom", "left", "right", NULL };
  static const gchar * const nextstep_vals[] = { "left", "right", NULL };

  switch (flavor)
    {
    case FLAVOR_WINDOWS:
      if (out_count)
        *out_count = 4;
      return windows_vals;
    case FLAVOR_NEXTSTEP:
      if (out_count)
        *out_count = 2;
      return nextstep_vals;
    case FLAVOR_DEFAULT:
    default:
      if (out_count)
        *out_count = 3;
      return default_vals;
    }
}

static void
update_position_row_for_flavor (CcDockPanel *self, FlavorId flavor)
{
  const gchar * const *values;
  gsize count = 0;
  g_autofree gchar *current_pos = NULL;
  guint target_index = 0;

  if (!self->position_row)
    return;

  self->updating_position_row = TRUE;

  values = get_position_values_for_flavor (flavor, &count);

  if (self->position_model_flavor != flavor)
    {
      GtkStringList *model = NULL;

      if (flavor == FLAVOR_WINDOWS)
        {
          const gchar *labels[] = {
            _("En haut"),
            _("En bas"),
            _("À gauche"),
            _("À droite"),
            NULL
          };
          model = gtk_string_list_new (labels);
        }
      else if (flavor == FLAVOR_NEXTSTEP)
        {
          const gchar *labels[] = {
            _("À gauche"),
            _("À droite"),
            NULL
          };
          model = gtk_string_list_new (labels);
        }
      else
        {
          const gchar *labels[] = {
            _("En bas"),
            _("À gauche"),
            _("À droite"),
            NULL
          };
          model = gtk_string_list_new (labels);
        }

      adw_combo_row_set_model (self->position_row, G_LIST_MODEL (model));
      g_object_unref (model);
      self->position_model_flavor = flavor;
    }

  if (self->desktop_settings)
    {
      GSettingsSchema *schema = NULL;
      g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
      if (schema)
        {
          if (g_settings_schema_has_key (schema, "position"))
            current_pos = g_settings_get_string (self->desktop_settings, "position");
          g_settings_schema_unref (schema);
        }
    }

  if (current_pos)
    {
      for (gsize i = 0; i < count; i++)
        {
          if (g_strcmp0 (current_pos, values[i]) == 0)
            {
              target_index = (guint) i;
              break;
            }
        }
    }

  if (adw_combo_row_get_selected (self->position_row) != target_index)
    adw_combo_row_set_selected (self->position_row, target_index);

  gtk_widget_set_sensitive (GTK_WIDGET (self->position_row), TRUE);
  adw_action_row_set_subtitle (ADW_ACTION_ROW (self->position_row), NULL);

  self->updating_position_row = FALSE;
}

static void
on_position_row_selected (CcDockPanel *self)
{
  const gchar * const *values;
  gsize count = 0;
  guint idx;
  GSettingsSchema *schema = NULL;

  if (self->updating_position_row || !self->desktop_settings || !self->position_row)
    return;

  idx = adw_combo_row_get_selected (self->position_row);
  values = get_position_values_for_flavor (self->position_model_flavor, &count);
  if (idx >= count)
    return;

  g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
  if (!schema)
    return;

  if (g_settings_schema_has_key (schema, "position"))
    {
      g_autoptr(GSettingsSchemaKey) key = g_settings_schema_get_key (schema, "position");
      g_autoptr(GVariant) variant = g_variant_ref_sink (g_variant_new_string (values[idx]));

      if (g_settings_schema_key_range_check (key, variant))
        {
          g_settings_set_string (self->desktop_settings, "position", values[idx]);
        }
      else
        {
          update_position_row_for_flavor (self, self->current_flavor);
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

static void
update_selected_flavor_highlight (CcDockPanel *self)
{
  FlavorId current;
  gboolean can_autohide;
  gboolean can_change_dock_theme;
  gboolean can_change_topbar_theme;

  struct {
    GtkWidget *widget;
    FlavorId   flavor;
  } cards[] = {
    { self->card_default,  FLAVOR_DEFAULT },
    { self->card_windows,  FLAVOR_WINDOWS },
    { self->card_nextstep, FLAVOR_NEXTSTEP },
  };

  g_assert (CC_IS_DOCK_PANEL (self));

  current = detect_current_flavor (self);
  self->current_flavor = current;

  for (gsize i = 0; i < G_N_ELEMENTS (cards); i++)
    {
      if (!cards[i].widget)
        continue;

      if (cards[i].flavor == current)
        gtk_widget_add_css_class (cards[i].widget, "flavor-selected");
      else
        gtk_widget_remove_css_class (cards[i].widget, "flavor-selected");
    }

  /* Masquage automatique : masqué sous NeXTStep */
  can_autohide = (current != FLAVOR_NEXTSTEP);
  if (self->autohide_row)
    gtk_widget_set_visible (GTK_WIDGET (self->autohide_row), can_autohide);

  /* Emplacement du dock : déverrouillé sur toutes les saveurs avec choix adaptés */
  update_position_row_for_flavor (self, current);

  /* Thème du dock : masqué sous NeXTStep */
  can_change_dock_theme = (current != FLAVOR_NEXTSTEP);
  if (self->dock_theme_row)
    gtk_widget_set_visible (GTK_WIDGET (self->dock_theme_row), can_change_dock_theme);

  /* Thème de la barre supérieure : masqué sous Windows et NeXTStep */
  can_change_topbar_theme = (current == FLAVOR_DEFAULT);
  if (self->topbar_theme_row)
    gtk_widget_set_visible (GTK_WIDGET (self->topbar_theme_row), can_change_topbar_theme);

  sync_gpaste_row (self);
}

static void
on_apply_flavor_default_clicked (CcDockPanel *self)
{
  g_assert (CC_IS_DOCK_PANEL (self));

  self->current_flavor = FLAVOR_DEFAULT;

  apply_extensions_config (self->shell_settings,
                           flavor_default_extensions,
                           G_N_ELEMENTS (flavor_default_extensions));
  apply_default_settings (self);
  reload_extensions_async ();
  update_selected_flavor_highlight (self);

  if (self->toast_overlay)
    {
      adw_toast_overlay_add_toast (self->toast_overlay,
                                   adw_toast_new (_("Saveur « Default » appliquée !")));
    }
}

static void
on_apply_flavor_windows_clicked (CcDockPanel *self)
{
  g_assert (CC_IS_DOCK_PANEL (self));

  self->current_flavor = FLAVOR_WINDOWS;

  apply_extensions_config (self->shell_settings,
                           flavor_default_extensions,
                           G_N_ELEMENTS (flavor_default_extensions));
  apply_windows_settings (self);
  reload_extensions_async ();
  update_selected_flavor_highlight (self);

  if (self->toast_overlay)
    {
      adw_toast_overlay_add_toast (self->toast_overlay,
                                   adw_toast_new (_("Saveur « Windows » appliquée !")));
    }
}

static void
on_apply_flavor_nextstep_clicked (CcDockPanel *self)
{
  g_assert (CC_IS_DOCK_PANEL (self));

  self->current_flavor = FLAVOR_NEXTSTEP;

  apply_extensions_config (self->shell_settings,
                           flavor_default_extensions,
                           G_N_ELEMENTS (flavor_default_extensions));
  apply_nextstep_settings (self);
  reload_extensions_async ();
  update_selected_flavor_highlight (self);

  if (self->toast_overlay)
    {
      adw_toast_overlay_add_toast (self->toast_overlay,
                                   adw_toast_new (_("Saveur « NeXTStep » appliquée !")));
    }
}

static gboolean
icon_size_get_mapping (GValue   *value,
                       GVariant *variant,
                       gpointer  user_data)
{
  const gchar *str = g_variant_get_string (variant, NULL);
  guint index = 1; /* medium par défaut */

  if (g_strcmp0 (str, "small") == 0)
    index = 0;
  else if (g_strcmp0 (str, "medium") == 0)
    index = 1;
  else if (g_strcmp0 (str, "large") == 0)
    index = 2;

  g_value_set_uint (value, index);
  return TRUE;
}

static GVariant *
icon_size_set_mapping (const GValue       *value,
                       const GVariantType *expected_type,
                       gpointer            user_data)
{
  guint index = g_value_get_uint (value);
  const gchar *str = "medium";

  switch (index)
    {
    case 0:
      str = "small";
      break;
    case 1:
      str = "medium";
      break;
    case 2:
      str = "large";
      break;
    default:
      break;
    }

  return g_variant_new_string (str);
}

static gboolean
app_menu_mode_get_mapping (GValue   *value,
                           GVariant *variant,
                           gpointer  user_data)
{
  const gchar *str = g_variant_get_string (variant, NULL);
  guint index = 0; /* normal par défaut */

  if (g_strcmp0 (str, "normal") == 0)
    index = 0;
  else if (g_strcmp0 (str, "windows") == 0)
    index = 1;
  else if (g_strcmp0 (str, "gnome") == 0)
    index = 2;

  g_value_set_uint (value, index);
  return TRUE;
}

static GVariant *
app_menu_mode_set_mapping (const GValue       *value,
                           const GVariantType *expected_type,
                           gpointer            user_data)
{
  guint index = g_value_get_uint (value);
  const gchar *str = "normal";

  switch (index)
    {
    case 0:
      str = "normal";
      break;
    case 1:
      str = "windows";
      break;
    case 2:
      str = "gnome";
      break;
    default:
      break;
    }

  return g_variant_new_string (str);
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

static gboolean
topbar_theme_get_mapping (GValue   *value,
                          GVariant *variant,
                          gpointer  user_data)
{
  const gchar *str = g_variant_get_string (variant, NULL);
  guint index = 0; /* default vanilla */

  if (g_strcmp0 (str, "vanilla") == 0)
    index = 0;
  else if (g_strcmp0 (str, "material-expressive") == 0)
    index = 1;
  else if (g_strcmp0 (str, "invisible") == 0)
    index = 2;
  else if (g_strcmp0 (str, "tinted-dark") == 0)
    index = 3;
  else if (g_strcmp0 (str, "tinted-light") == 0)
    index = 4;

  g_value_set_uint (value, index);
  return TRUE;
}

static GVariant *
topbar_theme_set_mapping (const GValue       *value,
                          const GVariantType *expected_type,
                          gpointer            user_data)
{
  guint index = g_value_get_uint (value);
  const gchar *str = "vanilla";

  switch (index)
    {
    case 0:
      str = "vanilla";
      break;
    case 1:
      str = "material-expressive";
      break;
    case 2:
      str = "invisible";
      break;
    case 3:
      str = "tinted-dark";
      break;
    case 4:
      str = "tinted-light";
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

  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, card_default);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, card_windows);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, card_nextstep);

  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, autohide_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, icon_size_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, position_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, dock_theme_row);

  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, topbar_theme_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, app_menu_mode_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, desktop_icons_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, disable_overview_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, spot_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, gpaste_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, forge_row);
  gtk_widget_class_bind_template_child (widget_class, CcDockPanel, shake_screenshot_row);

  gtk_widget_class_bind_template_callback (widget_class, on_apply_flavor_default_clicked);
  gtk_widget_class_bind_template_callback (widget_class, on_apply_flavor_windows_clicked);
  gtk_widget_class_bind_template_callback (widget_class, on_apply_flavor_nextstep_clicked);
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

  load_custom_css ();

  self->shell_settings = load_settings_safely ("org.gnome.shell", NULL);
  self->desktop_settings = load_settings_safely ("org.gnome.shell.extensions.arrera-desktop", desktop_ext_dirs);

  if (self->desktop_settings)
    {
      GSettingsSchema *schema = NULL;
      g_object_get (self->desktop_settings, "settings-schema", &schema, NULL);
      if (schema)
        {
          if (g_settings_schema_has_key (schema, "autohide"))
            g_settings_bind (self->desktop_settings, "autohide",
                             self->autohide_row, "active",
                             G_SETTINGS_BIND_DEFAULT | G_SETTINGS_BIND_NO_SENSITIVITY);

          if (g_settings_schema_has_key (schema, "icon-size"))
            g_settings_bind_with_mapping (self->desktop_settings, "icon-size",
                                          self->icon_size_row, "selected",
                                          G_SETTINGS_BIND_DEFAULT,
                                          icon_size_get_mapping,
                                          icon_size_set_mapping,
                                          NULL, NULL);

          if (self->position_row)
            g_signal_connect_swapped (self->position_row, "notify::selected",
                                      G_CALLBACK (on_position_row_selected), self);

          if (g_settings_schema_has_key (schema, "theme-mode"))
            g_settings_bind_with_mapping (self->desktop_settings, "theme-mode",
                                          self->dock_theme_row, "selected",
                                          G_SETTINGS_BIND_DEFAULT | G_SETTINGS_BIND_NO_SENSITIVITY,
                                          dock_theme_get_mapping,
                                          dock_theme_set_mapping,
                                          NULL, NULL);

          if (g_settings_schema_has_key (schema, "topbar-theme"))
            g_settings_bind_with_mapping (self->desktop_settings, "topbar-theme",
                                          self->topbar_theme_row, "selected",
                                          G_SETTINGS_BIND_DEFAULT | G_SETTINGS_BIND_NO_SENSITIVITY,
                                          topbar_theme_get_mapping,
                                          topbar_theme_set_mapping,
                                          NULL, NULL);

          if (g_settings_schema_has_key (schema, "app-menu-mode"))
            g_settings_bind_with_mapping (self->desktop_settings, "app-menu-mode",
                                          self->app_menu_mode_row, "selected",
                                          G_SETTINGS_BIND_DEFAULT,
                                          app_menu_mode_get_mapping,
                                          app_menu_mode_set_mapping,
                                          NULL, NULL);

          if (self->desktop_icons_row && g_settings_schema_has_key (schema, "enable-desktop-icons"))
            g_settings_bind (self->desktop_settings, "enable-desktop-icons",
                             self->desktop_icons_row, "active",
                             G_SETTINGS_BIND_DEFAULT);

          if (self->disable_overview_row && g_settings_schema_has_key (schema, "disable-overview-at-startup"))
            g_settings_bind (self->desktop_settings, "disable-overview-at-startup",
                             self->disable_overview_row, "active",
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
    }

  if (self->gpaste_row)
    g_signal_connect_swapped (self->gpaste_row, "notify::active",
                              G_CALLBACK (on_gpaste_row_active_changed), self);

  update_selected_flavor_highlight (self);

  if (self->shell_settings)
    {
      gboolean need_apply = FALSE;
      for (gsize i = 0; i < G_N_ELEMENTS (flavor_default_extensions); i++)
        {
          if (g_strcmp0 (flavor_default_extensions[i].uuid, "GPaste@gnome-shell-extensions.gnome.org") == 0 ||
              g_strcmp0 (flavor_default_extensions[i].uuid, "gpaste@gnome-shell-extensions.gnome.org") == 0)
            continue;

          if (flavor_default_extensions[i].enable &&
              !is_extension_enabled (self->shell_settings, flavor_default_extensions[i].uuid))
            {
              need_apply = TRUE;
              break;
            }
        }

      if (need_apply)
        {
          apply_extensions_config (self->shell_settings,
                                   flavor_default_extensions,
                                   G_N_ELEMENTS (flavor_default_extensions));
        }
    }

  if (self->desktop_settings)
    g_signal_connect_swapped (self->desktop_settings, "changed", G_CALLBACK (update_selected_flavor_highlight), self);
  if (self->shell_settings)
    g_signal_connect_swapped (self->shell_settings, "changed::enabled-extensions", G_CALLBACK (update_selected_flavor_highlight), self);
}
