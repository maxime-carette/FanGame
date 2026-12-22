// Tests sans framework : chaque CHECK qui echoue affiche la ligne, le code de sortie = nb d'echecs.
#include "pe/ActionStateHelper.hpp"
#include "pe/AnimationHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/Layout.hpp"
#include "pe/AttackHelper.hpp"
#include "pe/CinematicStage.hpp"
#include "pe/CombatRules.hpp"
#include "pe/CombatStage.hpp"
#include "pe/FadeHelper.hpp"
#include "pe/Database.hpp"
#include "pe/DialogueHelper.hpp"
#include "pe/Interface.hpp"
#include "pe/ui/UiDraw.hpp"

#include <SFML/Graphics/Text.hpp>
#include "pe/Game.hpp"
#include "pe/MapLoader.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/CameraRules.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/InputManager.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/PhaseHelper.hpp"
#include "pe/PokemonFactory.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/PropHelper.hpp"
#include "pe/Renderer.hpp"
#include "pe/ShakeHelper.hpp"
#include "pe/TypeHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/StageCommon.hpp"
#include "pe/ai/AiArchetypes.hpp"
#include "pe/ai/AiHelper.hpp"
#include "pe/ai/AiScoreHelper.hpp"
#include "pe/ai/EnemyAi.hpp"
#include "pe/components/AiComponents.hpp"
#include "pe/components/CameraComponents.hpp"
#include "pe/components/CinematicComponents.hpp"
#include "pe/components/CursorComponents.hpp"
#include "pe/components/DialogueComponents.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/CombatComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/PropComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// Roster des tests : les 4 starters (avec Evoli), sur lequel les stages de test sont ecrits.
static const fs::path kTestRoster = "res/data/test_new_game.json";

static int g_failures = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            ++g_failures;                                                                 \
            std::cerr << "  ECHEC ligne " << __LINE__ << " : " #cond << '\n';             \
        }                                                                                 \
    } while (0)

template <typename F>
static bool throws(F&& f)
{
    try {
        f();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

static void writeFile(const fs::path& path, const std::string& content)
{
    std::ofstream(path) << content;
}

// --- Mini-cartes pour le BFS -------------------------------------------------

static pe::MapLoader::Terrain terrainFrom(const std::vector<std::string>& rows)
{
    pe::MapLoader::Terrain t;
    t.height = static_cast<int>(rows.size());
    t.width = static_cast<int>(rows[0].size());
    for (const auto& row : rows) {
        for (char c : row) {
            t.cells.push_back(c == '#' ? pe::TileModifier::Wall
                              : c == '~' ? pe::TileModifier::Water
                                         : pe::TileModifier::None);
        }
    }
    return t;
}

static entt::entity addPokemon(entt::registry& r, int x, int y, int movePoints, bool playable, int rangeMin = 1,
                               int rangeMax = 1)
{
    const auto e = r.create();
    r.emplace<pe::PokemonInfo>(e, 0, "test", 1, 0, movePoints, pe::RangeHelper::tileAt(r, {x, y}));
    const auto move = r.create();
    r.emplace<pe::MoveInfo>(move, "move", 10, 10, 40, pe::MoveCategory::Physical, 100, rangeMin, rangeMax);
    pe::PokemonMovePool pool;
    pool.moves[pool.count++] = move;
    r.emplace<pe::PokemonMovePool>(e, pool);
    if (playable) {
        r.emplace<pe::Playable>(e);
    }
    return e;
}

static size_t reachable(entt::registry& r, entt::entity p)
{
    return pe::RangeHelper::reachableTiles(r, p).size();
}

static void testRanges()
{
    std::cout << "BFS / portees\n";
    {   // Terrain ouvert : losange de 13 cases pour 2 PM
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({".....", ".....", ".....", ".....", "....."}), 24, {});
        const auto p = addPokemon(r, 2, 2, 2, true);
        CHECK(reachable(r, p) == 13);
    }
    {   // Mur : on ne passe pas
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({".#..."}), 24, {});
        CHECK(reachable(r, addPokemon(r, 0, 0, 5, true)) == 1);
    }
    {   // Eau : on ne passe pas, on contourne
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({".~.", "..."}), 24, {});
        const auto p = addPokemon(r, 0, 0, 4, true);
        const auto tiles = pe::RangeHelper::reachableTiles(r, p);
        CHECK(tiles.size() == 5); // tout sauf l'eau (le coin haut-droit coute 4 en contournant)
        bool hasWater = false;
        for (auto t : tiles) {
            hasWater |= r.get<pe::TileInfo>(t).modifier == pe::TileModifier::Water;
        }
        CHECK(!hasWater);
    }
    {   // Ennemi : bloque le passage
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"....."}), 24, {});
        const auto p = addPokemon(r, 0, 0, 4, true);
        addPokemon(r, 2, 0, 4, false);
        CHECK(reachable(r, p) == 2);
    }
    {   // Allie : se traverse, mais on ne s'y arrete pas
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"....."}), 24, {});
        const auto p = addPokemon(r, 0, 0, 2, true);
        addPokemon(r, 1, 0, 4, true);
        CHECK(reachable(r, p) == 2); // depart + case 2
        r.get<pe::PokemonInfo>(p).movePoints = 1;
        CHECK(reachable(r, p) == 1);
    }
    {   // Bord de carte
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"...", "...", "..."}), 24, {});
        CHECK(reachable(r, addPokemon(r, 0, 0, 1, true)) == 3);
    }
    {   // Portee d'attaque 1-2 autour des cases de deplacement
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"......"}), 24, {});
        const auto p = addPokemon(r, 0, 0, 1, true, 1, 2);
        const auto move = pe::RangeHelper::reachableTiles(r, p);
        CHECK(move.size() == 2);
        CHECK(pe::RangeHelper::attackTiles(r, p, move, pe::AttackHelper::equippedMove(r, p)).size() == 2); // cases 2 et 3
    }
    {   // Attaque : un ennemi est vise, un allie non
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"....."}), 24, {});
        const auto p = addPokemon(r, 0, 0, 0, true, 1, 4);
        addPokemon(r, 2, 0, 0, true);
        addPokemon(r, 4, 0, 0, false);
        const auto tiles = pe::RangeHelper::attackTiles(r, p, pe::RangeHelper::reachableTiles(r, p),
                                                        pe::AttackHelper::equippedMove(r, p));
        CHECK(tiles.size() == 3); // cases 1, 3, 4
    }
    {   // showRanges / clearRanges posent et retirent les TileRange
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"....."}), 24, {});
        const auto p = addPokemon(r, 0, 0, 1, true, 1, 1);
        pe::RangeHelper::showRanges(r, p);
        size_t moveCount = 0, attackCount = 0;
        for (auto [e, range] : r.view<pe::TileRange>().each()) {
            (range.kind == pe::TileRange::Kind::Move ? moveCount : attackCount)++;
        }
        CHECK(moveCount == 2);
        CHECK(attackCount == 1);
        pe::RangeHelper::clearRanges(r);
        CHECK(r.view<pe::TileRange>().empty());
    }
}

static void testPmdmap(const fs::path& tmp)
{
    std::cout << "Lecture .pmdmap\n";
    writeFile(tmp / "t.pmdmap", "PMDMAP 1\ntileset x.png\nsize 3 2\nseed 1\nterrain\n#.~\r\n...\noverrides\n0 0 3 4\n");
    const auto t = pe::MapLoader::readPmdmap(tmp / "t.pmdmap");
    CHECK(t.width == 3 && t.height == 2);
    CHECK(t.cells[0] == pe::TileModifier::Wall);
    CHECK(t.cells[1] == pe::TileModifier::None);
    CHECK(t.cells[2] == pe::TileModifier::Water);
    writeFile(tmp / "short.pmdmap", "size 3 2\nterrain\n#.\n...\n");
    CHECK(throws([&] { pe::MapLoader::readPmdmap(tmp / "short.pmdmap"); }));
    CHECK(throws([&] { pe::MapLoader::readPmdmap(tmp / "absent.pmdmap"); }));

    // Le terrain du stage 01 : murs et eau infranchissables
    const auto stage = pe::MapLoader::readPmdmap("res/stage/test_combat/background.pmdmap");
    CHECK(stage.width == 10 && stage.height == 15);
    CHECK(pe::isBlocked(stage.cells[0]));
}

static void testStats()
{
    std::cout << "Stats au niveau\n";
    CHECK(pe::PokemonFactory::hpAtLevel(50, 5) == 20);   // Gobou niv. 5
    CHECK(pe::PokemonFactory::statAtLevel(70, 5) == 12);
}

static void testStage(const fs::path& tmp)
{
    std::cout << "Partie / stage\n";
    entt::registry r;
    pe::initData(r);
    const auto roster = pe::createNewGame(r, kTestRoster);
    CHECK(roster.size() == 4);
    for (auto p : roster) {
        CHECK(r.all_of<pe::Playable>(p));
        CHECK(r.get<pe::PokemonInfo>(p).level == 5);
        CHECK(r.get<pe::Animator>(p).catalog != nullptr); // animations Donjon Mystere trouvees
    }
    const size_t rosterMoves = r.view<pe::MoveInfo>().size();
    CHECK(rosterMoves == 14);

    pe::loadStage(r, roster, "res/stage/test_combat/map.json");
    CHECK(r.view<pe::MapInfo>().size() == 1);
    CHECK(r.view<pe::TileInfo>().size() == 150);
    CHECK(r.view<pe::PokemonInfo>().size() == 7);
    for (auto p : roster) {
        CHECK(r.get<pe::PokemonInfo>(p).tile != entt::null);
    }

    pe::unloadStage(r);
    CHECK(r.view<pe::MapInfo>().empty());
    CHECK(r.view<pe::TileInfo>().empty());
    CHECK(r.view<pe::PokemonInfo>().size() == 4);       // seuls nos pokemon restent
    CHECK(r.view<pe::MoveInfo>().size() == rosterMoves); // les attaques ennemies sont detruites
    for (auto p : roster) {
        CHECK(r.valid(p));
        CHECK(r.get<pe::PokemonInfo>(p).tile == entt::null);
    }

    // On peut recharger le stage apres l'avoir quitte
    pe::loadStage(r, roster, "res/stage/test_combat/map.json");
    CHECK(r.view<pe::PokemonInfo>().size() == 7);
    pe::unloadStage(r);

    const std::string terrain = fs::absolute("res/stage/test_combat/background.pmdmap").generic_string();
    const std::string background = fs::absolute("res/stage/test_combat/background.png").generic_string();

    // Spawn sur un mur -> erreur, et rien ne reste
    writeFile(tmp / "wall.json", R"({ "background": "none.png", "terrain": ")" + terrain +
                                     R"(", "playerSpawns": [ { "x": 0, "y": 0 } ], "enemies": [] })");
    CHECK(throws([&] { pe::loadStage(r, roster, tmp / "wall.json"); }));
    CHECK(r.view<pe::MapInfo>().empty());
    CHECK(r.view<pe::TileInfo>().empty());

    // Ennemi dans l'eau -> erreur
    writeFile(tmp / "water.json", R"({ "background": "none.png", "terrain": ")" + terrain +
                                      R"(", "playerSpawns": [], "enemies": [ { "pokemonId": 504, "x": 3, "y": 5 } ] })");
    CHECK(throws([&] { pe::loadStage(r, roster, tmp / "water.json"); }));

    // PNG de mauvaise taille -> erreur
    writeFile(tmp / "small.pmdmap", "size 5 5\nterrain\n.....\n.....\n.....\n.....\n.....\n");
    writeFile(tmp / "size.json", R"({ "background": ")" + background +
                                     R"(", "terrain": "small.pmdmap", "playerSpawns": [] })");
    CHECK(throws([&] { pe::loadStage(r, roster, tmp / "size.json"); }));

    // Pokemon inconnu -> erreur
    writeFile(tmp / "unknown.json", R"({ "background": "none.png", "terrain": ")" + terrain +
                                        R"(", "playerSpawns": [], "enemies": [ { "pokemonId": 9999, "x": 2, "y": 2 } ] })");
    CHECK(throws([&] { pe::loadStage(r, roster, tmp / "unknown.json"); }));
    CHECK(r.view<pe::PokemonInfo>().size() == 4);
}

static void testDatabase(const fs::path& tmp)
{
    std::cout << "Base de donnees\n";
    const auto db = pe::loadDatabase("res/data/pokemon.json", "res/data/moves.json");
    CHECK(db.species.size() == 8);                                  // + Racaillou, Embrylex
    CHECK(db.species.at(74).name == "Racaillou" && db.moves.contains("rock_throw"));
    CHECK(db.species.at(258).movePoints == 4);
    CHECK(db.moves.at("water_gun").category == pe::MoveCategory::Special);

    CHECK(db.species.at(722).types.count == 2 && db.species.at(722).types.types[1] == pe::PokemonType::Flying);
    CHECK(db.moves.at("bite").type == pe::PokemonType::Dark);

    writeFile(tmp / "moves.json", R"({ "tackle": { "name": "Charge", "type": "normal", "category": "physical", "power": 40,
                                        "accuracy": 100, "pp": 35, "rangeMin": 1, "rangeMax": 1 } })");
    writeFile(tmp / "bad_pokemon.json", R"({ "1": { "name": "X", "types": ["fire"], "base": { "hp": 1, "atk": 1, "def": 1,
                                        "spAtk": 1, "spDef": 1, "speed": 1 }, "movePoints": 3, "moves": ["foo"] } })");
    CHECK(throws([&] { pe::loadDatabase(tmp / "bad_pokemon.json", tmp / "moves.json"); }));
    writeFile(tmp / "five.json", R"({ "1": { "name": "X", "types": ["fire"], "base": { "hp": 1, "atk": 1, "def": 1, "spAtk": 1,
                                  "spDef": 1, "speed": 1 }, "movePoints": 3,
                                  "moves": ["tackle", "tackle", "tackle", "tackle", "tackle"] } })");
    CHECK(throws([&] { pe::loadDatabase(tmp / "five.json", tmp / "moves.json"); }));

    // Types : 1 ou 2, connus. La meme fiche passe quand ils sont bons.
    const auto typesFail = [&](const std::string& types) {
        writeFile(tmp / "types_pokemon.json", R"({ "1": { "name": "X", )" + types + R"( "base": { "hp": 1, "atk": 1,
                  "def": 1, "spAtk": 1, "spDef": 1, "speed": 1 }, "movePoints": 3, "moves": ["tackle"] } })");
        return throws([&] { pe::loadDatabase(tmp / "types_pokemon.json", tmp / "moves.json"); });
    };
    CHECK(!typesFail(R"("types": ["fire", "water"],)"));
    CHECK(typesFail(""));
    CHECK(typesFail(R"("types": [],)"));
    CHECK(typesFail(R"("types": ["fire", "water", "grass"],)"));
    CHECK(typesFail(R"("types": ["feu"],)"));
    for (const std::string type : {"", R"("type": "feu",)"}) {
        writeFile(tmp / "bad_moves.json", R"({ "tackle": { "name": "Charge", )" + type + R"( "category": "physical",
                  "power": 40, "accuracy": 100, "pp": 35, "rangeMin": 1, "rangeMax": 1 } })");
        CHECK(throws([&] { pe::loadDatabase(tmp / "types_pokemon.json", tmp / "bad_moves.json"); }));
    }
}

// --- Outils pour les tests sur le stage 01 -----------------------------------
// Roster : Evoli (3,12), Gobou (4,13), Ouisticram (5,13), Brindibou (6,12)
// Ratentif : niv. 3 (2,2), niv. 4 (5,2), niv. 5 (7,3)

static entt::entity tileAt(entt::registry& r, int x, int y)
{
    return pe::RangeHelper::tileAt(r, {x, y});
}

static entt::entity pokemonAt(entt::registry& r, int x, int y)
{
    return pe::CursorHelper::pokemonOnTile(r, tileAt(r, x, y));
}

// Clic gauche sur la case (x, y), puis on laisse finir une eventuelle marche (pour les tests
// qui ne regardent que le resultat ; testMovement verifie la marche pas a pas).
static void clickCell(entt::registry& r, int x, int y)
{
    pe::ActionStateHelper::handleClick(r, tileAt(r, x, y));
    pe::MovementHelper::update(r, 10.f);
    pe::CombatStage::consumeArrivals(r); // passage a Moved (fait par CombatStage::update en jeu)
}

// Place directement un pokemon (pour preparer une situation de test).
static void teleport(entt::registry& r, entt::entity pokemon, int x, int y)
{
    r.get<pe::PokemonInfo>(pokemon).tile = tileAt(r, x, y);
}

static void startStage(entt::registry& r, std::vector<entt::entity>& roster)
{
    pe::initData(r);
    r.ctx().get<pe::CombatRng>().engine.seed(42);
    roster = pe::createNewGame(r, kTestRoster);
    pe::loadStage(r, roster, "res/stage/test_combat/map.json");
}

