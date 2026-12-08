# PokémonEmblem — partie, stage, carte, tuiles, pokémon et attaques en entités EnTT

## Contexte
Projet neuf (D:\PokemonEmblem est vide). Combat tactique façon Fire Emblem avec des pokémon (sprites Donjon Mystère, cases 24×24 px). Stack : C++20, SFML 3, EnTT, nlohmann/json, CMake + FetchContent.
Cette étape : créer une nouvelle partie (4 pokémon jouables persistants), charger le premier stage depuis son JSON, créer **une entité par carte, par tuile, par pokémon et par attaque**, afficher le tout avec une caméra qui défile aux bords, et au clic sur un pokémon jouable surligner en bleu sa portée de déplacement max et en rouge sa portée d'attaque max. Jeu uniquement à la souris. Pas encore de tours, dégâts ni sauvegarde.

Règle de code : les helpers (`RangeHelper`, `CameraHelper`, `MouseHelper`) et les fonctions de jeu sont des **fonctions libres dans un namespace**, qui prennent toutes `entt::registry&` en paramètre. Pas de classes à état ; l'état vit dans des composants ou dans `registry.ctx()`.

**Première action à l'implémentation : copier ce plan dans `D:\PokemonEmblem\docs\PLAN.md`** pour qu'il vive avec le projet.

**Hors périmètre de cette étape (développé plus tard)** : combat (attaquer, dégâts, précision, PP consommés, KO), tours joueur/ennemi, déplacement effectif d'un pokémon, IA ennemie, application des bonus de case, expérience/montée de niveau, sauvegarde. Les attaques, stats, PP et bonus sont seulement **chargés et stockés** ; la portée d'attaque n'est qu'un **affichage** (cases rouges).

## Arborescence
```
CMakeLists.txt                 // FetchContent : SFML 3.0.x, EnTT v3.14, nlohmann/json v3.11, pugixml v1.14 ; copie res/ en post-build
include/pe/
  components/MapComponents.hpp     // MapInfo, TileInfo, TileRange
  components/PokemonComponents.hpp // PokemonInfo, PokemonStats, PokemonSprite, PokemonMovePool, Playable
  components/MoveComponents.hpp    // MoveInfo
  components/CameraComponents.hpp  // CameraInfo
  components/StageComponents.hpp   // StageEntity (tag), MouseInfo
  Game.hpp          // initLibraries, createNewGame, loadStage, stageLoop, unloadStage
  PokemonFactory.hpp// createPokemon(registry, id, level) : stats + attaques depuis data/*.json
  RangeHelper.hpp   // calcul portée déplacement / attaque → pose des TileRange
  CameraHelper.hpp  // défilement aux bords, zoom, sf::View
  MouseHelper.hpp   // survol, sélection, clics
  Renderer.hpp      // drawBackground / drawTileRanges / drawPokemons
src/  Game.cpp  PokemonFactory.cpp  RangeHelper.cpp  CameraHelper.cpp  MouseHelper.cpp  Renderer.cpp  main.cpp
res/                                  (déjà fourni par toi, on garde ce dossier)
  pokemon/0133/ 0258/ 0390/ 0722/     Évoli, Gobou, Ouisticram, Brindibou : portrait + sprite/ (AnimData.xml + *-Anim.png)
  pokemon/0504/                       Ratentif (ennemi)
  tools/MapMaker/                     ton éditeur de fond (MapMaker.cs + planche Tiny Meadow) — pas touché par le jeu
  stage/01/background.png             ton fond, 240×360 px = 10×15 tuiles de 24 px (bordure de murs, 2 plans d'eau)
  stage/01/background.pmdmap          terrain sauvé par MapMaker (# mur, . sol, ~ eau) — voir ci-dessous
  stage/01/map.json                   (je le crée)
  data/pokemon.json  data/moves.json  data/new_game.json   (je les crée)
```

### Fond des stages
Choix validé : **tu fabriques le fond avec ton MapMaker** (`res/tools/MapMaker`). Il produit deux fichiers par stage, que le jeu lit tous les deux :
- `background.png` (Exporter PNG) : l'image affichée telle quelle.
- `background.pmdmap` (Enregistrer) : le **terrain**. Le jeu lit seulement `size W H` et la section `terrain` (`#` → `Wall`, `~` → `Water`, `.` → sol) ; `tileset`, `seed` et `overrides` sont ignorés (purement visuels). Murs et eau deviennent infranchissables automatiquement, sans rien recopier.
- Contrôle au chargement : taille du PNG = W×24 par H×24, sinon erreur claire.

Pour le stage 01, le `.pmdmap` n'est pas encore dans le dossier : **enregistre-le depuis MapMaker** à côté du PNG. En attendant, je génère un `background.pmdmap` de dépannage en lisant les couleurs de ton PNG (centre de chaque tuile : bleu → eau, bordure de troncs → mur) ; tu pourras l'écraser par le vrai.

Repli si `background.png` manque : un rectangle de couleur par type de case. Touche **F1** (debug) : superpose la grille, les murs/eau du `.pmdmap` et les bonus de `map.json` sur le fond pour vérifier l'alignement.

