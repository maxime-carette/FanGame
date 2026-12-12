#include "pe/Game.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/AnimationHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/Database.hpp"
#include "pe/MapLoader.hpp"
#include "pe/MouseHelper.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/PhaseHelper.hpp"
#include "pe/PokemonFactory.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/Renderer.hpp"
#include "pe/Resources.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/CombatComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>
#include <nlohmann/json.hpp>

#include <fstream>
#include <stdexcept>
#include <string>

namespace pe {

namespace {

nlohmann::json readJson(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Fichier introuvable : " + path.string());
    }
    try {
        return nlohmann::json::parse(file);
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error("JSON invalide dans " + path.string() + " : " + e.what());
    }
}

std::string cellName(int x, int y)
{
    return "(" + std::to_string(x) + ", " + std::to_string(y) + ")";
}

// Verifie qu'une case est dans la carte et franchissable, et renvoie sa tuile.
entt::entity walkableTile(entt::registry& registry, const nlohmann::json& j, const std::string& what)
{
    const int x = j.at("x").get<int>();
    const int y = j.at("y").get<int>();
    const entt::entity tile = RangeHelper::tileAt(registry, {x, y});
    if (tile == entt::null) {
        throw std::runtime_error(what + " hors de la carte en " + cellName(x, y));
    }
    if (isBlocked(registry.get<TileInfo>(tile).modifier)) {
        throw std::runtime_error(what + " sur un mur ou de l'eau en " + cellName(x, y));
    }
    return tile;
}

void placePokemon(entt::registry& registry, entt::entity pokemon, entt::entity tile, const std::string& what)
{
    if (MouseHelper::pokemonOnTile(registry, tile) != entt::null) {
        const auto pos = registry.get<TileInfo>(tile).pos;
        throw std::runtime_error(what + " sur une case deja occupee " + cellName(pos.x, pos.y));
    }
    registry.get<PokemonInfo>(pokemon).tile = tile;
}

TileModifier parseBonus(const std::string& type)
{
    if (type == "attack") {
        return TileModifier::Attack;
    }
    if (type == "spAttack") {
        return TileModifier::SpAttack;
    }
    if (type == "defense") {
        return TileModifier::Defense;
    }
    if (type == "heal") {
        return TileModifier::Heal;
    }
    throw std::runtime_error("type de bonus inconnu '" + type + "' (attack, spAttack, defense, heal)");
}

// --- Les trois etapes de la boucle ---------------------------------------

void handleEvents(entt::registry& registry, sf::RenderWindow& window)
{
    while (const std::optional event = window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            window.close();
        } else if (const auto* click = event->getIf<sf::Event::MouseButtonPressed>()) {
            MouseHelper::update(registry, window, click->position);
            if (click->button == sf::Mouse::Button::Left) {
                MouseHelper::onLeftClick(registry, window);
            } else if (click->button == sf::Mouse::Button::Right) {
                MouseHelper::onRightClick(registry);
            }
        } else if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>()) {
            CameraHelper::zoomAt(registry, wheel->delta);
        } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::F1) {
                auto& state = registry.ctx().get<StageState>();
                state.debugOverlay = !state.debugOverlay;
            } else if (key->code == sf::Keyboard::Key::Escape) {
                MouseHelper::onRightClick(registry);
            }
        }
    }
}

void update(entt::registry& registry, sf::RenderWindow& window, float dt)
{
    CameraHelper::update(registry, window, dt);
    MovementHelper::update(registry, dt);   // marches en cours (finishMove a l arrivee)
    AnimationHelper::update(registry, dt);
    PhaseHelper::update(registry);
    // A chaque frame : la camera peut bouger alors que la souris reste immobile.
    MouseHelper::update(registry, window, sf::Mouse::getPosition(window));
    MovementHelper::updatePreview(registry); // fleche vers la case survolee
}

