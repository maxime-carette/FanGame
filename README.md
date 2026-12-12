# PokémonEmblem

Combat tactique façon Fire Emblem avec des pokémon (sprites Donjon Mystère). C++20, SFML 3, EnTT, nlohmann/json, pugixml.
Le plan de conception est dans [docs/PLAN.md](docs/PLAN.md).

## Documentation

Trois pages HTML à ouvrir dans un navigateur (elles utilisent les images de `res/`) :

- [docs/architecture.html](docs/architecture.html) — démarrage d'une partie : base de données, roster, chargement d'un stage, boucle du jeu.
- [docs/pokemon.html](docs/pokemon.html) — un pokémon et ses composants, avec Évoli qui réagit à chaque section.
- [docs/tour-de-jeu.html](docs/tour-de-jeu.html) — un tour de jeu : machine à états, portées, combat, KO, phases.

## Compiler

CMake télécharge les dépendances au premier configure.

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

Si le téléchargement échoue avec `SSL certificate problem: unable to get local issuer certificate`, demande à git d'utiliser les certificats Windows, uniquement pour cette console :

```powershell
$env:GIT_CONFIG_COUNT="1"; $env:GIT_CONFIG_KEY_0="http.sslBackend"; $env:GIT_CONFIG_VALUE_0="schannel"
```

## Lancer

```powershell
.\build\Debug\PokemonEmblem.exe
```

- Clic gauche sur un de tes pokémon (ombre bleue) : il est sélectionné (panneau gauche). Bleu = déplacement, rouge = portée de l'attaque équipée.
- Clic sur une attaque dans le panneau gauche : elle devient l'attaque équipée (utilisée aussi pour riposter).
- Clic sur une case bleue : il s'y déplace (il peut encore attaquer). Clic droit : annuler le déplacement.
- Survol d'un ennemi à portée : prévision du combat dans le panneau droit. 1er clic sur l'ennemi : il devient la cible ;
  2e clic (ou bouton Attaquer) : attaque. Clic droit : retirer la cible.
- Clic sur ton pokémon sélectionné : il passe son tour (grisé).
- Quand tes pokémon ont tous joué : phase ennemie (les ennemis ne font rien pour l'instant), puis tour suivant.
- Tous les ennemis KO : victoire. Tous tes pokémon KO : défaite.
- Mets une police `.ttf` ou `.otf` dans `res/font/` pour afficher le texte des panneaux.
- Souris au bord de la zone de carte : la caméra défile. Molette : zoom.
- F1 : grille + murs/eau du terrain par-dessus le fond.

## Tests

```powershell
.\build\Debug\pe_tests.exe
```

## Ajouter un stage

1. Dessine le fond avec `res/tools/MapMaker` : *Enregistrer* → `background.pmdmap`, *Exporter PNG* → `background.png`, dans `res/stage/XX/`.
2. Écris `res/stage/XX/map.json` (bonus, spawns joueur, ennemis) sur le modèle de `res/stage/01/map.json`.