### Sprites Donjon Mystère
`AnimData.xml` (lu avec pugixml) donne pour chaque animation la taille d'une frame (`FrameWidth`/`FrameHeight`, ex. Idle de Gobou = 24×40) ; `Idle-Anim.png` = frames en colonnes, 8 directions en lignes (ligne 0 = face bas). On prend la frame 0 de la ligne 0. Le sprite est centré horizontalement sur la tuile, pieds en bas de la tuile (il dépasse vers le haut, comme dans Donjon Mystère). Les durées d'animation (`Durations`) et les ombres serviront plus tard.

## Déroulement du programme
```cpp
int main() {
  auto ctx = pe::initLibraries();                         // fenêtre SFML, registre EnTT, données JSON (pokemon/moves) en ctx
  std::vector<entt::entity> roster = pe::createNewGame(registry);   // 4 pokémon principaux
  pe::loadStage(registry, roster, "res/stage/01/map.json");
  pe::stageLoop(registry, window);                        // boucle tant qu'on est dans le stage
  pe::unloadStage(registry);
}
```
- **`initLibraries`** : crée la fenêtre, le registre, charge `pokemon.json` / `moves.json` dans `registry.ctx()` (base de données accessible partout), crée le `MouseInfo` en ctx.
- **`createNewGame`** : lit `res/data/new_game.json` (`{ "starters": [ {"pokemonId": 133, "level": 5}, {"pokemonId": 258, ...}, {"pokemonId": 390, ...}, {"pokemonId": 722, ...} ] }` — Évoli, Gobou, Ouisticram, Brindibou, **tous niveau 5**, expérience 0) et crée les 4 pokémon via `createPokemon` + le tag `Playable`. Ils sont rangés dans un `std::vector<entt::entity> roster` (gardé aussi en ctx). **Jamais détruits** ; le roster grandira au fil de la partie.
- **`loadStage(registry, roster, path)`** : lit le JSON du stage, crée l'entité carte, les tuiles, les ennemis, la caméra. Place les pokémon du roster sur les spawns joueurs (renseigne `PokemonInfo::tile`). Toutes les entités créées par le stage (carte, tuiles, ennemis **et leurs attaques**, caméra) reçoivent un tag vide `StageEntity`.
- **`stageLoop`** : la boucle principale, tourne tant que la fenêtre est ouverte et que le stage n'est pas terminé (plus tard : victoire/défaite).
- **`unloadStage`** : détruit toutes les entités `StageEntity` (`registry.view<StageEntity>()` → `registry.destroy`) ; retire les `TileRange`, remet `PokemonInfo::tile` du roster à `entt::null`. Le roster survit.

## Fichiers JSON
**res/stage/<nn>/map.json** — un par stage :
```json
{ "tileSize": 24, "background": "background.png", "terrain": "background.pmdmap",
  "bonuses": [ { "x": 2, "y": 2, "type": "attack" }, { "x": 7, "y": 12, "type": "heal" } ],
  "playerSpawns": [ {"x": 2, "y": 11}, {"x": 3, "y": 12}, {"x": 5, "y": 12}, {"x": 6, "y": 11} ],
  "enemies": [ { "pokemonId": 504, "level": 4, "x": 5, "y": 2 } ] }
```
La taille vient du `.pmdmap`. Les bonus sont une **liste de cases** (`attack`, `spAttack`, `defense`, `heal`) plutôt qu'une grille, puisque la plupart des cases n'en ont pas. Les pokémon sont identifiés par leur ID (numéro de Pokédex = nom du dossier `res/pokemon/0258`). Le roster est placé dans l'ordre sur `playerSpawns`. Erreur au chargement si un spawn, un ennemi ou un bonus est hors carte ou sur un mur/eau.
Pour le stage 01 d'exemple, les ennemis sont des Ratentif (0504) ; il suffira d'ajouter des dossiers `res/pokemon/XXXX` et des entrées dans `pokemon.json` pour en avoir d'autres. Un pokémon sans dossier sprite est dessiné comme un carré coloré.

**res/data/pokemon.json** — je le remplis **à la main** avec les **stats de base officielles** de chaque espèce (celles des jeux principaux), écrites par moi, rien n'est téléchargé. Le dossier du sprite se déduit de l'ID (`res/pokemon/%04d/sprite/`). Le JSON contient la **base**, pas la valeur finale : la valeur réelle dépend du niveau.
```json
{ "258": { "name": "Gobou", "type": "water",
           "base": { "hp": 50, "atk": 70, "def": 50, "spAtk": 50, "spDef": 50, "speed": 40 },
           "movePoints": 4,
           "moves": ["tackle", "water_gun", "mud_slap"] } }
```
Contenu initial (base PV/Att/Déf/AttSpé/DéfSpé/Vit · PM · attaques) :

| ID | Nom | Base | PM | Attaques |
|---|---|---|---|---|
| 133 | Évoli | 55/55/50/45/65/55 | 5 | Charge, Vive-Attaque, Météores, Morsure |
| 258 | Gobou | 50/70/50/50/50/40 | 4 | Charge, Pistolet à O, Coud'Boue |
| 390 | Ouisticram | 44/58/44/58/44/61 | 6 | Griffe, Flammèche, Mach Punch |
| 722 | Brindibou | 68/55/55/50/50/42 | 5 | Charge, Feuillage, Picpic, Étonnement |
| 504 | Ratentif (ennemi) | 45/55/39/35/39/42 | 4 | Charge, Morsure |

