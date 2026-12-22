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
  components/MapComponents.hpp     // MapInfo, TileInfo, TileRange, TileHoverRange (survol)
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


---

# Étape 4a — Expressions des portraits (préparation des dialogues)

## Contexte
Les dialogues (scènes d'avant niveau et répliques en combat) auront besoin d'afficher la bonne tête du pokémon qui parle : content, en colère, surpris… Aujourd'hui, `PokemonSprite::portrait` pointe sur la planche entière et l'interface affiche toujours la case (0,0). On charge donc, pour chaque pokémon, ses différentes expressions, et on lui donne une **expression courante** que l'interface (puis les dialogues) n'a qu'à lire.

## Ce que contiennent les planches (vérifié sur tes fichiers)
`res/pokemon/XXXX/portrait*.png` = 200×320 = 5 colonnes × 8 lignes de 40×40, format SpriteCollab :
- lignes 0-3 : 20 expressions dans un ordre fixe, regard vers la droite ; lignes 4-7 : versions retournées (optionnelles) — **on ne les charge pas** : pour regarder vers la gauche on affiche la version droite **en miroir** ;
- une case **vide (transparente)** = expression non dessinée. Gobou n'en a que 18, Ouisticram a ses versions retournées, etc.
Ordre (index = ligne × 5 + colonne) : Normal, Happy, Pain, Angry, Worried, Sad, Crying, Shouting, TearyEyed, Determined, Joyous, Inspired, Surprised, Dizzy, Special0, Special1, Sigh, Stunned, Special2, Special3.

## Choix : une planche + des rectangles, pas un PNG ni un chemin par expression
Les expressions sont des morceaux d'**une seule image**, déjà chargée une fois dans le `TextureCache`. Pour chaque expression, on garde donc le **rectangle** (`sf::IntRect`) où elle se trouve dans la planche :
- pas de 20 fichiers à découper, pas 20 textures en mémoire par pokémon ;
- un chemin ne servirait à rien au moment de dessiner (il faudrait recharger l'image).
Et plutôt qu'une `std::map`, un **`std::array` indexé par l'enum** : la liste d'expressions est fixe, l'accès est direct, et une case `std::optional` vide = expression absente.

## Nouveau code
`include/pe/components/PortraitComponents.hpp` :
```cpp
enum class Expression { Normal, Happy, Pain, Angry, Worried, Sad, Crying, Shouting, TearyEyed,
                        Determined, Joyous, Inspired, Surprised, Dizzy, Special0, Special1,
                        Sigh, Stunned, Special2, Special3, Count };

struct PokemonPortrait {
  const sf::Texture* sheet = nullptr;                                        // la planche entière
  std::array<std::optional<sf::IntRect>, size_t(Expression::Count)> faces;    // lignes 0-3, regard vers la droite
  Expression current = Expression::Normal;                                   // toujours une expression présente
};
```
`PokemonSprite::portrait` est retiré : le portrait a désormais son propre composant (le sprite de carte et le portrait d'interface/dialogue sont deux choses différentes).

`include/pe/PortraitHelper.hpp` / `src/PortraitHelper.cpp` (fonctions libres, `entt::registry&`) :
```cpp
namespace pe::PortraitHelper {
  PokemonPortrait load(entt::registry&, const std::filesystem::path& pokemonDir);  // planche + détection des cases non vides
  // Expression absente de la planche -> current = Normal (et renvoie false).
  bool setExpression(entt::registry&, entt::entity pokemon, Expression);
  bool hasExpression(entt::registry&, entt::entity pokemon, Expression);
  // Ce qu'il faut dessiner pour l'expression courante (nullopt si le pokémon n'a pas de planche).
  struct Face { const sf::Texture* sheet; sf::IntRect rect; };
  std::optional<Face> currentFace(entt::registry&, entt::entity pokemon);
  // Dessine la tête courante ; mirror = true pour regarder vers la gauche.
  void draw(entt::registry&, entt::entity pokemon, sf::RenderTarget&, sf::Vector2f pos, float scale, bool mirror);
  std::optional<Expression> fromString(std::string_view);   // "determined" -> Determined (pour les JSON de dialogue)
  std::string_view toString(Expression);
}
```
- Détection : `load` charge la planche dans un `sf::Image` et marque une case des lignes 0-3 présente si un de ses pixels n'est pas transparent. Fait une fois par pokémon créé (5 planches, négligeable).
- Comme `setExpression` retombe sur `Normal`, `current` désigne **toujours** une expression qui existe : le dessin n'a jamais de cas particulier à gérer.
- Miroir : `scale.x` négatif sur le `sf::Sprite` (avec l'origine décalée), aucune image en plus.
- `PokemonFactory::createPokemon` pose `PokemonPortrait` (remplace l'actuel `loadPortrait`).

## Interface
`drawPokemonDetails` (`src/Interface.cpp`) appelle `PortraitHelper::draw` au lieu de dessiner la case (0,0) :
- panneau gauche (alliés) : regard vers la droite, vers la carte ;
- panneau droit (ennemis) : en miroir, regard vers la gauche — les deux camps se font face, comme le feront les dialogues.
## Expression automatique : Pain sous un quart des PV
`PortraitHelper::updateFromHealth(registry, pokemon)` :
- PV < quart des PV max (`hp * 4 < maxHp`) → `setExpression(Pain)` (retombe sur `Normal` si la planche n'a pas Pain) ;
- sinon, si l'expression courante est `Pain` → retour à `Normal` (on ne touche pas une autre expression posée par un dialogue).

Appelée **après chaque coup qui touche**, pour la cible du coup : dans `AttackHelper::resolve`, après l'attaque (défenseur) et après la riposte (attaquant). Appelée aussi là où les PV remontent, pour que la tête suive : soin de case (`PhaseHelper`) et retour aux PV max en fin de stage (`unloadStage`).

## Fichiers
- nouveaux : `components/PortraitComponents.hpp`, `PortraitHelper.hpp/.cpp`
- `components/PokemonComponents.hpp` (retrait de `portrait`), `src/PokemonFactory.cpp`, `src/Interface.cpp`, `src/AttackHelper.cpp`, `src/PhaseHelper.cpp`, `src/Game.cpp`, `CMakeLists.txt`, `tests/tests.cpp`, `docs/PLAN.md`

## Vérification
1. Tests :
   - Gobou : `Normal`, `Happy`, `Determined` présents ; une expression vide de sa planche absente ;
   - `setExpression(Angry)` → `current == Angry`, `currentFace` renvoie le rectangle colonne 3, ligne 0 ;
   - `setExpression` d'une expression absente → renvoie false et `current == Normal` ;
   - `fromString` / `toString` aller-retour pour les 20 noms, nom inconnu → vide ;
   - une attaque qui fait passer le défenseur sous le quart de ses PV → `Pain` ; au-dessus du quart → reste `Normal` ; une riposte qui fait passer l'attaquant sous le quart → `Pain` pour lui ;
   - soin de case qui repasse au-dessus du quart → retour à `Normal` ; une expression autre que `Pain` (ex. `Angry`) n'est pas écrasée par le retour à la normale.
2. Rendu hors écran : Ouisticram à gauche avec `Determined`, Ratentif à droite en miroir (regard vers la gauche).


---

# Étape 4b — Animations des pokémon sur la carte (Idle, Walk, Faint, Hop)

## Contexte
Les pokémon sont aujourd'hui figés (1re image de Idle). On charge pour chaque espèce un **catalogue** de 4 animations (Idle, Walk, Faint, Hop — « Jump » n'existe pas dans ce format, Hop est le saut sur place) et on joue celles qui servent déjà : Idle en continu, Faint au KO, Hop à la sélection. Walk est chargée mais **pas encore jouée** : le déplacement case par case est retiré pour l'instant (le pokémon continue de se téléporter). Le combat aura plus tard sa propre mise en scène : rien pour l'instant.

On ajoute aussi une **règle globale de blocage des interactions du joueur**, qui servira à tout ce qui doit faire attendre (chute au KO maintenant, dialogues et animations de combat plus tard).

## Principe : les animations ne touchent pas aux règles
| Couche | Question | Change | Composant |
|---|---|---|---|
| Règles | Que peut-il encore faire ce tour ? | instantanément | `ActionStateMachine` (inchangée) |
| Animation | Quelle image de quelle planche ? | image par image | `Animator` (nouveau, permanent) |
| Blocage | Le joueur peut-il cliquer ? | tant que quelque chose doit être vu jusqu'au bout | tag `BlocksInput` (nouveau, global) |

## Ce que contiennent les fichiers (vérifié)
Pour les 5 pokémon, Idle / Walk / Hop existent, en **8 directions** (une ligne par direction : Bas, Bas-droite, Droite, Haut-droite, Haut, Haut-gauche, Gauche, Bas-gauche ; une colonne par image). Faint existe pour tous **sauf Ratentif**. Taille d'image et durées (en 1/60 s) dans `AnimData.xml`, ex. Idle de Gobou 24×40, 7 images : 38,2,2,5,3,3,2.

## Données : une seule struct pour toutes les animations
Pas une struct par animation : Idle, Walk, Faint et Hop sont décrites par la même struct de données `AnimationClip`, rangées dans un tableau indexé par l'enum `AnimId`.
`include/pe/components/AnimationComponents.hpp` :
```cpp
enum class AnimId { Idle, Walk, Faint, Hop, Count };
enum class Direction { Down, DownRight, Right, UpRight, Up, UpLeft, Left, DownLeft }; // = ligne dans la planche

struct AnimationClip {               // donnée pure : une animation d'une espèce
  const sf::Texture* sheet = nullptr;
  sf::Vector2i frameSize;
  std::vector<float> durations;      // secondes par image
  bool loop = true;                  // Idle, Walk : oui ; Faint, Hop : non
};
struct AnimationCatalog {            // les animations d'une espèce
  std::array<std::optional<AnimationClip>, size_t(AnimId::Count)> clips;   // vide = absente
};

struct Animator {                    // par pokémon, permanent : quelle image afficher
  const AnimationCatalog* catalog = nullptr;   // pointe dans l'AnimationLibrary
  AnimId current = AnimId::Idle;
  Direction facing = Direction::Down;
  int frame = 0;
  float elapsed = 0.f;
  bool finished = false;             // animation non bouclée arrivée au bout
};

struct Fainting { entt::entity tile; };  // KO en train de tomber : hors carte pour les règles, encore dessiné sur `tile`
```

**Durée de vie du catalogue** — même principe que le `TextureCache` existant :
```cpp
struct AnimationLibrary {            // dans registry.ctx(), créé par initData
  std::unordered_map<int, std::unique_ptr<AnimationCatalog>> bySpecies;    // clé = id Pokédex
};
```
- Créé la première fois qu'un pokémon de l'espèce est créé (`AnimationHelper::catalogFor`), puis réutilisé par tous les pokémon de l'espèce (3 Ratentif = 1 catalogue).
- Vit aussi longtemps que le registre (toute la partie), jamais effacé (quelques espèces). Les textures sont dans le `TextureCache`, même durée de vie.
- `unique_ptr` → l'adresse d'un catalogue ne bouge jamais même si la map grandit : l'`Animator` garde un simple pointeur sans risque, y compris pour le roster qui survit aux stages.

`PokemonSprite` est **supprimé** : le dessin lit directement l'`Animator`.

## Règle globale : blocage des interactions du joueur
Nouveau tag et nouveau helper, indépendants des animations :
```cpp
struct BlocksInput {};               // components/StageComponents.hpp

namespace pe::InputLock {
  bool isLocked(entt::registry&);    // = au moins une entité porte BlocksInput
}
```
- **Une seule règle pour tout le jeu** : tant qu'une entité porte `BlocksInput`, le joueur ne peut rien faire. Celui qui a besoin de faire attendre pose le tag, et le retire quand il a fini. Aujourd'hui : la chute au KO. Demain : une ligne de dialogue, une animation d'attaque, un déplacement case par case — sans toucher à la règle.
- **Qui la lit** :
  1. `ActionStateHelper::inputEnabled` = phase joueur **et** stage pas terminé **et** `!InputLock::isLocked`. `handleClick`, `handleCancel`, `confirmAttack` et `equipMove` (clic panneau via `MouseHelper::onLeftClick`) passent tous par là : **tous les clics de jeu sont ignorés**. Le survol, les panneaux et la caméra continuent.
  2. `PhaseHelper::update` : verrouillé → ne fait rien cette frame (la phase ennemie n'arrive pas en pleine chute).
- Hop ne pose **pas** `BlocksInput` : c'est un petit effet à la sélection, il ne doit pas empêcher de cliquer.

## AnimationHelper (fonctions libres, `entt::registry&`)
```cpp
namespace pe::AnimationHelper {
  const AnimationCatalog* catalogFor(entt::registry&, int pokemonId);  // AnimationLibrary, charge si besoin
  bool has(entt::registry&, entt::entity, AnimId);
  void play(entt::registry&, entt::entity, AnimId);                     // absente -> Idle ; repart à l'image 0
  void update(entt::registry&, float dt);                               // appelé à chaque frame
}
```
`update(dt)` :
- **Animator** : `elapsed += dt` ; dépasse la durée de l'image → image suivante. Bouclée → repart à 0 ; non bouclée → reste sur la dernière, `finished = true`. Hop fini → `play(Idle)`.
- **Fainting** : Faint `finished` → ennemi détruit avec ses attaques ; allié : `Fainting` et `BlocksInput` retirés, il n'est plus dessiné.

## Le KO
`AttackHelper::knockOut` :
- règles inchangées et instantanées : `tile = entt::null`, `checkOutcome` voit la victoire tout de suite ;
- s'il a Faint : pose `Fainting{case}` + `BlocksInput` et `play(Faint)` ; la destruction de l'ennemi se fait à la fin de l'animation ;
- s'il n'a pas Faint (Ratentif) : comme aujourd'hui, détruit tout de suite (ennemi) ou masqué (allié), rien ne bloque.

## Le dessin
`Renderer::drawPokemons` trie les pokémon à dessiner (ceux qui ont une case **ou** `Fainting`) par ligne, puis appelle pour chacun :
```cpp
void Renderer::drawPokemon(entt::registry&, entt::entity pokemon, sf::RenderTarget&);
```
1. **Où** : centre de `PokemonInfo::tile`, ou de `Fainting::tile` s'il tombe.
2. **Quelle image** : `clip = catalog->clips[animator.current]` ; rectangle = colonne `frame`, ligne `facing` → `{frame * w, int(facing) * h, w, h}`.
3. **Comment** : ombre de camp (bleu / rouge), sprite centré comme aujourd'hui (centre de l'image ~4 px au-dessus du point au sol, valable pour toutes les animations Donjon Mystère), grisé s'il a `HasActed`. Sans catalogue → le carré coloré actuel.
`drawPokemon` **ne décide rien** : il affiche l'état de l'Animator ; c'est `AnimationHelper::update` qui fait avancer les images.

## Où chaque animation se joue
- **Idle** : par défaut, en boucle, face au bas.
- **Faint** : au KO (bloquant).
- **Hop** : quand on sélectionne un allié (non bloquant).
- **Walk** : chargée, pas encore utilisée (servira au déplacement case par case et aux scènes).

## Fichiers
- nouveaux : `components/AnimationComponents.hpp`, `AnimationHelper.hpp/.cpp`, `InputLock.hpp/.cpp`
- `components/StageComponents.hpp` (`BlocksInput`), `components/PokemonComponents.hpp` (`PokemonSprite` retiré), `PokemonFactory.cpp` (pose `Animator`, `loadSprite` remplacé par `catalogFor`), `Renderer.hpp/.cpp` (`drawPokemon`), `ActionStateHelper.cpp` (`inputEnabled`, Hop à la sélection), `AttackHelper.cpp` (`knockOut` → `Fainting`), `PhaseHelper.cpp` (verrou), `Game.cpp` (`AnimationLibrary` en ctx, `update`), `CMakeLists.txt`, `tests/tests.cpp`, `docs/PLAN.md`

## Vérification
1. Tests (sans fenêtre, en appelant `AnimationHelper::update` avec des `dt` choisis) :
   - catalogue : Évoli a les 4 animations ; Ratentif n'a pas Faint ; tailles et durées lues dans `AnimData.xml` ; les 3 Ratentif partagent **le même** catalogue ;
   - Animator : change d'image aux bons instants ; Idle boucle ; Hop s'arrête puis revient à Idle ; `play(Faint)` sur Ratentif → Idle ;
   - InputLock : une entité avec `BlocksInput` → `handleClick`, `handleCancel`, `equipMove` ignorés et `PhaseHelper::update` ne change pas de phase ; tag retiré → tout refonctionne ;
   - Hop à la sélection ne bloque pas les clics ;
   - KO d'un allié avec Faint : bloque pendant la chute, puis plus dessiné ni bloquant ; KO de Ratentif (sans Faint) : détruit tout de suite, rien ne bloque ; victoire détectée dès le coup.
2. Rendu hors écran : un Idle à une image intermédiaire, un Hop, un Faint.
3. En jeu : les pokémon respirent (Idle), sélectionner un allié (il saute), mettre un allié KO par riposte (il tombe, les clics attendent la fin).


---

# Étape 5 — Déplacement : flèche de chemin + marche animée (asynchrone)

## Contexte
Aujourd'hui, cliquer une case bleue téléporte le pokémon. On veut, comme dans Fire Emblem :
1. pendant qu'un pokémon est sélectionné, **une flèche** qui montre le chemin jusqu'à la case bleue survolée ;
2. au clic, **la marche animée** case par case. La boucle du jeu continue de tourner (affichage, caméra, survol), les clics sont ignorés, et **c'est à la fin de la marche** — pas à la fin de `moveTo` — qu'on met à jour la machine à états (Idle → Moved) puis le reste (case, portées rouges).

## Principe de l'asynchrone (sans thread ni callback)
« Asynchrone » ici = **une action qui dure plusieurs images**. On la représente par un **composant temporaire** :
```
clic case bleue -> moveTo : vérifie, calcule le chemin, pose Walking + BlocksInput   (rien d'autre ne change)
images suivantes -> la boucle tourne normalement ; MovementHelper::update(dt) fait avancer Walking ;
                    les clics sont ignorés (règle globale BlocksInput, déjà en place)
dernière case    -> MovementHelper::update appelle ActionStateHelper::finishMove :
                    tile = arrivée, état Moved, originTile, portées rouges ; retire Walking + BlocksInput
```
La « suite » n'est pas un pointeur de fonction stocké : c'est le système qui fait avancer `Walking` qui, lorsqu'il le voit fini, appelle `finishMove`. Même modèle qu'on a déjà pour la chute au KO (`Fainting` fini → destruction). Pendant la marche, l'état reste `Idle` et `PokemonInfo::tile` reste la case de départ : **les règles ne changent qu'à l'arrivée**.

## Composants (`include/pe/components/MovementComponents.hpp`)
```cpp
// Sur l'allié sélectionné qui peut encore bouger : le chemin vers la case bleue survolée.
struct PathPreview {
  std::vector<entt::entity> path;   // cases à traverser, départ exclu ; vide = rien à montrer
};

// Marche en cours (action asynchrone).
struct Walking {
  std::vector<entt::entity> path;   // cases à traverser, départ exclu
  std::size_t next = 0;             // prochaine case visée
  sf::Vector2f position;            // position dessinée, en pixels monde
  float speed = 0.f;                // pixels par seconde, = kWalkTilesPerSecond * tileSize
};

// Morceaux de flèche (un PNG chacun).
enum class ArrowPiece { HeadFromTop, HeadFromBottom, HeadFromLeft, HeadFromRight,
                        Horizontal, Vertical,
                        CornerTopRight, CornerTopLeft, CornerBottomRight, CornerBottomLeft, Count };
```
(`MoveInfo` existe déjà pour les attaques, d'où le nom `PathPreview`.)

- `PathPreview` : posé par `ActionStateHelper::select` si le pokémon peut bouger (`canMove`) ; retiré par `deselect`, au début d'une marche et par `endTurn`.
- `Walking` : posé par `moveTo`, retiré par `finishMove`.

## Vitesse de marche : rapide
Constante unique `kWalkTilesPerSecond = 10.f` (dans un nouveau `include/pe/MovementRules.hpp`, comme `CombatRules.hpp`) :
- **10 cases par seconde** = 0,1 s par case (240 px/s avec des cases de 24 px), l'ordre de grandeur de Fire Emblem ;
- un déplacement typique de 4-6 cases dure **0,4 à 0,6 s**, le plus long possible ici (Ouisticram, 6 PM) 0,6 s ;
- l'animation Walk est accélérée pour suivre (`Animator` reçoit un multiplicateur de vitesse `speed = 2` pendant la marche) sinon les pattes « glissent » ;
- à régler en changeant une seule valeur.

## Les flèches dans `res/`
10 images 24×24 transparentes dans `res/ui/arrows/` (une par `ArrowPiece`), nommées par leurs connexions :
- **bouts** : `head_from_top.png`, `head_from_bottom.png`, `head_from_left.png`, `head_from_right.png` (la flèche arrive de ce côté et pointe à l'opposé) ;
- **corps** : `horizontal.png`, `vertical.png` ;
- **coins** : `corner_top_right.png`, `corner_top_left.png`, `corner_bottom_right.png`, `corner_bottom_left.png` (relie les deux côtés nommés).

Générées par un script gardé dans le projet, `res/tools/ArrowMaker/make_arrows.ps1` (System.Drawing, comme MapMaker) : bande bleu clair à bord blanc de 8 px centrée, pointe triangulaire. Tu peux relancer le script ou redessiner les PNG à la main : le jeu ne fait que les charger. Chargées une fois dans `initData` (struct `ArrowSprites` en ctx : un pointeur de texture par morceau, via le `TextureCache`).

## Code
`RangeHelper::pathTo(registry, pokemon, tile)` : même parcours en largeur que `reachableTiles` (mêmes règles : murs, eau, ennemis bloquent, alliés traversables), en retenant d'où vient chaque case ; on remonte depuis l'arrivée. Renvoie le plus court chemin, départ exclu (vide si inaccessible). `reachableTiles` et `pathTo` partagent le même BFS interne.

`include/pe/MovementHelper.hpp` (fonctions libres, `entt::registry&`) :
```cpp
namespace pe::MovementHelper {
  void updatePreview(entt::registry&);                       // recalcule PathPreview selon la case survolée
  std::vector<std::pair<entt::entity, ArrowPiece>> arrowPieces(entt::registry&, entt::entity start,
                                                               const std::vector<entt::entity>& path); // pur, testable
  void startWalk(entt::registry&, entt::entity pokemon, std::vector<entt::entity> path); // pose Walking + BlocksInput
  void update(entt::registry&, float dt);                    // fait avancer les Walking, appelle finishMove à l'arrivée
}
```
- `updatePreview` : pour l'entité qui a `PathPreview`, si la case survolée a `TileRange{Move}` et n'est pas la sienne → `path = pathTo(...)`, sinon `path` vide. Appelé dans `update()` après `MouseHelper::update`.
- `arrowPieces` : pour chaque case du chemin, regarde la case d'avant (et d'après) : dernière case → bout (`HeadFromX` selon le côté de la case précédente) ; sinon les deux côtés reliés → `Horizontal`, `Vertical` ou un coin.
- `update(dt)` : avance `position` vers le centre de `path[next]` à `speed` ; tourne `Animator::facing` vers cette case et joue Walk ; arrivé sur une case → `next++` ; plus de case → `ActionStateHelper::finishMove`.

`ActionStateHelper` :
- `moveTo(pokemon, tile)` : mêmes vérifications qu'aujourd'hui (`canMove`, case accessible) ; calcule `pathTo`, retire `PathPreview` et les portées, appelle `startWalk`. **Ne change ni la case ni l'état.**
- nouveau `finishMove(pokemon)` : `originTile = tile actuelle`, `tile = dernière case`, état `Moved`, `play(Idle)`, retire `Walking` + `BlocksInput`, recalcule les portées (rouge seul) si le pokémon est toujours sélectionné.
- `cancelMove` inchangé (retour instantané depuis `Moved`) ; pas d'annulation pendant la marche (clics bloqués).

## Dessin et boucle
- `Renderer::drawPathPreview(registry, target)` : une vue sur `PathPreview`, dessine chaque morceau de `arrowPieces` sur sa case. Dans `render`, après les cases bleues/rouges, avant le curseur et les pokémon.
- `Renderer::drawPokemon` : position = `Walking::position` si présent, sinon le centre de sa case ; tri d'affichage sur cette position (un pokémon qui descend passe devant).
- `Game.cpp` `update()` : caméra → `MovementHelper::update` → `AnimationHelper::update` → phases → souris → `MovementHelper::updatePreview`.
- `PhaseHelper::update` attend déjà tant que `BlocksInput` existe : pas de phase ennemie pendant une marche.

## Fichiers
- nouveaux : `components/MovementComponents.hpp`, `MovementHelper.hpp/.cpp`, `MovementRules.hpp`, `res/tools/ArrowMaker/make_arrows.ps1`, `res/ui/arrows/*.png` (10)
- `components/AnimationComponents.hpp` + `AnimationHelper.cpp` (`Animator::speed`, multiplicateur de vitesse, 1 par défaut),
- `RangeHelper.hpp/.cpp` (`pathTo`, BFS partagé), `ActionStateHelper.hpp/.cpp` (`moveTo`, `finishMove`, `PathPreview` dans `select`/`deselect`), `Renderer.hpp/.cpp` (`drawPathPreview`, position de marche), `Game.cpp` (ctx `ArrowSprites`, ordre de `update`, `render`, nettoyage dans `unloadStage`), `CMakeLists.txt`, `tests/tests.cpp`, `docs/PLAN.md`, `docs/tour-de-jeu.html` (section déplacement)

## Vérification
1. Tests (sans fenêtre) :
   - `pathTo` : cases adjacentes une à une, longueur = distance BFS, contourne l'eau, passe à travers un allié, vide si case inaccessible ;
   - `arrowPieces` : ligne droite → `Vertical`… + `HeadFromBottom` ; chemin en L → bon coin ; chemin d'une case → un seul bout ;
   - `PathPreview` : posé à la sélection, rempli quand on survole une case bleue, vide sur une case rouge ou sur soi, retiré à la désélection ;
   - vitesse : une marche de 5 cases est finie après 0,5 s de `update`, pas avant 0,45 s ;
   - marche : après `moveTo`, `tile` et état **inchangés**, `Walking` + `BlocksInput` posés, `handleClick` ignoré ; après assez de `update(dt)` → `tile` = arrivée, état `Moved`, `originTile` correct, plus de `Walking` ni de blocage, portées rouges seules ; `facing` = Droite quand la case suivante est à droite ;
   - `PhaseHelper::update` ne passe pas en phase ennemie pendant la marche du dernier allié.
2. Rendu hors écran : flèche en L vers une case bleue ; pokémon à mi-chemin entre deux cases en Walk de profil.
3. En jeu : sélectionner Ouisticram, promener la souris sur les cases bleues (la flèche suit), cliquer : il marche en tournant aux angles, puis on peut attaquer ou passer ; clic droit le ramène.


---

# Étape 6 — Deux types de stage : combat et cinématique

## Contexte
Un stage = un fond de carte + des pokémon. Jusqu'ici il n'existait que le **combat** (règles, machine à états, tours, interface, clics). On ajoute la **cinématique** : aucun clic du joueur (pour le moment), le JSON du stage contient un **script** (déplacements, animations, expressions, fondus, attentes) que le jeu lit et joue, puis le stage se termine tout seul. Exemple : une scène avant un combat.

Choix validés : pas encore de fichier de scénario, **`main()` enchaîne en dur une cinématique puis un combat** ; à la fin d'un combat on **sort de la boucle du stage** et on affiche Victoire / Défaite en attendant le choix du joueur (continuer / recommencer) ; chaque combat a **ses propres conditions** de victoire et de défaite ; pendant une cinématique, le joueur ne peut rien faire **pour le moment** ; les **dialogues viendront ensuite** (commande `say` dans le même moteur de script).

Prérequis : commiter l'étape 5 (déplacement) avant de commencer.

## Ce qu'on mutualise, ce qui diffère
| | Commun | Combat | Cinématique |
|---|---|---|---|
| Chargement | fond + `.pmdmap`, carte + cases, caméra, placement des pokémon, **instantané du roster** | bonus, spawns, ennemis, conditions, phase joueur tour 1 | `actors`, file du script |
| Entrées | fermer la fenêtre, F1 | clics carte / panneaux, clic droit, molette | aucune (pour le moment) |
| `update(dt)` | caméra, marches, animations, fondu | phases, souris, flèche, arrivées de marche, **conditions** | **file du script** |
| Dessin | fond, pokémon, fondu | bonus, bleu / rouge, flèche, curseur, panneaux | rien de plus : **même mise en page, panneaux non dessinés** |
| Fin de boucle | — | une condition atteinte | file vide |
| Déchargement | `StageEntity` détruits, roster hors carte, tags de stage retirés | PV des KO | `ScriptActor`, `Hidden` |

**Une seule boucle** `stageLoop` : `handleEvents / update / render`, chaque étape fait le commun puis appelle la partie du type (`switch` sur `StageState::type`).

## Comment tout s'imbrique dans la boucle
```
update(dt)
  commun : CameraHelper::update      MovementHelper::update (Walking)
           AnimationHelper::update   FadeHelper::update (ScreenFade)
  switch (type)
    Combat     -> CombatStage::update     : arrivées de marche, phases, souris, flèche, conditions
    Cinematic  -> CinematicStage::update  : file du script
```
**Le script ne fait rien bouger lui-même.** Une commande ne fait que **poser les mêmes composants** que le combat utilise : `walk` → `MovementHelper::startWalk` (pose `Walking`), `anim` → `AnimationHelper::play`, `fadeOut` → `ScreenFade`. Ce sont les systèmes communs (étape « commun » ci-dessus) qui les font avancer, en combat comme en cinématique. Le script se contente ensuite de **regarder** si c'est fini (plus de `Walking`, animation `finished`, fondu terminé).

## Organisation du code
- `StageState` gagne `enum class StageType { Combat, Cinematic } type` (champ `"type"` de `map.json`, `"combat"` par défaut).
- `src/Game.cpp` : le commun (`loadStage`, `stageLoop`, `unloadStage`, `runStage`).
- `src/CombatStage.cpp` (`pe::CombatStage` : `load`, `handleEvent`, `update`, `render`, `unload`) : le code combat actuel **déplacé**, pas réécrit.
- `src/CinematicStage.cpp` (`pe::CinematicStage`, même découpage) : le moteur de script.

## Les composants du roster selon le stage
- **Combat** — entrée : `tile` (spawn), Idle. Pendant : `ActionStateMachine`, `Selected`, `Targeted`, `HasActed`, `PathPreview`, `Walking`, `Fainting`, `Fainted`, `BlocksInput`. Sortie : tout est retiré.
- **Cinématique** — entrée : seuls les membres cités dans `actors` reçoivent `tile` et `ScriptActor { id }`. Pendant : `Walking`, `Hidden`. Sortie : `ScriptActor`, `Hidden`, `Walking` retirés.
- **Commun à la sortie** : `tile = null`, Idle face au bas, `StageEntity` détruits (figurants compris).
```cpp
struct ScriptActor { std::string id; };   // nom de l'acteur dans le script (CinematicComponents.hpp)
struct Hidden {};                          // pas dessiné
```

## La fin de marche, sans drapeau
Aujourd'hui `MovementHelper` appelle `ActionStateHelper::finishMove`, donc la marche dépend du combat. Plutôt qu'un booléen « marche de combat » dans `Walking`, on passe par un **composant événement** :
- à l'arrivée, `MovementHelper` fait la **fin commune** (case = arrivée, Idle, retire `Walking`, libère son verrou) et pose **`WalkFinished { entt::entity from; }`** (la case de départ) ;
- **`CombatStage::update`** consomme `view<WalkFinished, ActionStateMachine>` → `ActionStateHelper::finishMove` (état Moved, `originTile = from`, portées rouges), puis retire `WalkFinished` ;
- la cinématique n'a pas de machine à états : elle retire simplement les `WalkFinished`.
`MovementHelper` ne connaît plus du tout le combat.
`RangeHelper::pathBetween(registry, from, to)` : plus court chemin sans limite de points de mouvement, sans gêne des autres pokémon (chorégraphie) ; murs et eau infranchissables. Utilisé par `walk`.

## Blocage : un verrou compté
Une même entité peut bloquer pour plusieurs raisons en même temps (elle marche **et** joue une animation bloquante). `BlocksInput` devient un compteur, manipulé uniquement par `InputLock` :
```cpp
struct BlocksInput { int count = 0; };
namespace pe::InputLock {
  void acquire(entt::registry&, entt::entity);   // count++ (pose le composant si besoin)
  void release(entt::registry&, entt::entity);   // count-- ; retiré à 0
  bool isLocked(entt::registry&);                // inchangé : au moins un BlocksInput
}
```
`Walking`, `Fainting` et les animations bloquantes utilisent `acquire` / `release` (plus de `emplace` / `remove` directs).

## Animations : attendre la fin ou non
Toute animation peut être jouée **bloquante** ou non :
```cpp
enum class AnimWait { No, Yes };
void AnimationHelper::play(registry, pokemon, AnimId, AnimWait wait = AnimWait::No);
```
- `Yes` : `InputLock::acquire` au lancement ; à la fin d'une animation non bouclée, `AnimationHelper::update` fait `release`. `Animator` retient `blocking`.
- Combat : Hop à la sélection = `No` ; Faint au KO = `Yes` ; plus tard une attaque en scène = `Yes`.
- Cinématique : la commande `anim` a son option `"wait"` (le **script** attend la fin ou passe à la suite) ; c'est indépendant du blocage des clics, qui n'existent pas en cinématique.

## Le JSON et la file du script
Exemple livré, `res/stage/00_intro/map.json` (réutilise le fond du stage 01) :
```json
{
  "type": "cinematic",
  "background": "../01/background.png", "terrain": "../01/background.pmdmap",
  "actors": [
    { "id": "evoli",  "roster": 133, "x": 3, "y": 13 },
    { "id": "ouisti", "roster": 390, "x": 6, "y": 13 },
    { "id": "chef",   "pokemonId": 504, "level": 5, "x": 5, "y": 2, "hidden": true }
  ],
  "script": [
    { "do": "fadeIn", "seconds": 1.0 },
    { "do": "walk", "actor": "evoli",  "to": [4, 9], "wait": false },
    { "do": "walk", "actor": "ouisti", "to": [5, 9] },
    { "do": "waitAll" },
    { "do": "face", "actor": "evoli", "direction": "up" },
    { "do": "face", "actor": "ouisti", "direction": "up" },
    { "do": "show", "actor": "chef" },
    { "do": "anim", "actor": "chef", "name": "hop" },
    { "do": "expression", "actor": "ouisti", "name": "determined" },
    { "do": "anim", "actor": "ouisti", "name": "hop", "wait": false },
    { "do": "wait", "seconds": 0.8 },
    { "do": "fadeOut", "seconds": 1.0 }
  ]
}
```
- `actors` : `"roster": id` = un membre du roster (n° de Pokédex) ; `"pokemonId"` + `"level"` = un figurant (`StageEntity`). `facing`, `hidden` optionnels.
- Commandes : `wait`, `waitAll`, `walk` (`to`), `face`, `anim` (`idle` / `walk` / `hop` / `faint`), `expression`, `show`, `hide`, `fadeIn`, `fadeOut`. `"wait"` vrai par défaut.
- Chargement refusé si acteur inconnu, commande inconnue, case hors carte, membre du roster absent.

**Qui gère la file : `CinematicStage::update`**, en ctx :
```cpp
struct ScriptCommand { /* do, actor, to, seconds, name, direction, wait */ };
struct RunningCommand { ScriptCommand command; float elapsed; };
struct CinematicScript {
  std::deque<ScriptCommand> pending;    // la file, lue du JSON
  std::vector<RunningCommand> running;  // commandes démarrées, pas encore finies
};
```
À chaque image :
1. **nettoyer** : retirer de `running` celles qui sont finies (`isDone` : délai écoulé, plus de `Walking`, animation `finished`, fondu fini) ;
2. **avancer** : tant que la file n'est pas vide et qu'aucune commande de `running` n'est **bloquante** : `pop_front`, `start` (pose les composants), et la mettre dans `running` (une commande instantanée comme `face` / `show` / `expression` est finie tout de suite). `waitAll` = attendre que `running` soit vide ;
3. **finir** : file vide et `running` vide → `StageState::running = false`.

## Conditions de victoire / défaite (combat)
Par stage, dans `map.json` (valeurs par défaut si absent) :
```json
"victory": { "type": "defeatAll" },               // ou { "type": "surviveTurns", "turns": 5 }
"defeat":  { "type": "allAlliesKo" }              // ou { "type": "allyKo", "pokemonId": 390 }
```
- Stockées en ctx (`CombatConditions`), remplacent le calcul en dur de `AttackHelper::checkOutcome`.
- **Vérifiées à chaque image** dans `CombatStage::update`, **quand rien ne bloque** (`!InputLock::isLocked`) : un KO doit être vu tomber avant d'arrêter le stage, et « survivre N tours » est vu dès le changement de tour. C'est une poignée de comparaisons : vérifier à chaque image coûte rien et ne rate aucun moment, contrairement à « seulement en début de tour » (un KO en milieu de tour attendrait).
- Défaite prioritaire si les deux arrivent en même temps.
- Condition atteinte → `outcome` posé, `running = false` : on **sort de la boucle**.

## Fin de combat et écran de résultat
- Après `stageLoop`, si c'est un combat : **`showStageResult(registry, window, outcome)`**, une petite boucle à part qui dessine la dernière image du stage assombrie + « Victoire ! » ou « Défaite… » et un bouton **Continuer** (victoire) ou **Recommencer** (défaite), et attend le clic. Elle renvoie le choix.
- **Instantané du roster** (`RosterSnapshot` en ctx) pris au **chargement de chaque stage** (combat ou cinématique) : PV, PP, attaque équipée, expression. Recommencer → restauration avant de recharger.
  - C'est l'idée « jouer sur une copie du roster » **dans l'autre sens** : on joue sur le **vrai** roster et on garde la copie de côté ; victoire → on jette la copie (le roster est déjà à jour) ; défaite → on recopie la copie dans le roster.
  - La copie est de la **donnée pure** dans `registry.ctx()` (une liste `{ entité, PokemonStats, PP de chaque attaque, attaque équipée, expression }`), **pas des entités** : aucune vue ne la voit, il n'y a jamais deux roster dans le registre, et rien à fusionner après une victoire.
  - Copier les entités elles-mêmes obligerait au contraire à exclure les copies de toutes les vues (`PokemonInfo`, `Playable`…) et à réassocier les attaques à la fin.
- `main.cpp`, en dur en attendant un scénario :
```cpp
runStage(registry, window, roster, "res/stage/00_intro/map.json");          // cinématique
while (window.isOpen()) {
  const auto outcome = runStage(registry, window, roster, "res/stage/01/map.json"); // combat
  const auto choice = showStageResult(registry, window, outcome);
  if (choice == Choice::Retry) { restoreRosterSnapshot(registry); continue; }
  break;                                                                        // Continuer
}
```
`runStage` = `loadStage` + `stageLoop` + `unloadStage`.

## Fichiers
- nouveaux : `CombatStage.hpp/.cpp`, `CinematicStage.hpp/.cpp`, `FadeHelper.hpp/.cpp`, `components/CinematicComponents.hpp`, `res/stage/00_intro/map.json`
- docs : `docs/architecture.html` (**1** : il y a deux types de stage, ce qui est commun, l'enchaînement dans `main`), `docs/pokemon.html` (**2** : les composants d'un pokémon **selon le type de stage** — ce qui est toujours là, ce qui n'existe qu'en combat, ce qui n'existe qu'en cinématique), `docs/tour-de-jeu.html` (**3** : un tour d'un **stage de combat**, conditions de victoire / défaite et écran de résultat), nouveau `docs/cinematique.html` (**4** : les stages cinématiques, le JSON, la file du script, chaque commande, `wait`), barre de navigation à 4 entrées
- `Game.hpp/.cpp` (commun, `runStage`, `showStageResult`, snapshot), `main.cpp`, `StageComponents.hpp` (`StageType`, `ScreenFade`, `RosterSnapshot`, `CombatConditions`, `BlocksInput` compteur), `InputLock` (`acquire` / `release`), `MovementComponents.hpp` + `MovementHelper.cpp` (`WalkFinished`, fin commune), `ActionStateHelper.cpp` (`finishMove(pokemon, from)`), `AnimationHelper` + `AnimationComponents.hpp` (`AnimWait`, `blocking`), `AttackHelper.cpp` (`knockOut` via `acquire`, plus de `checkOutcome` en dur), `PhaseHelper.cpp`, `RangeHelper` (`pathBetween`), `Renderer.cpp` (`Hidden`, fondu), `Interface.cpp` (panneaux seulement en combat), `CMakeLists.txt`, `tests/tests.cpp`, `docs/PLAN.md`

## Vérification
1. Tests :
   - cinématique : chargement (acteurs, roster cité → `ScriptActor`, roster non cité hors carte, figurant, `hidden`) ; erreurs (acteur / commande inconnus) ;
   - file : `walk` bloquant / non bloquant + `waitAll`, `anim` avec et sans `wait`, `face`, `expression`, `show` / `hide`, `fadeIn` / `fadeOut` (alpha), fin → `running == false` ;
   - marche : en cinématique, pas de passage à Moved (`WalkFinished` simplement retiré) ; en combat, toujours Moved avec `originTile` correct ;
   - verrou compté : marche + animation bloquante sur la même entité → toujours verrouillé tant que l'une des deux dure ;
   - `play(..., AnimWait::Yes)` bloque jusqu'à la fin ; Hop ne bloque pas ;
   - conditions : `defeatAll`, `surviveTurns`, `allAlliesKo`, `allyKo` ; pas de fin tant qu'une chute bloque ; la boucle s'arrête ;
   - instantané : restauré après une défaite (PV, PP, attaque équipée) ;
   - tous les tests existants passent toujours.
2. Rendu hors écran : la cinématique à mi-fondu (panneaux vides), l'écran de résultat.
3. En jeu : la cinématique se joue seule, puis le combat ; gagner → écran Victoire → Continuer ; perdre → écran Défaite → Recommencer relance le combat dans l'état du début.

---

# Étape 7 — Les dialogues (fait)

- Une réplique = une entité `DialogueLine { speaker, text (sf::String, UTF-32), revealed }` + `StageEntity` + un verrou `InputLock`. Fermer = détruire l'entité.
- `DialogueHelper` (fonctions libres) : `open(speaker, utf8Text, expression?)`, `isOpen`, `current`, `isFullyRevealed`, `update(dt)` (40 lettres / s, `DialogueRules::kCharsPerSecond`), `confirm` (1er appui : tout afficher ; 2e : fermer), `close`.
- Boucle commune (`Game.cpp`) : Entrée (y compris pavé numérique) ou clic gauche → `confirm` seulement si une réplique est ouverte, et l'événement est consommé ; `DialogueHelper::update` ; `Renderer::drawDialogue` après les panneaux, avant le fondu.
- Boîte (`Interface.cpp`) : en bas entre les deux panneaux, 150 px ; portrait ×2, nom (bleu allié / rouge ennemi), texte coupé mot par mot, ▼ clignotant quand tout est affiché. Narrateur : sans portrait ni nom.
- Script : `{"do":"say","actor"?,"expression"?,"text"}` → `ScriptOp::Say`, toujours bloquant. Répliques ajoutées à `00_intro`.
- Fenêtre non redimensionnable : `sf::Style::Titlebar | sf::Style::Close`.
- Tests : ouverture / verrou / expression, défilement accentué, confirm en deux temps, clic de combat ignoré et phase figée, unload, `say` dans la file, erreurs de chargement.
- Règle : aucune commande git qui modifie le dépôt.

---

# Stage 1 : la grotte (fait)

- Stages de debug renommés : `res/stage/00_intro` → `res/stage/test_intro`, `res/stage/01` → `res/stage/test_combat`. Retirés de `main.cpp`, utilisés seulement par les tests.
- Nouvelle partie : `res/data/new_game.json` = Gobou, Ouisticram, Brindibou (Évoli viendra plus tard). `createNewGame(registry, starters = "res/data/new_game.json")` ; les tests passent `res/data/test_new_game.json` (les 4 starters).
- L'ancien stage 02 devient le stage 1 : `res/stage/01/` (fond Crystal Crossing + terrain) et `res/stage/01_intro/map.json` (cinématique d'entrée).
- `res/stage/01/map.json` : combat sur la même carte, sans case bonus ; alliés en bas (4,14) (5,14) (6,14) ; Ramboum niv. 6 en (5,1) et 3 Racaillou niv. 4 en (3,2) (7,2) (9,3) ; victoire `defeatAll`.
- Données : Racaillou (n° 74, roche, PM 3, Charge + Jet-Pierres) et l'attaque `rock_throw` (physique, 50, portée 1–2).
- `main.cpp` : `01_intro` puis `01` (Recommencer relance le combat).

---

# Étape 8 — Les entrées : nos propres événements et un curseur dans le jeu (fait)

- `InputManager` (classe créée dans `main`, seul fichier à lire `sf::Mouse`, `sf::Keyboard`, `sf::Joystick` et les événements SFML) : `collect(window, dt)` traduit le matériel en `InputEvent`, que le jeu lit avec `poll()`. `push()` sert aux tests. Touches en dur en haut de `InputManager.cpp`.
- `InputEvent` : `Accept`, `Cancel`, `CursorMove(position)`, `Zoom(crans)`, `ToggleDebug`, `Quit`.
- Le curseur est une entité (`Cursor { pixel, hoveredTile, hoveredPokemon }`), créée par `initData`, jamais détruite ; elle remplace `MouseInfo` (ctx). `MouseHelper` devient `CursorHelper` (`get`, `moveTo`, `refresh`, `clearHover`, `pixelToCell`, `cellToPixel`, `onAccept`).
- Souris, flèches, croix et stick déplacent le curseur de la même façon : librement, à 500 px/s pour les flèches (stick proportionnel, zone morte 20 %). La souris de Windows est cachée et suit le curseur.
- `handleInputEvent` (Game.cpp) : commun `Quit`, `ToggleDebug`, `CursorMove`, `Accept` sur une réplique ; combat `Accept` / `Cancel` / `Zoom`. `CameraHelper` défile d'après le curseur, et sait convertir pixel ↔ monde sans fenêtre (`pixelToWorld`, `worldToPixel`).
- `Renderer::drawCursor` dessine la flèche ; l'ancien `drawCursor` (cadres de case) devient `drawTileFrames`. Textes des panneaux : « valider » au lieu de « clic ».
- Docs : nouvelle section « Les entrées » dans `architecture.html` ; `tour-de-jeu.html`, `cinematique.html`, README (tableau des touches).

---

# Étape 9 — L'IA des ennemis : un système à notes (fait)

- Façon Larian (Divinity, BG3) : à chaque décision, l'IA énumère tous les coups avec les vraies règles, les note, joue le meilleur, puis recommence.
- Mêmes tuyaux pour les deux camps : en phase ennemie, `ActionStateMachine` sur les ennemis ; l'IA appelle `moveTo`, `equipMove`, `attack`, `endTurn` ; pas d'`InputEvent`.
- `AiHelper` (récolter) : `enemiesOnMap`, `unitsToAct`, `opponents`, `candidates` (cases atteignables × attaques × cibles à portée), `forecastFrom` (unité posée sur la case le temps du calcul), `threatsAgainst` / `dangerOn`, distances à pied (`opponentDistanceField`). `RangeHelper::moveCosts` ajouté.
- `AiScoreHelper` (noter) : `AiScore` détaillé, tout en PV ; `bestFor`, `best` (toutes les unités, départage stable).
- `AiWeights` par ennemi, archétypes `guard`, `brute`, `coward` (`"archetype"` dans map.json) ; un poids `death` (riposte mortelle) s'ajoute au tableau prévu. Drapeaux `AiDormant` (`"dormant": true`) et `AiPriorityTarget`.
- Une classe par niveau (`EnemyAi`, `"ai"` dans map.json, `EnemyAiFactory`, `IdleAi` par défaut, `EnemyBrain` dans le ctx). `Stage01Ai` : quand plus aucun ennemi n'est éveillé, les dormants se réveillent.
- `EnemyTurn` : `AiOrder` Focus → Move → Aim → Attack → End, pauses dans `AiRules.hpp`, plafond d'actions. Cadre orange sur l'ennemi qui joue, rouge sur sa cible.
- La grotte : deux Racaillou `brute` éveillés, Ramboum et le 3e Racaillou `guard` endormis.

---

# Animation Sleep (fait)

- `AnimId::Sleep` (boucle), lue dans `AnimData.xml` comme les autres ; présente chez les 9 espèces de `res/pokemon`.
- Les planches Sleep n'ont qu'une ligne (pas de directions) : `AnimationClip::rows` (hauteur de la planche / hauteur d'une image) ; `currentFrameRect` lit la ligne 0 quand la planche n'a pas la ligne de la direction.
- Script : `{"do": "anim", "name": "sleep"}`.
- Animation absente : ignorée au chargement, remplacée par Idle quand on la joue (pas de verrou, puisque Idle boucle).
- Tests : alignés sur les données du stage 1 (2 Racaillou, nombre de répliques et dernière expression lus dans le JSON).

---

# Étape 10 — Assommé, tremblement et décors (fait)

- `AnimId::KnockedOut` = `EventSleep` de PMDCollab (sprites complets seulement). Script `"name": "knockedOut"`. Animation absente : Idle, comme avant, sans vérification.
- `ShakeHelper` (ctx `ScreenShake`) : `start(seconds, strength)`, décalage pseudo-aléatoire reproductible qui décroît ; appliqué dans `CameraHelper::view`. Le fond, les pokémon et les décors de carte tremblent ; décors d'écran, interface et curseur restent fixes.
- Décors (`PropComponents.hpp`, `PropHelper`) : `res/props/<nom>/prop.json` (image ou planche, `durations`, `loop`, `origin`, `scale`), `PropLibrary` en ctx. Deux calques :
  - `Map` : en pixels de carte (cases dans les JSON), dessiné avec les pokémon et trié par profondeur (`Renderer::mapDrawOrder` / `drawMapObjects`) ;
  - `Screen` : en pixels de la zone de carte, au-dessus de la carte et des pokémon, sous l'interface (`drawScreenProps`), seul calque concerné par `scale`.
- `PropMotion` (`linear` / `fall`), images animées, `StageEntity`.
- Script : `shake`, `prop`, `moveProp`, `removeProp` ; `"props"` dans map.json (combat et cinématique), visuels seulement.
- `res/tools/PropMaker/make_rock.ps1` → `res/props/rock/` (4 images 32×32) ; `res/props/test_still/` (une image, pour les tests).
- `res/stage/test_props` : cinématique de démonstration (Gobou assommé, Ouisticram endormi, trois rochers, un rocher de carte).

---

# Étape 11 — Refonte de l'interface de combat (fait)

- Dessinée d'abord en maquette : `maquette/combat.html` ; décisions et choses à faire ensuite dans `maquette/a-faire.md`.
- Trois classes dans `pe/ui/`, créées pour l'image en cours puis jetées : `StageTitle`, `PokemonCombatInfo` (une par pokémon affiché, deux au maximum), `PrevisionInfo`. Outils communs en fonctions libres : `UiDraw`.
- `Interface::combatScreen` décide de ce qui est à l'écran ; le dessin et `hitTest` l'utilisent tous les deux.
- Panneaux vides cachés ; phase ennemie : le titre seul, même au survol.
- Prévision en bas de la carte, une ligne par action, avec la même barre de PV que les fiches. Survol : les deux lignes ; cible : bouton Attaquer en plus.
- Boutons Passer et Annuler déplacement (`confirmEndTurn`, `confirmCancelMove`). `CursorHelper::onAccept` interroge l'interface avant la carte.
- Case, état du pokémon et aide : en debug (F1) seulement. « Dernier combat » n'est plus affiché, `LastCombat` reste rempli.

---

# Étape 12 — La caméra de combat (fait)

- Zone utile (`Layout::usableArea`) : la carte sans le bandeau ni la prévision. `CameraInfo::center` est le point montré en son milieu ; bords noirs en haut et en bas, à tous les zooms.
- `CameraHelper` : file de plans (`CameraPath`, `CameraShot`), `moveTo`, `frame`, `ensureVisible`, `keepInside`, `follow`, `skip`. Un plan en cours porte un `InputLock` et vide le survol. Constantes : `CameraRules.hpp`.
- `CombatCamera::update` déduit de l'état du jeu ce qu'il faut montrer : ennemi ciblé et l'allié (le curseur suit la cible), ennemi qui joue, sa cible, retour à la vue du joueur.
- Zoom et défilement refusés hors `inputEnabled` ; pas de défilement sur un bouton, ni avant 0,15 s au bord ; vitesse en pixels d'écran.
- Ouverture : `"opening"` dans map.json (3 arrêts maximum), zoom de départ 2,5, `Accept` la passe, pas rejouée après « Recommencer » (`StageState::skipOpening`).
- Cinématiques : commandes `camera` et `cameraFollow`.
- Événement `Pan` (clic droit glissé, stick droit) : `RightDrag` sépare le clic du glissement, `CameraHelper::pan` range la demande, `CameraHelper::update` l'applique.

---

# Étape 13 — Les types (fait)

- `PokemonType` (18), `PokemonTypes` (1 ou 2 par pokémon), `MoveInfo::type`, `TypeHelper`.
- `TypeChart` en ctx : `multiplier[attaque][défenseur]`, lu au lancement dans `res/data/types.json` (écrit du côté du défenseur).
- Dégâts : formule des jeux, x1,5 pour une attaque de son type, x efficacité ; 0 si sans effet, sinon 1 minimum. Remplace la soustraction des étapes précédentes. Ni hasard ni critique.
- IA : une attaque sans effet n'est pas proposée.
- Fiche : icônes de type (`res/ui/types`) et de catégorie (`res/ui/categories`), attaques de 76 px. Prévision inchangée.
