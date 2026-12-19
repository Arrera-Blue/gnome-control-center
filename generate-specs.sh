#!/usr/bin/env bash
# Génère les specs des deux éditions depuis arrera-control-center.spec.in
#
# Les deux paquets installent les mêmes fichiers, compilés différemment : ils ne peuvent
# pas être deux sous-paquets d'un seul spec. Ce modèle évite de tout tenir en double.
#
#   ./generate-specs.sh          -> régénère les deux specs
#   ./generate-specs.sh --check  -> échoue si un spec n'est pas à jour
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"
TEMPLATE="arrera-control-center.spec.in"

generate() {
    local name="$1" other="$2" edition="$3" summary="$4" distribution="$5" history="$6" content
    content="$(<"$TEMPLATE")"
    content="${content//@NAME@/"$name"}"
    content="${content//@OTHER_NAME@/"$other"}"
    content="${content//@EDITION@/"$edition"}"
    content="${content//@SUMMARY@/"$summary"}"
    content="${content//@DISTRIBUTION@/"$distribution"}"
    content="${content//@CHANGELOG_HISTORY@/"$history"}"

    if [ "${CHECK:-0}" = 1 ]; then
        if [ "$content" != "$(<"$name.spec")" ]; then
            echo "❌ $name.spec n'est pas à jour : modifiez $TEMPLATE puis lancez ./generate-specs.sh" >&2
            return 1
        fi
    else
        printf '%s\n' "$content" > "$name.spec"
    fi
}

[ "${1:-}" = "--check" ] && CHECK=1

generate "arrera-gnome-control-center" "arrera-education-control-center" "default" \
    "Paramètres GNOME personnalisés avec support natif de l'extension Arrera Desktop" \
    "Arrera Linux (Home & Entreprise)" "
* Fri Nov 13 2026 Baptiste Pauchet <contact@arrera-linux.org> - 2:50.4-2026.beta.3
- Support unifié pour l'extension arrera-desktop
- Déblocage du masquage automatique du dock sur toutes les saveurs (sauf NeXTStep)
- Ajout de l'interrupteur pour la capture par secouement de souris
- Intégration et recommandations pour GPaste et AppIndicator

* Sun Sep 06 2026 BaptisteP <contact@arrera-linux.org> - 1:50.4-0.1.beta1.arrera
- Version bêta initiale de arrera-gnome-control-center avec support natif du dock Arrera"

generate "arrera-education-control-center" "arrera-gnome-control-center" "education" \
    "Paramètres GNOME personnalisés avec support natif d'Arrera Desktop (Édition Éducation)" \
    "Arrera Linux Éducation" "
* Tue Dec 01 2026 Baptiste Pauchet <contact@arrera-linux.org> - 3:50.4-2026.beta.3
- Création du paquet dédié Arrera Éducation (arrera-education-control-center) avec panneau Arrera Desktop dédié"