static void testActions()
{
    std::cout << "Machine a etats des actions\n";
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    using pe::ActionState;
    namespace ash = pe::ActionStateHelper;
    const auto evoli = roster[0], gobou = roster[1], ouisti = roster[2], brindi = roster[3];

    // Tous les allies commencent en Idle
    for (auto p : roster) {
        CHECK(ash::stateOf(r, p) == ActionState::Idle);
    }
    CHECK(ash::canMove(r, evoli) && ash::canEnd(r, evoli));

    // Selection : tag Selected unique
    clickCell(r, 3, 12);
    CHECK(ash::selected(r) == evoli);
    CHECK(r.view<pe::Selected>().size() == 1);
    CHECK(!r.view<pe::TileRange>().empty());

    // Un ennemi n'est pas selectionnable, ni un mur
    CHECK(!ash::moveTo(r, evoli, tileAt(r, 0, 0)));

    // Chemin Idle -> Moved -> (annuler) -> Idle
    clickCell(r, 3, 10);
    CHECK(ash::stateOf(r, evoli) == ActionState::Moved);
    CHECK(r.get<pe::PokemonInfo>(evoli).tile == tileAt(r, 3, 10));
    CHECK(!ash::canMove(r, evoli));
    CHECK(!ash::moveTo(r, evoli, tileAt(r, 3, 9)));      // pas deux deplacements
    {   // en Moved : plus de bleu, seulement du rouge autour de sa case
        bool anyBlue = false;
        for (auto [e, range] : r.view<pe::TileRange>().each()) {
            anyBlue |= range.kind == pe::TileRange::Kind::Move;
        }
        CHECK(!anyBlue);
    }
    ash::handleCancel(r);
    CHECK(ash::stateOf(r, evoli) == ActionState::Idle);
    CHECK(r.get<pe::PokemonInfo>(evoli).tile == tileAt(r, 3, 12));
    CHECK(ash::selected(r) == evoli);

    // Chemin Idle -> Moved -> End
    clickCell(r, 3, 10);
    clickCell(r, 3, 10); // clic sur lui-meme = passer
    CHECK(ash::stateOf(r, evoli) == ActionState::End);
    CHECK(r.all_of<pe::HasActed>(evoli));
    CHECK(ash::selected(r) == entt::null);
    CHECK(!ash::canAttack(r, evoli) && !ash::canEnd(r, evoli) && !ash::endTurn(r, evoli));
    clickCell(r, 3, 10); // plus selectionnable
    CHECK(ash::selected(r) == entt::null);

    // Chemin Idle -> End
    clickCell(r, 6, 12);
    clickCell(r, 6, 12);
    CHECK(ash::stateOf(r, brindi) == ActionState::End);

    // Chemin Idle -> Attack -> End (Gobou place contre le Ratentif niv. 4)
    const auto ratentif4 = pokemonAt(r, 5, 2);
    teleport(r, gobou, 5, 3);
    clickCell(r, 5, 3);
    clickCell(r, 5, 2);                                   // 1er clic : cible, pas d'attaque
    CHECK(r.all_of<pe::Targeted>(ratentif4));
    CHECK(r.get<pe::PokemonStats>(ratentif4).hp == r.get<pe::PokemonStats>(ratentif4).maxHp);
    ash::handleCancel(r);                                 // clic droit : retire la cible seulement
    CHECK(r.view<pe::Targeted>().empty());
    CHECK(ash::selected(r) == gobou);
    clickCell(r, 5, 2);
    clickCell(r, 5, 2);                                   // 2e clic : attaque
    CHECK(ash::stateOf(r, gobou) == ActionState::End);
    CHECK(r.get<pe::PokemonStats>(ratentif4).hp < r.get<pe::PokemonStats>(ratentif4).maxHp);
    CHECK(r.ctx().get<pe::LastCombat>().valid);
    CHECK(r.view<pe::Targeted>().empty());

    // Chemin Idle -> Moved -> Attack -> End, a distance avec Flammeche (pas de riposte)
    const auto ratentif5 = pokemonAt(r, 7, 3);
    teleport(r, ouisti, 8, 7);
    clickCell(r, 8, 7);
    clickCell(r, 7, 5);                                   // deplacement a 2 cases du Ratentif
    CHECK(ash::stateOf(r, ouisti) == ActionState::Moved);
    CHECK(!ash::canAttackTarget(r, ouisti, ratentif5));   // Griffe (contact) equipee : hors portee
    CHECK(ash::equipMove(r, ouisti, 1));                  // Flammeche, portee 1-2
    CHECK(ash::canAttackTarget(r, ouisti, ratentif5));
    clickCell(r, 7, 3);
    ash::confirmAttack(r);                                // bouton Attaquer
    CHECK(ash::stateOf(r, ouisti) == ActionState::End);
    CHECK(!r.ctx().get<pe::LastCombat>().result.countered);

    // Tout le monde a joue : phase ennemie, puis retour au tour 2 avec des machines neuves
    pe::PhaseHelper::update(r, 0.f);
    CHECK(r.ctx().get<pe::StageState>().phase == pe::Phase::Enemy);
    clickCell(r, 4, 13);                                  // clics ignores
    CHECK(ash::selected(r) == entt::null);
    pe::PhaseHelper::update(r, 0.f);
    CHECK(r.ctx().get<pe::StageState>().turn == 2);
    for (auto p : roster) {
        CHECK(ash::stateOf(r, p) == ActionState::Idle);
    }
    CHECK(r.view<pe::HasActed>().empty());

    // Une attaque sans PP ne peut pas etre equipee
    auto& pool = r.get<pe::PokemonMovePool>(evoli);
    r.get<pe::MoveInfo>(pool.moves[2]).pp = 0;
    CHECK(!ash::equipMove(r, evoli, 2));

    pe::unloadStage(r);
}

// Le tableau des types et la formule de degats.
static void testTypes(const fs::path& tmp)
{
    std::cout << "Types\n";
    namespace th = pe::TypeHelper;
    namespace ah = pe::AttackHelper;

    // types.json est ecrit du cote du defenseur. Ici, les listes officielles du cote de l'attaquant.
    struct Row {
        std::string attack;
        std::vector<std::string> twice, half, none;
    };
    const std::vector<Row> official = {
        {"normal", {}, {"rock", "steel"}, {"ghost"}},
        {"fighting", {"normal", "rock", "steel", "ice", "dark"}, {"flying", "poison", "bug", "psychic", "fairy"}, {"ghost"}},
        {"flying", {"fighting", "bug", "grass"}, {"rock", "steel", "electric"}, {}},
        {"poison", {"grass", "fairy"}, {"poison", "ground", "rock", "ghost"}, {"steel"}},
        {"ground", {"poison", "rock", "steel", "fire", "electric"}, {"bug", "grass"}, {"flying"}},
        {"rock", {"flying", "bug", "fire", "ice"}, {"fighting", "ground", "steel"}, {}},
        {"bug", {"grass", "psychic", "dark"}, {"fighting", "flying", "poison", "ghost", "steel", "fire", "fairy"}, {}},
        {"ghost", {"ghost", "psychic"}, {"dark"}, {"normal"}},
        {"steel", {"rock", "ice", "fairy"}, {"steel", "fire", "water", "electric"}, {}},
        {"fire", {"bug", "steel", "grass", "ice"}, {"rock", "fire", "water", "dragon"}, {}},
        {"water", {"ground", "rock", "fire"}, {"water", "grass", "dragon"}, {}},
        {"grass", {"ground", "rock", "water"}, {"flying", "poison", "bug", "steel", "fire", "grass", "dragon"}, {}},
        {"electric", {"flying", "water"}, {"grass", "electric", "dragon"}, {"ground"}},
        {"psychic", {"fighting", "poison"}, {"steel", "psychic"}, {"dark"}},
        {"ice", {"flying", "ground", "grass", "dragon"}, {"steel", "fire", "water", "ice"}, {}},
        {"dragon", {"dragon"}, {"steel"}, {"fairy"}},
        {"dark", {"ghost", "psychic"}, {"fighting", "dark", "fairy"}, {}},
        {"fairy", {"fighting", "dragon", "dark"}, {"poison", "steel", "fire"}, {}}};
    CHECK(official.size() == pe::kTypeCount);
    const auto chart = th::loadChart("res/data/types.json");
    const auto has = [](const std::vector<std::string>& list, const std::string& id) {
        return std::find(list.begin(), list.end(), id) != list.end();
    };
    for (const auto& row : official) {
        for (std::size_t d = 0; d < pe::kTypeCount; ++d) {
            const std::string defender = th::id(static_cast<pe::PokemonType>(d));
            const float expected = has(row.twice, defender) ? 2.f : has(row.half, defender) ? 0.5f
                                 : has(row.none, defender) ? 0.f : 1.f;
            CHECK(chart.multiplier[static_cast<std::size_t>(th::fromId(row.attack))][d] == expected);
        }
    }
    CHECK(chart.names[static_cast<std::size_t>(pe::PokemonType::Fire)] == "Feu");

    // Erreurs : type manquant, type inconnu
    CHECK(throws([] { th::fromId("feu"); }));
    writeFile(tmp / "types.json", R"({ "fire": { "name": "Feu", "weaknesses": [], "resistances": [], "immunities": [] } })");
    CHECK(throws([&] { th::loadChart(tmp / "types.json"); }));
    writeFile(tmp / "types.json", R"({ "feu": {} })");
    CHECK(throws([&] { th::loadChart(tmp / "types.json"); }));

    // --- Degats, avec les pokemon du stage 01 ---
    entt::registry r;
    pe::initData(r);
    const auto make = [&](int id, int level) { return pe::PokemonFactory::createPokemon(r, id, level); };
    const auto moveOf = [&](entt::entity pokemon, int i) { return r.get<pe::PokemonMovePool>(pokemon).moves[i]; };
    const auto gobou = make(258, 5), ouisti = make(390, 5), brindibou = make(722, 5);
    const auto rac = make(74, 4), ramboum = make(294, 6);
    CHECK(r.ctx().get<pe::TypeIcons>().types[0] && r.ctx().get<pe::TypeIcons>().physical);

    CHECK(th::effectiveness(r, moveOf(gobou, 1), rac) == 4.f);          // Eau -> Roche / Sol
    CHECK(ah::damage(r, gobou, moveOf(gobou, 1), rac) == 36);           // (4*40*10/7/50 + 2) = 6, x1.5, x4
    CHECK(ah::damage(r, brindibou, moveOf(brindibou, 1), rac) == 24);
    CHECK(ah::damage(r, rac, moveOf(rac, 1), ouisti) == 14);
    CHECK(ah::damage(r, ramboum, moveOf(ramboum, 0), gobou) == 9);
    CHECK(th::sameType(r, brindibou, moveOf(brindibou, 2)));            // Picpic : son 2e type (Vol)
    CHECK(!th::sameType(r, gobou, moveOf(gobou, 0)));                   // Charge : pas de bonus

    // Sans effet : 0, pas le minimum
    CHECK(th::effectiveness(r, moveOf(ramboum, 1), ramboum) == 0.f);    // Spectre -> Normal
    CHECK(ah::damage(r, brindibou, moveOf(brindibou, 3), ramboum) == 0);
    CHECK(ah::damage(r, gobou, moveOf(gobou, 2), brindibou) == 0);      // Sol -> Plante / Vol : le x0 gagne

    // x0.25, et minimum 1
    auto& move = r.get<pe::MoveInfo>(moveOf(gobou, 0));
    move.type = pe::PokemonType::Fire;
    r.get<pe::PokemonTypes>(rac) = {{pe::PokemonType::Rock, pe::PokemonType::Water}, 2};
    CHECK(th::effectiveness(r, moveOf(gobou, 0), rac) == 0.25f);
    r.get<pe::PokemonStats>(gobou).attack = 0;
    CHECK(ah::damage(r, gobou, moveOf(gobou, 0), rac) == 1);
}

static void testCombat()
{
    std::cout << "Combat\n";
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    namespace ah = pe::AttackHelper;
    const auto evoli = roster[0], ouisti = roster[2];
    const auto ratentif4 = pokemonAt(r, 5, 2);
    const auto evoliCharge = ah::equippedMove(r, evoli);
    const auto ouistiEmber = r.get<pe::PokemonMovePool>(ouisti).moves[1];

    // Degats : Evoli niv. 5 (Att 10) Charge (40) contre Ratentif niv. 4 (Def 8) : 4*40*10/8/50 + 2 = 6, x1.5
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 9);
    // Speciale : Ouisticram (Att. spe 10) Flammeche (40) contre Def. spe 8
    CHECK(ah::damage(r, ouisti, ouistiEmber, ratentif4) == 9);
    // Bonus de case : attaquant sur case Attaque (6,6) +2, defenseur sur case Defenses (8,5) -2
    r.get<pe::PokemonStats>(evoli).attack = 11;             // a 10, l'arrondi cache le bonus
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 9);
    teleport(r, evoli, 6, 6);
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 10);
    teleport(r, ratentif4, 8, 5);
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 9);
    r.get<pe::PokemonStats>(evoli).attack = 10;
    // La case Att. spe. ne donne rien a une attaque physique
    teleport(r, evoli, 5, 9);
    teleport(r, ratentif4, 5, 2);
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 9);

    // Echange au contact : touche, riposte avec l'attaque equipee du defenseur, PP -1 des deux cotes
    teleport(r, evoli, 5, 3);
    const auto ratentifTackle = ah::equippedMove(r, ratentif4);
    const auto f = ah::forecast(r, evoli, evoliCharge, ratentif4);
    CHECK(f.damage == 9 && f.hitChance == 100 && f.counter && f.counterDamage == 6);
    auto result = ah::resolve(r, evoli, evoliCharge, ratentif4);
    CHECK(result.hit && result.damage == 9 && !result.defenderKo);
    CHECK(result.countered && result.counterHit && result.counterDamage == 6);
    CHECK(r.get<pe::PokemonStats>(ratentif4).hp == 17 - 9);
    CHECK(r.get<pe::PokemonStats>(evoli).hp == 20 - 6);
    CHECK(r.get<pe::MoveInfo>(evoliCharge).pp == 34);
    CHECK(r.get<pe::MoveInfo>(ratentifTackle).pp == 34);

    // Rate : PP -1 quand meme, pas de degats
    r.get<pe::MoveInfo>(evoliCharge).accuracy = 0;
    const int hpBefore = r.get<pe::PokemonStats>(ratentif4).hp;
    result = ah::resolve(r, evoli, evoliCharge, ratentif4);
    CHECK(!result.hit && r.get<pe::PokemonStats>(ratentif4).hp == hpBefore);
    CHECK(r.get<pe::MoveInfo>(evoliCharge).pp == 33);
    r.get<pe::MoveInfo>(evoliCharge).accuracy = 100;

    r.get<pe::PokemonStats>(ratentif4).hp = 17;
    r.get<pe::PokemonStats>(evoli).hp = 20;

    // Plus de PP : l'attaque suivante est equipee automatiquement
    r.get<pe::MoveInfo>(evoliCharge).pp = 1;
    ah::resolve(r, evoli, evoliCharge, ratentif4);
    CHECK(r.get<pe::PokemonMovePool>(evoli).equipped == 1);
    r.get<pe::PokemonMovePool>(evoli).equipped = 0;
    r.get<pe::MoveInfo>(evoliCharge).pp = 30;

    // KO ennemi : detruit avec ses attaques, pas de riposte
    const size_t movesBefore = r.view<pe::MoveInfo>().size();
    r.get<pe::PokemonStats>(ratentif4).hp = 1;
    result = ah::resolve(r, evoli, evoliCharge, ratentif4);
    CHECK(result.defenderKo && !result.countered);
    CHECK(!r.valid(ratentif4));
    CHECK(r.view<pe::MoveInfo>().size() == movesBefore - 2);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);

    // KO allie par riposte : retire de la carte, Fainted, reste dans le roster
    const auto ratentif3 = pokemonAt(r, 2, 2);
    teleport(r, evoli, 2, 3);
    r.get<pe::PokemonStats>(evoli).hp = 1;
    r.get<pe::MoveInfo>(evoliCharge).accuracy = 0; // Evoli rate, Ratentif riposte
    result = ah::resolve(r, evoli, evoliCharge, ratentif3);
    CHECK(result.countered && result.attackerKo);
    CHECK(r.valid(evoli) && r.all_of<pe::Fainted>(evoli));
    CHECK(r.get<pe::PokemonInfo>(evoli).tile == entt::null);
    r.get<pe::MoveInfo>(evoliCharge).accuracy = 100;

    // Soin : case Soin (1,9) au debut de la phase joueur, 10 % des PV max
    const auto gobou = roster[1];
    teleport(r, gobou, 1, 9);
    r.get<pe::PokemonStats>(gobou).hp = 5;
    pe::PhaseHelper::startPlayerPhase(r);
    CHECK(r.get<pe::PokemonStats>(gobou).hp == 7);
    CHECK(!r.all_of<pe::ActionStateMachine>(evoli)); // un KO ne rejoue pas

    // Victoire : on met KO les deux Ratentif restants
    for (auto enemy : {ratentif3, pokemonAt(r, 7, 3)}) {
        ah::knockOut(r, enemy);
    }
    pe::AnimationHelper::update(r, 1.f); // la chute d Evoli doit finir avant la fin du stage
    pe::CombatStage::checkConditions(r);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Victory);
    CHECK(!pe::ActionStateHelper::inputEnabled(r));

    // Apres le stage : l'allie KO revient avec tous ses PV
    pe::unloadStage(r);
    CHECK(!r.all_of<pe::Fainted>(evoli));
    CHECK(r.get<pe::PokemonStats>(evoli).hp == r.get<pe::PokemonStats>(evoli).maxHp);

    // Defaite : tous les allies KO
    pe::loadStage(r, roster, "res/stage/test_combat/map.json");
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);
    for (auto p : roster) {
        ah::knockOut(r, p);
    }
    pe::AnimationHelper::update(r, 1.f); // laisser les chutes se terminer
    pe::CombatStage::checkConditions(r);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Defeat);
    pe::unloadStage(r);
}

