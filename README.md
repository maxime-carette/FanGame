# PokémonEmblem

Combat tactique façon Fire Emblem avec des pokémon (sprites Donjon Mystère). C++20, SFML 3, EnTT, nlohmann/json, pugixml.
Le plan de conception est dans [docs/PLAN.md](docs/PLAN.md).

## Documentation

Le dossier `docs/` est un site autonome, prêt pour GitHub Pages (Settings → Pages → *Deploy from a branch*, branche `master`, dossier `/docs`). Il commence par [docs/index.html](docs/index.html) et a ses propres copies des images dans `docs/res/` (si tu changes un portrait ou un sprite utilisé par la doc, recopie-le là).

Quatre pages, plus la page d'accueil :

- [docs/architecture.html](docs/architecture.html) — démarrage d'une partie : les deux types de stage, base de données, roster, chargement, boucle du jeu.
- [docs/pokemon.html](docs/pokemon.html) — un pokémon et ses composants selon le type de stage, avec Évoli qui réagit à chaque section.
- [docs/tour-de-jeu.html](docs/tour-de-jeu.html) — un tour de combat : machine à états, portées, combat, KO, phases, conditions de fin.
- [docs/cinematique.html](docs/cinematique.html) — les stages cinématiques : JSON, acteurs, commandes, file du script.

## Compiler

CMake télécharge les dépendances au premier configure. La configuration est dans `CMakePresets.json` : générateur Visual Studio (MSBuild), tout va dans `build/`.

```powershell
cmake --preset msvc
```

```powershell
cmake --build --preset debug
```

**Dans Visual Studio** : ouvre le dossier du projet, choisis la configuration « Visual Studio (MSBuild) » dans la liste en haut, puis `PokemonEmblem.exe` comme élément de démarrage. Visual Studio et la ligne de commande partagent le même dossier `build/`.

Pourquoi MSBuild et pas Ninja (le choix par défaut de Visual Studio, dans `out/`) : avec le compilateur en français, Ninja ne voit pas les en-têtes inclus. Modifier un `.hpp` ne recompile alors pas les `.cpp` qui l'incluent, et l'exécutable mélange d'anciennes et de nouvelles versions des structures (plantages du type « Stack around the variable ... was corrupted »).

Si le téléchargement échoue avec `SSL certificate problem: unable to get local issuer certificate`, demande à git d'utiliser les certificats Windows, uniquement pour cette console :

```powershell
$env:GIT_CONFIG_COUNT="1"; $env:GIT_CONFIG_KEY_0="http.sslBackend"; $env:GIT_CONFIG_VALUE_0="schannel"
```

## Lancer

```powershell
.\build\Debug\PokemonEmblem.exe
```

En **Debug** seulement, on peut lancer directement un stage existant en passant son nom (`res/stage/<nom>/map.json`) :

```powershell
.\build\Debug\PokemonEmblem.exe 01_outro
```

Un nom qui ne correspond à aucun stage lance le jeu normal. Ce bloc est entre `#ifndef NDEBUG` et `#endif` dans `src/main.cpp`, facile à retirer.

Le jeu commence par le stage 1, la grotte : une cinématique d'entrée avec des répliques de dialogue (`res/stage/01_intro`), puis le combat contre Ramboum et deux Racaillou (`res/stage/01`), puis la cinématique de sortie (`res/stage/01_outro`). On part avec Gobou, Ouisticram et Brindibou ; Évoli rejoindra l'équipe plus tard. La fenêtre a une taille fixe (1280×720).

Les stages `res/stage/test_intro` et `res/stage/test_combat` (avec le roster de test `res/data/test_new_game.json`, qui contient Évoli) ne servent qu'aux tests.

### Les commandes

Le jeu se joue au clavier, à la souris ou à la manette (Xbox), et on peut passer de l'un à l'autre à tout moment. Le jeu dessine son propre curseur : la souris le déplace, et les flèches, la croix ou le stick gauche le font glisser de la même façon.

| Action | Clavier | Souris | Manette |
|---|---|---|---|
| Valider (`Accept`) | Entrée, Espace | clic gauche | A |
| Annuler (`Cancel`) | Échap, Retour arrière | clic droit (sans glisser) | B |
| Déplacer le curseur | flèches | mouvement | croix, stick gauche |
| Zoom | + / − | molette | gâchettes RT / LT |
| Déplacer la caméra (`Pan`) | — | clic droit maintenu et glissé | stick droit |
| Grille de debug | F1 | — | View |

Le détail est dans la partie « Les entrées » de [docs/architecture.html](docs/architecture.html).

### Jouer un combat

- Valider sur un de tes pokémon (ombre bleue) : il est sélectionné (fiche à gauche). Bleu = déplacement, rouge = portée de l'attaque équipée.
- Valider sur une attaque dans sa fiche : elle devient l'attaque équipée (utilisée aussi pour riposter).
- Valider sur une case bleue : il s'y déplace (il peut encore attaquer). Annuler (ou bouton Annuler déplacement) : revenir avant le déplacement.
- Types : comme dans les jeux Pokémon. Une attaque du type de ton pokémon fait x1,5, puis x4, x2, x0,5, x0,25 ou 0 selon les types de la cible (`res/data/types.json`).
- Curseur sur un ennemi à portée : prévision du combat en bas de la carte. 1re validation sur l'ennemi : il devient la cible ;
  2e validation (ou bouton Attaquer) : attaque. Annuler : retirer la cible.
- Bouton Passer, ou valider sur ton pokémon sélectionné : il passe son tour (grisé).
- Quand tes pokémon ont tous joué : phase ennemie. Chaque ennemi évalue tous ses coups et joue le mieux noté (une courte pause avant de bouger et avant de frapper), puis tour suivant. Dans la grotte, deux Racaillou foncent dès le début ; Ramboum et le dernier Racaillou dorment jusqu'à ce qu'ils soient tombés. Voir « La phase ennemie » dans [docs/tour-de-jeu.html](docs/tour-de-jeu.html).
- Tous les ennemis KO : victoire, puis bouton Continuer. Tous tes pokémon KO : défaite, puis bouton Recommencer (le combat repart dans l'état du début).
- Au début d'un combat, la caméra montre les ennemis puis tes pokémon ; valider passe cette ouverture.
- Curseur au bord de la zone de carte : la caméra défile. En phase ennemie, elle suit l'ennemi qui joue, puis revient où tu étais.
- Pendant un dialogue : valider affiche tout le texte, puis passe à la réplique suivante.
- Mets une police `.ttf` ou `.otf` dans `res/font/` pour afficher les textes.

## Tests

```powershell
.\build\Debug\pe_tests.exe
```

## Ajouter un stage

1. Dessine le fond avec `res/tools/MapMaker` : *Enregistrer* → `background.pmdmap`, *Exporter PNG* → `background.png`, dans `res/stage/XX/`.
2. Écris `res/stage/XX/map.json` (bonus, spawns joueur, ennemis) sur le modèle de `res/stage/01/map.json` (ou `res/stage/test_combat/map.json` pour un exemple avec des cases bonus).
