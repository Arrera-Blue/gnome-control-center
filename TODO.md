# TODO : `gnome-control-center` (fork Arrera)

Relecture du 14/12/2026, limitée aux changements Arrera (30 fichiers, environ 3 400 lignes ajoutées). Les deux éditions ont été compilées en RPM le 19/12/2026 (branche `maj-50.5`), mais pas encore essayées dans une vraie session.

**Point fort :** les changements sont bien isolés dans `panels/dock/`, seules 3 lignes touchent `shell/`.

## 📦 Passage au dépôt repos.arrera-software.fr (01/01/2027)

Les paquets quittent COPR pour le dépôt d'Arrera ([depots](https://github.com/Arrera-Blue/depots)). **COPR reste actif jusqu'à la fin de la migration.**
La compilation n'a pas encore été essayée sur le VPS.

- [x] Dans `arrera-gnome-control-center.spec` et `arrera-education-control-center.spec`, passer `Release` de `2026.beta.6` à `2026.beta.7` et ajouter l'entrée `%changelog`. À version égale, `dnf` garderait le paquet COPR déjà installé.
- [ ] Attendre l'adaptation du script de `depots` : il ne prend pas encore les sous-projets `gvc` et `libgxdp`, que `build-copr.sh` ajoute à l'archive. Rien à changer ici.
- [ ] Pousser, puis ajouter le commit dans `packages/<paquet>/meta.toml` du dépôt `depots` (2 paquets : `arrera-gnome-control-center` et `arrera-education-control-center`) : le VPS compile et publie dans testing.
- [ ] Installer la version de testing sur une machine ou une VM et la tester.
- [ ] La publier dans stable avec `arrera-repo promote` (responsable seulement).

## 🟠 Important
- [x] **Retard sur Fedora** : fork en 50.4, Fedora 44 en est à 50.5. Comme le paquet a une `Epoch` et remplace l'original, les utilisateurs ne reçoivent plus les correctifs Fedora, sécurité comprise.
  - [x] Passer en 50.5 maintenant.
  - [x] Fixer une règle : suivre chaque version 50.x sous quelques jours, avec une alerte automatique. *Règle dans `git.md`, alerte dans `.github/workflows/upstream-release.yml`, active une fois sur la branche par défaut.*
- [ ] **À terme, sortir le panneau du fork** : une petite application séparée « Arrera Desktop » (GTK4/libadwaita) donnerait les mêmes réglages sans maintenir tout le Centre de contrôle.
- [x] **Contrôle parental désactivé** (`-Dmalcontent=false` dans les 2 specs), alors que Fedora l'active et qu'il est attendu dans l'édition Éducation.
- [x] **Changer de saveur modifie les extensions de l'utilisateur** (`cc-dock-panel.c`, `flavor_default_extensions`) : GSConnect, Dash to Dock et d'autres sont désactivées, Night Theme Switcher est activée. Ne toucher qu'aux extensions Arrera.
- [x] La même fonction ajoute des identifiants inexistants (`arrera-desktop`, `arrera-dock`, `gpaste@...`) à la liste des extensions. Les retirer.
- [x] `reload_extensions_async` lance un script `bash` avec des `sleep` : utiliser l'interface D-Bus `org.gnome.Shell.Extensions`.

## 🟡 Qualité
- [x] 2 specs presque identiques, à tenir en double : un seul spec avec 2 sous-paquets. *Les deux paquets installent les mêmes fichiers, donc des sous-paquets sont impossibles : un seul modèle, `arrera-control-center.spec.in`, génère les deux specs avec `generate-specs.sh`.*
- [x] Changelogs décalés : `3:50.4-beta.3` et `2:50.4-beta.3` pour une version réelle `5:50.4-beta.5`. Ne plus augmenter l'`Epoch` à chaque fois.
- [x] `education/cc-dock-panel.c` recopie une partie du panneau principal : mettre le code commun à part. *Voir `cc-dock-common.c` et `cc-dock-extensions.c`.*
- [x] `build-aux/flatpak/org.gnome.Settings.Devel.json` a été reformaté : revenir à la version d'origine pour éviter des conflits au prochain rebase.
- [x] `build-copr.sh` ajoute tout le dossier de travail à l'archive, fichiers non suivis compris : utiliser `git archive`.