static void testInterface()
{
    std::cout << "Interface : ce qui est a l'ecran et zones cliquables\n";
    namespace ash = pe::ActionStateHelper;
    namespace ui = pe::Interface;
    using Kind = ui::Hit::Kind;
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const sf::Vector2u window{1280u, 720u};
    auto center = [](sf::FloatRect rect) { return sf::Vector2i(rect.position + rect.size / 2.f); };
    auto& cursor = pe::CursorHelper::get(r);
    auto& state = r.ctx().get<pe::StageState>();
    const auto evoli = roster[0], gobou = roster[1];
    const auto enemy = pe::CursorHelper::pokemonOnTile(r, tileAt(r, 5, 2));
    // Accept avec le curseur sur ce pixel ; `tile` = la case de la carte qui est dessous.
    auto acceptOn = [&](sf::Vector2i pixel, entt::entity tile) {
        cursor.pixel = pixel;
        cursor.hoveredTile = tile;
        pe::CursorHelper::onAccept(r, window);
    };

    // Rien : pas de fiche, pas de prevision, rien de cliquable
    cursor.hoveredPokemon = entt::null;
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(!screen.ally && !screen.enemy && !screen.prevision);
        CHECK(ui::hitTest(r, window, {150, 280}).kind == Kind::None);
    }

    // Survol : l'allie a gauche, l'ennemi a droite ; leurs attaques ne sont pas cliquables
    cursor.hoveredPokemon = evoli;
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(screen.ally && screen.ally->pokemon() == evoli && !screen.enemy && !screen.prevision);
        CHECK(screen.ally->box().position.x == 0.f && !screen.ally->passButton());
        CHECK(ui::hitTest(r, window, center(screen.ally->moveSlotRect(0))).kind == Kind::None);
    }
    cursor.hoveredPokemon = enemy;
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(!screen.ally && screen.enemy && screen.enemy->pokemon() == enemy && !screen.prevision);
        CHECK(screen.enemy->box().position.x == 980.f && !screen.enemy->passButton());
        CHECK(ui::hitTest(r, window, center(screen.enemy->moveSlotRect(0))).kind == Kind::None);
    }

    // Evoli selectionnee, ennemi survole mais trop loin : deux fiches, pas de prevision
    clickCell(r, 3, 12);
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(screen.ally && screen.enemy && !screen.prevision);
        // Ses attaques sont cliquables ; "Passer" est la, pas encore "Annuler deplacement"
        const auto hit = ui::hitTest(r, window, center(screen.ally->moveSlotRect(1)));
        CHECK(hit.kind == Kind::MoveSlot && hit.index == 1);
        CHECK(ui::hitTest(r, window, center(screen.ally->moveSlotRect(3))).index == 3);
        CHECK(screen.ally->passButton() && !screen.ally->cancelButton());
        CHECK(ui::hitTest(r, window, center(*screen.ally->passButton())).kind == Kind::PassButton);
        // 4 attaques + boutons : tout tient dans la fenetre, au-dessus des lignes de debug
        const auto pass = *screen.ally->passButton();
        CHECK(pass.position.y + pass.size.y < 720.f - 48.f);
    }

    // Une autre fiche alliee survolee ne remplace pas celle du selectionne
    cursor.hoveredPokemon = gobou;
    CHECK(ui::combatScreen(r, window).ally->pokemon() == evoli);

    // A portee et survole : prevision sans bouton, et le clic la traverse (un ennemi peut etre dessous)
    teleport(r, evoli, 5, 3);
    pe::RangeHelper::showRanges(r, evoli);
    cursor.hoveredPokemon = enemy;
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(screen.prevision && !screen.prevision->attackButton());
        const auto pixel = center(screen.prevision->box());
        CHECK(ui::hitTest(r, window, pixel).kind == Kind::None);
        acceptOn(pixel, tileAt(r, 5, 2));
        CHECK(ash::target(r) == enemy);
    }

    // Cible : bouton Attaquer ; a cote du bouton, le clic ne va pas a la carte
    cursor.hoveredPokemon = entt::null;
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(screen.enemy && screen.enemy->pokemon() == enemy);
        CHECK(screen.prevision && screen.prevision->attackButton());
        CHECK(ui::hitTest(r, window, center(*screen.prevision->attackButton())).kind == Kind::AttackButton);
        const sf::Vector2i beside(screen.prevision->box().position + sf::Vector2f{4.f, 4.f});
        CHECK(ui::hitTest(r, window, beside).kind == Kind::Panel);
        acceptOn(beside, tileAt(r, 0, 0));
        CHECK(ash::selected(r) == evoli && ash::target(r) == enemy); // sinon : deselection

        // Pendant un verrou (marche, chute) : pas de prevision
        pe::InputLock::acquire(r, gobou);
        CHECK(!ui::combatScreen(r, window).prevision);
        pe::InputLock::release(r, gobou);

        // Phase ennemie : plus rien, meme au survol
        state.phase = pe::Phase::Enemy;
        cursor.hoveredPokemon = enemy;
        const auto watching = ui::combatScreen(r, window);
        CHECK(!watching.ally && !watching.enemy && !watching.prevision);
        cursor.hoveredPokemon = entt::null;
        state.phase = pe::Phase::Player;

        // Attaquer : le combat a lieu, Evoli a fini
        acceptOn(center(*screen.prevision->attackButton()), tileAt(r, 0, 0));
        CHECK(r.ctx().get<pe::LastCombat>().valid && ash::stateOf(r, evoli) == pe::ActionState::End);
    }

    // Annuler deplacement, puis Passer
    pe::AnimationHelper::update(r, 10.f); // une chute eventuelle est finie
    const auto start = r.get<pe::PokemonInfo>(gobou).tile;
    clickCell(r, 4, 13);
    clickCell(r, 4, 11);
    CHECK(ash::selected(r) == gobou && ash::stateOf(r, gobou) == pe::ActionState::Moved);
    {
        const auto screen = ui::combatScreen(r, window);
        CHECK(screen.ally->cancelButton() && screen.ally->passButton());
        const auto cancel = *screen.ally->cancelButton(), pass = *screen.ally->passButton();
        CHECK(!cancel.findIntersection(pass));
        CHECK(pass.position.x + pass.size.x <= 300.f);
        acceptOn(center(cancel), entt::null);
        CHECK(r.get<pe::PokemonInfo>(gobou).tile == start && ash::stateOf(r, gobou) == pe::ActionState::Idle);
        CHECK(ash::selected(r) == gobou && !ui::combatScreen(r, window).ally->cancelButton());
    }
    acceptOn(center(*ui::combatScreen(r, window).ally->passButton()), entt::null);
    CHECK(ash::stateOf(r, gobou) == pe::ActionState::End && ash::selected(r) == entt::null);

    // Noms trop longs : le debut, puis "..."
    const sf::Font* font = pe::UiDraw::uiFont(r);
    CHECK(font != nullptr);
    if (font) {
        auto width = [&](const std::string& s) {
            return sf::Text(*font, sf::String::fromUtf8(s.begin(), s.end()), 15).getLocalBounds().size.x;
        };
        CHECK(pe::UiDraw::fitText(font, "Flammèche", 15, 128.f) == "Flammèche");
        const auto cut = pe::UiDraw::fitText(font, "Déflagration Ultime Suprême", 15, 128.f);
        CHECK(cut.rfind("Déflag", 0) == 0 && cut.size() > 3 && cut.substr(cut.size() - 3) == "...");
        CHECK(width(cut) <= 128.f);
        // Place prevue : 4 chiffres de degats entre le nom et la precision, "999 / 999" a cote de la barre
        CHECK(width("9999 dégâts") <= 104.f);
        CHECK(sf::Text(*font, "999 / 999", 14).getLocalBounds().size.x <=
              pe::UiDraw::kHpLineWidth - 28.f - pe::UiDraw::kHpBarWidth - 4.f);
    }
    pe::unloadStage(r);
}

static void testPortraits()
{
    std::cout << "Portraits / expressions\n";
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    namespace ph = pe::PortraitHelper;
    using pe::Expression;
    const auto evoli = roster[0], gobou = roster[1];
    const auto ratentif4 = pokemonAt(r, 5, 2);
    auto current = [&](entt::entity e) { return r.get<pe::PokemonPortrait>(e).current; };

    // Detection des cases dessinees
    CHECK(ph::hasExpression(r, gobou, Expression::Normal));
    CHECK(ph::hasExpression(r, gobou, Expression::Happy));
    CHECK(ph::hasExpression(r, gobou, Expression::Determined));
    CHECK(!ph::hasExpression(r, gobou, Expression::Special0)); // case vide de sa planche
    CHECK(!ph::hasExpression(r, ratentif4, Expression::Pain)); // Ratentif n'a que Normal

    // setExpression + rectangle dans la planche (Angry = colonne 3, ligne 0)
    CHECK(ph::setExpression(r, gobou, Expression::Angry));
    CHECK(current(gobou) == Expression::Angry);
    const auto face = ph::currentFace(r, gobou);
    CHECK(face && face->rect.position == sf::Vector2i(120, 0) && face->rect.size == sf::Vector2i(40, 40));
    // Expression absente -> Normal
    CHECK(!ph::setExpression(r, gobou, Expression::Special0));
    CHECK(current(gobou) == Expression::Normal);

    // Noms des JSON
    for (std::size_t i = 0; i < pe::kExpressionCount; ++i) {
        const auto e = static_cast<Expression>(i);
        CHECK(ph::fromString(ph::toString(e)) == e);
    }
    CHECK(ph::fromString("determined") == Expression::Determined);
    CHECK(!ph::fromString("inconnu").has_value());

    // Attaque qui laisse le defenseur au-dessus du quart : reste Normal
    teleport(r, gobou, 5, 3);
    const auto tackle = pe::AttackHelper::equippedMove(r, ratentif4);
    pe::AttackHelper::resolve(r, ratentif4, tackle, gobou);   // Gobou 20 -> 14
    CHECK(current(gobou) == Expression::Normal);
    // ... sous le quart (6 degats : 10 -> 4, et 4 * 4 < 20) : Pain
    r.get<pe::PokemonStats>(gobou).hp = 10;
    pe::AttackHelper::resolve(r, ratentif4, tackle, gobou);
    CHECK(r.get<pe::PokemonStats>(gobou).hp == 4);
    CHECK(current(gobou) == Expression::Pain);

    // Riposte qui fait passer l'attaquant sous le quart : Pain pour lui
    teleport(r, evoli, 4, 2);
    r.get<pe::PokemonStats>(evoli).hp = 7;
    r.get<pe::PokemonStats>(ratentif4).hp = 17;
    const auto result = pe::AttackHelper::resolve(r, evoli, pe::AttackHelper::equippedMove(r, evoli), ratentif4);
    CHECK(result.countered && result.counterHit);
    CHECK(current(evoli) == Expression::Pain);

    // Pokemon sans Pain : sous le quart, il reste Normal
    r.get<pe::PokemonStats>(ratentif4).hp = 1;
    pe::PortraitHelper::updateFromHealth(r, ratentif4);
    CHECK(current(ratentif4) == Expression::Normal);

    // Soin de case qui repasse au-dessus du quart : retour a Normal (Gobou 4 -> 6, 6 * 4 >= 20)
    teleport(r, gobou, 1, 9);
    pe::PhaseHelper::startPlayerPhase(r);
    CHECK(r.get<pe::PokemonStats>(gobou).hp == 6);
    CHECK(current(gobou) == Expression::Normal);

    // Une autre expression (posee par un dialogue) n'est pas ecrasee par le retour a la normale
    ph::setExpression(r, gobou, Expression::Angry);
    ph::updateFromHealth(r, gobou);
    CHECK(current(gobou) == Expression::Angry);

    // Fin de stage : un KO revient avec tous ses PV et quitte Pain
    pe::AttackHelper::knockOut(r, evoli);
    pe::unloadStage(r);
    CHECK(current(evoli) == Expression::Normal);
}

static void testAnimations()
{
    std::cout << "Animations / blocage\n";
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    namespace anim = pe::AnimationHelper;
    namespace ash = pe::ActionStateHelper;
    using pe::AnimId;
    const auto evoli = roster[0], gobou = roster[1];
    auto& gobouAnim = r.get<pe::Animator>(gobou);

    // Catalogues : lus dans AnimData.xml, un par espece
    const auto* evoliCat = r.get<pe::Animator>(evoli).catalog;
    for (auto id : {AnimId::Idle, AnimId::Walk, AnimId::Faint, AnimId::Hop, AnimId::Sleep}) {
        CHECK(evoliCat->clips[static_cast<size_t>(id)].has_value());
    }
    const auto& walk = *evoliCat->clips[static_cast<size_t>(AnimId::Walk)];
    CHECK(walk.frameSize == sf::Vector2i(40, 48) && walk.durations.size() == 7 && walk.loop);
    const auto r3 = pokemonAt(r, 2, 2), r4 = pokemonAt(r, 5, 2), r5 = pokemonAt(r, 7, 3);
    CHECK(!anim::has(r, r4, AnimId::Faint));                                     // Ratentif n'a pas Faint
    CHECK(r.get<pe::Animator>(r3).catalog == r.get<pe::Animator>(r4).catalog);    // meme catalogue partage
    CHECK(r.get<pe::Animator>(r4).catalog == r.get<pe::Animator>(r5).catalog);

    // Animator : Idle de Gobou = 38,2,2,5,3,3,2 (1/60 s)
    CHECK(gobouAnim.current == AnimId::Idle && gobouAnim.frame == 0);
    anim::update(r, 0.60f);
    CHECK(gobouAnim.frame == 0);
    anim::update(r, 0.05f);   // 0.65 s > 38/60
    CHECK(gobouAnim.frame == 1);
    CHECK(anim::currentFrameRect(r, gobou) == sf::IntRect({24, 0}, {24, 40})); // colonne 1, ligne Bas
    anim::update(r, 0.30f);   // 0.95 s > 55/60 : Idle boucle
    CHECK(gobouAnim.current == AnimId::Idle && gobouAnim.frame == 0);

    // Sleep : une planche d'une seule ligne (pas de directions), qui boucle
    const auto& sleep = *evoliCat->clips[static_cast<size_t>(AnimId::Sleep)];
    CHECK(sleep.rows == 1 && sleep.loop && sleep.frameSize == sf::Vector2i(32, 24));
    CHECK(walk.rows == 8);
    auto& evoliAnim = r.get<pe::Animator>(evoli);
    anim::play(r, evoli, AnimId::Sleep, pe::AnimWait::Yes);
    CHECK(evoliAnim.current == AnimId::Sleep && !pe::InputLock::isLocked(r)); // boucle : ne bloque jamais
    evoliAnim.facing = pe::Direction::Left;
    CHECK(anim::currentFrameRect(r, evoli).position.y == 0);                // toujours la ligne 0
    anim::update(r, 0.6f);                                                   // 30/60 s : image suivante
    CHECK(evoliAnim.frame == 1 && anim::currentFrameRect(r, evoli) == sf::IntRect({32, 0}, {32, 24}));
    evoliAnim.facing = pe::Direction::Down;
    anim::play(r, evoli, AnimId::Idle);

    // Animation absente -> Idle
    anim::play(r, r4, AnimId::Faint);
    CHECK(r.get<pe::Animator>(r4).current == AnimId::Idle);

    // Hop a la selection : ne bloque pas, revient a Idle
    clickCell(r, 4, 13);
    CHECK(gobouAnim.current == AnimId::Hop);
    CHECK(ash::inputEnabled(r));
    clickCell(r, 4, 11);                       // on peut deplacer pendant le saut
    CHECK(ash::stateOf(r, gobou) == pe::ActionState::Moved);
    anim::update(r, 0.5f);                     // Hop = 24/60 s
    CHECK(gobouAnim.current == AnimId::Idle);
    ash::handleCancel(r);
    ash::deselect(r);

    // Regle globale : une entite avec BlocksInput bloque tout
    const auto lock = r.create();
    r.emplace<pe::BlocksInput>(lock);
    CHECK(pe::InputLock::isLocked(r) && !ash::inputEnabled(r));
    clickCell(r, 3, 12);
    CHECK(ash::selected(r) == entt::null);
    CHECK(!ash::equipMove(r, evoli, 1));
    for (auto p : roster) {
        r.emplace_or_replace<pe::HasActed>(p);
    }
    pe::PhaseHelper::update(r, 0.f);
    CHECK(r.ctx().get<pe::StageState>().phase == pe::Phase::Player); // pas de changement de phase
    r.destroy(lock);
    CHECK(!pe::InputLock::isLocked(r));
    CHECK(ash::equipMove(r, evoli, 1));
    pe::PhaseHelper::update(r, 0.f);
    CHECK(r.ctx().get<pe::StageState>().phase == pe::Phase::Enemy);
    pe::PhaseHelper::update(r, 0.f);                // retour phase joueur, tour 2

    // KO d'un allie qui a Faint : hors carte tout de suite, dessine et bloquant pendant la chute
    pe::AttackHelper::knockOut(r, evoli);
    CHECK(r.get<pe::PokemonInfo>(evoli).tile == entt::null && r.all_of<pe::Fainted>(evoli));
    CHECK(r.all_of<pe::Fainting>(evoli) && r.get<pe::Animator>(evoli).current == AnimId::Faint);
    CHECK(!ash::inputEnabled(r));
    anim::update(r, 0.3f);                     // Faint = 34/60 s
    CHECK(r.all_of<pe::Fainting>(evoli));
    anim::update(r, 0.4f);
    CHECK(!r.all_of<pe::Fainting>(evoli) && !pe::InputLock::isLocked(r));
    CHECK(r.valid(evoli) && ash::inputEnabled(r));

    // KO d'un Ratentif (sans Faint) : detruit tout de suite, rien ne bloque
    pe::AttackHelper::knockOut(r, r4);
    CHECK(!r.valid(r4) && !pe::InputLock::isLocked(r));

    // Ennemi avec Faint (un Evoli ennemi) : reste valide pendant la chute, puis detruit
    const auto foe = pe::PokemonFactory::createPokemon(r, 133, 3);
    pe::PokemonFactory::markStageEntity(r, foe);
    teleport(r, foe, 8, 12);
    pe::AttackHelper::knockOut(r, foe);
    CHECK(r.valid(foe) && pe::InputLock::isLocked(r));
    // La victoire attend la fin de la chute (on doit voir le dernier ennemi tomber)
    pe::AttackHelper::knockOut(r, r3);
    pe::AttackHelper::knockOut(r, r5);
    pe::CombatStage::checkConditions(r);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);
    anim::update(r, 1.f);
    CHECK(!r.valid(foe) && !pe::InputLock::isLocked(r));
    pe::CombatStage::checkConditions(r);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Victory);
    CHECK(!r.ctx().get<pe::StageState>().running); // on sort de la boucle du stage

    pe::unloadStage(r);
}

