[English](README.md) · [简体中文](README.zh-CN.md) · **Français**

# Codex Naturalis

`LO02` · `C++17` · `CMake 3.20+` · `v3.5.1`

Jeu de cartes stratégique réalisé pour le cours LO02. Affrontez Tybor en solo ou jouez à 2–4 sur un même clavier, avec ou sans IA. La console est en anglais.

[Télécharger la v3.5.1](https://github.com/sryhorizon222gh/Codex-Naturalis-LO02/releases/tag/v3.5.1) · [Algorithmes](ALGORITHMS.md) · [Historique](progress.md)

## Démarrage rapide

Utilisez un compilateur C++17 et CMake 3.20 ou ultérieur. Lancez ces commandes à la racine du projet. Ninja est facultatif.

```sh
cmake -S . -B build
cmake --build build --config Release
./build/codex_naturalis --style ascii --seed 1 --no-save
```

Sous Windows, lancez `build\codex_naturalis.exe` ou, avec Visual Studio, `build\Release\codex_naturalis.exe`. Avec `--no-save`, les sauvegardes et les succès restent en mémoire jusqu’à la fermeture du jeu.

> **Première partie ?** Tapez `howto` pour les règles, `help` pour les commandes ou `rules` au menu principal pour les paramètres.

### Premier tour · graine 1

1. Saisissez `easy`, puis `A` comme nom. Appuyez sur Entrée pour garder la couleur proposée.
2. Choisissez `b` pour le verso de la carte de départ et `1` pour l’objectif secret.
3. Tapez `hint`. Le premier coup proposé rapporte 1 point. Sa note de 5,2 sert à classer les coups.
4. Essayez `l 74 f`. Il manque deux symboles Insecte. Avec `l 74 b`, vous voyez quatre emplacements possibles pour le verso.
5. L’emplacement 2 indique `-1 Fungi +1 Insect`. Tapez `p #2` pour y jouer la carte.
6. Piochez avec `3`. Observez Tybor prendre une carte par colonne, puis tapez `progress`.

## Règles du jeu

- **Mise en place.** Choisissez la face de départ avant de voir votre main. Le recto offre des symboles permanents au centre, le verso quatre coins de règne. Choisissez ensuite un objectif secret parmi deux.
- **Tour.** Posez une carte en diagonale sur au moins un coin, puis piochez si le jeu le demande. Chaque coin recouvert doit être libre (`.` ou symbole). Évitez les `x`. Les symboles recouverts disparaissent. Le verso des cartes Ressource et Dorure offre sans condition quatre coins libres et une ressource permanente.
- **Dorures.** Vérifiez `needs` avant la pose. Les ressources restent disponibles. Comptez les points une seule fois après la pose. `[X]` indique uniquement la couleur. `2C` rapporte 2 points par coin recouvert, `1Q/K/M` 1 point par objet correspondant visible. Dans Forest Chronicles, `1S/2S/3S` indique les points par série complète.
- **Fin de partie.** À 20 points immédiats par défaut ou quand les deux pioches sont épuisées, terminez la manche puis jouez-en une dernière. Ajoutez les points des deux objectifs communs et de l’objectif secret. Le total le plus élevé gagne. À plusieurs, les points d’objectifs départagent les ex æquo. Si l’égalité persiste, la victoire est partagée.
- **Tybor.** Il examine A puis B et prend au plus une carte par colonne. Si la Dorure est jouable, il marque sa valeur imprimée. Sinon, il garde comme ressource une Dorure à 5 points ou liée à un objectif commun, puis privilégie une Ressource par rapport aux autres Dorures. Il ne construit pas de plateau, ne marque aucun point d’objectif et gagne en cas d’égalité.

## Commandes

Tapez `1` ou `tybor` pour choisir la difficulté, ou directement `easy`, `standard` ou `hard`. Pour 2 à 4 joueurs, entrez le nombre puis les noms et couleurs. Utilisez `ai random|greedy|heuristic [name]` pour une IA. Lors de la saisie du nom, `q` est accepté et `/cancel` ou `/quit` ramène au menu.

`rules target N` · `rules final-draw on|off` · `rules expansion standard|chronicles`

Ces réglages du menu s’appliquent aux nouvelles parties. Choisissez un seuil entier positif. Les sauvegardes conservent leurs règles et les permissions d’annulation.

| Saisie | Action |
| --- | --- |
| `howto` / `help` / `?` | Règles ou liste des commandes. |
| `l ID f` / `l ID b` | Afficher les emplacements possibles, les points et la variation nette des symboles visibles par numéro de carte (L minuscule). |
| `p #1` / `p 1` | Choisir la première position du dernier aperçu du tour. |
| `p ID f X Y` | Poser directement. Utiliser `b` pour le verso. X croît vers la droite et Y vers le bas. |
| `1–6` / `rest` | Choisir où piocher ou passer si aucune pose n’est possible. |
| `boards` / `hand` / `goals` / `progress` | Voir les plateaux publics, sa main ou les schémas des objectifs avec le total estimé. Disponibles aussi à la pioche. |
| `hint` | Conseiller une face de départ, un objectif ou jusqu’à trois poses ou pioches. |
| `undo` / `redo` | Annuler ou rejouer une décision et les réponses automatiques. |
| `save [name]` / `load [name]` / `saves` / `delete <name>` | Sauvegarder, charger, lister ou supprimer. Emplacement par défaut : `quicksave`. |
| `replay [name]` | Revoir une sauvegarde ou la partie en cours, même après la fin. Naviguer avec `n`, `p`, `g N`, `log`. Quitter avec `q`. |
| `ach` / `achievements` | Voir les 37 succès. Les succès cachés apparaissent une fois débloqués. |
| `show` / `redraw` | Rafraîchir le tour, y compris lors de la pioche. |
| `style color` / `style unicode` / `style ascii` | Changer l’affichage. |
| `menu` / `q` / `quit` | Revenir au menu ou quitter. |

<details>
<summary>Options de lancement et fichiers</summary>

- `--help` / `-h` affiche les options, utilisables dans tout ordre. La graine `--seed` accepte 0 à 4294967295 et augmente à chaque partie.
- `--target-score N`, `--no-final-draw`, `--expansion standard|chronicles` fixent les règles initiales.
- `--style color|unicode|ascii` remplace la détection. Sinon, `TERM=dumb` active ASCII, `NO_COLOR` non vide active Unicode sans couleur et les terminaux interactifs compatibles utilisent la couleur.
- `--benchmark N` alterne les places de Heuristic, Greedy et Random sur N parties. Choisissez un multiple de trois et une graine explicite. Chaque trio de rotations partage une graine.
- `--profile PATH` choisit le profil commun aux humains. `--no-save` est prioritaire. `--saves-dir DIR` remplace le dossier `saves` situé par défaut à côté de `achievements.txt`.
  - Windows · `%APPDATA%\CodexNaturalis`
  - macOS · `~/Library/Application Support/CodexNaturalis`
  - Linux · `$XDG_DATA_HOME/codex-naturalis` / `~/.local/share/codex-naturalis`

</details>

## LO02 · Architecture

- **Moteur** · Dans `src/core/`, `GameBuilder` prépare la partie et `GameStateValidator` vérifie l’inventaire, les phases, les superpositions, la connexité et les résultats. `Game` gère les tours. `Board` propose des aperçus et une itération en lecture seule. Les catalogues possèdent les cartes polymorphes via `std::unique_ptr`. Le jeu de base intégré comprend 40 cartes Ressource, 40 Dorure, 6 de départ et 16 Objectif.
- **IA** · Dans `src/ai/`, les stratégies RandomAI, GreedyAI et HeuristicAI de `PlayerController` reçoivent une vue limitée `PlayerView` avec un instantané public du marché et renvoient des commandes intégrées. `MoveAnalyzer` évalue la demande, les ressources permanentes et les positions légales. La dernière pose maximise les points exacts. La dernière pioche solo estime la fourchette de score de Tybor à partir des informations publiques.
- **Historique** · `src/session/` enregistre les commandes et le curseur au format v2, vérifie la version du catalogue et son empreinte FNV-1a sur 64 bits et synchronise via `SessionObserver`. L’annulation inclut Tybor en solo et exige l’unanimité avant une partie à plusieurs. Un coup refusé préserve le rétablissement. Les arrêts intermédiaires de l’IA sont temporaires. Le chargement reprend les actions enregistrées.
- **Console** · `src/console/` lit les événements `GameEvent` pour reconstruire les plateaux et expliquer les coups de Tybor. Confirmez le joueur suivant avant de révéler ses informations privées. La relecture montre les actions et plateaux publics. L’historique du terminal et les sauvegardes peuvent révéler des données privées.
- **Succès** · `src/achievements/` consulte `Game::events()`. Factory Method crée le catalogue, Template Method associe les règles Strategy et Composite et Memento sépare les instantanés du stockage. Seuls les humains obtiennent des succès. Tous participent au classement.
- **Extensions** · Dans `src/expansions/`, `ExpansionRegistry` enchaîne les décorateurs de fabriques. Forest Chronicles ajoute des bonus de séries et des objectifs en losange. Pour Ludikbazar, personnalisez `CardFactory` et `ObjectiveFactory`. Les cartes esprits pourraient utiliser `BonusStrategy` pour les points. Modifier l’ordre des tours exige aussi des transitions dans `Game`. Injectez un adversaire solo via `RivalStrategy` et testez avec un `DeckOrder` fixe.

## Tests et export pour le cours

```sh
ctest --test-dir build -C Release --output-on-failure
cmake -S . -B build -DCODEX_EXTENDED_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Avec `BUILD_TESTING`, `codex_tests` exécute les 14 groupes ou le groupe indiqué en argument. Les tests étendus incluent 1 000 parties.

Sur macOS Intel avec AppleClang 16, l’édition de liens peut altérer les marqueurs de type de fonction UBSan. Utilisez le LTO complet dans une compilation Debug distincte pour conserver les contrôles des appels indirects.

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-flto -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build build-san
ctest --test-dir build-san --output-on-failure
```

### Projet.zip

```sh
python3 tools/export_course_zip.py --dry-run
python3 tools/export_course_zip.py
python3 tools/export_course_zip.py --output /tmp/codex-course
```

La première commande vérifie les fichiers. Choisissez ensuite une des deux commandes d’export pour copier les sources et les trois README dans un dossier nouveau ou vide (par défaut `Projet/Codex-Naturalis-V3.5.1`). Créez le ZIP séparément.

---

L’interface Qt, le code réseau local et les ressources graphiques sont archivés sous l’étiquette `v2.0`.
