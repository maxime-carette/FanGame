// Tests sans framework : chaque CHECK qui echoue affiche la ligne, le code de sortie = nb d'echecs.
#include "pe/ActionStateHelper.hpp"
#include "pe/AttackHelper.hpp"
#include "pe/Database.hpp"
#include "pe/Interface.hpp"
#include "pe/Game.hpp"
#include "pe/MapLoader.hpp"
#include "pe/MouseHelper.hpp"
#include "pe/PhaseHelper.hpp"
#include "pe/PokemonFactory.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/CombatComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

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
    for (const auto& row : rows)
        for (char c : row)
            t.cells.push_back(c == '#' ? pe::TileModifier::Wall
                              : c == '~' ? pe::TileModifier::Water
                                         : pe::TileModifier::None);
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
    if (playable)
        r.emplace<pe::Playable>(e);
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
        for (auto t : tiles)
            hasWater |= r.get<pe::TileInfo>(t).modifier == pe::TileModifier::Water;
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
        for (auto [e, range] : r.view<pe::TileRange>().each())
            (range.kind == pe::TileRange::Kind::Move ? moveCount : attackCount)++;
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
    const auto stage = pe::MapLoader::readPmdmap("res/stage/01/background.pmdmap");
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
    const auto roster = pe::createNewGame(r);
    CHECK(roster.size() == 4);
    for (auto p : roster) {
        CHECK(r.all_of<pe::Playable>(p));
        CHECK(r.get<pe::PokemonInfo>(p).level == 5);
        CHECK(r.get<pe::PokemonSprite>(p).texture != nullptr); // sprites Donjon Mystere trouves
    }
    const size_t rosterMoves = r.view<pe::MoveInfo>().size();
    CHECK(rosterMoves == 14);

    pe::loadStage(r, roster, "res/stage/01/map.json");
    CHECK(r.view<pe::MapInfo>().size() == 1);
    CHECK(r.view<pe::TileInfo>().size() == 150);
    CHECK(r.view<pe::PokemonInfo>().size() == 7);
    for (auto p : roster)
        CHECK(r.get<pe::PokemonInfo>(p).tile != entt::null);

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
    pe::loadStage(r, roster, "res/stage/01/map.json");
    CHECK(r.view<pe::PokemonInfo>().size() == 7);
    pe::unloadStage(r);

    const std::string terrain = fs::absolute("res/stage/01/background.pmdmap").generic_string();
    const std::string background = fs::absolute("res/stage/01/background.png").generic_string();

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
    CHECK(db.species.size() == 5);
    CHECK(db.species.at(258).movePoints == 4);
    CHECK(db.moves.at("water_gun").category == pe::MoveCategory::Special);

    writeFile(tmp / "moves.json", R"({ "tackle": { "name": "Charge", "category": "physical", "power": 40,
                                        "accuracy": 100, "pp": 35, "rangeMin": 1, "rangeMax": 1 } })");
    writeFile(tmp / "bad_pokemon.json", R"({ "1": { "name": "X", "base": { "hp": 1, "atk": 1, "def": 1,
                                        "spAtk": 1, "spDef": 1, "speed": 1 }, "movePoints": 3, "moves": ["foo"] } })");
    CHECK(throws([&] { pe::loadDatabase(tmp / "bad_pokemon.json", tmp / "moves.json"); }));
    writeFile(tmp / "five.json", R"({ "1": { "name": "X", "base": { "hp": 1, "atk": 1, "def": 1, "spAtk": 1,
                                  "spDef": 1, "speed": 1 }, "movePoints": 3,
                                  "moves": ["tackle", "tackle", "tackle", "tackle", "tackle"] } })");
    CHECK(throws([&] { pe::loadDatabase(tmp / "five.json", tmp / "moves.json"); }));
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
    return pe::MouseHelper::pokemonOnTile(r, tileAt(r, x, y));
}

