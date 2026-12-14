# TODO : `gnome-control-center` (fork Arrera)

Relecture du 14/12/2026, limitée aux changements Arrera (30 fichiers, environ 3 400 lignes ajoutées). Le fork n'a pas été compilé.

**Point fort :** les changements sont bien isolés dans `panels/dock/`, seules 3 lignes touchent `shell/`.

## 🟠 Important
- [ ] **Retard sur Fedora** : fork en 50.4, Fedora 44 en est à 50.5. Comme le paquet a une `Epoch` et remplace l'original, les utilisateurs ne reçoivent plus les correctifs Fedora, sécurité comprise.
  - [ ] Passer en 50.5 maintenant.
  - [ ] Fixer une règle : suivre chaque version 50.x sous quelques jours, avec une alerte automatique.
- [ ] **À terme, sortir le panneau du fork** : une petite application séparée « Arrera Desktop » (GTK4/libadwaita) donnerait les mêmes réglages sans maintenir tout le Centre de contrôle.
- [ ] **Contrôle parental désactivé** (`-Dmalcontent=false` dans les 2 specs), alors que Fedora l'active et qu'il est attendu dans l'édition Éducation.
- [ ] **Changer de saveur modifie les extensions de l'utilisateur** (`cc-dock-panel.c`, `flavor_default_extensions`) : GSConnect, Dash to Dock et d'autres sont désactivées, Night Theme Switcher est activée. Ne toucher qu'aux extensions Arrera.
- [ ] La même fonction ajoute des identifiants inexistants (`arrera-desktop`, `arrera-dock`, `gpaste@...`) à la liste des extensions. Les retirer.
- [ ] `reload_extensions_async` lance un script `bash` avec des `sleep` : utiliser l'interface D-Bus `org.gnome.Shell.Extensions`.

## 🟡 Qualité
- [ ] 2 specs presque identiques, à tenir en double : un seul spec avec 2 sous-paquets.
- [ ] Changelogs décalés : `3:50.4-beta.3` et `2:50.4-beta.3` pour une version réelle `5:50.4-beta.5`. Ne plus augmenter l'`Epoch` à chaque fois.
- [ ] `education/cc-dock-panel.c` recopie une partie du panneau principal : mettre le code commun à part.
- [ ] `build-aux/flatpak/org.gnome.Settings.Devel.json` a été reformaté : revenir à la version d'origine pour éviter des conflits au prochain rebase.
- [ ] `build-copr.sh` ajoute tout le dossier de travail à l'archive, fichiers non suivis compris : utiliser `git archive`.