static void testMovement()
{
    std::cout << "Deplacement : chemin, fleche, marche\n";
    namespace ash = pe::ActionStateHelper;
    namespace mv = pe::MovementHelper;
    using pe::ArrowPiece;

    {   // pathTo sur des mini-cartes
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"....", "####"}), 24, {});
        const auto p = addPokemon(r, 0, 0, 3, true);
        addPokemon(r, 1, 0, 3, true); // allie sur le chemin : on le traverse
        const auto path = pe::RangeHelper::pathTo(r, p, tileAt(r, 2, 0));
        CHECK(path.size() == 2 && path[0] == tileAt(r, 1, 0) && path[1] == tileAt(r, 2, 0));
        CHECK(pe::RangeHelper::pathTo(r, p, tileAt(r, 1, 0)).empty()); // case de l'allie : on ne s'y arrete pas
        CHECK(pe::RangeHelper::pathTo(r, p, tileAt(r, 0, 0)).empty()); // sa propre case
        CHECK(pe::RangeHelper::pathTo(r, p, tileAt(r, 0, 1)).empty()); // mur
    }
    {   // contourne l'eau, cases adjacentes une a une
        entt::registry r;
        pe::MapLoader::createMap(r, terrainFrom({"...", ".~.", "..."}), 24, {});
        const auto p = addPokemon(r, 0, 1, 4, true);
        const auto path = pe::RangeHelper::pathTo(r, p, tileAt(r, 2, 1));
        CHECK(path.size() == 4);
        sf::Vector2i previous{0, 1};
        for (auto t : path) {
            const auto pos = r.get<pe::TileInfo>(t).pos;
            CHECK(pe::RangeHelper::distance(previous, pos) == 1);
            CHECK(r.get<pe::TileInfo>(t).modifier != pe::TileModifier::Water);
            previous = pos;
        }
        CHECK(pe::RangeHelper::pathTo(r, addPokemon(r, 1, 0, 1, true), tileAt(r, 1, 2)).empty()); // trop loin
    }

    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const auto gobou = roster[1], ouisti = roster[2];
    auto& mouse = pe::CursorHelper::get(r);

    // Morceaux de fleche : ligne droite, coin, une seule case
    const auto start = tileAt(r, 4, 13);
    auto pieces = mv::arrowPieces(r, start, {tileAt(r, 4, 12), tileAt(r, 4, 11), tileAt(r, 4, 10)});
    CHECK(pieces.size() == 3 && pieces[0].second == ArrowPiece::Vertical && pieces[1].second == ArrowPiece::Vertical);
    CHECK(pieces[2].second == ArrowPiece::HeadFromBottom);
    pieces = mv::arrowPieces(r, start, {tileAt(r, 4, 12), tileAt(r, 4, 11), tileAt(r, 5, 11)});
    CHECK(pieces[1].second == ArrowPiece::CornerBottomRight && pieces[2].second == ArrowPiece::HeadFromLeft);
    pieces = mv::arrowPieces(r, start, {tileAt(r, 3, 13)});
    CHECK(pieces.size() == 1 && pieces[0].second == ArrowPiece::HeadFromRight);

    // PathPreview : pose a la selection, suit la case survolee, retire a la deselection
    ash::handleClick(r, tileAt(r, 4, 13));
    CHECK(r.all_of<pe::PathPreview>(gobou) && r.get<pe::PathPreview>(gobou).path.empty());
    mouse.hoveredTile = tileAt(r, 4, 10);
    mv::updatePreview(r);
    CHECK(r.get<pe::PathPreview>(gobou).path.size() == 3);
    mouse.hoveredTile = tileAt(r, 4, 13);   // sa propre case
    mv::updatePreview(r);
    CHECK(r.get<pe::PathPreview>(gobou).path.empty());
    mouse.hoveredTile = tileAt(r, 0, 0);    // pas une case bleue
    mv::updatePreview(r);
    CHECK(r.get<pe::PathPreview>(gobou).path.empty());
    ash::deselect(r);
    CHECK(!r.all_of<pe::PathPreview>(gobou));

    // Marche asynchrone : Ouisticram (5,13) -> (5,8), 5 cases a 10 cases/s
    ash::handleClick(r, tileAt(r, 5, 13));
    ash::handleClick(r, tileAt(r, 5, 8));
    CHECK(r.all_of<pe::Walking>(ouisti) && pe::InputLock::isLocked(r));
    CHECK(r.get<pe::PokemonInfo>(ouisti).tile == tileAt(r, 5, 13));       // case inchangee
    CHECK(ash::stateOf(r, ouisti) == pe::ActionState::Idle);               // etat inchange
    CHECK(!r.all_of<pe::PathPreview>(ouisti) && r.view<pe::TileRange>().empty());
    ash::handleClick(r, tileAt(r, 3, 12));                                 // clic ignore pendant la marche
    CHECK(ash::selected(r) == ouisti);
    mv::update(r, 0.05f);
    CHECK(r.get<pe::Animator>(ouisti).current == pe::AnimId::Walk);
    CHECK(r.get<pe::Animator>(ouisti).facing == pe::Direction::Up);
    mv::update(r, 0.40f);                                                  // 0,45 s : pas encore arrive
    CHECK(r.all_of<pe::Walking>(ouisti));
    mv::update(r, 0.06f);                                                  // 0,51 s : arrive
    pe::CombatStage::consumeArrivals(r);                                   // WalkFinished -> Moved
    CHECK(!r.all_of<pe::Walking>(ouisti) && !pe::InputLock::isLocked(r));
    CHECK(r.get<pe::PokemonInfo>(ouisti).tile == tileAt(r, 5, 8));
    CHECK(ash::stateOf(r, ouisti) == pe::ActionState::Moved);
    CHECK(r.get<pe::ActionStateMachine>(ouisti).originTile == tileAt(r, 5, 13));
    CHECK(r.get<pe::Animator>(ouisti).current == pe::AnimId::Idle && r.get<pe::Animator>(ouisti).speed == 1.f);
    bool anyBlue = false, anyRed = false;
    for (auto [e, range] : r.view<pe::TileRange>().each()) {
        (range.kind == pe::TileRange::Kind::Move ? anyBlue : anyRed) = true;
    }
    CHECK(!anyBlue && anyRed);                                             // Moved : rouge seulement
    ash::handleCancel(r);                                                  // clic droit : retour instantane
    CHECK(r.get<pe::PokemonInfo>(ouisti).tile == tileAt(r, 5, 13) && r.all_of<pe::PathPreview>(ouisti));
    ash::deselect(r);

    // Direction : une case a droite -> face a droite
    ash::handleClick(r, tileAt(r, 4, 13));
    mv::startWalk(r, gobou, {tileAt(r, 4, 12), tileAt(r, 5, 12)});
    mv::update(r, 0.12f);                                                  // a depasse la 1re case
    CHECK(r.get<pe::Animator>(gobou).facing == pe::Direction::Right);
    mv::update(r, 1.f);
    ash::deselect(r);

    // La phase ennemie n'arrive pas pendant la marche du dernier allie
    entt::registry r2;
    std::vector<entt::entity> roster2;
    startStage(r2, roster2);
    for (auto p : {roster2[0], roster2[2], roster2[3]}) {
        ash::endTurn(r2, p);
    }
    ash::handleClick(r2, tileAt(r2, 4, 13));
    ash::handleClick(r2, tileAt(r2, 4, 10));
    pe::PhaseHelper::update(r2, 0.f);
    CHECK(r2.ctx().get<pe::StageState>().phase == pe::Phase::Player);
    mv::update(r2, 1.f);
    ash::endTurn(r2, roster2[1]);
    pe::PhaseHelper::update(r2, 0.f);
    CHECK(r2.ctx().get<pe::StageState>().phase == pe::Phase::Enemy);

    pe::unloadStage(r);
    pe::unloadStage(r2);
}

// Portee au survol : composant a part, calcule comme Idle, jamais utilise par les regles.
static void testHoverRanges()
{
    std::cout << "Portee au survol\n";
    namespace ash = pe::ActionStateHelper;
    namespace rh = pe::RangeHelper;
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const auto gobou = roster[1], ouisti = roster[2];
    auto& mouse = pe::CursorHelper::get(r);
    entt::entity enemy = entt::null;
    for (auto [e, info] : r.view<pe::PokemonInfo>().each()) {
        if (!r.all_of<pe::Playable>(e) && info.tile != entt::null) {
            enemy = e;
        }
    }
    CHECK(enemy != entt::null);

    const auto countHover = [&r](pe::TileRange::Kind kind) {
        int n = 0;
        for (auto [e, range] : r.view<pe::TileHoverRange>().each()) {
            n += range.kind == kind ? 1 : 0;
        }
        return n;
    };

    // Rien survole : rien d'affiche
    rh::updateHover(r);
    CHECK(r.view<pe::TileHoverRange>().empty() && rh::hoverShown(r) == entt::null);

    // Un ennemi (sans machine a etats) : calcule comme Idle, bleu + rouge
    mouse.hoveredPokemon = enemy;
    rh::updateHover(r);
    CHECK(rh::hoverShown(r) == enemy);
    CHECK(countHover(pe::TileRange::Kind::Move) == static_cast<int>(rh::reachableTiles(r, enemy).size()));
    CHECK(countHover(pe::TileRange::Kind::Attack) > 0);
    CHECK(r.view<pe::TileRange>().empty());                       // la selection n'est pas touchee

    // Pas de recalcul tant que le pokemon survole ne change pas
    const auto someTile = r.view<pe::TileHoverRange>().front();
    r.remove<pe::TileHoverRange>(someTile);
    rh::updateHover(r);
    CHECK(!r.all_of<pe::TileHoverRange>(someTile));

    // Une case bleue de survol ne permet pas de se deplacer
    ash::handleClick(r, r.get<pe::PokemonInfo>(gobou).tile);
    CHECK(ash::selected(r) == gobou);
    entt::entity hoverOnly = entt::null;
    for (auto [e, range] : r.view<pe::TileHoverRange>().each()) {
        if (range.kind == pe::TileRange::Kind::Move && !r.all_of<pe::TileRange>(e)
            && pe::CursorHelper::pokemonOnTile(r, e) == entt::null) {
            hoverOnly = e;
        }
    }
    if (hoverOnly != entt::null) {
        ash::handleClick(r, hoverOnly);
        CHECK(!r.all_of<pe::Walking>(gobou));
    }

    // Pendant une selection : le survol d'un autre pokemon reste, superpose
    ash::deselect(r);
    ash::handleClick(r, r.get<pe::PokemonInfo>(gobou).tile);
    mouse.hoveredPokemon = ouisti;
    rh::updateHover(r);
    CHECK(rh::hoverShown(r) == ouisti && !r.view<pe::TileRange>().empty());
    CHECK(countHover(pe::TileRange::Kind::Move) == static_cast<int>(rh::reachableTiles(r, ouisti).size()));

    // ... mais pas celui du pokemon selectionne
    mouse.hoveredPokemon = gobou;
    rh::updateHover(r);
    CHECK(r.view<pe::TileHoverRange>().empty() && rh::hoverShown(r) == entt::null);

    // Un allie qui a deja bouge : toujours sa zone complete
    ash::deselect(r);
    ash::handleClick(r, r.get<pe::PokemonInfo>(ouisti).tile);
    const auto origin = r.get<pe::PokemonInfo>(ouisti).tile;
    const auto target = rh::reachableTiles(r, ouisti).back();
    ash::handleClick(r, target);
    if (target != origin) {
        // Pendant la marche (verrou) : rien
        mouse.hoveredPokemon = gobou;
        rh::updateHover(r);
        CHECK(r.view<pe::TileHoverRange>().empty());
        pe::MovementHelper::update(r, 5.f);
        pe::CombatStage::consumeArrivals(r);
    }
    ash::deselect(r);
    mouse.hoveredPokemon = ouisti;
    rh::updateHover(r);
    CHECK(rh::hoverShown(r) == ouisti);
    CHECK(countHover(pe::TileRange::Kind::Move) == static_cast<int>(rh::reachableTiles(r, ouisti).size()));

    // Plus rien sous le curseur : efface
    mouse.hoveredPokemon = entt::null;
    rh::updateHover(r);
    CHECK(r.view<pe::TileHoverRange>().empty());

    // Phase ennemie : rien
    mouse.hoveredPokemon = enemy;
    r.ctx().get<pe::StageState>().phase = pe::Phase::Enemy;
    rh::updateHover(r);
    CHECK(r.view<pe::TileHoverRange>().empty());
    r.ctx().get<pe::StageState>().phase = pe::Phase::Player;

    // La fin du stage efface tout
    rh::updateHover(r);
    CHECK(!r.view<pe::TileHoverRange>().empty());
    pe::unloadStage(r);
    CHECK(r.view<pe::TileHoverRange>().empty() && rh::hoverShown(r) == entt::null);
}

// Une image de la boucle commune + la partie cinematique (sans fenetre).
static void cinematicFrame(entt::registry& r, float dt)
{
    pe::MovementHelper::update(r, dt);
    pe::AnimationHelper::update(r, dt);
    pe::FadeHelper::update(r, dt);
    pe::ShakeHelper::update(r, dt);
    pe::PropHelper::update(r, dt);
    pe::DialogueHelper::update(r, dt);
    pe::CinematicStage::update(r, dt);
}

// Ecrit un map.json de combat derive du stage 01, avec des champs remplaces.
static fs::path writeCombatVariant(const fs::path& tmp, const std::string& name, const nlohmann::json& patch)
{
    auto json = pe::StageCommon::readJson("res/stage/test_combat/map.json");
    json["background"] = fs::absolute("res/stage/test_combat/background.png").generic_string();
    json["terrain"] = fs::absolute("res/stage/test_combat/background.pmdmap").generic_string();
    for (const auto& [key, value] : patch.items()) {
        json[key] = value;
    }
    const auto path = tmp / name;
    std::ofstream(path) << json.dump(2);
    return path;
}