void render(entt::registry& registry, sf::RenderWindow& window)
{
    window.setView(CameraHelper::view(registry, window));
    window.clear(sf::Color(20, 20, 28));
    Renderer::drawBackground(registry, window);
    Renderer::drawBonusMarkers(registry, window);
    Renderer::drawTileRanges(registry, window);
    Renderer::drawPathPreview(registry, window);
    if (registry.ctx().get<StageState>().debugOverlay) {
        Renderer::drawDebugOverlay(registry, window);
    }
    Renderer::drawCursor(registry, window);
    Renderer::drawPokemons(registry, window);
    Renderer::renderInterface(registry, window); // calque par-dessus le jeu
    window.display();
}

} // namespace

// Les 10 morceaux de la fleche de deplacement (res/ui/arrows, generes par res/tools/ArrowMaker).
static void loadArrowSprites(entt::registry& registry)
{
    static constexpr const char* kFiles[kArrowPieceCount] = {
        "head_from_top", "head_from_bottom", "head_from_left", "head_from_right",
        "horizontal", "vertical",
        "corner_top_right", "corner_top_left", "corner_bottom_right", "corner_bottom_left"};
    ArrowSprites sprites;
    for (std::size_t i = 0; i < kArrowPieceCount; ++i) {
        const auto path = std::filesystem::path("res/ui/arrows") / (std::string(kFiles[i]) + ".png");
        sprites.textures[i] = Resources::loadTexture(registry, path);
    }
    registry.ctx().emplace<ArrowSprites>(sprites);
}

void initData(entt::registry& registry)
{
    auto& ctx = registry.ctx();
    ctx.emplace<GameDatabase>(loadDatabase("res/data/pokemon.json", "res/data/moves.json"));
    ctx.emplace<TextureCache>();
    ctx.emplace<StageResources>();
    ctx.emplace<MouseInfo>();
    ctx.emplace<StageState>();
    ctx.emplace<Roster>();
    ctx.emplace<UiResources>();
    ctx.emplace<LastCombat>();
    ctx.emplace<CombatRng>();
    ctx.emplace<AnimationLibrary>();
    Resources::loadUiFont(registry, "res/font");
    loadArrowSprites(registry);
}

void initLibraries(entt::registry& registry, sf::RenderWindow& window)
{
    window.create(sf::VideoMode({1280u, 720u}), "PokemonEmblem");
    window.setFramerateLimit(60);
    initData(registry);
}

std::vector<entt::entity> createNewGame(entt::registry& registry)
{
    std::vector<entt::entity> roster;
    const auto json = readJson("res/data/new_game.json");
    for (const auto& starter : json.at("starters")) {
        const auto pokemon = PokemonFactory::createPokemon(registry, starter.at("pokemonId").get<int>(),
                                                           starter.value("level", 5));
        registry.emplace<Playable>(pokemon);
        roster.push_back(pokemon);
    }
    registry.ctx().get<Roster>().members = roster;
    return roster;
}

