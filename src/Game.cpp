// Partie commune a tous les stages. Ce qui est propre a un type de stage est dans
// CombatStage.cpp et CinematicStage.cpp, appeles selon StageState::type.
#include "pe/Game.hpp"

#include "pe/AnimationHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/CinematicStage.hpp"
#include "pe/CombatStage.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/Database.hpp"
#include "pe/DialogueHelper.hpp"
#include "pe/FadeHelper.hpp"
#include "pe/Interface.hpp"
#include "pe/MapLoader.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/PokemonFactory.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/PropHelper.hpp"
#include "pe/Renderer.hpp"
#include "pe/Resources.hpp"
#include "pe/ShakeHelper.hpp"
#include "pe/TypeHelper.hpp"
#include "pe/StageCommon.hpp"
#include "pe/components/AnimationComponents.hpp"
#include "pe/components/CinematicComponents.hpp"
#include "pe/components/CombatComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/PropComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/System/Clock.hpp>
#include <nlohmann/json.hpp>

#include <stdexcept>
#include <string>

namespace pe {

namespace {

StageType parseStageType(const nlohmann::json& json)
{
    const auto type = json.value("type", std::string("combat"));
    if (type == "combat") {
        return StageType::Combat;
    }
    if (type == "cinematic") {
        return StageType::Cinematic;
    }
    throw std::runtime_error("type de stage inconnu '" + type + "' (combat, cinematic)");
}

// Terrain (.pmdmap), fond (PNG de la bonne taille), entite carte + une entite par case.
void loadMap(entt::registry& registry, const nlohmann::json& json, const std::filesystem::path& dir)
{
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
            throw std::runtime_error(backgroundPath.string() + " fait " + std::to_string(texture->getSize().x) + "x" +
                                     std::to_string(texture->getSize().y) + " px, attendu " +
                                     std::to_string(expected.x) + "x" + std::to_string(expected.y) + " (terrain " +
                                     std::to_string(terrain.width) + "x" + std::to_string(terrain.height) +
                                     " cases de " + std::to_string(tileSize) + " px)");
        }
        resources.background = std::move(texture);
    }
    MapLoader::createMap(registry, terrain, tileSize, backgroundPath);
}

// Decors de carte poses par map.json ("props"), communs aux deux types de stage : visuels seulement.
void loadMapProps(entt::registry& registry, const nlohmann::json& json)
{
    for (const auto& p : json.value("props", nlohmann::json::array())) {
        const auto id = p.value("id", std::string());
        if (!id.empty() && PropHelper::find(registry, id) != entt::null) {
            throw std::runtime_error("decor '" + id + "' : id en double dans \"props\"");
        }
        const sf::Vector2i cell{p.at("x").get<int>(), p.at("y").get<int>()};
        PropHelper::spawn(registry, p.at("prop").get<std::string>(), PropHelper::cellCenter(registry, cell),
                          PropLayer::Map, id);
    }
}

// --- Les trois etapes de la boucle : commun puis partie du type de stage -------------

StageType currentType(entt::registry& registry)
{
    return registry.ctx().get<StageState>().type;
}

void handleEvents(entt::registry& registry, sf::RenderWindow& window, InputManager& input)
{
    while (const std::optional event = input.poll()) {
        handleInputEvent(registry, window.getSize(), *event);
    }
}

void update(entt::registry& registry, sf::RenderWindow& window, float dt)
{
    // Commun : les systemes qui font avancer les composants poses par le combat ou par le script.
    MovementHelper::update(registry, dt);  // marches (Walking) ; a l'arrivee : WalkFinished
    CameraHelper::update(registry, window.getSize(), dt); // plan en cours (CameraPath) ou suivi
    AnimationHelper::update(registry, dt); // images des Animator, fin des chutes
    FadeHelper::update(registry, dt);      // fondu de l'ecran
    ShakeHelper::update(registry, dt);     // tremblement de la carte
    PropHelper::update(registry, dt);      // images et deplacements des decors
    DialogueHelper::update(registry, dt);  // texte qui defile

    switch (currentType(registry)) {
    case StageType::Combat:
        CombatStage::update(registry, window.getSize(), window.hasFocus(), dt);
        break;
    case StageType::Cinematic:
        CinematicStage::update(registry, dt);
        break;
    }
}

// Le monde (sans display) : partage par la boucle du stage et par l'ecran de fin.
void drawWorld(entt::registry& registry, sf::RenderTarget& target)
{
    const bool combat = currentType(registry) == StageType::Combat;
    target.setView(CameraHelper::view(registry, target));
    target.clear(sf::Color(20, 20, 28));
    Renderer::drawBackground(registry, target);
    if (combat) {
        CombatStage::renderUnderPokemons(registry, target);
    }
    if (registry.ctx().get<StageState>().debugOverlay) {
        Renderer::drawDebugOverlay(registry, target);
    }
    Renderer::drawMapObjects(registry, target); // pokemon et decors de carte, tries par profondeur
    PropHelper::drawScreenProps(registry, target); // decors d'ecran : sur la carte, sous l'interface
    if (combat) {
        CombatStage::renderOverPokemons(registry, target); // panneaux ; en cinematique, rien
    }
    FadeHelper::draw(registry, target);       // le fondu recouvre la carte et les panneaux...
    Renderer::drawDialogue(registry, target); // ...mais pas la replique : on peut parler dans le noir
}