- **PM** : n'existe pas dans les jeux officiels, je les choisis selon la vitesse et le gabarit (4 à 6), à ajuster.
- **Stats au niveau** (calculées par `createPokemon`, formule officielle simplifiée sans IV/EV/nature) : PV = ⌊2·base·niv/100⌋ + niv + 10 ; autres = ⌊2·base·niv/100⌋ + 5. Ex. Gobou niv. 5 : 20 PV, 12 Att. Petits chiffres lisibles comme dans Fire Emblem.
- **Type** stocké dès maintenant (pas encore utilisé, servira aux faiblesses/résistances).
- Les attaques de statut (Rugissement, Jet de Sable…) sont laissées de côté tant qu'il n'y a pas de système d'altérations.

**res/data/moves.json** — même principe, puissance/précision/PP officiels ; la **portée** est mon choix : contact = 1–1, projectile = 1–2.

| ID | Nom | Cat. | Puiss. | Préc. | PP | Portée |
|---|---|---|---|---|---|---|
| tackle | Charge | phys | 40 | 100 | 35 | 1–1 |
| quick_attack | Vive-Attaque | phys | 40 | 100 | 30 | 1–1 |
| bite | Morsure | phys | 60 | 100 | 25 | 1–1 |
| scratch | Griffe | phys | 40 | 100 | 35 | 1–1 |
| mach_punch | Mach Punch | phys | 40 | 100 | 30 | 1–1 |
| peck | Picpic | phys | 35 | 100 | 35 | 1–1 |
| astonish | Étonnement | phys | 30 | 100 | 15 | 1–1 |
| leafage | Feuillage | phys | 40 | 100 | 40 | 1–2 |
| swift | Météores | spé | 60 | 100 | 20 | 1–2 |
| water_gun | Pistolet à O | spé | 40 | 100 | 25 | 1–2 |
| mud_slap | Coud'Boue | spé | 20 | 100 | 10 | 1–2 |
| ember | Flammèche | spé | 40 | 100 | 25 | 1–2 |

Le stage 01 d'exemple aura 3 Ratentif ennemis (niv. 3–5).

## Entités et composants

**Carte** — 1 entité :
- `MapInfo { int width, height, tileSize; std::filesystem::path backgroundPath; std::vector<entt::entity> tiles; }` — `tiles[y*width + x]` donne l'entité tuile en O(1). La texture du fond est gardée en `registry.ctx()`.

**Tuile** — 1 entité par case :
- `TileInfo { sf::Vector2i pos; TileModifier modifier; }` avec `enum class TileModifier { None, Attack, SpAttack, Defense, Heal, Wall, Water }` ; `Wall` et `Water` sont infranchissables (`isBlocked()`).
- `TileRange { enum class Kind { Move, Attack } kind; }` — ajouté/retiré dynamiquement ; présent = surlignage bleu (`Move`) ou rouge (`Attack`).

**Pokémon** — même composants pour alliés et ennemis :
- `PokemonInfo { int id; std::string name; int level; int experience; int movePoints; entt::entity tile; }`
- `PokemonStats { int hp, maxHp, attack, spAttack, defense, spDefense, speed; }`
- `PokemonSprite { sf::Texture* texture; sf::IntRect frame; }` — 1re frame face bas de la sheet Idle ; animations plus tard.
- `PokemonMovePool { std::array<entt::entity, 4> moves; int count; }`
- **`Playable`** (tag vide) : uniquement sur nos pokémon. Seuls les `Playable` sont sélectionnables. « Allié » = même statut `Playable` que le pokémon qui bouge, « ennemi » = statut différent (sert au blocage dans le BFS, et marchera aussi pour l'IA ennemie plus tard).

**Attaque** — 1 entité par attaque équipée par pokémon (PP propres à chaque pokémon) :
- `MoveInfo { std::string name; int pp, maxPp; int power; MoveCategory category; int accuracy; int rangeMin, rangeMax; }`

## RangeHelper
```cpp
namespace pe::RangeHelper {
  void showRanges(entt::registry& registry, entt::entity pokemon);   // pose les TileRange Move + Attack
  void clearRanges(entt::registry& registry);                        // registry.clear<TileRange>()
  std::vector<entt::entity> reachableTiles(entt::registry& registry, entt::entity pokemon);
  std::vector<entt::entity> attackTiles(entt::registry& registry, entt::entity pokemon,
                                        const std::vector<entt::entity>& from);
  entt::entity tileAt(entt::registry& registry, sf::Vector2i cell);  // entt::null si hors carte
  int distance(sf::Vector2i a, sf::Vector2i b);                      // Manhattan
}
```
`showRanges` : 1) `clearRanges` ; 2) BFS 4-directions depuis `PokemonInfo::tile`, limite `movePoints` ; `Blocked` et ennemis bloquent, alliés traversables sans arrêt → `TileRange{Move}` ; 3) depuis chaque case atteignable, cases à distance ∈ [plus petit rangeMin, plus grand rangeMax] des attaques, non déjà `Move` → `TileRange{Attack}`.

