#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

./generate-specs.sh --check
VERSION="$(awk '/^Version:/ {print $2; exit}' arrera-control-center.spec.in)"
DEFAULT_REPO="arrera-software/arrera-blue"

# Usage : ./build-copr.sh [default|education|all] [copr-repo]
EDITION_ARG="default"
COPR_REPO="$DEFAULT_REPO"

case "${1:-}" in
    default|home|entreprise)
        EDITION_ARG="default"
        COPR_REPO="${2:-$DEFAULT_REPO}"
        ;;
    education)
        EDITION_ARG="education"
        COPR_REPO="${2:-$DEFAULT_REPO}"
        ;;
    all)
        EDITION_ARG="all"
        COPR_REPO="${2:-$DEFAULT_REPO}"
        ;;
    "")
        EDITION_ARG="default"
        ;;
    *)
        # Compatibilité ascendante : 1er argument = nom du dépôt Copr
        EDITION_ARG="default"
        COPR_REPO="$1"
        ;;
esac

echo "=================================================="
echo "📦 Préparation du paquet RPM pour Copr ($EDITION_ARG)"
echo "=================================================="

# 1. Vérification des outils requis
echo "🔍 [1/4] Vérification des outils nécessaires..."
for tool in rpmbuild copr-cli tar git meson; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "❌ Outil manquant : $tool. Veuillez l'installer (ex: sudo dnf install $tool)."
        exit 1
    fi
done

# L'archive est faite depuis le dernier commit : refuser d'envoyer un paquet incomplet
if [ -n "$(git status --porcelain)" ]; then
    echo "❌ Des fichiers ne sont pas commités, ils manqueraient dans le paquet :"
    git status --short
    exit 1
fi

# 2. Préparation de l'arborescence rpmbuild
echo "📁 [2/4] Préparation de l'environnement rpmbuild..."
RPMBUILD_DIR="$HOME/rpmbuild"
mkdir -p "$RPMBUILD_DIR"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}

# Synchronisation des sous-projets requis (gvc et libgxdp) pour un build hors-ligne sur Copr
echo "🔄 Synchronisation des sous-projets (git submodule et wraps)..."
git submodule update --init --recursive
if [ ! -d "subprojects/libgxdp" ] || [ -z "$(ls -A subprojects/libgxdp 2>/dev/null)" ]; then
    meson subprojects download libgxdp
fi

build_and_submit() {
    local PKG_NAME="$1"
    local SPEC_FILE="${PKG_NAME}.spec"

    # 3. Création de l'archive source tarball (fichiers commités et sous-projets)
    echo "🗜️ [3/4] Création de l'archive source (${PKG_NAME}-${VERSION}.tar.gz)..."
    local TMP_STAGE
    TMP_STAGE="$(mktemp -d)"
    mkdir -p "$TMP_STAGE/${PKG_NAME}-${VERSION}"

    local STAGE_DIR="$TMP_STAGE/${PKG_NAME}-${VERSION}"
    # Uniquement les fichiers commités, plus les deux sous-projets nécessaires hors ligne
    git archive HEAD | tar -x -C "$STAGE_DIR"
    local sub
    for sub in subprojects/gvc subprojects/libgxdp; do
        mkdir -p "$STAGE_DIR/$sub"
        git -C "$sub" archive HEAD | tar -x -C "$STAGE_DIR/$sub"
    done

    tar -czf "$RPMBUILD_DIR/SOURCES/${PKG_NAME}-${VERSION}.tar.gz" -C "$TMP_STAGE" "${PKG_NAME}-${VERSION}"
    rm -rf "$TMP_STAGE"

    # 4. Génération du SRPM (.src.rpm)
    echo "📦 [4/4] Création du fichier source RPM (SRPM) pour ${PKG_NAME}..."
    cp "$SPEC_FILE" "$RPMBUILD_DIR/SPECS/"
    rpmbuild -bs "$RPMBUILD_DIR/SPECS/$SPEC_FILE"

    local SRPM_FILE
    SRPM_FILE=$(ls -t "$RPMBUILD_DIR/SRPMS/${PKG_NAME}-${VERSION}"*.src.rpm | head -n 1)
    echo "✅ SRPM généré avec succès : $SRPM_FILE"

    # 5. Envoi vers Fedora Copr
    echo ""
    echo "=================================================="
    echo "🚀 Envoi vers Fedora Copr : $COPR_REPO ($PKG_NAME)"
    echo "=================================================="
    echo "   (Copr va compiler automatiquement pour x86_64 et aarch64)"
    copr-cli build "$COPR_REPO" "$SRPM_FILE"
}

if [ "$EDITION_ARG" = "all" ]; then
    build_and_submit "arrera-gnome-control-center"
    build_and_submit "arrera-education-control-center"
elif [ "$EDITION_ARG" = "education" ]; then
    build_and_submit "arrera-education-control-center"
else
    build_and_submit "arrera-gnome-control-center"
fi

echo ""
echo "🎉 Le build a été soumis avec succès à Copr !"
echo "Suivez la progression sur : https://copr.fedorainfracloud.org/coprs/$COPR_REPO/builds/"