static void testStages(const fs::path& tmp)
{
    std::cout << "Stages : cinematique, conditions, instantane\n";
    using pe::Expression;

    {   // --- Cinematique : chargement ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r, kTestRoster);
        const auto evoli = roster[0], gobou = roster[1], ouisti = roster[2];
        pe::loadStage(r, roster, "res/stage/test_intro/map.json");
        auto& state = r.ctx().get<pe::StageState>();
        CHECK(state.type == pe::StageType::Cinematic && state.running);
        CHECK(r.get<pe::PokemonInfo>(evoli).tile == tileAt(r, 3, 13));
        CHECK(r.get<pe::ScriptActor>(evoli).id == "evoli");
        CHECK(r.get<pe::Animator>(evoli).facing == pe::Direction::Up);
        CHECK(r.get<pe::PokemonInfo>(gobou).tile == entt::null);   // roster non cite : hors carte
        CHECK(!r.all_of<pe::ScriptActor>(gobou));
        entt::entity chef = entt::null;
        for (auto [e, actor] : r.view<pe::ScriptActor>().each()) {
            if (actor.id == "chef") {
                chef = e;
            }
        }
        CHECK(chef != entt::null && r.all_of<pe::Hidden>(chef) && r.all_of<pe::StageEntity>(chef));
        CHECK(r.view<pe::ActionStateMachine>().empty());             // pas de regles de combat

        // --- La file du script ---
        cinematicFrame(r, 1.f / 60.f);
        CHECK(pe::FadeHelper::isFading(r) && r.ctx().get<pe::ScreenFade>().alpha > 0.9f); // fadeIn demarre
        CHECK(!r.all_of<pe::Walking>(evoli));                         // bloque par le fondu
        bool bothWalking = false;
        float time = 0.f;
        int said = 0;
        while (state.running && time < 20.f) {
            cinematicFrame(r, 1.f / 60.f);
            time += 1.f / 60.f;
            bothWalking = bothWalking || (r.all_of<pe::Walking>(evoli) && r.all_of<pe::Walking>(ouisti));
            // Le joueur appuie sur Entree des que la replique est entierement affichee.
            if (pe::DialogueHelper::isOpen(r) && pe::DialogueHelper::isFullyRevealed(r)) {
                pe::DialogueHelper::confirm(r);
                ++said;
            }
        }
        CHECK(!state.running);                                        // script termine -> fin du stage
        CHECK(bothWalking);                                           // "wait": false : marches en parallele
        CHECK(said == 5);                                             // les 5 repliques du script
        CHECK(time > 3.f && time < 15.f);
        CHECK(r.get<pe::PokemonInfo>(evoli).tile == tileAt(r, 4, 9));
        CHECK(r.get<pe::PokemonInfo>(ouisti).tile == tileAt(r, 5, 9));
        CHECK(r.get<pe::Animator>(ouisti).facing == pe::Direction::Up);
        CHECK(!r.all_of<pe::Hidden>(chef));
        CHECK(r.get<pe::PokemonPortrait>(ouisti).current == Expression::Determined);
        CHECK(r.ctx().get<pe::ScreenFade>().alpha > 0.99f);           // fadeOut termine
        CHECK(r.view<pe::WalkFinished>().empty() && r.view<pe::ActionStateMachine>().empty());

        // --- Dechargement ---
        pe::unloadStage(r);
        CHECK(!r.valid(chef));                                        // figurant detruit
        CHECK(r.view<pe::ScriptActor>().empty() && r.view<pe::Hidden>().empty());
        CHECK(r.get<pe::PokemonInfo>(evoli).tile == entt::null);
        CHECK(r.get<pe::Animator>(evoli).facing == pe::Direction::Down);

        // Un combat apres la cinematique fonctionne normalement
        pe::loadStage(r, roster, "res/stage/test_combat/map.json");
        CHECK(r.ctx().get<pe::StageState>().type == pe::StageType::Combat);
        CHECK(r.ctx().get<pe::ScreenFade>().alpha == 0.f);
        CHECK(r.view<pe::ActionStateMachine>().size() == 4);
        pe::unloadStage(r);
    }

    {   // --- Nouvelle partie : 3 starters, sans Evoli ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r);
        CHECK(roster.size() == 3);
        CHECK(r.get<pe::PokemonInfo>(roster[0]).id == 258);
        CHECK(r.get<pe::PokemonInfo>(roster[1]).id == 390);
        CHECK(r.get<pe::PokemonInfo>(roster[2]).id == 722);
    }

    {   // --- Stage 1 : le combat contre Ramboum et 3 Racaillou ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r);
        r.ctx().get<pe::StageState>().skipOpening = true; // testee dans testCamera
        pe::loadStage(r, roster, "res/stage/01/map.json");
        CHECK(r.ctx().get<pe::StageState>().type == pe::StageType::Combat);
        CHECK(r.ctx().get<pe::CombatConditions>().victory == pe::VictoryRule::DefeatAll);
        for (auto [tile, info] : r.view<pe::TileInfo>().each()) {
            CHECK(info.modifier == pe::TileModifier::None || pe::isBlocked(info.modifier)); // aucun bonus
        }
        int allies = 0, ramboum = 0, racaillou = 0;
        for (auto [e, info] : r.view<pe::PokemonInfo>().each()) {
            if (info.tile == entt::null) {
                continue;
            }
            const int y = r.get<pe::TileInfo>(info.tile).pos.y;
            if (r.all_of<pe::Playable>(e)) {
                ++allies;
                CHECK(y >= 10);                                         // en bas
            } else {
                ramboum += info.id == 294 ? 1 : 0;
                racaillou += info.id == 74 ? 1 : 0;
                CHECK(y <= 3);                                          // en haut
            }
        }
        CHECK(allies == 3 && ramboum == 1 && racaillou == 2);
        pe::unloadStage(r);
    }

    {   // --- Cinematique du stage 1 : la grotte, jouee jusqu'au bout ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r, kTestRoster);
        const auto gobou = roster[1], ouisti = roster[2], brindi = roster[3];
        pe::loadStage(r, roster, "res/stage/01_intro/map.json");
        auto& state = r.ctx().get<pe::StageState>();
        CHECK(state.type == pe::StageType::Cinematic && state.running);
        float time = 0.f;
        int said = 0;
        while (state.running && time < 60.f) {
            cinematicFrame(r, 1.f / 60.f);
            time += 1.f / 60.f;
            if (pe::DialogueHelper::isOpen(r) && pe::DialogueHelper::isFullyRevealed(r)) {
                pe::DialogueHelper::confirm(r);
                ++said;
            }
        }
        CHECK(!state.running);
        // Autant de repliques que de "say" dans le script, et Ouisticram garde la derniere expression qu'on lui a donnee.
        const auto script = pe::StageCommon::readJson("res/stage/01_intro/map.json").at("script");
        int says = 0;
        std::string lastOuistiExpression = "normal";
        for (const auto& command : script) {
            says += command.at("do") == "say" ? 1 : 0;
            const bool ouistiCommand = command.value("actor", std::string()) == "ouisti";
            if (ouistiCommand && command.at("do") == "say" && command.contains("expression")) {
                lastOuistiExpression = command.at("expression").get<std::string>();
            }
            if (ouistiCommand && command.at("do") == "expression") {
                lastOuistiExpression = command.at("name").get<std::string>();
            }
        }
        CHECK(said == says);
        CHECK(r.get<pe::PokemonInfo>(ouisti).tile == tileAt(r, 5, 7));
        CHECK(r.get<pe::PokemonInfo>(gobou).tile == tileAt(r, 4, 7));
        CHECK(r.get<pe::PokemonInfo>(brindi).tile == tileAt(r, 5, 8));
        CHECK(r.view<pe::Hidden>().empty());                          // Ramboum est apparu
        CHECK(r.get<pe::PokemonPortrait>(ouisti).current == *pe::PortraitHelper::fromString(lastOuistiExpression));
        pe::unloadStage(r);
        for (auto p : roster) {                                       // le stage suivant repart en Normal
            CHECK(r.get<pe::PokemonPortrait>(p).current == Expression::Normal);
        }
    }

    {   // --- Cinematique d'entree du stage 2 : le sous-sol, jouee jusqu'au bout ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r, kTestRoster);
        const auto gobou = roster[1], ouisti = roster[2], brindi = roster[3];
        pe::loadStage(r, roster, "res/stage/02_intro/map.json");
        auto& state = r.ctx().get<pe::StageState>();
        CHECK(state.type == pe::StageType::Cinematic && state.running);
        cinematicFrame(r, 1.f / 60.f);
        const auto evoli = pe::PropHelper::find(r, "evoli");
        CHECK(evoli != entt::null && r.get<pe::Prop>(evoli).alpha == 0.f);  // invisible au debut
        float time = 0.f;
        int said = 0;
        bool halfVisible = false;
        while (state.running && time < 90.f) {
            const float alpha = r.get<pe::Prop>(evoli).alpha;
            halfVisible = halfVisible || (alpha > 0.2f && alpha < 0.8f);
            cinematicFrame(r, 1.f / 60.f);
            time += 1.f / 60.f;
            if (pe::DialogueHelper::isOpen(r) && pe::DialogueHelper::isFullyRevealed(r)) {
                pe::DialogueHelper::confirm(r);
                ++said;
            }
        }
        CHECK(!state.running);
        const auto json = pe::StageCommon::readJson("res/stage/02_intro/map.json");
        int says = 0;
        for (const auto& command : json.at("script")) {
            says += command.at("do") == "say" ? 1 : 0;
        }
        CHECK(said == says);
        CHECK(r.get<pe::PokemonInfo>(ouisti).tile == tileAt(r, 12, 8));   // devant le cristal
        CHECK(r.get<pe::PokemonInfo>(gobou).tile == tileAt(r, 10, 8));
        CHECK(r.get<pe::PokemonInfo>(brindi).tile == tileAt(r, 11, 9));
        CHECK(r.view<pe::Hidden>().empty());                              // Embrylex et les gardes sont la
        CHECK(halfVisible);                                               // fondu progressif
        CHECK(r.get<pe::Prop>(evoli).alpha == 1.f && !pe::PropHelper::isFading(r, evoli));
        pe::unloadStage(r);
    }

    {   // --- Cinematique de fin du stage 1 : Ramboum se releve, jouee jusqu'au bout ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r, kTestRoster);
        pe::loadStage(r, roster, "res/stage/01_outro/map.json");
        auto& state = r.ctx().get<pe::StageState>();
        CHECK(state.type == pe::StageType::Cinematic && state.running);
        entt::entity ramboum = entt::null;
        for (auto [e, actor] : r.view<pe::ScriptActor>().each()) {
            if (actor.id == "ramboum") {
                ramboum = e;
            }
        }
        CHECK(ramboum != entt::null);
        cinematicFrame(r, 1.f / 60.f);
        CHECK(r.get<pe::Animator>(ramboum).current == pe::AnimId::Sleep); // K.O. simule des le debut
        float time = 0.f;
        int said = 0;
        while (state.running && time < 60.f) {
            cinematicFrame(r, 1.f / 60.f);
            time += 1.f / 60.f;
            if (pe::DialogueHelper::isOpen(r) && pe::DialogueHelper::isFullyRevealed(r)) {
                pe::DialogueHelper::confirm(r);
                ++said;
            }
        }
        CHECK(!state.running);
        int says = 0;
        const auto outro = pe::StageCommon::readJson("res/stage/01_outro/map.json");
        for (const auto& command : outro.at("script")) {
            says += command.at("do") == "say" ? 1 : 0;
        }
        CHECK(said == says);
        CHECK(r.get<pe::Animator>(ramboum).current != pe::AnimId::Sleep); // il s'est releve
        CHECK(r.get<pe::Animator>(ramboum).facing == pe::Direction::Down); // tour complet
        pe::unloadStage(r);
    }

    {   // --- Erreurs de script ---
        entt::registry r;
        pe::initData(r);
        const auto roster = pe::createNewGame(r, kTestRoster);
        auto base = pe::StageCommon::readJson("res/stage/test_intro/map.json");
        base["background"] = fs::absolute("res/stage/test_combat/background.png").generic_string();
        base["terrain"] = fs::absolute("res/stage/test_combat/background.pmdmap").generic_string();
        auto unknownActor = base;
        unknownActor["script"] = nlohmann::json::array({{{"do", "hide"}, {"actor", "personne"}}});
        std::ofstream(tmp / "actor.json") << unknownActor.dump();
        CHECK(throws([&] { pe::loadStage(r, roster, tmp / "actor.json"); }));
        auto unknownCommand = base;
        unknownCommand["script"] = nlohmann::json::array({{{"do", "danser"}}});
        std::ofstream(tmp / "command.json") << unknownCommand.dump();
        CHECK(throws([&] { pe::loadStage(r, roster, tmp / "command.json"); }));
        CHECK(r.view<pe::MapInfo>().empty() && r.view<pe::ScriptActor>().empty()); // rien ne reste
    }

    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const auto gobou = roster[1], ouisti = roster[2];

    {   // --- Verrou compte ---
        pe::InputLock::acquire(r, gobou);
        pe::InputLock::acquire(r, gobou);
        pe::InputLock::release(r, gobou);
        CHECK(pe::InputLock::isLocked(r));
        pe::InputLock::release(r, gobou);
        CHECK(!pe::InputLock::isLocked(r));

        // Marche + un autre verrou (ex. un futur dialogue) sur la meme entite : la fin de la
        // marche ne libere que son propre verrou.
        pe::MovementHelper::startWalk(r, gobou, {tileAt(r, 4, 12)});
        pe::InputLock::acquire(r, gobou);
        pe::MovementHelper::update(r, 1.f);                           // la marche finit
        CHECK(!r.all_of<pe::Walking>(gobou) && pe::InputLock::isLocked(r));
        pe::InputLock::release(r, gobou);
    }
    pe::AnimationHelper::update(r, 1.f);
    pe::CombatStage::consumeArrivals(r);
    CHECK(!pe::InputLock::isLocked(r));

    {   // --- AnimWait ---
        pe::AnimationHelper::play(r, ouisti, pe::AnimId::Hop);       // No par defaut
        CHECK(!pe::InputLock::isLocked(r));
        pe::AnimationHelper::play(r, ouisti, pe::AnimId::Hop, pe::AnimWait::Yes);
        CHECK(pe::InputLock::isLocked(r) && !pe::ActionStateHelper::inputEnabled(r));
        pe::AnimationHelper::update(r, 0.2f);
        CHECK(pe::InputLock::isLocked(r));
        pe::AnimationHelper::update(r, 0.3f);                         // Hop = 0,4 s
        CHECK(!pe::InputLock::isLocked(r));
        pe::AnimationHelper::play(r, ouisti, pe::AnimId::Idle, pe::AnimWait::Yes); // boucle : jamais bloquante
        CHECK(!pe::InputLock::isLocked(r));
    }

    {   // --- Instantane du roster ---
        auto& stats = r.get<pe::PokemonStats>(gobou);
        auto& pool = r.get<pe::PokemonMovePool>(gobou);
        const int hp = stats.hp;
        const int pp = r.get<pe::MoveInfo>(pool.moves[0]).pp;
        stats.hp = 3;
        r.get<pe::MoveInfo>(pool.moves[0]).pp = 1;
        pool.equipped = 1;
        pe::restoreRosterSnapshot(r);
        CHECK(stats.hp == hp && r.get<pe::MoveInfo>(pool.moves[0]).pp == pp && pool.equipped == 0);
    }
    pe::unloadStage(r);

    {   // --- Conditions : survivre 1 tour ---
        const auto path = writeCombatVariant(tmp, "survive.json", {{"victory", {{"type", "surviveTurns"}, {"turns", 1}}}});
        pe::loadStage(r, roster, path);
        pe::CombatStage::checkConditions(r);
        CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);
        for (auto p : roster) {
            pe::ActionStateHelper::endTurn(r, p);
        }
        pe::PhaseHelper::update(r, 0.f);                                   // phase ennemie
        pe::PhaseHelper::update(r, 0.f);                                   // tour 2
        pe::CombatStage::checkConditions(r);
        CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Victory);
        pe::unloadStage(r);
    }
    {   // --- Conditions : Ouisticram doit survivre ---
        const auto path = writeCombatVariant(tmp, "protect.json", {{"defeat", {{"type", "allyKo"}, {"pokemonId", 390}}}});
        pe::loadStage(r, roster, path);
        pe::AttackHelper::knockOut(r, roster[0]);                     // un autre allie KO : pas de defaite
        pe::AnimationHelper::update(r, 1.f);
        pe::CombatStage::checkConditions(r);
        CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);
        pe::AttackHelper::knockOut(r, ouisti);
        pe::CombatStage::checkConditions(r);                          // pendant la chute : on attend
        CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);
        pe::AnimationHelper::update(r, 1.f);
        pe::CombatStage::checkConditions(r);
        CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Defeat);
        CHECK(!r.ctx().get<pe::StageState>().running);
        pe::unloadStage(r);
        CHECK(r.get<pe::PokemonStats>(ouisti).hp == r.get<pe::PokemonStats>(ouisti).maxHp);
    }
}

static void testDialogues(const fs::path& tmp)
{
    std::cout << "Dialogues\n";
    namespace dh = pe::DialogueHelper;
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const auto evoli = roster[0], gobou = roster[1];

    // Ouvrir : une entite, un verrou, l'expression du speaker change
    dh::open(r, evoli, "Bonjour", pe::Expression::Happy);
    CHECK(dh::isOpen(r) && r.view<pe::DialogueLine>().size() == 1);
    CHECK(pe::InputLock::isLocked(r) && !pe::ActionStateHelper::inputEnabled(r));
    CHECK(r.get<pe::PokemonPortrait>(evoli).current == pe::Expression::Happy);

    // Defilement : 40 lettres / s ; les lettres accentuees comptent pour une
    dh::open(r, evoli, "Évoli éé : déjà là, au-delà des fleurs !");     // remplace la precedente
    CHECK(r.view<pe::DialogueLine>().size() == 1);
    const auto& line = r.get<pe::DialogueLine>(dh::current(r));
    CHECK(line.text.getSize() == 40);                                   // 40 caracteres, pas 48 octets
    dh::update(r, 0.25f);
    CHECK(static_cast<int>(r.get<pe::DialogueLine>(dh::current(r)).revealed) == 10);
    CHECK(!dh::isFullyRevealed(r));

    // Confirmer : d'abord tout afficher, puis fermer
    dh::confirm(r);
    CHECK(dh::isOpen(r) && dh::isFullyRevealed(r));
    dh::confirm(r);
    CHECK(!dh::isOpen(r) && !pe::InputLock::isLocked(r));

    // En combat : pendant une replique, rien ne se passe en dessous
    dh::open(r, entt::null, "Le narrateur parle.");
    clickCell(r, 4, 13);                                                // Gobou n'est pas selectionne
    CHECK(pe::ActionStateHelper::selected(r) == entt::null);
    for (auto p : roster) {
        r.emplace_or_replace<pe::HasActed>(p);
    }
    pe::PhaseHelper::update(r, 0.f);
    CHECK(r.ctx().get<pe::StageState>().phase == pe::Phase::Player);    // la phase attend
    r.clear<pe::HasActed>();
    dh::confirm(r);
    dh::confirm(r);
    clickCell(r, 4, 13);
    CHECK(pe::ActionStateHelper::selected(r) == gobou);

    // Fin du stage avec une replique ouverte : plus d'entite, plus de verrou
    dh::open(r, gobou, "Au revoir");
    pe::unloadStage(r);
    CHECK(r.view<pe::DialogueLine>().empty() && !pe::InputLock::isLocked(r));

    // Script : "say" bloque la file jusqu'a la confirmation
    auto base = pe::StageCommon::readJson("res/stage/test_intro/map.json");
    base["background"] = fs::absolute("res/stage/test_combat/background.png").generic_string();
    base["terrain"] = fs::absolute("res/stage/test_combat/background.pmdmap").generic_string();
    auto sayJson = base;
    sayJson["script"] = nlohmann::json::array({
        {{"do", "say"}, {"actor", "evoli"}, {"expression", "angry"}, {"text", "Hé !"}},
        {{"do", "say"}, {"text", "Narrateur."}},
        {{"do", "face"}, {"actor", "evoli"}, {"direction", "left"}}});
    std::ofstream(tmp / "say.json") << sayJson.dump();
    pe::loadStage(r, roster, tmp / "say.json");
    cinematicFrame(r, 1.f);
    CHECK(dh::isOpen(r) && r.get<pe::DialogueLine>(dh::current(r)).speaker == evoli);
    CHECK(r.get<pe::PokemonPortrait>(evoli).current == pe::Expression::Angry);
    cinematicFrame(r, 5.f);
    CHECK(dh::isOpen(r) && r.ctx().get<pe::StageState>().running); // la file attend toujours
    dh::confirm(r);
    cinematicFrame(r, 1.f / 60.f);
    CHECK(dh::isOpen(r) && r.get<pe::DialogueLine>(dh::current(r)).speaker == entt::null); // narrateur
    cinematicFrame(r, 1.f);
    dh::confirm(r);
    cinematicFrame(r, 1.f / 60.f);
    CHECK(!dh::isOpen(r) && !r.ctx().get<pe::StageState>().running);
    CHECK(r.get<pe::Animator>(evoli).facing == pe::Direction::Left);
    pe::unloadStage(r);

    // Erreurs de chargement : acteur ou expression inconnus
    auto badActor = base;
    badActor["script"] = nlohmann::json::array({{{"do", "say"}, {"actor", "personne"}, {"text", "?"}}});
    std::ofstream(tmp / "say_actor.json") << badActor.dump();
    CHECK(throws([&] { pe::loadStage(r, roster, tmp / "say_actor.json"); }));
    auto badExpression = base;
    badExpression["script"] =
        nlohmann::json::array({{{"do", "say"}, {"actor", "evoli"}, {"expression", "furieux"}, {"text", "?"}}});
    std::ofstream(tmp / "say_expr.json") << badExpression.dump();
    CHECK(throws([&] { pe::loadStage(r, roster, tmp / "say_expr.json"); }));
}