## Caméra
```cpp
struct CameraInfo {
  sf::Vector2f center;        // point du monde au centre de l'écran
  float zoom = 2.f;           // 2 = une tuile de 24 px fait 48 px à l'écran
  float minZoom = 1.f, maxZoom = 4.f;
  float edgeMargin = 20.f;    // bande en pixels écran près du bord qui déclenche le défilement
  float scrollSpeed = 400.f;  // pixels monde par seconde
};
namespace pe::CameraHelper {
  entt::entity createCamera(entt::registry& registry);   // centrée sur la carte, tag StageEntity
  void update(entt::registry& registry, const sf::RenderWindow& window, float dt);
  void zoomAt(entt::registry& registry, float delta);
  sf::View view(entt::registry& registry, const sf::RenderWindow& window);
}
```
`update` : souris à moins de `edgeMargin` d'un bord (et fenêtre active) → `center` se déplace de `scrollSpeed * dt` dans ce sens, puis est borné pour ne jamais montrer hors carte (carte plus petite que l'écran → centrée). `zoomAt` borné. `view` = taille fenêtre / zoom, centrée sur `center`.

## MouseHelper
```cpp
struct MouseInfo {                    // en registry.ctx()
  sf::Vector2i pixel;
  entt::entity hoveredTile = entt::null;
  entt::entity hoveredPokemon = entt::null;
  entt::entity selectedPokemon = entt::null;
};
namespace pe::MouseHelper {
  void update(entt::registry& registry, const sf::RenderWindow& window, sf::Vector2i pixel);
  std::optional<sf::Vector2i> pixelToCell(entt::registry& registry, const sf::RenderWindow& window, sf::Vector2i pixel); // via la vue caméra
  entt::entity hoveredTile(entt::registry& registry);
  entt::entity hoveredPokemon(entt::registry& registry);
  entt::entity pokemonOnTile(entt::registry& registry, entt::entity tile);
  void onLeftClick(entt::registry& registry);   // sur un Playable → sélection + showRanges ; ailleurs → désélection
  void onRightClick(entt::registry& registry);  // désélection + clearRanges
}
```
Surbrillance blanche sur la case survolée. Survoler un ennemi n'affiche rien pour l'instant (afficher sa portée au survol, comme FE, sera facile à ajouter plus tard).

## stageLoop
SFML est une bibliothèque, pas un moteur : elle ne fournit pas de `Update()` appelé automatiquement comme Unity. Elle donne les briques (`pollEvent`, `sf::Clock`, `clear/draw/display`) et c'est nous qui écrivons la boucle. On la découpe donc nous-mêmes en trois étapes façon Unity, pour que `stageLoop` reste lisible :
```cpp
void stageLoop(entt::registry& registry, sf::RenderWindow& window) {
  sf::Clock clock;
  while (window.isOpen() && stageRunning(registry)) {
    float dt = clock.restart().asSeconds();
    handleEvents(registry, window);   // ≈ callbacks d'input Unity
    update(registry, window, dt);     // ≈ Update()
    render(registry, window);         // ≈ rendu
  }
}
```
- `handleEvents` : `while (auto e = window.pollEvent())` → fermeture, `MouseMoved` → `MouseHelper::update`, clic gauche/droit → `onLeftClick`/`onRightClick`, molette → `CameraHelper::zoomAt`.
- `update` : `CameraHelper::update(registry, window, dt)` (plus tard : animations, IA, tours).
- `render` : `window.setView(CameraHelper::view(...))`, `clear`, `drawBackground` (fond de MapInfo), `drawTileRanges` (view<TileInfo, TileRange> → rectangle bleu/rouge translucide), `drawPokemons` (view<PokemonInfo, PokemonSprite>, seulement `tile != null`), `display`.
- `stageRunning` lit un flag en `registry.ctx()` (plus tard mis à faux par victoire/défaite). Fenêtre limitée à 60 FPS via `window.setFramerateLimit(60)`.
Monde dessiné avec la vue caméra ; un futur HUD utilisera `window.getDefaultView()`.

## Vérification
1. `cmake -S . -B build` puis `cmake --build build --config Debug`.
2. Lancer `build/Debug/PokemonEmblem.exe` avec le stage 01 (ton fond 10×15, quelques bonus, 4 starters en bas + 3 Ratentif en haut). La carte est plus petite que la fenêtre au zoom ×2 : elle est centrée, le défilement aux bords ne s'active qu'en zoomant. Vérifier que les 5 sprites (Évoli, Gobou, Ouisticram, Brindibou, Ratentif) s'affichent face bas, pieds sur leur case. Sans `background.png` : fond de remplacement coloré ; avec ton dessin : F1 pour vérifier l'alignement grille/dessin.
3. Caméra : souris au bord → défilement borné à la carte ; molette → zoom borné. Clic sur un starter → bleu qui contourne les `X`, s'arrête à `movePoints`, traverse un allié sans s'y arrêter, bloqué par un ennemi ; rouge autour selon la portée max. Clic sur un ennemi → rien n'est sélectionné. Clic droit efface.
4. Petit exécutable `tests` (sans framework) : BFS sur mini-cartes (mur, allié, ennemi, bord) ; `unloadStage` détruit carte/tuiles/ennemis mais pas le roster ; lecture d'un `.pmdmap` (murs/eau bloquants) ; rejet des données invalides (PNG de mauvaise taille, spawn sur mur/eau, attaque inconnue).


---

# Étape 2 — Interface (calque à droite) + phases joueur / ennemi

