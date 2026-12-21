#include "pe/CombatStage.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/PhaseHelper.hpp"
#include "pe/PokemonFactory.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/Renderer.hpp"
#include "pe/StageCommon.hpp"
#include "pe/ai/AiArchetypes.hpp"
#include "pe/ai/EnemyAi.hpp"
#include "pe/ai/EnemyAiFactory.hpp"
#include "pe/components/AiComponents.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/CombatComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <stdexcept>
#include <string>

namespace pe::CombatStage {

namespace {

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

// "victory" / "defeat" de map.json ; absents = battre tout le monde / tous nos pokemon KO.
CombatConditions parseConditions(const nlohmann::json& json)
{
    CombatConditions conditions;
    if (json.contains("victory")) {
        const auto& v = json.at("victory");
        const auto type = v.at("type").get<std::string>();
        if (type == "defeatAll") {
            conditions.victory = VictoryRule::DefeatAll;
        } else if (type == "surviveTurns") {
            conditions.victory = VictoryRule::SurviveTurns;
            conditions.surviveTurns = v.at("turns").get<int>();
        } else {
            throw std::runtime_error("condition de victoire inconnue '" + type + "' (defeatAll, surviveTurns)");
        }
    }
    if (json.contains("defeat")) {
        const auto& d = json.at("defeat");
        const auto type = d.at("type").get<std::string>();
        if (type == "allAlliesKo") {
            conditions.defeat = DefeatRule::AllAlliesKo;
        } else if (type == "allyKo") {
            conditions.defeat = DefeatRule::AllyKo;
            conditions.allyId = d.at("pokemonId").get<int>();
        } else {
            throw std::runtime_error("condition de defaite inconnue '" + type + "' (allAlliesKo, allyKo)");
        }
    }
    return conditions;
}

} // namespace

void load(entt::registry& registry, const std::vector<entt::entity>& roster, const nlohmann::json& json)
{
    // Bonus
    for (const auto& bonus : json.value("bonuses", nlohmann::json::array())) {
        const auto tile = StageCommon::walkableTile(registry, bonus, "bonus");
        registry.get<TileInfo>(tile).modifier = parseBonus(bonus.at("type").get<std::string>());
    }

    // Nos pokemon, dans l'ordre des spawns
    const auto& spawns = json.at("playerSpawns");
    for (size_t i = 0; i < roster.size() && i < spawns.size(); ++i) {
        StageCommon::placePokemon(registry, roster[i], StageCommon::walkableTile(registry, spawns[i], "spawn joueur"),
                                  "spawn joueur");
    }

    // Ennemis
    for (const auto& enemy : json.value("enemies", nlohmann::json::array())) {
        const auto tile = StageCommon::walkableTile(registry, enemy, "ennemi");
        const auto pokemon = PokemonFactory::createPokemon(registry, enemy.at("pokemonId").get<int>(),
                                                           enemy.value("level", 1));
        PokemonFactory::markStageEntity(registry, pokemon);
        StageCommon::placePokemon(registry, pokemon, tile, "ennemi");
        // IA : les poids de son archetype (guard par defaut) et le drapeau "dort" s'il est demande.
        registry.emplace<AiWeights>(pokemon, AiArchetypes::byName(enemy.value("archetype", std::string("guard"))));
        if (enemy.value("dormant", false)) {
            registry.emplace<AiDormant>(pokemon);
        }
    }

    registry.ctx().insert_or_assign(parseConditions(json));
    // L'IA du niveau (une classe par niveau, champ "ai" ; sans "ai" : IdleAi).
    registry.ctx().insert_or_assign(EnemyBrain{EnemyAiFactory::create(json.value("ai", std::string()))});
    registry.ctx().get<LastCombat>() = {};
    auto& state = registry.ctx().get<StageState>();
    state.turn = 1;
    PhaseHelper::startPlayerPhase(registry);
}

void handleEvent(entt::registry& registry, sf::Vector2u windowSize, const InputEvent& event)
{
    switch (event.type) {
    case InputEvent::Type::Accept:
        CursorHelper::onAccept(registry, windowSize); // panneau ou carte, la ou est le curseur
        break;
    case InputEvent::Type::Cancel:
        ActionStateHelper::handleCancel(registry);
        break;
    case InputEvent::Type::Zoom:
        CameraHelper::zoomAt(registry, event.zoom);
        break;
    default:
        break; // CursorMove, ToggleDebug et Quit sont traites par la partie commune (Game.cpp)
    }
}

void consumeArrivals(entt::registry& registry)
{
    std::vector<std::pair<entt::entity, entt::entity>> arrivals;
    for (auto [entity, finished] : registry.view<WalkFinished>().each()) {
        arrivals.emplace_back(entity, finished.from);
    }
    for (const auto& [pokemon, from] : arrivals) {
        registry.remove<WalkFinished>(pokemon);
        ActionStateHelper::finishMove(registry, pokemon, from); // ne fait rien sans machine a etats
    }
}

void checkConditions(entt::registry& registry)
{
    auto& state = registry.ctx().get<StageState>();
    if (state.outcome != Outcome::None || InputLock::isLocked(registry)) {
        return; // deja fini, ou on attend la fin d'une chute / d'une marche
    }
    const auto& conditions = registry.ctx().get<CombatConditions>();

    int allies = 0;
    int enemies = 0;
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        if (info.tile == entt::null) {
            continue;
        }
        if (registry.all_of<Playable>(entity)) {
            ++allies;
        } else {
            ++enemies;
        }
    }