static void testInputs()
{
    std::cout << "Entrees : evenements et curseur\n";
    using Type = pe::InputEvent::Type;
    using IM = pe::InputManager;
    const sf::Vector2u win{1280u, 720u};
    auto event = [](Type type) {
        pe::InputEvent e;
        e.type = type;
        return e;
    };
    auto cursorMove = [](sf::Vector2i pixel) {
        pe::InputEvent e;
        e.type = Type::CursorMove;
        e.position = pixel;
        return e;
    };

    // Glisser (fleches, croix, stick) : calculs purs, sans fenetre
    sf::Vector2f p = IM::slide({100.f, 100.f}, {1.f, 0.f}, 0.5f, win);
    CHECK(std::abs(p.x - (100.f + IM::kCursorSpeed * 0.5f)) < 0.01f && p.y == 100.f); // droite pendant 0,5 s
    p = IM::slide({500.f, 300.f}, {1.f, 1.f}, 0.5f, win);
    CHECK(std::abs((p - sf::Vector2f{500.f, 300.f}).length() - IM::kCursorSpeed * 0.5f) < 0.01f); // diagonale : pas plus vite
    p = IM::slide({1275.f, 4.f}, {1.f, -1.f}, 1.f, win);
    CHECK(p.x == 1279.f && p.y == 0.f);                                // reste dans la fenetre
    CHECK(IM::stickDirection(10.f, 10.f) == sf::Vector2f{});           // sous la zone morte
    CHECK(IM::stickDirection(100.f, 0.f) == sf::Vector2f(1.f, 0.f));   // a fond
    CHECK(IM::stickDirection(100.f, 100.f).length() <= 1.0001f);       // pas plus que 1 en diagonale

    // La file, comme window.pollEvent()
    pe::InputManager input;
    CHECK(!input.poll());
    input.push(event(Type::Accept));
    input.push(event(Type::Cancel));
    CHECK(input.poll()->type == Type::Accept && input.poll()->type == Type::Cancel && !input.poll());

    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const auto gobou = roster[1];
    auto send = [&](const pe::InputEvent& e) {
        input.push(e);
        while (const auto next = input.poll()) {
            pe::handleInputEvent(r, win, *next);
        }
    };

    // Le curseur est une entite, toujours la
    CHECK(r.view<pe::Cursor>().size() == 1);
    const auto cursorEntity = pe::CursorHelper::cursor(r);

    // CursorMove sur Gobou puis Accept : il est selectionne
    send(cursorMove(pe::CursorHelper::cellToPixel(r, win, {4, 13})));
    CHECK(pe::CursorHelper::hoveredTile(r) == tileAt(r, 4, 13));
    CHECK(pe::CursorHelper::hoveredPokemon(r) == gobou);
    send(event(Type::Accept));
    CHECK(pe::ActionStateHelper::selected(r) == gobou);

    // Le curseur sur sa 2e attaque, dans le panneau gauche, puis Accept : elle est equipee
    sf::Vector2i slot{-1, -1};
    for (int y = 0; y < static_cast<int>(win.y) && slot.x < 0; ++y) {
        const auto hit = pe::Interface::hitTest(r, win, {150, y});
        if (hit.kind == pe::Interface::Hit::Kind::MoveSlot && hit.index == 1) {
            slot = {150, y};
        }
    }
    CHECK(slot.x >= 0);
    send(cursorMove(slot));
    CHECK(pe::CursorHelper::hoveredTile(r) == entt::null); // sur un panneau : pas de case
    send(event(Type::Accept));
    CHECK(r.get<pe::PokemonMovePool>(gobou).equipped == 1);
    CHECK(pe::ActionStateHelper::selected(r) == gobou);   // toujours selectionne

    // Cancel : deselection
    send(event(Type::Cancel));
    CHECK(pe::ActionStateHelper::selected(r) == entt::null);

    // Une replique ouverte prend Accept pour elle : rien n'est selectionne dessous
    send(cursorMove(pe::CursorHelper::cellToPixel(r, win, {4, 13})));
    pe::DialogueHelper::open(r, gobou, "Bonjour !");
    send(event(Type::Accept));
    CHECK(pe::DialogueHelper::isOpen(r) && pe::DialogueHelper::isFullyRevealed(r));
    send(event(Type::Accept));
    CHECK(!pe::DialogueHelper::isOpen(r));
    CHECK(pe::ActionStateHelper::selected(r) == entt::null);

    // Zoom, grille de debug
    auto& state = r.ctx().get<pe::StageState>();
    const float zoomBefore = r.get<pe::CameraInfo>(r.view<pe::CameraInfo>().front()).zoom;
    pe::InputEvent zoom = event(Type::Zoom);
    zoom.zoom = 1.f;
    send(zoom);
    CHECK(r.get<pe::CameraInfo>(r.view<pe::CameraInfo>().front()).zoom > zoomBefore);
    const bool debug = state.debugOverlay;
    send(event(Type::ToggleDebug));
    CHECK(state.debugOverlay != debug);

    // Quit arrete le stage
    CHECK(state.running);
    send(event(Type::Quit));
    CHECK(!state.running && state.quit);

    // Le curseur survit a la fin du stage, sans survol (les cases n'existent plus)
    pe::unloadStage(r);
    CHECK(r.valid(cursorEntity) && r.all_of<pe::Cursor>(cursorEntity));
    CHECK(pe::CursorHelper::hoveredTile(r) == entt::null && pe::CursorHelper::hoveredPokemon(r) == entt::null);
}

// Une image de combat sans fenetre : ce que fait CombatStage::update, hors camera et curseur.
static void combatFrame(entt::registry& r, float dt)
{
    pe::MovementHelper::update(r, dt);
    pe::AnimationHelper::update(r, dt);
    pe::CombatStage::consumeArrivals(r);
    pe::PhaseHelper::update(r, dt);
    pe::CombatStage::checkConditions(r);
}

// Joue des images jusqu'au retour en phase joueur (ou la fin du combat). Renvoie le nombre d'images.
static int playEnemyPhase(entt::registry& r)
{
    auto& state = r.ctx().get<pe::StageState>();
    int frames = 0;
    while (state.phase == pe::Phase::Enemy && state.outcome == pe::Outcome::None && frames < 5000) {
        combatFrame(r, 1.f / 60.f);
        ++frames;
    }
    return frames;
}

// Retire un allie de la carte (pour isoler une situation).
static void offMap(entt::registry& r, entt::entity pokemon)
{
    r.get<pe::PokemonInfo>(pokemon).tile = entt::null;
}

static void testEnemyAi(const fs::path& tmp)
{
    std::cout << "IA des ennemis\n";
    namespace ai = pe::AiHelper;
    namespace sc = pe::AiScoreHelper;
    using pe::AiDormant;

    // Un Racaillou seul face a Gobou, sur test_combat. Case Attaque en (4,11), juste au-dessus de Gobou.
    const auto duel = writeCombatVariant(tmp, "ai_duel.json", {
        {"ai", "stage01"},
        {"bonuses", nlohmann::json::array({{{"x", 4}, {"y", 11}, {"type", "attack"}}})},
        {"enemies", nlohmann::json::array({{{"pokemonId", 74}, {"level", 4}, {"x", 4}, {"y", 8}, {"archetype", "guard"}}})}});

    entt::registry r;
    pe::initData(r);
    r.ctx().get<pe::CombatRng>().engine.seed(42);
    auto roster = pe::createNewGame(r, kTestRoster);
    pe::loadStage(r, roster, duel);
    const auto gobou = roster[1];
    offMap(r, roster[0]);
    offMap(r, roster[2]);
    offMap(r, roster[3]);
    teleport(r, gobou, 4, 12);
    auto& gobouStats = r.get<pe::PokemonStats>(gobou);
    gobouStats.hp = gobouStats.maxHp = 100;                      // pas de KO dans ces calculs
    const auto rac = ai::enemiesOnMap(r).front();
    gobouStats.attack = r.get<pe::PokemonStats>(rac).defense + 2;  // riposte (Charge) : 4*40*15/13/50 + 2 = 5, x0.5
    gobouStats.defense = 5;                                        // Jet-Pierres : 12, et 13 sur la case Attaque
    r.get<pe::PokemonMovePool>(gobou).equipped = 0;                // Charge : portee 1
    pe::PhaseHelper::startEnemyPhase(r);

    // --- Recolter ---------------------------------------------------------------------
    const int rock = 1; // Jet-Pierres (portee 1-2), Charge = 0
    const auto above = tileAt(r, 4, 11), twoAbove = tileAt(r, 4, 10);
    const auto onBonus = ai::forecastFrom(r, rac, above, rock, gobou);
    const auto atRange = ai::forecastFrom(r, rac, twoAbove, rock, gobou);
    CHECK(onBonus.damage == 13 && atRange.damage == 12); // bonus de la case Attaque
    CHECK(onBonus.counter && onBonus.counterDamage == 2);                // collé : Gobou riposte
    CHECK(!atRange.counter);                                             // a 2 cases : Charge ne porte pas
    CHECK(r.get<pe::PokemonInfo>(rac).tile == tileAt(r, 4, 8));          // remis sur sa case
    CHECK(ai::dangerOn(r, rac, tileAt(r, 1, 1)) == 0.f);                 // loin de Gobou
    CHECK(ai::dangerOn(r, rac, above) > 0.f);                            // a cote de Gobou
    CHECK(ai::distanceToNearestOpponent(r, rac, tileAt(r, 4, 8)) == 4);

    // --- Archetypes : guard tape a distance, brute va sur la case bonus -----------------
    auto chosen = sc::bestFor(r, rac);
    CHECK(chosen && chosen->target == gobou && chosen->tile == twoAbove);
    r.replace<pe::AiWeights>(rac, pe::AiArchetypes::brute());            // changer les poids change le coup
    chosen = sc::bestFor(r, rac);
    CHECK(chosen && chosen->target == gobou && chosen->tile == above);

    // Un coup qui tue vaut plus que le meme coup sans KO
    const ai::AiCandidate ranged{rac, twoAbove, gobou, rock, 2};
    const float noKill = sc::score(r, ranged).total;
    gobouStats.hp = 3;
    CHECK(sc::score(r, ranged).kill > 0.f && sc::score(r, ranged).total > noKill);
    gobouStats.hp = 100;

    // AiDormant : seul "rester sur place" est permis
    r.emplace<AiDormant>(rac);
    for (const auto& c : ai::candidates(r, rac)) {
        const bool stay = c.tile == tileAt(r, 4, 8) && !c.attacks();
        CHECK(sc::score(r, c).forbidden == !stay);
    }
    chosen = sc::bestFor(r, rac);
    CHECK(chosen && chosen->tile == tileAt(r, 4, 8) && !chosen->attacks());
    r.remove<AiDormant>(rac);

    // Brute sans cible a portee : elle avance au maximum vers Gobou, sans attaquer
    teleport(r, rac, 4, 1);
    CHECK(ai::candidates(r, rac).size() > 1);
    for (const auto& c : ai::candidates(r, rac)) {
        CHECK(!c.attacks());                                             // personne a portee
    }
    chosen = sc::bestFor(r, rac);
    CHECK(chosen && !chosen->attacks());
    CHECK(ai::distanceToNearestOpponent(r, rac, chosen->tile) ==
          ai::distanceToNearestOpponent(r, rac, tileAt(r, 4, 1)) - r.get<pe::PokemonInfo>(rac).movePoints);
    teleport(r, rac, 4, 8);

    // Coward, seulement Charge (portee 1) : face a une riposte, il ne frappe pas ; il acheve un adversaire a 1 PV
    r.replace<pe::AiWeights>(rac, pe::AiArchetypes::coward());
    const auto& pool = r.get<pe::PokemonMovePool>(rac);
    r.get<pe::MoveInfo>(pool.moves[rock]).pp = 0;
    const int gobouAttack = gobouStats.attack;
    gobouStats.attack = 26;                                              // riposte : 4 (elle compte x3 pour lui)
    chosen = sc::bestFor(r, rac);
    CHECK(chosen && !chosen->attacks());
    gobouStats.hp = 1;
    chosen = sc::bestFor(r, rac);
    CHECK(chosen && chosen->target == gobou);
    gobouStats.hp = 100;
    gobouStats.attack = gobouAttack;

    // Une attaque sans effet n'est jamais proposee : Charge (Normal) contre un Spectre
    const auto gobouTypes = r.get<pe::PokemonTypes>(gobou);
    r.get<pe::PokemonTypes>(gobou) = {{pe::PokemonType::Ghost}, 1};
    for (const auto& c : ai::candidates(r, rac)) {
        CHECK(!c.attacks());
    }
    r.get<pe::PokemonTypes>(gobou) = gobouTypes;
    r.get<pe::MoveInfo>(pool.moves[rock]).pp = 15;
    r.replace<pe::AiWeights>(rac, pe::AiArchetypes::guard());

    // AiPriorityTarget : Ouisticram de l'autre cote, on le vise lui
    const auto ouisti = roster[2];
    teleport(r, ouisti, 5, 10);
    teleport(r, rac, 4, 10);                                             // colle a Ouisticram, a 2 cases de Gobou
    r.get<pe::ActionStateMachine>(rac).state = pe::ActionState::Idle;
    const auto withoutFlag = sc::bestFor(r, rac);
    const auto other = withoutFlag && withoutFlag->target == ouisti ? gobou : ouisti;
    r.emplace<pe::AiPriorityTarget>(other);
    chosen = sc::bestFor(r, rac);
    CHECK(chosen && chosen->target == other);
    r.remove<pe::AiPriorityTarget>(other);
    offMap(r, ouisti);
    pe::unloadStage(r);

    // --- best : d'abord l'unite qui peut achever un allie ----------------------------------
    const auto pair = writeCombatVariant(tmp, "ai_pair.json", {
        {"ai", "stage01"},
        {"bonuses", nlohmann::json::array()},
        {"enemies", nlohmann::json::array({
            {{"pokemonId", 74}, {"level", 4}, {"x", 2}, {"y", 10}, {"archetype", "brute"}},
            {{"pokemonId", 74}, {"level", 4}, {"x", 6}, {"y", 10}, {"archetype", "brute"}}})}});
    pe::loadStage(r, roster, pair);
    offMap(r, roster[0]);
    offMap(r, roster[3]);
    teleport(r, roster[1], 2, 12);       // Gobou, sous le premier Racaillou
    teleport(r, roster[2], 6, 12);       // Ouisticram, sous le second
    r.get<pe::PokemonStats>(roster[2]).hp = 1;
    pe::PhaseHelper::startEnemyPhase(r);
    const auto second = pe::CursorHelper::pokemonOnTile(r, tileAt(r, 6, 10));
    const auto first = sc::best(r);
    CHECK(first && first->unit == second && first->target == roster[2]);
    pe::unloadStage(r);
    r.get<pe::PokemonStats>(roster[2]).hp = r.get<pe::PokemonStats>(roster[2]).maxHp;

    // --- Erreurs de chargement -----------------------------------------------------------
    CHECK(throws([&] { pe::loadStage(r, roster, writeCombatVariant(tmp, "ai_bad.json", {{"ai", "personne"}})); }));
    CHECK(throws([&] {
        pe::loadStage(r, roster, writeCombatVariant(tmp, "ai_badarch.json", {
            {"enemies", nlohmann::json::array({{{"pokemonId", 74}, {"level", 4}, {"x", 4}, {"y", 2}, {"archetype", "ninja"}}})}}));
    }));

    // --- Sans "ai" : IdleAi, la phase ennemie ne fait rien -----------------------------------
    pe::loadStage(r, roster, "res/stage/test_combat/map.json");
    CHECK(r.ctx().get<pe::EnemyBrain>().ai != nullptr);
    pe::PhaseHelper::startEnemyPhase(r);
    combatFrame(r, 0.f);
    CHECK(r.ctx().get<pe::StageState>().phase == pe::Phase::Player && r.ctx().get<pe::StageState>().turn == 2);
    pe::unloadStage(r);

    // --- La grotte (Stage01Ai) : deux vagues --------------------------------------------------
    {
        entt::registry g;
        pe::initData(g);
        g.ctx().get<pe::CombatRng>().engine.seed(7);
        const auto team = pe::createNewGame(g);
        g.ctx().get<pe::StageState>().skipOpening = true; // testee dans testCamera
        pe::loadStage(g, team, "res/stage/01/map.json");
        auto& state = g.ctx().get<pe::StageState>();
        const auto foes = ai::enemiesOnMap(g);
        CHECK(foes.size() == 3);                                         // Ramboum (endormi) et deux Racaillou "brute"
        const auto ramboum = foes[0], brute1 = foes[1], brute2 = foes[2];
        CHECK(g.all_of<AiDormant>(ramboum));
        CHECK(!g.all_of<AiDormant>(brute1) && !g.all_of<AiDormant>(brute2));
        const auto ramboumTile = g.get<pe::PokemonInfo>(ramboum).tile;
        const auto brute1Tile = g.get<pe::PokemonInfo>(brute1).tile;

        // Tour 1 : nos pokemon passent, les deux brute foncent, les dormants ne bougent pas
        for (auto p : team) {
            pe::ActionStateHelper::endTurn(g, p);
        }
        combatFrame(g, 0.f);                                             // -> phase ennemie
        CHECK(state.phase == pe::Phase::Enemy);

        // Pendant la phase ennemie : Accept et Zoom du joueur ne font rien
        const sf::Vector2u win{1280u, 720u};
        pe::InputEvent move;
        move.type = pe::InputEvent::Type::CursorMove;
        move.position = pe::CursorHelper::cellToPixel(g, win, {5, 14});
        pe::handleInputEvent(g, win, move);
        pe::InputEvent accept;
        accept.type = pe::InputEvent::Type::Accept;
        pe::handleInputEvent(g, win, accept);
        CHECK(pe::ActionStateHelper::selected(g) == entt::null);
        const float zoomBefore = g.get<pe::CameraInfo>(g.view<pe::CameraInfo>().front()).zoom;
        pe::InputEvent zoom;
        zoom.type = pe::InputEvent::Type::Zoom;
        zoom.zoom = 1.f;
        pe::handleInputEvent(g, win, zoom);
        CHECK(g.get<pe::CameraInfo>(g.view<pe::CameraInfo>().front()).zoom == zoomBefore);

        const int frames = playEnemyPhase(g);
        CHECK(frames < 5000);                                            // la phase se termine
        CHECK(state.phase == pe::Phase::Player && state.turn == 2);
        CHECK(g.get<pe::PokemonInfo>(ramboum).tile == ramboumTile);      // endormi : sur place
        CHECK(g.all_of<AiDormant>(ramboum));
        CHECK(g.get<pe::PokemonInfo>(brute1).tile != brute1Tile);        // la brute a fonce
        CHECK(g.view<pe::AiOrder>().empty());

        // Les deux brute KO : a la decision suivante, tout le monde se reveille
        pe::AttackHelper::knockOut(g, brute1);
        pe::AttackHelper::knockOut(g, brute2);
        for (int i = 0; i < 120; ++i) {
            pe::AnimationHelper::update(g, 1.f / 60.f);                  // fin des chutes
        }
        pe::PhaseHelper::startEnemyPhase(g);
        (void)g.ctx().get<pe::EnemyBrain>().ai->next(g);
        CHECK(!g.all_of<AiDormant>(ramboum));
        g.clear<pe::AiOrder>();
        pe::unloadStage(g);
        CHECK(!g.ctx().get<pe::EnemyBrain>().ai);                       // l'IA disparait avec le niveau
    }

    // --- KO par la riposte pendant son attaque : la phase continue -----------------------------
    {
        entt::registry k;
        pe::initData(k);
        k.ctx().get<pe::CombatRng>().engine.seed(3);
        auto team = pe::createNewGame(k, kTestRoster);
        pe::loadStage(k, team, writeCombatVariant(tmp, "ai_counter.json", {
            {"ai", "stage01"},
            {"bonuses", nlohmann::json::array()},
            {"enemies", nlohmann::json::array({{{"pokemonId", 74}, {"level", 4}, {"x", 4}, {"y", 11}, {"archetype", "brute"}}})}}));
        for (auto p : team) {
            offMap(k, p);
        }
        teleport(k, team[1], 4, 12);                                    // Gobou, colle au Racaillou
        auto& g = k.get<pe::PokemonStats>(team[1]);
        g.hp = g.maxHp = 200;
        const auto foe = ai::enemiesOnMap(k).front();
        g.attack = 200;                                                 // riposte (Charge) mortelle, meme x0.5
        const auto& foeMoves = k.get<pe::PokemonMovePool>(foe).moves;
        k.get<pe::MoveInfo>(foeMoves[0]).accuracy = 100;                // Charge, au contact
        k.get<pe::MoveInfo>(foeMoves[1]).pp = 0;                        // pas de Jet-Pierres : pas de coup a distance
        k.get<pe::MoveInfo>(k.get<pe::PokemonMovePool>(team[1]).moves[0]).accuracy = 100;
        k.get<pe::PokemonMovePool>(team[1]).equipped = 0;
        pe::PhaseHelper::startEnemyPhase(k);
        playEnemyPhase(k);
        CHECK(!k.valid(foe));                                           // la brute a frappe et est tombee sous la riposte
        CHECK(g.hp < g.maxHp);                                          // elle a bien touche Gobou avant
        CHECK(k.ctx().get<pe::StageState>().outcome == pe::Outcome::Victory); // plus d'ennemi : victoire
        pe::unloadStage(k);
    }

    // --- Tous les allies KO pendant la phase ennemie : defaite -----------------------------------
    {
        entt::registry d;
        pe::initData(d);
        d.ctx().get<pe::CombatRng>().engine.seed(5);
        auto team = pe::createNewGame(d, kTestRoster);
        pe::loadStage(d, team, writeCombatVariant(tmp, "ai_defeat.json", {
            {"ai", "stage01"},
            {"bonuses", nlohmann::json::array()},
            {"enemies", nlohmann::json::array({{{"pokemonId", 74}, {"level", 4}, {"x", 4}, {"y", 10}, {"archetype", "brute"}}})}}));
        for (auto p : team) {
            pe::AttackHelper::knockOut(d, p);                            // tout le monde KO...
        }
        d.remove<pe::Fainted>(team[1]);
        teleport(d, team[1], 4, 12);                                    // ...sauf Gobou, a 1 PV
        d.get<pe::PokemonStats>(team[1]).hp = 1;
        for (int i = 0; i < 120; ++i) {
            pe::AnimationHelper::update(d, 1.f / 60.f);
        }
        for (auto m : d.get<pe::PokemonMovePool>(ai::enemiesOnMap(d).front()).moves) {
            if (m != entt::null) {
                d.get<pe::MoveInfo>(m).accuracy = 100;
            }
        }
        pe::PhaseHelper::startEnemyPhase(d);
        playEnemyPhase(d);
        CHECK(d.ctx().get<pe::StageState>().outcome == pe::Outcome::Defeat);
        pe::unloadStage(d);
    }
}