## Contexte
L'étape 1 est faite (voir `docs/PLAN.md`) : carte, tuiles, pokémon et attaques en entités EnTT ; caméra ; portées bleu/rouge au clic. Prochaines briques : **l'interface** et **le combat**. On commence par l'interface, et on prépare le combat avec un **cycle de tours** :
- Un calque d'interface (« papier transparent ») dessiné par-dessus le jeu, sur le **côté droit** de l'écran, avec deux éléments : **hoverDetails** (pokémon + case survolés, lus dans `MouseInfo`) et le **panneau de combat** (les attaques du pokémon survolé).
- `stageLoop` passe par deux phases : **joueur** puis **ennemi**. On change de phase quand tous nos pokémon ont bougé. La phase ennemie ne fait rien pour l'instant et rend la main au joueur.

Choix validés : clic sur une case bleue = le pokémon s'y déplace (téléportation) et **a fini son tour** ; tu fournis la police dans `res/fonts/` ; le panneau d'attaques suit le **pokémon survolé** (ennemis compris).

Hors périmètre : attaquer / dégâts (prochaine étape), animation de marche, IA ennemie, bouton « Attendre » / annulation.

Règle de code inchangée : helpers = fonctions libres dans un namespace avec `entt::registry&`, état dans des composants ou `registry.ctx()`.

## Phases (StageState)
`include/pe/components/StageComponents.hpp` :
```cpp
enum class Phase { Player, Enemy };
struct StageState {
  bool running = false;
  bool debugOverlay = false;
  Phase phase = Phase::Player;
  int turn = 1;
};
struct HasActed {};   // tag : ce pokémon a joué ce tour-ci
```
Nouveau helper `include/pe/PhaseHelper.hpp` / `src/PhaseHelper.cpp` :
```cpp
namespace pe::PhaseHelper {
  void startPlayerPhase(entt::registry&);   // retire HasActed de tous, phase = Player
  void startEnemyPhase(entt::registry&);    // phase = Enemy, désélection
  bool allPlayersActed(entt::registry&);    // tous les Playable placés sur la carte ont HasActed
  void update(entt::registry&);             // appelé dans update() de stageLoop
}
```
`update` : en phase joueur, si `allPlayersActed` → `startEnemyPhase`. En phase ennemie : rien à faire pour l'instant → `turn++` et `startPlayerPhase`. (Plus tard l'IA ennemie jouera ici, et on ne repassera au joueur qu'une fois tous les ennemis joués.)
`loadStage` démarre en phase joueur, tour 1.

