/* cc-dock-extensions.h
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <gio/gio.h>

G_BEGIN_DECLS

#define ARRERA_DESKTOP_UUID "arrera-desktop@linux.arrera-software.fr"
#define APPINDICATOR_UUID   "appindicatorsupport@rgcjonas.gmail.com"
#define GPASTE_UUID         "GPaste@gnome-shell-extensions.gnome.org"

typedef struct
{
  const gchar *uuid;
  gboolean     enable;
} ExtensionConfig;

gboolean cc_dock_extension_is_enabled    (GSettings             *shell_settings,
                                          const gchar           *uuid);
void     cc_dock_extensions_apply        (GSettings             *shell_settings,
                                          const ExtensionConfig *configs,
                                          gsize                  n_configs);
void     cc_dock_extensions_ensure       (GSettings             *shell_settings);
void     cc_dock_extensions_apply_flavor (GSettings             *shell_settings);
void     cc_dock_extensions_set_gpaste   (GSettings             *shell_settings,
                                          gboolean               enable);

G_END_DECLS