    bool defeat = false;
    if (conditions.defeat == DefeatRule::AllAlliesKo) {
        defeat = allies == 0;
    } else {
        for (auto [entity, info] : registry.view<PokemonInfo, Playable, Fainted>().each()) {
            defeat = defeat || info.id == conditions.allyId;
        }
    }

    bool victory = false;
    if (conditions.victory == VictoryRule::DefeatAll) {
        victory = enemies == 0;
    } else {
        victory = state.turn > conditions.surviveTurns;
    }

    // La defaite l'emporte si les deux arrivent en meme temps.
    if (defeat) {
        state.outcome = Outcome::Defeat;
    } else if (victory) {
        state.outcome = Outcome::Victory;
    }
    if (state.outcome != Outcome::None) {
        ActionStateHelper::deselect(registry);
        state.running = false; // on sort de la boucle du stage
    }
}

void update(entt::registry& registry, sf::RenderWindow& window, float dt)
{
    CameraHelper::update(registry, window, dt);
    consumeArrivals(registry);
    PhaseHelper::update(registry, dt);
    // A chaque frame : la camera peut bouger alors que le curseur reste immobile.
    CursorHelper::refresh(registry, window.getSize());
    MovementHelper::updatePreview(registry); // fleche vers la case survolee
    checkConditions(registry);
    RangeHelper::updateHover(registry);      // portee transparente du pokemon survole
}

void renderUnderPokemons(entt::registry& registry, sf::RenderTarget& target)
{
    Renderer::drawBonusMarkers(registry, target);
    Renderer::drawTileRanges(registry, target);
    Renderer::drawPathPreview(registry, target);
    Renderer::drawTileFrames(registry, target);
}

void renderOverPokemons(entt::registry& registry, sf::RenderTarget& target)
{
    Renderer::renderInterface(registry, target); // calque par-dessus le jeu
}

void unload(entt::registry& registry)
{
    RangeHelper::clearRanges(registry);
    RangeHelper::clearHoverRanges(registry);
    // Nos pokemon KO reviennent avec tous leurs PV apres le stage.
    for (auto [entity, stats] : registry.view<PokemonStats, Fainted>().each()) {
        stats.hp = stats.maxHp;
        PortraitHelper::updateFromHealth(registry, entity); // quitte Pain
    }
    registry.clear<Fainted, HasActed, ActionStateMachine, Selected, Targeted, PathPreview>();
    registry.clear<AiOrder, AiDormant, AiPriorityTarget, AiWeights>();
    if (auto* brain = registry.ctx().find<EnemyBrain>()) {
        brain->ai.reset(); // l'IA du niveau disparait avec lui
    }
}

} // namespace pe::CombatStage