## Déplacement (MouseHelper)
`onLeftClick`, uniquement en phase joueur :
1. Un pokémon est sélectionné et la case cliquée a `TileRange{Move}` → `PokemonInfo::tile = case`, ajoute `HasActed`, désélectionne. Cliquer sur sa propre case (qui est bleue) = rester sur place et finir son tour.
2. Sinon, clic sur un `Playable` sans `HasActed` → sélection + portées (comme aujourd'hui).
3. Sinon → désélection.
En phase ennemie, les clics sont ignorés. Un pokémon qui a joué est dessiné **grisé** (`sprite.setColor(130,130,130)`).

## Interface (calque)
Dessinée **après** le monde, avec `target.getDefaultView()` (coordonnées écran fixes). Panneau à droite de largeur fixe `kPanelWidth = 320` px, fond sombre semi-transparent.

**La carte ne passe plus sous le panneau** : la vue caméra reçoit un viewport réduit à la partie gauche (`CameraHelper::view` règle `setViewport` sur `(fenêtre − 320) / fenêtre`). `mapPixelToCoords` tient compte du viewport, donc la souris reste juste ; un pixel sur le panneau ne survole aucune case. Le défilement « bord droit » se déclenche au bord du panneau, pas de la fenêtre.

`Renderer.hpp` :
```cpp
void renderInterface(entt::registry&, sf::RenderTarget&);   // appelé à la fin de render()
```
Implémenté dans un nouveau `src/Interface.cpp` (namespace `pe::Renderer`, fonctions internes) :
- **Bandeau de phase** (haut du panneau) : « Tour 3 — Phase joueur », et « 2 / 4 pokémon ont joué ». En phase ennemie : « Phase ennemie ».
- **hoverDetails** (lit `MouseInfo::hoveredPokemon` et `hoveredTile`) :
  - Pokémon : portrait (`res/pokemon/XXXX/portrait*.png`, il y en a pour tes 5 pokémon), nom, niveau, camp (allié / ennemi), barre de PV `hp/maxHp`, Att / Déf / Att. spé / Déf. spé / Vit, PM, « a déjà joué » si `HasActed`.
  - Case : coordonnées et type en clair (Sol, Mur, Eau, « Bonus attaque », « Soin »…).
  - Rien survolé → section vide.
- **Panneau de combat** (pokémon survolé) : une ligne par attaque (jusqu'à 4) : nom, Phys./Spé., puissance, précision, `PP x/y`, portée (`1` ou `1–2`). Affichage seulement pour l'instant ; deviendra cliquable à l'étape combat.

Ressources : `PokemonSprite` gagne `const sf::Texture* portrait` (chargé par `PokemonFactory`, nullptr si absent). Police : nouveau struct `UiResources { std::optional<sf::Font> font; }` en ctx, chargé dans `initData` depuis le **premier `.ttf`/`.otf` trouvé dans `res/font/`**. Sans police : le panneau, les barres et les portraits s'affichent quand même, sans texte, avec un avertissement dans la console (le jeu ne plante pas, les tests non plus).

## Fichiers touchés
- `include/pe/components/StageComponents.hpp` — `Phase`, `StageState`, `HasActed`
- `include/pe/components/PokemonComponents.hpp` — `PokemonSprite::portrait`
- `include/pe/Resources.hpp` / `src/Resources.cpp` — `UiResources`, chargement police
- nouveaux `include/pe/PhaseHelper.hpp`, `src/PhaseHelper.cpp`, `src/Interface.cpp`
- `src/MouseHelper.cpp` — déplacement, phase, `HasActed`
- `src/CameraHelper.cpp` — viewport gauche, bord de défilement
- `src/Renderer.cpp` / `include/pe/Renderer.hpp` — grisé, `renderInterface`
- `src/Game.cpp` — `update` appelle `PhaseHelper::update`, `render` appelle `renderInterface`, `loadStage` démarre la phase joueur
- `src/PokemonFactory.cpp` — portrait
- `CMakeLists.txt` — nouveaux .cpp ; `tests/tests.cpp` — nouveaux tests
- `docs/PLAN.md` — ajout de cette étape

## Vérification
1. Tests (`pe_tests`) :
   - déplacer un pokémon sur une case bleue change sa tuile et ajoute `HasActed` ; une case non bleue est refusée ; un pokémon `HasActed` n'est plus sélectionnable ;
   - quand les 4 ont joué, `PhaseHelper::update` passe en phase ennemie puis revient en phase joueur au tour 2, sans aucun `HasActed` ;
   - en phase ennemie, `onLeftClick` ne fait rien.
2. Rendu hors écran (même méthode qu'à l'étape 1) : panneau à droite avec bandeau, hoverDetails d'un pokémon survolé, ses attaques, un pokémon grisé.
3. Dans le jeu : déplacer les 4 pokémon → le bandeau passe à « Tour 2 — Phase joueur » et tout le monde est de nouveau en couleur ; survoler un Ratentif affiche ses stats et ses 2 attaques ; la carte n'est jamais cachée sous le panneau, même en zoomant et en défilant.


---

# Étape 3 — Machine à états des actions + combat

## Contexte
À l'étape 2, le tour d'un pokémon tenait dans `MouseHelper::onLeftClick` (déplacement + `HasActed`) : peu clair, fragile, et inutilisable par une future IA. On sépare :
- **l'état du tour de chaque pokémon** → composant `ActionStateMachine` ;
- **les règles** (peut-il bouger ? attaquer ? que fait un clic ?) → `ActionStateHelper` ;
- **le calcul du combat** → `AttackHelper`.
La souris ne fait plus qu'appeler `ActionStateHelper::handleClick` / `handleCancel`.

Choix validés : chemins `Idle → Move → Attack → End`, `Idle → Move → End`, `Idle → Attack → End`, `Idle → End` ; à l'arrivée sur `End` → tag `HasActed` (le `PhaseHelper` actuel continue de marcher). Chaque pokémon a une **attaque équipée** (utilisée en défense, sélectionnée par défaut dans l'interface). Choix de l'attaque par **clic dans le panneau**. Formule **simple** (la formule Pokémon viendra avec les types). **KO** : ennemi détruit ; allié retiré de la carte pour le stage ; victoire / défaite.

Hors périmètre : IA ennemie (les ennemis ne jouent toujours pas), types, échange / objets (la machine est prête à recevoir d'autres actions), animations.

## Machine à états
`include/pe/components/ActionComponents.hpp` :
```cpp
enum class ActionState { Idle, Moved, End };
struct ActionStateMachine {
  ActionState state = ActionState::Idle;
  entt::entity originTile = entt::null;   // pour annuler le déplacement
};
```
`Attack` n'est pas un état qui dure : attaquer fait passer directement à `End` (depuis `Idle` ou `Moved`).
Posée au début de chaque phase joueur sur tous les alliés présents sur la carte (`PhaseHelper::startPlayerPhase`), retirée quand le tour finit.

`include/pe/ActionStateHelper.hpp` (fonctions libres, `entt::registry&`) :
```cpp
namespace pe::ActionStateHelper {
  bool canMove(registry, pokemon);                 // state == Idle
  bool canAttack(registry, pokemon);               // state Idle ou Moved et attaque équipée avec PP > 0
  bool canAttackTarget(registry, pokemon, target); // + ennemi à portée de l'attaque équipée depuis sa case actuelle
  bool canEnd(registry, pokemon);                  // state Idle ou Moved

  void moveTo(registry, pokemon, tile);            // Idle → Moved, mémorise originTile
  AttackResult attack(registry, pokemon, target);  // Idle/Moved → End (appelle AttackHelper)
  void endTurn(registry, pokemon);                 // → End + HasActed
  void cancelMove(registry, pokemon);              // Moved → Idle, retour à originTile

  void handleClick(registry, tile);                // appelé par MouseHelper::onLeftClick
  void handleCancel(registry);                     // appelé par MouseHelper::onRightClick
}
```
Les fonctions `moveTo`/`attack`/`endTurn` **vérifient elles-mêmes** leur `can…` : l'IA ennemie pourra les appeler plus tard sans passer par la souris.

`handleClick(tile)` selon la sélection et l'état :
| Situation | Clic sur | Effet |
|---|---|---|
| rien de sélectionné | allié pas `End` | sélection + portées |
| sélectionné, `Idle` | case bleue (autre que la sienne) | `moveTo` → `Moved` |
| sélectionné, `Idle` ou `Moved` | ennemi attaquable depuis sa case, pas encore cible | devient la cible (prévision à droite) |
| sélectionné, `Idle` ou `Moved` | l'ennemi déjà ciblé (ou bouton Attaquer) | `attack` → `End` |
| sélectionné, `Idle` ou `Moved` | sa propre case | `endTurn` (« passer ») |
| sélectionné | autre allié pas `End` | change de sélection (un allié `Moved` garde son état) |
| sélectionné | ailleurs | désélection |

`handleCancel` : une cible verrouillée → on la retire ; sinon sélectionné en `Moved` → `cancelMove` (reste sélectionné, revient en `Idle`) ; sinon désélection. Phase ennemie ou stage fini → rien.

## Portées selon l'état (RangeHelper)
`showRanges(registry, pokemon)` lit la machine :
- `Idle` : bleu = `reachableTiles` ; rouge = `attackTiles` depuis les cases bleues avec **l'attaque équipée**.
- `Moved` : pas de bleu ; rouge = `attackTiles` depuis **sa case actuelle** uniquement.
- `End` : rien.
`attackTiles(registry, pokemon, from, move)` prend désormais l'attaque en paramètre (au lieu de toutes les attaques). Changer d'attaque dans le panneau recalcule le rouge.

## Attaque équipée
`PokemonMovePool` gagne `int equipped = 0` (index dans `moves`). `ActionStateHelper::equipMove(registry, pokemon, index)` (refusé si PP = 0). Clic sur une attaque dans le panneau → `equipMove` sur le pokémon sélectionné. Si l'attaque équipée tombe à 0 PP, on équipe automatiquement la suivante qui a des PP.

## AttackHelper (combat)
```cpp
struct AttackResult { bool hit; int damage; bool ko;
                      bool countered; bool counterHit; int counterDamage; bool attackerKo; };
namespace pe::AttackHelper {
  int  damage(registry, attacker, move, defender);          // calcul pur, sans hasard
  int  hitChance(registry, attacker, move, defender);       // = précision de l'attaque pour l'instant
  AttackResult resolve(registry, attacker, move, defender); // un échange complet
}
```
**Dégâts** = `max(1, A + bonusCaseA + puissance/10 − (D + bonusCaseD))`
- Physique : A = Attaque, D = Défense. Spéciale : A = Att. spé., D = Déf. spé.
- Bonus de case lus via `PokemonInfo::tile` → `TileInfo::modifier` : case Attaque +2 (physique), case Att. spé. +2 (spéciale), case Défenses +2 au défenseur. Constantes dans `include/pe/CombatRules.hpp`.
- Ex. Évoli niv. 5 (Att 10) Charge (40) sur Ratentif niv. 4 (Déf 8) : 10 + 4 − 8 = **6** (Ratentif a 18 PV → 3 coups).

(Formule confirmée : attaque de l'attaquant − défense du défenseur.) L'attaque équipée du défenseur sert à la **riposte**, comme l'arme équipée dans Fire Emblem.

`resolve` :
1. Tirage de précision (`std::mt19937` stocké en `registry.ctx()`, graine fixe possible pour les tests), PP −1 même si raté.
2. Touché → PV − dégâts ; PV ≤ 0 → KO.
3. Si le défenseur survit, que l'attaquant est à portée de **l'attaque équipée du défenseur** et qu'elle a des PP → **riposte** (même calcul, peut mettre l'attaquant KO).
4. Le résultat est gardé en `ctx` (`LastCombat`) pour l'interface.

**Bonus de soin** : au début de la phase d'un camp, ses pokémon sur une case Soin récupèrent 10 % des PV max (min 1).

## KO et fin de stage
- Tag `Fainted`. Ennemi KO → détruit avec ses attaques. Allié KO → `tile = entt::null` + `Fainted` (reste dans le roster) ; `unloadStage` remet ses PV au max et retire `Fainted`.
- `StageState` gagne `enum class Outcome { None, Victory, Defeat } outcome`. Vérifié après chaque attaque : plus d'ennemis → Victoire ; plus d'alliés sur la carte → Défaite. Le bandeau l'affiche, les clics sont ignorés ; la fenêtre reste ouverte (pas encore de stage suivant).
- `allPlayersActed` ignore les `Fainted`.

## Interface : panneau gauche | terrain | panneau droit
`Layout` : deux panneaux de 300 px, la carte au milieu (680 px sur une fenêtre de 1280). Le viewport de la caméra est décalé (`left = 300 / largeur`) ; `MouseHelper::pixelToCell`, le défilement aux bords et `mapPixelToCoords` utilisent la zone centrale. Un pixel sur un panneau ne survole aucune case.

**Sélection et cible = composants tags** (à la place de `MouseInfo::selectedPokemon`) :
```cpp
struct Selected {};   // au plus une entité : l'allié en cours d'action
struct Targeted {};   // au plus une entité : l'ennemi verrouillé comme cible
```
Posés / retirés uniquement par `ActionStateHelper` (`select`, `deselect`, `setTarget`, `clearTarget`, qui garantissent l'unicité). `MouseInfo` ne garde que le survol (`hoveredTile`, `hoveredPokemon`). Le rendu (cadre jaune), `RangeHelper` et les panneaux lisent `registry.view<Selected>()` / `view<Targeted>()`.

> **Mise à jour :** panneau gauche = **alliés seulement** (l'allié `Selected`, sinon l'allié survolé) ; panneau droit = **ennemis seulement** (l'ennemi `Targeted`, sinon l'ennemi survolé, avec la prévision si un allié est sélectionné, sinon ses attaques). Les deux puces suivantes décrivent l'ancienne règle.

**Panneau gauche = « acteur »** — règle : *une entité a `Selected` ? on l'affiche ; sinon on affiche le survol.*
- Bandeau tour / phase / Victoire / Défaite en haut.
- Pas de `Selected` : affiche ce qui est **survolé** (pokémon + case), comme aujourd'hui.
- Une entité `Selected` : on affiche **elle**, quoi que survole la souris. Ses attaques sont **cliquables** (équiper), l'équipée est encadrée, celles à 0 PP grisées. Ligne d'état : « Peut se déplacer ou attaquer », « Déplacé : attaque ou clic sur lui pour passer — clic droit annule ».

**Panneau droit = « cible »** — règle : *une entité a `Selected` ? on affiche le survol ; sinon rien.*
- Pas de `Selected` : panneau vide (seul « Dernier combat » reste affiché en bas).
- `Selected` présent : affiche le pokémon / la case **survolés**. Si c'est un ennemi attaquable : **prévision** (« Charge : 6 dégâts, 100 % », PV après coup, riposte prévue ou non).
- Une entité `Targeted` (ennemi cliqué) : elle prend la place du survol, avec la prévision et un bouton **Attaquer**.
- En bas : « Dernier combat » (`LastCombat`) : touché / raté, dégâts, riposte, KO.

**Validation de l'attaque** — pour ne pas que ce soit trop long : la prévision s'affiche déjà au **survol**. Le 1er clic sur l'ennemi le verrouille comme cible, le **2e clic sur le même ennemi** (ou le bouton Attaquer) lance l'attaque. Changer d'attaque dans le panneau gauche met la prévision à jour ; clic droit retire la cible (un 2e clic droit annule le déplacement). Concrètement 2 clics sur l'ennemi : rapide, et pas d'attaque par erreur.

La cible n'est pas un état de la machine du pokémon : c'est le tag `Targeted` sur l'ennemi. `handleClick` sur un ennemi attaquable : s'il a déjà `Targeted` → `attack`, sinon → `setTarget`. Désélectionner retire aussi `Targeted`.

Les rectangles cliquables (attaques à gauche, bouton Attaquer à droite) sont calculés par une fonction de layout partagée entre le dessin et le test de clic (`Interface::hitTest(registry, window, pixel)` → `{type, index}`), pour que dessin et clic ne divergent jamais.

## Fichiers
- nouveaux : `components/ActionComponents.hpp`, `ActionStateHelper.hpp/.cpp`, `AttackHelper.hpp/.cpp`, `CombatRules.hpp`
- `components/PokemonComponents.hpp` (`equipped`, `Fainted`), `components/StageComponents.hpp` (`Outcome`, `LastCombat`)
- `MouseHelper.cpp` : n'appelle plus que `handleClick` / `handleCancel` / clic panneau → `equipMove`
- `RangeHelper.cpp` : portées selon l'état et l'attaque équipée
- `PhaseHelper.cpp` : pose les machines, soin, ignore `Fainted`
- `Layout.hpp` (deux panneaux), `CameraHelper.cpp` (viewport central), `StageComponents.hpp` (tags `Selected` / `Targeted`, `MouseInfo` sans `selectedPokemon`) ; `Renderer.cpp` / `PhaseHelper.cpp` / tests passent aux tags
- `Interface.cpp` (deux panneaux, `hitTest`), `Game.cpp` (RNG en ctx, `unloadStage`), `CMakeLists.txt`, `tests/tests.cpp`, `docs/PLAN.md`

## Vérification
1. Tests :
   - les 4 chemins de la machine ; transitions interdites refusées (bouger après avoir bougé ou attaqué, attaquer hors portée, attaquer avec 0 PP) ; `cancelMove` remet la case d'origine ; `End` pose `HasActed` ;
   - `damage` : cas chiffré Évoli / Ratentif, bonus de case attaquant et défenseur, minimum 1, physique vs spéciale ;
   - `resolve` avec graine fixe : PP −1, KO, riposte avec l'attaque équipée, pas de riposte hors portée ou si KO ;
   - KO ennemi détruit, KO allié retiré puis restauré par `unloadStage` ; victoire et défaite ;
   - soin en début de phase.
   - cible : 1er clic sur un ennemi = cible sans attaquer, 2e clic = attaque ; clic droit retire la cible puis annule le déplacement ; `hitTest` renvoie bien l'attaque / le bouton sous un pixel donné.
2. Rendu hors écran : survol sans sélection (gauche seulement), allié sélectionné + survol d'un ennemi (gauche verrouillée, prévision à droite), cible verrouillée avec bouton Attaquer.
3. En jeu : déplacer Ouisticram, choisir Flammèche dans le panneau gauche, 2 clics sur un Ratentif à 2 cases (pas de riposte, Ratentif n'a que du contact), puis au corps à corps (riposte) ; vaincre les 3 Ratentif → « Victoire ».