static void testPropsAndShake(const fs::path& tmp)
{
    std::cout << "Decors, tremblement, assomme\n";
    namespace props = pe::PropHelper;
    using pe::AnimId;

    // --- knockedOut : la pose "EventSleep" de PMDCollab ----------------------------------------
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const auto evoli = roster[0];
    const auto* evoliCat = r.get<pe::Animator>(evoli).catalog;
    const auto& knockedOut = *evoliCat->clips[static_cast<size_t>(AnimId::KnockedOut)];
    CHECK(knockedOut.rows == 8 && knockedOut.loop);
    const auto rac = pe::PokemonFactory::createPokemon(r, 74, 4);
    CHECK(!pe::AnimationHelper::has(r, rac, AnimId::KnockedOut));                // Racaillou ne l'a pas
    pe::AnimationHelper::play(r, rac, AnimId::KnockedOut);
    CHECK(r.get<pe::Animator>(rac).current == AnimId::Idle);                     // -> Idle, comme avant
    r.destroy(rac);

    // --- Tremblement ---------------------------------------------------------------------------
    const sf::Vector2u win{1280u, 720u};
    const sf::Vector2f still = pe::CameraHelper::view(r, win).getCenter();
    CHECK(pe::ShakeHelper::offset(r) == sf::Vector2f{});
    pe::ShakeHelper::start(r, 1.f, 6.f);
    pe::ShakeHelper::update(r, 0.1f);
    CHECK(pe::ShakeHelper::isShaking(r) && pe::ShakeHelper::offset(r) != sf::Vector2f{});
    CHECK(pe::ShakeHelper::offset(r).length() <= 6.f);
    CHECK(pe::CameraHelper::view(r, win).getCenter() != still);                  // la carte bouge
    pe::ShakeHelper::update(r, 1.f);
    CHECK(!pe::ShakeHelper::isShaking(r) && pe::ShakeHelper::offset(r) == sf::Vector2f{});
    CHECK(pe::CameraHelper::view(r, win).getCenter() == still);                  // et revient

    // --- Decors : apparition, deplacement, images ------------------------------------------------
    const auto at = props::cellCenter(r, {2, 3});
    CHECK(at == sf::Vector2f(2.5f * 24.f, 3.5f * 24.f));                         // centre de la case
    const auto rock = props::spawn(r, "rock", at, pe::PropLayer::Map, "rock");
    CHECK(props::find(r, "rock") == rock && r.all_of<pe::StageEntity>(rock));
    props::moveTo(r, rock, at + sf::Vector2f(0.f, 48.f), 1.f);
    props::update(r, 0.5f);
    const float halfway = r.get<pe::Prop>(rock).position.y;
    CHECK(halfway > at.y && halfway < at.y + 48.f && props::isMoving(r, rock));
    props::update(r, 0.6f);
    CHECK(r.get<pe::Prop>(rock).position == at + sf::Vector2f(0.f, 48.f) && !r.all_of<pe::PropMotion>(rock));
    CHECK(r.get<pe::Prop>(rock).frame == 1);                                     // 1,1 s : 4 images de 0,08 s, en boucle
    const auto falling = props::spawn(r, "rock", at, pe::PropLayer::Screen);
    props::moveTo(r, falling, at + sf::Vector2f(0.f, 100.f), 1.f, pe::PropEasing::Fall);
    props::update(r, 0.5f);
    CHECK(r.get<pe::Prop>(falling).position.y < at.y + 50.f);                    // "fall" part doucement
    const auto fixed = props::spawn(r, "test_still", at, pe::PropLayer::Map);
    props::update(r, 1.f);
    CHECK(r.get<pe::Prop>(fixed).frame == 0);                                    // une seule image
    CHECK(props::frameRect(r.get<pe::Prop>(fixed)).size == sf::Vector2i(128, 32)); // toute l'image
    CHECK(throws([&] { props::spawn(r, "personne", at, pe::PropLayer::Map); }));
    props::remove(r, falling);
    props::remove(r, fixed);
    CHECK(!r.valid(falling) && props::find(r, "rock") == rock);

    // --- Tri des decors de carte avec les pokemon ----------------------------------------------
    r.get<pe::Prop>(rock).position = props::cellCenter(r, {4, 12});
    teleport(r, evoli, 2, 10);                                                   // plus haut que le rocher
    const auto order = pe::Renderer::mapDrawOrder(r);
    auto index = [&](entt::entity e) { return std::find(order.begin(), order.end(), e) - order.begin(); };
    CHECK(index(evoli) < index(rock));                                           // derriere le rocher
    CHECK(index(rock) < index(roster[1]));                                       // Gobou (4,13) : devant
    pe::ShakeHelper::start(r, 1.f, 6.f);

    // Fin du stage : plus de decor, plus de tremblement
    pe::unloadStage(r);
    CHECK(r.view<pe::Prop>().empty() && !pe::ShakeHelper::isShaking(r));

    // --- "props" dans le map.json d'un combat : visuels seulement -------------------------------
    pe::loadStage(r, roster, writeCombatVariant(tmp, "props_combat.json", {
        {"props", nlohmann::json::array({
            {{"id", "portail"}, {"prop", "rock"}, {"x", 3}, {"y", 11}},
            {{"id", "sur_ennemi"}, {"prop", "rock"}, {"x", 5}, {"y", 2}}})}}));
    CHECK(r.view<pe::Prop>().size() == 2 && props::find(r, "portail") != entt::null);
    const auto reach = pe::RangeHelper::reachableTiles(r, evoli);
    CHECK(std::find(reach.begin(), reach.end(), tileAt(r, 3, 11)) != reach.end()); // la case reste atteignable
    teleport(r, evoli, 5, 3);
    const auto ratentif = pokemonAt(r, 5, 2);
    CHECK(pe::ActionStateHelper::canAttackTarget(r, evoli, ratentif));            // et l'ennemi attaquable
    pe::unloadStage(r);
    CHECK(throws([&] {
        pe::loadStage(r, roster, writeCombatVariant(tmp, "props_double.json", {
            {"props", nlohmann::json::array({{{"id", "a"}, {"prop", "rock"}, {"x", 3}, {"y", 11}},
                                             {{"id", "a"}, {"prop", "rock"}, {"x", 4}, {"y", 11}}})}}));
    }));

    // --- La cinematique de demonstration ---------------------------------------------------------
    {
        entt::registry c;
        pe::initData(c);
        const auto team = pe::createNewGame(c, kTestRoster);
        pe::loadStage(c, team, "res/stage/test_props/map.json");
        auto& state = c.ctx().get<pe::StageState>();
        const auto gobou = team[1], ouisti = team[2];
        CHECK(props::find(c, "eboulis") != entt::null);                           // pose par "props"
        bool shookWhileFalling = false, twoFalling = false, r3BeforeR2Landed = false;
        float time = 0.f;
        while (state.running && time < 20.f) {
            cinematicFrame(c, 1.f / 60.f);
            time += 1.f / 60.f;
            const auto r1 = props::find(c, "r1"), r2 = props::find(c, "r2");
            shookWhileFalling = shookWhileFalling || (pe::ShakeHelper::isShaking(c) && props::isMoving(c, r1));
            twoFalling = twoFalling || (props::isMoving(c, r1) && props::isMoving(c, r2));
            r3BeforeR2Landed = r3BeforeR2Landed || (props::isMoving(c, r2) && props::find(c, "r3") != entt::null);
        }
        CHECK(!state.running);
        CHECK(shookWhileFalling && twoFalling);                                  // "wait": false
        CHECK(!r3BeforeR2Landed);                                                // r2 bloque le script jusqu'a l'arrivee
        CHECK(props::find(c, "r3") == entt::null);                               // removeProp
        CHECK(c.get<pe::Prop>(props::find(c, "r2")).position == sf::Vector2f(430.f, 470.f));
        CHECK(c.get<pe::Prop>(props::find(c, "r2")).layer == pe::PropLayer::Screen);
        CHECK(c.get<pe::Animator>(gobou).current == AnimId::KnockedOut);
        CHECK(c.get<pe::Animator>(ouisti).current == AnimId::Sleep);
        pe::unloadStage(c);
        CHECK(c.view<pe::Prop>().empty());

        // Erreurs de chargement du script : decor inconnu, id inconnu, id en double
        auto base = pe::StageCommon::readJson("res/stage/test_props/map.json");
        base["background"] = fs::absolute("res/stage/01/background.png").generic_string();
        base["terrain"] = fs::absolute("res/stage/01/background.pmdmap").generic_string();
        auto bad = [&](const std::string& name, const nlohmann::json& command) {
            auto json = base;
            json["script"] = nlohmann::json::array({command});
            std::ofstream(tmp / name) << json.dump();
            return throws([&] { pe::loadStage(c, team, tmp / name); });
        };
        {
            const bool failed = bad("props_unknown.json", {{"do", "prop"}, {"id", "x"}, {"prop", "personne"}, {"at", {1, 1}}});
            CHECK(failed);
        }
        {
            const bool failed = bad("props_noid.json", {{"do", "moveProp"}, {"id", "x"}, {"to", {1, 1}}, {"seconds", 1}});
            CHECK(failed);
        }
        {
            const bool failed = bad("props_dup.json", {{"do", "prop"}, {"id", "eboulis"}, {"prop", "rock"}, {"at", {1, 1}}});
            CHECK(failed);
        }
        {
            const bool failed = bad("props_layer.json", {{"do", "prop"}, {"id", "x"}, {"prop", "rock"}, {"layer", "ciel"}, {"at", {1, 1}}});
            CHECK(failed);
        }
    }
}

// Une image complete d'un combat, comme Game.cpp, sans fenetre.
static void fullFrame(entt::registry& r, sf::Vector2u window, float dt = 1.f / 60.f)
{
    pe::MovementHelper::update(r, dt);
    pe::CameraHelper::update(r, window, dt);
    pe::AnimationHelper::update(r, dt);
    pe::CombatStage::update(r, window, true, dt);
}

static void settle(entt::registry& r, sf::Vector2u window)
{
    fullFrame(r, window);
    for (int i = 0; i < 2000 && pe::InputLock::isLocked(r); ++i) {
        fullFrame(r, window);
    }
    CHECK(!pe::InputLock::isLocked(r));
}