void render(entt::registry& registry, sf::RenderWindow& window)
{
    drawWorld(registry, window);
    Renderer::drawCursor(registry, window); // le curseur du jeu, par-dessus tout
    window.display();
}

} // namespace

void handleInputEvent(entt::registry& registry, sf::Vector2u windowSize, const InputEvent& event)
{
    auto& state = registry.ctx().get<StageState>();

    // Commun : quitter, grille de debug, curseur (dans tous les types de stage).
    switch (event.type) {
    case InputEvent::Type::Quit:
        state.quit = true;
        state.running = false;
        return;
    case InputEvent::Type::ToggleDebug:
        state.debugOverlay = !state.debugOverlay;
        return;
    case InputEvent::Type::CursorMove:
        CursorHelper::moveTo(registry, windowSize, event.position);
        return;
    default:
        break;
    }

    // Commun : une replique ouverte prend Accept pour elle seule
    // (fermer une replique ne doit pas selectionner le pokemon qui est dessous).
    if (DialogueHelper::isOpen(registry) && event.type == InputEvent::Type::Accept) {
        DialogueHelper::confirm(registry);
        return;
    }

    // Propre au type : seul le combat reagit au joueur (la cinematique n'a aucune entree pour le moment).
    if (currentType(registry) == StageType::Combat) {
        CombatStage::handleEvent(registry, windowSize, event);
    }
}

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
    ctx.emplace<TypeChart>(TypeHelper::loadChart("res/data/types.json")); // attaque x defenseur
    ctx.emplace<TextureCache>();
    ctx.emplace<StageResources>();
    CursorHelper::create(registry); // le curseur du jeu : une entite, jamais detruite
    ctx.emplace<StageState>();
    ctx.emplace<Roster>();
    ctx.emplace<UiResources>();
    ctx.emplace<LastCombat>();
    ctx.emplace<CombatRng>();
    ctx.emplace<AnimationLibrary>();
    ctx.emplace<ScreenFade>();
    ctx.emplace<ScreenShake>();
    ctx.emplace<PropLibrary>();
    ctx.emplace<CombatConditions>();
    ctx.emplace<CinematicScript>();
    ctx.emplace<RosterSnapshot>();
    Resources::loadUiFont(registry, "res/font");
    loadArrowSprites(registry);
    TypeHelper::loadIcons(registry);
}

void initLibraries(entt::registry& registry, sf::RenderWindow& window)
{
    // Taille fixe : pas de bord redimensionnable ni de bouton agrandir.
    window.create(sf::VideoMode({1280u, 720u}), "PokemonEmblem", sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);
    window.setMouseCursorVisible(false); // le jeu dessine son propre curseur
    window.setKeyRepeatEnabled(false);   // les fleches sont lues comme tenues (InputManager)
    initData(registry);
}

std::vector<entt::entity> createNewGame(entt::registry& registry, const std::filesystem::path& starters)
{
    std::vector<entt::entity> roster;
    const auto json = StageCommon::readJson(starters);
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
    const auto json = StageCommon::readJson(mapJson);
    const auto dir = mapJson.parent_path();
    auto& state = registry.ctx().get<StageState>();

    try {
        // Le type d'abord : en cas d'erreur, unloadStage doit savoir quoi defaire.
        state.type = parseStageType(json);
        state.outcome = Outcome::None;
        takeRosterSnapshot(registry);
        loadMap(registry, json, dir);
        loadMapProps(registry, json);
        CameraHelper::createCamera(registry); // avant le type : l'ouverture d'un combat y range ses plans
        switch (state.type) {
        case StageType::Combat:
            CombatStage::load(registry, roster, json);
            break;
        case StageType::Cinematic:
            CinematicStage::load(registry, roster, json);
            break;
        }
    } catch (const nlohmann::json::exception& e) {
        unloadStage(registry);
        throw std::runtime_error(mapJson.string() + " : " + e.what());
    } catch (const std::exception& e) {
        unloadStage(registry);
        throw std::runtime_error(mapJson.string() + " : " + e.what());
    }

    CursorHelper::clearHover(registry);
    FadeHelper::reset(registry);
    ShakeHelper::reset(registry);
    state.quit = false;
    state.skipOpening = false; // ne vaut que pour ce chargement
    state.running = true;
}

void stageLoop(entt::registry& registry, sf::RenderWindow& window, InputManager& input)
{
    sf::Clock clock;
    while (window.isOpen() && registry.ctx().get<StageState>().running) {
        const float dt = clock.restart().asSeconds();
        input.collect(window, dt); // le materiel -> nos evenements
        handleEvents(registry, window, input);
        update(registry, window, dt);
        input.syncCursor(window, CursorHelper::get(registry).pixel);
        render(registry, window);
    }
    if (registry.ctx().get<StageState>().quit) {
        window.close();
    }
}