void loadStage(entt::registry& registry, const std::vector<entt::entity>& roster,
               const std::filesystem::path& mapJson)
{
    const auto json = readJson(mapJson);
    const auto dir = mapJson.parent_path();

    try {
        // Terrain (murs / eau) depuis le .pmdmap de MapMaker
        const int tileSize = json.value("tileSize", 24);
        const auto terrain = MapLoader::readPmdmap(dir / json.at("terrain").get<std::string>());
        const auto backgroundPath = dir / json.at("background").get<std::string>();

        // Fond : optionnel, mais s'il existe il doit correspondre au terrain
        auto& resources = registry.ctx().get<StageResources>();
        resources.background.reset();
        if (std::filesystem::exists(backgroundPath)) {
            auto texture = std::make_unique<sf::Texture>();
            if (!texture->loadFromFile(backgroundPath)) {
                throw std::runtime_error("impossible de lire " + backgroundPath.string());
            }
            const sf::Vector2u expected(static_cast<unsigned>(terrain.width * tileSize),
                                        static_cast<unsigned>(terrain.height * tileSize));
            if (texture->getSize() != expected) {
                throw std::runtime_error(backgroundPath.string() + " fait " + std::to_string(texture->getSize().x) +
                                         "x" + std::to_string(texture->getSize().y) + " px, attendu " +
                                         std::to_string(expected.x) + "x" + std::to_string(expected.y) +
                                         " (terrain " + std::to_string(terrain.width) + "x" +
                                         std::to_string(terrain.height) + " cases de " +
                                         std::to_string(tileSize) + " px)");
            }
            resources.background = std::move(texture);
        }

        MapLoader::createMap(registry, terrain, tileSize, backgroundPath);

        // Bonus
        for (const auto& bonus : json.value("bonuses", nlohmann::json::array())) {
            const auto tile = walkableTile(registry, bonus, "bonus");
            registry.get<TileInfo>(tile).modifier = parseBonus(bonus.at("type").get<std::string>());
        }

        // Nos pokemon, dans l'ordre des spawns
        const auto& spawns = json.at("playerSpawns");
        for (size_t i = 0; i < roster.size() && i < spawns.size(); ++i) {
            placePokemon(registry, roster[i], walkableTile(registry, spawns[i], "spawn joueur"), "spawn joueur");
        }

        // Ennemis
        for (const auto& enemy : json.value("enemies", nlohmann::json::array())) {
            const auto tile = walkableTile(registry, enemy, "ennemi");
            const auto pokemon = PokemonFactory::createPokemon(registry, enemy.at("pokemonId").get<int>(),
                                                               enemy.value("level", 1));
            PokemonFactory::markStageEntity(registry, pokemon);
            placePokemon(registry, pokemon, tile, "ennemi");
        }
    } catch (const nlohmann::json::exception& e) {
        unloadStage(registry);
        throw std::runtime_error(mapJson.string() + " : " + e.what());
    } catch (const std::exception& e) {
        unloadStage(registry);
        throw std::runtime_error(mapJson.string() + " : " + e.what());
    }

    CameraHelper::createCamera(registry);
    registry.ctx().get<MouseInfo>() = {};
    auto& state = registry.ctx().get<StageState>();
    state.turn = 1;
    state.outcome = Outcome::None;
    registry.ctx().get<LastCombat>() = {};
    PhaseHelper::startPlayerPhase(registry);
    state.running = true;
}

void stageLoop(entt::registry& registry, sf::RenderWindow& window)
{
    sf::Clock clock;
    while (window.isOpen() && registry.ctx().get<StageState>().running) {
        const float dt = clock.restart().asSeconds();
        handleEvents(registry, window);
        update(registry, window, dt);
        render(registry, window);
    }
}

void unloadStage(entt::registry& registry)
{
    RangeHelper::clearRanges(registry);
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        info.tile = entt::null;
    }

    auto view = registry.view<StageEntity>();
    std::vector<entt::entity> toDestroy(view.begin(), view.end());
    registry.destroy(toDestroy.begin(), toDestroy.end());

    registry.ctx().get<StageResources>().background.reset();
    // Nos pokemon KO reviennent avec tous leurs PV apres le stage.
    for (auto [entity, stats] : registry.view<PokemonStats, Fainted>().each()) {
        stats.hp = stats.maxHp;
        PortraitHelper::updateFromHealth(registry, entity); // quitte Pain
    }
    registry.clear<Fainted>();

    registry.ctx().get<MouseInfo>() = {};
    registry.clear<HasActed, ActionStateMachine, Selected, Targeted, Fainting, BlocksInput, PathPreview, Walking>();
    // Nos pokemon repartent en Idle (une chute interrompue ne doit pas rester figee).
    for (auto [entity, animator] : registry.view<Animator, Playable>().each()) {
        AnimationHelper::play(registry, entity, AnimId::Idle);
    }
    registry.ctx().get<StageState>().running = false;
}

} // namespace pe