// Clic gauche sur la case (x, y), comme le fait la souris.
static void clickCell(entt::registry& r, int x, int y)
{
    pe::ActionStateHelper::handleClick(r, tileAt(r, x, y));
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
    roster = pe::createNewGame(r);
    pe::loadStage(r, roster, "res/stage/01/map.json");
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
    for (auto p : roster)
        CHECK(ash::stateOf(r, p) == ActionState::Idle);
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
        for (auto [e, range] : r.view<pe::TileRange>().each())
            anyBlue |= range.kind == pe::TileRange::Kind::Move;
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
    pe::PhaseHelper::update(r);
    CHECK(r.ctx().get<pe::StageState>().phase == pe::Phase::Enemy);
    clickCell(r, 4, 13);                                  // clics ignores
    CHECK(ash::selected(r) == entt::null);
    pe::PhaseHelper::update(r);
    CHECK(r.ctx().get<pe::StageState>().turn == 2);
    for (auto p : roster)
        CHECK(ash::stateOf(r, p) == ActionState::Idle);
    CHECK(r.view<pe::HasActed>().empty());

    // Une attaque sans PP ne peut pas etre equipee
    auto& pool = r.get<pe::PokemonMovePool>(evoli);
    r.get<pe::MoveInfo>(pool.moves[2]).pp = 0;
    CHECK(!ash::equipMove(r, evoli, 2));

    pe::unloadStage(r);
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

    // Degats : Evoli (Att 10) Charge (40) contre Ratentif niv. 4 (Def 8) = 10 + 4 - 8
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 6);
    // Speciale : Ouisticram (Att. spe 10) Flammeche (40) contre Def. spe 8
    CHECK(ah::damage(r, ouisti, ouistiEmber, ratentif4) == 6);
    // Bonus de case : attaquant sur case Attaque (6,6) +2, defenseur sur case Defenses (8,5) -2
    teleport(r, evoli, 6, 6);
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 8);
    teleport(r, ratentif4, 8, 5);
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 6);
    // La case Att. spe. ne donne rien a une attaque physique
    teleport(r, evoli, 5, 9);
    teleport(r, ratentif4, 5, 2);
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 6);
    // Minimum 1
    r.get<pe::PokemonStats>(evoli).attack = 0;
    CHECK(ah::damage(r, evoli, evoliCharge, ratentif4) == 1);
    r.get<pe::PokemonStats>(evoli).attack = 10;

    // Echange au contact : touche, riposte avec l'attaque equipee du defenseur, PP -1 des deux cotes
    teleport(r, evoli, 5, 3);
    const auto ratentifTackle = ah::equippedMove(r, ratentif4);
    const auto f = ah::forecast(r, evoli, evoliCharge, ratentif4);
    CHECK(f.damage == 6 && f.hitChance == 100 && f.counter && f.counterDamage == 3);
    auto result = ah::resolve(r, evoli, evoliCharge, ratentif4);
    CHECK(result.hit && result.damage == 6 && !result.defenderKo);
    CHECK(result.countered && result.counterHit && result.counterDamage == 3);
    CHECK(r.get<pe::PokemonStats>(ratentif4).hp == 17 - 6);
    CHECK(r.get<pe::PokemonStats>(evoli).hp == 20 - 3);
    CHECK(r.get<pe::MoveInfo>(evoliCharge).pp == 34);
    CHECK(r.get<pe::MoveInfo>(ratentifTackle).pp == 34);

    // Rate : PP -1 quand meme, pas de degats
    r.get<pe::MoveInfo>(evoliCharge).accuracy = 0;
    const int hpBefore = r.get<pe::PokemonStats>(ratentif4).hp;
    result = ah::resolve(r, evoli, evoliCharge, ratentif4);
    CHECK(!result.hit && r.get<pe::PokemonStats>(ratentif4).hp == hpBefore);
    CHECK(r.get<pe::MoveInfo>(evoliCharge).pp == 33);
    r.get<pe::MoveInfo>(evoliCharge).accuracy = 100;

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
    for (auto enemy : {ratentif3, pokemonAt(r, 7, 3)})
        ah::knockOut(r, enemy);
    ah::checkOutcome(r);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Victory);
    CHECK(!pe::ActionStateHelper::inputEnabled(r));

    // Apres le stage : l'allie KO revient avec tous ses PV
    pe::unloadStage(r);
    CHECK(!r.all_of<pe::Fainted>(evoli));
    CHECK(r.get<pe::PokemonStats>(evoli).hp == r.get<pe::PokemonStats>(evoli).maxHp);

    // Defaite : tous les allies KO
    pe::loadStage(r, roster, "res/stage/01/map.json");
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::None);
    for (auto p : roster)
        ah::knockOut(r, p);
    ah::checkOutcome(r);
    CHECK(r.ctx().get<pe::StageState>().outcome == pe::Outcome::Defeat);
    pe::unloadStage(r);
}

static void testInterfaceHitTest()
{
    std::cout << "Interface : zones cliquables\n";
    entt::registry r;
    std::vector<entt::entity> roster;
    startStage(r, roster);
    const sf::Vector2u window{1280u, 720u};
    auto center = [](sf::FloatRect rect) {
        return sf::Vector2i{static_cast<int>(rect.position.x + rect.size.x / 2.f),
                            static_cast<int>(rect.position.y + rect.size.y / 2.f)};
    };
    const auto slot1 = center(pe::Interface::moveSlotRect(window, 1));

    // Rien de selectionne : rien n'est cliquable
    CHECK(pe::Interface::hitTest(r, window, slot1).kind == pe::Interface::Hit::Kind::None);

    // Evoli selectionnee : ses attaques sont cliquables
    clickCell(r, 3, 12);
    const auto hit = pe::Interface::hitTest(r, window, slot1);
    CHECK(hit.kind == pe::Interface::Hit::Kind::MoveSlot && hit.index == 1);
    CHECK(pe::Interface::hitTest(r, window, center(pe::Interface::moveSlotRect(window, 3))).index == 3);

    // Bouton Attaquer : seulement avec une cible attaquable
    const auto button = center(pe::Interface::attackButtonRect(window));
    CHECK(pe::Interface::hitTest(r, window, button).kind == pe::Interface::Hit::Kind::None);
    teleport(r, roster[0], 5, 3);
    pe::RangeHelper::showRanges(r, roster[0]);
    clickCell(r, 5, 2);
    CHECK(pe::Interface::hitTest(r, window, button).kind == pe::Interface::Hit::Kind::AttackButton);
    pe::unloadStage(r);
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
        testStage(tmp);
        testActions();
        testCombat();
        testInterfaceHitTest();
    } catch (const std::exception& e) {
        std::cerr << "Exception inattendue : " << e.what() << '\n';
        ++g_failures;
    }

    fs::remove_all(tmp);
    if (g_failures == 0)
        std::cout << "Tous les tests passent.\n";
    else
        std::cout << g_failures << " echec(s).\n";
    return g_failures;
}