void unloadStage(entt::registry& registry)
{
    // Propre au type de stage
    switch (currentType(registry)) {
    case StageType::Combat:
        CombatStage::unload(registry);
        break;
    case StageType::Cinematic:
        CinematicStage::unload(registry);
        break;
    }

    // Commun : tout le monde quitte la carte, le stage est detruit.
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        info.tile = entt::null;
    }
    auto view = registry.view<StageEntity>();
    std::vector<entt::entity> toDestroy(view.begin(), view.end());
    registry.destroy(toDestroy.begin(), toDestroy.end());
    registry.ctx().get<StageResources>().background.reset();

    // Nos pokemon repartent en Idle, face au bas (une chute ou une marche interrompue ne reste pas figee).
    for (auto [entity, animator] : registry.view<Animator, Playable>().each()) {
        AnimationHelper::play(registry, entity, AnimId::Idle);
        animator.facing = Direction::Down;
        animator.speed = 1.f;
    }
    registry.clear<Walking, WalkFinished, Fainting, BlocksInput, PropMotion>();
    ShakeHelper::reset(registry);
    CursorHelper::clearHover(registry);
    registry.ctx().get<StageState>().running = false;
}

StageChoice showStageResult(entt::registry& registry, sf::RenderWindow& window, InputManager& input)
{
    const Outcome outcome = registry.ctx().get<StageState>().outcome;
    sf::Clock clock;
    while (window.isOpen()) {
        const float dt = clock.restart().asSeconds();
        input.collect(window, dt);
        const sf::FloatRect button = Interface::resultButtonRect(window.getSize());
        while (const std::optional event = input.poll()) {
            if (event->type == InputEvent::Type::Quit) {
                window.close();
                return StageChoice::Quit;
            }
            if (event->type == InputEvent::Type::CursorMove) {
                CursorHelper::moveTo(registry, window.getSize(), event->position);
            }
            if (event->type == InputEvent::Type::Accept &&
                button.contains(sf::Vector2f(CursorHelper::get(registry).pixel))) {
                return outcome == Outcome::Defeat ? StageChoice::Retry : StageChoice::Continue;
            }
        }
        AnimationHelper::update(registry, dt); // les pokemon continuent de respirer derriere
        drawWorld(registry, window);
        const bool hover = button.contains(sf::Vector2f(CursorHelper::get(registry).pixel));
        Renderer::drawStageResult(registry, window, outcome, hover);
        Renderer::drawCursor(registry, window);
        window.display();
    }
    return StageChoice::Quit;
}

StageChoice runStage(entt::registry& registry, sf::RenderWindow& window, InputManager& input,
                     const std::vector<entt::entity>& roster, const std::filesystem::path& mapJson)
{
    loadStage(registry, roster, mapJson);
    stageLoop(registry, window, input);

    StageChoice choice = window.isOpen() ? StageChoice::Continue : StageChoice::Quit;
    if (choice == StageChoice::Continue && currentType(registry) == StageType::Combat) {
        choice = showStageResult(registry, window, input);
    }
    unloadStage(registry);
    if (choice == StageChoice::Retry) {
        restoreRosterSnapshot(registry); // on recommence dans l'etat du debut du stage
        registry.ctx().get<StageState>().skipOpening = true; // il a deja vu l'ouverture
    }
    return choice;
}

void takeRosterSnapshot(entt::registry& registry)
{
    auto& snapshot = registry.ctx().get<RosterSnapshot>();
    snapshot.entries.clear();
    for (const auto pokemon : registry.ctx().get<Roster>().members) {
        RosterSnapshot::Entry entry;
        entry.pokemon = pokemon;
        entry.stats = registry.get<PokemonStats>(pokemon);
        const auto& pool = registry.get<PokemonMovePool>(pokemon);
        for (int i = 0; i < pool.count; ++i) {
            entry.pp.push_back(registry.get<MoveInfo>(pool.moves[i]).pp);
        }
        entry.equipped = pool.equipped;
        if (const auto* portrait = registry.try_get<PokemonPortrait>(pokemon)) {
            entry.expression = portrait->current;
        }
        snapshot.entries.push_back(entry);
    }
}

void restoreRosterSnapshot(entt::registry& registry)
{
    for (const auto& entry : registry.ctx().get<RosterSnapshot>().entries) {
        if (!registry.valid(entry.pokemon)) {
            continue;
        }
        registry.get<PokemonStats>(entry.pokemon) = entry.stats;
        auto& pool = registry.get<PokemonMovePool>(entry.pokemon);
        for (int i = 0; i < pool.count && i < static_cast<int>(entry.pp.size()); ++i) {
            registry.get<MoveInfo>(pool.moves[i]).pp = entry.pp[i];
        }
        pool.equipped = entry.equipped;
        PortraitHelper::setExpression(registry, entry.pokemon, entry.expression);
    }
}

} // namespace pe
