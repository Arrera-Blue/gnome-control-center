/* cc-dock-common.h
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <gio/gio.h>

G_BEGIN_DECLS

GSettings *cc_dock_load_settings_safely   (const gchar         *schema_id,
                                           const gchar * const *fallback_dirs);
gboolean   cc_dock_theme_get_mapping      (GValue              *value,
                                           GVariant            *variant,
                                           gpointer             user_data);
GVariant  *cc_dock_theme_set_mapping      (const GValue        *value,
                                           const GVariantType  *expected_type,
                                           gpointer             user_data);

G_END_DECLS