static void testCamera(const fs::path& tmp)
{
    std::cout << "Camera\n";
    namespace cam = pe::CameraHelper;
    namespace ash = pe::ActionStateHelper;
    using Type = pe::InputEvent::Type;
    const sf::Vector2u win{1280u, 720u};
    const sf::FloatRect usable = pe::Layout::usableArea(win);
    CHECK(usable.position == sf::Vector2f(300.f, 50.f) && usable.size == sf::Vector2f(680.f, 556.f));
    const sf::Vector2i middle(usable.position + usable.size / 2.f);

    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    auto info = [](entt::registry& reg) -> pe::CameraInfo& { return reg.get<pe::CameraInfo>(cam::camera(reg)); };
    auto cursorAt = [&](sf::Vector2i pixel) { pe::CursorHelper::moveTo(r, win, pixel); };
    auto send = [&](entt::registry& reg, Type type, float zoom = 0.f) {
        pe::InputEvent e;
        e.type = type;
        e.zoom = zoom;
        pe::handleInputEvent(reg, win, e);
    };
    auto corner = [](entt::registry& reg, sf::Vector2u w, sf::Vector2f world) {
        return sf::Vector2f(cam::worldToPixel(reg, w, world));
    };

    // --- Depart : pas d'ouverture ici, on est tout de suite sur les allies, au zoom de combat ------
    CHECK(info(r).zoom == pe::CameraRules::kCombatZoom && !cam::isMoving(r) && !pe::InputLock::isLocked(r));
    for (const auto ally : roster) {
        CHECK(cam::isVisible(r, win, cam::pokemonArea(r, ally)));
    }

    // --- Bords : premiere et derniere rangees hors de l'interface, a tous les zooms -----------------
    auto checkEdges = [&](entt::registry& reg, sf::Vector2f map) {
        for (const float zoom : {1.f, 2.f, 2.5f, 4.f}) {
            info(reg).zoom = zoom;
            info(reg).center = {0.f, -9999.f};
            const float top = corner(reg, win, {0.f, 0.f}).y;
            info(reg).center = {0.f, 9999.f};
            const float bottom = corner(reg, win, map).y;
            CHECK(top >= 49.f && bottom <= 607.f);                 // rien sous le bandeau ni la prevision
            if (map.y * zoom >= usable.size.y) {
                CHECK(top <= 51.f && bottom >= 605.f);             // et pas plus de noir que ca
            }
        }
    };
    checkEdges(r, {240.f, 360.f});
    {   // Grande carte : le terrain du stage 02
        entt::registry big;
        big.ctx().emplace<pe::StageState>();
        pe::MapLoader::createMap(big, pe::MapLoader::readPmdmap("res/stage/02/background.pmdmap"), 24, {});
        cam::createCamera(big);
        checkEdges(big, {720.f, 480.f});
    }

    // --- Defilement par les bords --------------------------------------------------------------------
    info(r).zoom = 2.5f;
    info(r).center = {120.f, 180.f};
    cursorAt({640, 5});
    fullFrame(r, win, 0.1f);
    CHECK(info(r).center.y == 180.f);                              // on ne fait peut-etre que passer
    fullFrame(r, win, 0.1f);
    CHECK(std::abs(info(r).center.y - (180.f - 800.f / 2.5f * 0.1f)) < 0.01f);
    cursorAt(middle);
    fullFrame(r, win);
    CHECK(info(r).edgeTime == 0.f);

    // --- Pan : clic droit glisse, stick droit ---------------------------------------------------------
    {
        pe::RightDrag drag;
        drag.press({100, 100});
        drag.move({103, 102});
        CHECK(!drag.dragging() && drag.release());                 // la main tremble : c'est un clic
        drag.press({100, 100});
        drag.move({120, 90});
        CHECK(drag.dragging() && drag.takePan() == sf::Vector2f(-20.f, 10.f)); // la carte suit la main
        CHECK(drag.takePan() == sf::Vector2f{});
        drag.move({100, 100});
        CHECK(drag.takePan() == sf::Vector2f(20.f, -10.f) && !drag.release()); // pas d'annulation
        drag.move({300, 300});
        CHECK(!drag.dragging());                                   // bouton relache : rien

        auto sendPan = [&](sf::Vector2f offset) {
            pe::InputEvent e;
            e.type = Type::Pan;
            e.pan = offset;
            pe::handleInputEvent(r, win, e);
        };
        info(r).zoom = 2.5f;
        info(r).center = {120.f, 180.f};
        sendPan({0.f, 10.f});
        sendPan({0.f, 15.f});
        CHECK(info(r).center.y == 180.f);                          // applique par update, pas avant
        fullFrame(r, win);
        CHECK(std::abs(info(r).center.y - 190.f) < 0.01f);         // 25 px d'ecran = 10 px de carte
        fullFrame(r, win);
        CHECK(std::abs(info(r).center.y - 190.f) < 0.01f);         // une seule fois
        sendPan({0.f, 99999.f});
        fullFrame(r, win);
        CHECK(cam::isVisible(r, win, cam::tileArea(r, tileAt(r, 4, 13)))); // bornee a la carte

        // Bouton tenu, curseur immobile au bord : pas de defilement par le bord
        info(r).center = {120.f, 180.f};
        cursorAt({640, 5});
        for (int i = 0; i < 30; ++i) {
            sendPan({});
            fullFrame(r, win);
        }
        CHECK(info(r).center.y == 180.f);
        cursorAt(middle);

        // Refuse quand le joueur n'a pas la main, et pas garde pour plus tard
        pe::InputLock::acquire(r, roster[1]);
        sendPan({0.f, 50.f});
        pe::InputLock::release(r, roster[1]);
        fullFrame(r, win);
        CHECK(info(r).center.y == 180.f);
    }

    // --- Selection, marche, annulation : la camera ne bouge jamais --------------------------------------
    const auto evoli = roster[0], gobou = roster[1];
    info(r).zoom = 4.f;
    info(r).center = {120.f, 9999.f};
    fullFrame(r, win);
    const auto low = info(r).center;
    teleport(r, evoli, 4, 9);
    CHECK(!cam::isVisible(r, win, cam::pokemonArea(r, evoli)));
    ash::select(r, evoli);
    fullFrame(r, win);
    CHECK(!cam::isMoving(r) && !pe::InputLock::isLocked(r));
    CHECK(ash::moveTo(r, evoli, tileAt(r, 4, 8)));
    settle(r, win);
    CHECK(ash::stateOf(r, evoli) == pe::ActionState::Moved);
    CHECK(ash::cancelMove(r, evoli));
    settle(r, win);
    CHECK(info(r).center == low);
    ash::deselect(r);

    // --- Cibler : deja visible, la camera ne bouge pas ; la 2e validation attaque -------------------------
    const auto foe = pe::CursorHelper::pokemonOnTile(r, tileAt(r, 5, 2));
    r.get<pe::PokemonStats>(foe).hp = r.get<pe::PokemonStats>(foe).maxHp = 200;
    teleport(r, evoli, 4, 6);
    teleport(r, foe, 4, 5);
    info(r).zoom = 2.5f;
    info(r).center = {120.f, 150.f};
    ash::select(r, evoli);
    fullFrame(r, win);
    const auto aim = info(r).center;
    cursorAt(pe::CursorHelper::cellToPixel(r, win, {4, 5}));
    send(r, Type::Accept);
    fullFrame(r, win);
    CHECK(ash::target(r) == foe && !cam::isMoving(r) && info(r).center == aim);
    ash::clearTarget(r);
    fullFrame(r, win);

    // L'ennemi est sous le bandeau : la camera le montre, et le curseur reste sur lui
    info(r).center.y = 9999.f;
    fullFrame(r, win);
    const float up = info(r).center.y - cam::usableArea(r, win).size.y / 2.f / 2.5f - 5.f * 24.f; // rangee 5 -> haut utile
    info(r).center.y -= up - 14.f;
    fullFrame(r, win);
    CHECK(!cam::isVisible(r, win, cam::pokemonArea(r, foe)));
    const auto behind = info(r).center;
    const auto clicked = pe::CursorHelper::cellToPixel(r, win, {4, 5});
    CHECK(clicked.y > 0 && clicked.y < 50);
    cursorAt(clicked);
    send(r, Type::Accept);
    fullFrame(r, win);
    CHECK(ash::target(r) == foe && cam::isMoving(r));
    fullFrame(r, win);
    CHECK(pe::Interface::combatScreen(r, win).prevision);          // elle ne clignote pas
    const float zoomLocked = info(r).zoom;
    send(r, Type::Zoom, 1.f);
    CHECK(info(r).zoom == zoomLocked);                             // pas de zoom pendant le mouvement
    settle(r, win);
    CHECK(info(r).center != behind && info(r).zoom == 2.5f);
    CHECK(cam::isVisible(r, win, cam::areaOf(r, {evoli, foe})));
    CHECK(pe::CursorHelper::get(r).pixel != clicked && pe::CursorHelper::hoveredPokemon(r) == foe);

    // Une fois par cible : ensuite, le joueur regarde ou il veut
    const auto shown = info(r).center;
    info(r).center = behind;
    settle(r, win);
    CHECK(info(r).center == behind);
    info(r).center = shown;

    // Sur le bouton Attaquer, colle au bord du bas : pas de defilement
    const auto button = pe::Interface::combatScreen(r, win).prevision->attackButton();
    cursorAt({640, 702});
    CHECK(button && button->contains({640.f, 702.f}));
    fullFrame(r, win, 0.2f);
    fullFrame(r, win, 0.2f);
    CHECK(info(r).center == shown);

    cursorAt(pe::CursorHelper::cellToPixel(r, win, {4, 5}));
    send(r, Type::Accept);
    CHECK(ash::stateOf(r, evoli) == pe::ActionState::End && r.ctx().get<pe::LastCombat>().valid);
    settle(r, win);

    // --- Les helpers : plans enchaines, dezoom si ca ne tient pas, suivi --------------------------------
    info(r).zoom = 4.f;
    cam::frame(r, {gobou, pe::CursorHelper::pokemonOnTile(r, tileAt(r, 2, 2))}, 4.f, 0.5f);
    cam::moveTo(r, {120.f, 180.f}, 3.f, 0.5f);
    CHECK(pe::InputLock::isLocked(r));
    cam::update(r, win, 0.25f);
    CHECK(info(r).zoom < 4.f && info(r).zoom > 1.f);               // en chemin
    cam::update(r, win, 0.3f);
    CHECK(info(r).zoom < 2.5f && cam::isMoving(r));                // les deux pokemon tiennent
    CHECK(cam::isVisible(r, win, cam::pokemonArea(r, gobou)));
    CHECK(cam::isVisible(r, win, cam::tileArea(r, tileAt(r, 2, 2))));
    cam::update(r, win, 0.6f);
    CHECK(!cam::isMoving(r) && !pe::InputLock::isLocked(r));
    CHECK(info(r).zoom == 3.f && std::abs(info(r).center.y - 180.f) < 0.01f);

    // Quitter le stage pendant un mouvement ne laisse pas de verrou
    cam::moveTo(r, {0.f, 0.f}, 2.f, 5.f);
    pe::unloadStage(r);
    CHECK(!pe::InputLock::isLocked(r) && !cam::isMoving(r) && cam::camera(r) == entt::null);

    // --- L'ouverture ----------------------------------------------------------------------------------------
    auto json = pe::StageCommon::readJson("res/stage/01/map.json");
    json["background"] = fs::absolute("res/stage/01/background.png").generic_string();
    json["terrain"] = fs::absolute("res/stage/01/background.pmdmap").generic_string();
    auto load = [&](entt::registry& g, const std::vector<entt::entity>& team, const nlohmann::json& opening) {
        json["opening"] = opening;
        writeFile(tmp / "opening.json", json.dump());
        pe::loadStage(g, team, tmp / "opening.json");
    };
    entt::registry g;
    pe::initData(g);
    const auto team = pe::createNewGame(g);
    load(g, team, {{1}, {0}});
    {
        const auto ramboum = pe::CursorHelper::pokemonOnTile(g, tileAt(g, 5, 1));
        const auto rac = pe::CursorHelper::pokemonOnTile(g, tileAt(g, 3, 2));
        fullFrame(g, win);
        const auto& path = g.get<pe::CameraPath>(cam::camera(g));
        CHECK(path.shots.size() == 3);                              // 2 arrets + les allies
        CHECK(path.shots[0].area == cam::pokemonArea(g, rac));
        CHECK(path.shots[1].area == cam::pokemonArea(g, ramboum));
        CHECK(cam::isVisible(g, win, cam::pokemonArea(g, rac)));
        CHECK(!ash::inputEnabled(g));
        settle(g, win);
        for (const auto ally : team) {
            CHECK(cam::isVisible(g, win, cam::pokemonArea(g, ally)));
        }
        CHECK(ash::inputEnabled(g) && g.ctx().get<pe::StageState>().turn == 1);
        const auto arrival = info(g).center;
        pe::unloadStage(g);

        // Accept la passe, et arrive au meme endroit
        load(g, team, {{1}, {0}});
        fullFrame(g, win);
        send(g, Type::Accept);
        CHECK(!cam::isMoving(g) && ash::inputEnabled(g) && ash::selected(g) == entt::null);
        CHECK((info(g).center - arrival).length() < 0.01f && info(g).zoom == pe::CameraRules::kCombatZoom);
        pe::unloadStage(g);

        // "Recommencer" : pas d'ouverture, mais seulement cette fois-la
        g.ctx().get<pe::StageState>().skipOpening = true;
        load(g, team, {{1}, {0}});
        CHECK(!cam::isMoving(g));
        CHECK(cam::isVisible(g, win, cam::pokemonArea(g, team[0])));
        CHECK(!g.ctx().get<pe::StageState>().skipOpening);
        pe::unloadStage(g);
    }
    {   // Erreurs
        const bool unknown = throws([&] { load(g, team, {{3}}); });
        const bool negative = throws([&] { load(g, team, {{-1}}); });
        const bool tooMany = throws([&] { load(g, team, {{0}, {1}, {2}, {0}}); });
        const bool empty = throws([&] { load(g, team, nlohmann::json::array({nlohmann::json::array()})); });
        CHECK(unknown && negative && tooMany && empty);
        CHECK(!pe::InputLock::isLocked(g) && cam::camera(g) == entt::null);
    }

    // --- Phase ennemie : on suit celui qui joue, puis on revient ------------------------------------------------
    g.ctx().get<pe::StageState>().skipOpening = true;
    g.ctx().get<pe::CombatRng>().engine.seed(7);
    load(g, team, nlohmann::json::array());
    {
        auto& state = g.ctx().get<pe::StageState>();
        for (const auto ally : team) {
            g.get<pe::PokemonStats>(ally).hp = g.get<pe::PokemonStats>(ally).maxHp = 500; // personne ne tombe
        }
        info(g).zoom = 4.f;
        info(g).center.y = 9999.f;
        fullFrame(g, win);
        bool walked = false, aimed = false, offscreen = false, hidden = false, zoomed = false;
        for (int turn = 1; turn <= 4; ++turn) {
            const auto view = info(g).center;
            for (const auto ally : team) {
                ash::endTurn(g, ally);
            }
            for (int i = 0; i < 20000 && (state.turn == turn || pe::InputLock::isLocked(g)); ++i) {
                pe::CursorHelper::moveTo(g, win, {640, 718}); // au bord : ne doit pas defiler
                fullFrame(g, win);
                auto orders = g.view<pe::AiOrder>();
                if (orders.empty() || cam::isMoving(g)) {
                    continue;
                }
                const auto unit = orders.front();
                const auto& order = g.get<pe::AiOrder>(unit);
                const auto area = cam::pokemonArea(g, unit);
                offscreen = offscreen || info(g).center != view;
                if (g.all_of<pe::Walking>(unit)) {
                    walked = true;
                    hidden = hidden || !cam::isVisible(g, win, area);
                } else if (order.step == pe::AiStep::Aim && order.decision.target != entt::null) {
                    aimed = true;
                    hidden = hidden || !cam::isVisible(g, win, area) ||
                             !cam::isVisible(g, win, cam::pokemonArea(g, order.decision.target));
                }
                const float zoom = info(g).zoom;
                send(g, Type::Zoom, 1.f);
                zoomed = zoomed || info(g).zoom != zoom;
                pe::InputEvent push;
                push.type = Type::Pan;
                push.pan = {0.f, 40.f};
                pe::handleInputEvent(g, win, push);
                zoomed = zoomed || info(g).pan != sf::Vector2f{};
            }
            CHECK(state.turn == turn + 1 && state.phase == pe::Phase::Player);
            CHECK((info(g).center - view).length() < 0.01f && info(g).zoom == 4.f); // la vue du joueur
        }
        CHECK(walked && aimed && offscreen);
        CHECK(!hidden && !zoomed);
        pe::unloadStage(g);
    }

    // --- Cinematique : "camera" et "cameraFollow" -------------------------------------------------------------------
    auto cine = pe::StageCommon::readJson("res/stage/test_props/map.json");
    cine["background"] = json["background"];
    cine["terrain"] = json["terrain"];
    const auto actor = cine["actors"][0]["id"];
    auto play = [&](const nlohmann::json& script) {
        cine["script"] = script;
        writeFile(tmp / "camera.json", cine.dump());
        pe::loadStage(g, team, tmp / "camera.json");
    };
    auto cineFrame = [&](float dt) {
        cam::update(g, win, dt);
        pe::CinematicStage::update(g, dt);
    };
    using nlohmann::json_literals::operator""_json;
    auto script = R"([
        {"do": "camera", "to": [5, 8], "zoom": 4, "seconds": 1},
        {"do": "cameraFollow", "actor": "?"},
        {"do": "wait", "seconds": 5},
        {"do": "cameraFollow"},
        {"do": "wait", "seconds": 5}
    ])"_json;
    script[1]["actor"] = actor;
    play(script);
    CHECK(info(g).zoom == 2.f && cam::usableArea(g, win) == pe::Layout::mapArea(win)); // cadrage habituel
    cineFrame(0.f);
    CHECK(cam::isMoving(g));
    cineFrame(0.5f);
    CHECK(info(g).zoom > 2.f && info(g).zoom < 4.f && g.view<pe::CameraFollow>().empty());
    cineFrame(0.6f);
    CHECK(info(g).zoom == 4.f && (info(g).center - sf::Vector2f(132.f, 204.f)).length() < 0.01f);
    CHECK(!g.view<pe::CameraFollow>().empty());                     // la commande suivante a demarre
    for (int i = 0; i < 120; ++i) {
        cineFrame(1.f / 60.f);
    }
    const auto subject = g.get<pe::CameraFollow>(cam::camera(g)).subject;
    CHECK(cam::isVisible(g, win, cam::pokemonArea(g, subject)));
    cineFrame(4.f);
    CHECK(g.view<pe::CameraFollow>().empty());
    pe::unloadStage(g);

    auto refused = [&](const nlohmann::json& command) {
        return throws([&] { play(nlohmann::json::array({command})); });
    };
    const bool both = refused({{"do", "camera"}, {"to", {1, 1}}, {"on", {actor}}, {"seconds", 1}});
    const bool none = refused({{"do", "camera"}, {"seconds", 1}});
    const bool zoom = refused({{"do", "camera"}, {"to", {1, 1}}, {"zoom", 9}, {"seconds", 1}});
    const bool nobody = refused({{"do", "cameraFollow"}, {"actor", "personne"}});
    CHECK(both && none && zoom && nobody);
}

int main()
{
    std::cout << std::unitbuf;
    fs::current_path(PE_SOURCE_DIR);
    const fs::path tmp = fs::temp_directory_path() / "pe_tests";
    fs::create_directories(tmp);

    try {
        testRanges();
        testPmdmap(tmp);
        testStats();
        testDatabase(tmp);
    testTypes(tmp);
        testStage(tmp);
        testActions();
        testCombat();
        testInterface();
        testPortraits();
        testAnimations();
        testMovement();
        testHoverRanges();
        testStages(tmp);
        testDialogues(tmp);
        testInputs();
        testEnemyAi(tmp);
        testPropsAndShake(tmp);
        testCamera(tmp);
    } catch (const std::exception& e) {
        std::cerr << "Exception inattendue : " << e.what() << '\n';
        ++g_failures;
    }

    fs::remove_all(tmp);
    if (g_failures == 0) {
        std::cout << "Tous les tests passent.\n";
    } else {
        std::cout << g_failures << " echec(s).\n";
    }
    return g_failures;
}
