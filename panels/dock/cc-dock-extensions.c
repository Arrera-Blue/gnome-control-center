/* cc-dock-extensions.c
 *
 * Gestion des extensions GNOME Shell d'Arrera Blue, commune aux deux éditions.
 * Seules les extensions Arrera sont modifiées : les autres appartiennent à l'utilisateur.
 *
 * Forge et Desktop Icone n'apparaissent pas ici : l'extension Arrera Desktop les gère
 * elle-même à partir des clés enable-forge et enable-desktop-icons.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "cc-dock-extensions.h"

#define RELOAD_DELAY_MS 250

/* Toujours actives : le bureau Arrera ne fonctionne pas correctement sans elles */
static const ExtensionConfig required_extensions[] = {
  { ARRERA_DESKTOP_UUID, TRUE },
  { APPINDICATOR_UUID, TRUE },
};

static const ExtensionConfig flavor_extensions[] = {
  { ARRERA_DESKTOP_UUID, TRUE },
  { APPINDICATOR_UUID, TRUE },
  { GPASTE_UUID, TRUE },
  /* Anciennes extensions Arrera, remplacées par arrera-desktop */
  { "dock@linux.arrera-software.fr", FALSE },
  { "top-bar@linux.arrera-software.fr", FALSE },
  { "app-menu@linux.arrera-software.fr", FALSE },
};

/* Extensions dont les icônes doivent être replacées après un changement de disposition */
static const gchar * const reloaded_extensions[] = {
  APPINDICATOR_UUID,
  GPASTE_UUID,
};

gboolean
cc_dock_extension_is_enabled (GSettings   *shell_settings,
                              const gchar *uuid)
{
  g_auto(GStrv) enabled = NULL;
  g_auto(GStrv) disabled = NULL;

  if (!shell_settings)
    return FALSE;

  enabled = g_settings_get_strv (shell_settings, "enabled-extensions");
  disabled = g_settings_get_strv (shell_settings, "disabled-extensions");

  /* disabled-extensions est prioritaire dans GNOME Shell */
  return g_strv_contains ((const gchar * const *) enabled, uuid) &&
         !g_strv_contains ((const gchar * const *) disabled, uuid);
}

/* Ajoute ou retire uuid d'une liste, en gardant l'ordre et sans écriture inutile */
static void
update_list (GSettings   *shell_settings,
             const gchar *key,
             const gchar *uuid,
             gboolean     present)
{
  g_auto(GStrv) current = g_settings_get_strv (shell_settings, key);
  g_auto(GStrv) updated = NULL;
  g_autoptr(GStrvBuilder) builder = NULL;

  if (g_strv_contains ((const gchar * const *) current, uuid) == present)
    return;

  builder = g_strv_builder_new ();
  for (guint i = 0; current[i]; i++)
    {
      if (g_strcmp0 (current[i], uuid) != 0)
        g_strv_builder_add (builder, current[i]);
    }
  if (present)
    g_strv_builder_add (builder, uuid);

  updated = g_strv_builder_end (builder);
  g_settings_set_strv (shell_settings, key, (const gchar * const *) updated);
}

void
cc_dock_extensions_apply (GSettings             *shell_settings,
                          const ExtensionConfig *configs,
                          gsize                  n_configs)
{
  if (!shell_settings)
    return;

  for (gsize i = 0; i < n_configs; i++)
    {
      update_list (shell_settings, "disabled-extensions", configs[i].uuid, !configs[i].enable);
      update_list (shell_settings, "enabled-extensions", configs[i].uuid, configs[i].enable);
    }
}

void
cc_dock_extensions_ensure (GSettings *shell_settings)
{
  cc_dock_extensions_apply (shell_settings, required_extensions, G_N_ELEMENTS (required_extensions));
}

static void
call_shell_extensions (const gchar *method,
                       const gchar *uuid)
{
  g_autoptr(GDBusConnection) connection = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, NULL);

  if (!connection)
    return;

  g_dbus_connection_call (connection,
                          "org.gnome.Shell.Extensions",
                          "/org/gnome/Shell/Extensions",
                          "org.gnome.Shell.Extensions",
                          method,
                          g_variant_new ("(s)", uuid),
                          NULL,
                          G_DBUS_CALL_FLAGS_NONE,
                          -1, NULL, NULL, NULL);
}

static void
start_gpaste_daemon (void)
{
  g_autoptr(GDBusConnection) connection = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, NULL);

  if (!connection)
    return;

  g_dbus_connection_call (connection,
                          "org.freedesktop.systemd1",
                          "/org/freedesktop/systemd1",
                          "org.freedesktop.systemd1.Manager",
                          "StartUnit",
                          g_variant_new ("(ss)", "org.gnome.GPaste.service", "replace"),
                          NULL,
                          G_DBUS_CALL_FLAGS_NONE,
                          -1, NULL, NULL, NULL);
}

static guint reload_timeout_id = 0;

static gboolean
enable_reloaded_extensions (gpointer user_data)
{
  reload_timeout_id = 0;

  for (gsize i = 0; i < G_N_ELEMENTS (reloaded_extensions); i++)
    call_shell_extensions ("EnableExtension", reloaded_extensions[i]);

  return G_SOURCE_REMOVE;
}

/* Active les extensions Arrera, puis recharge celles qui placent des icônes dans la barre */
void
cc_dock_extensions_apply_flavor (GSettings *shell_settings)
{
  cc_dock_extensions_apply (shell_settings, flavor_extensions, G_N_ELEMENTS (flavor_extensions));
  start_gpaste_daemon ();

  for (gsize i = 0; i < G_N_ELEMENTS (reloaded_extensions); i++)
    call_shell_extensions ("DisableExtension", reloaded_extensions[i]);

  /* Laisser à GNOME Shell le temps de les retirer avant de les remettre */
  g_clear_handle_id (&reload_timeout_id, g_source_remove);
  reload_timeout_id = g_timeout_add (RELOAD_DELAY_MS, enable_reloaded_extensions, NULL);
}

void
cc_dock_extensions_set_gpaste (GSettings *shell_settings,
                               gboolean   enable)
{
  const ExtensionConfig config[] = { { GPASTE_UUID, enable } };

  if (enable)
    start_gpaste_daemon ();

  cc_dock_extensions_apply (shell_settings, config, G_N_ELEMENTS (config));
}
