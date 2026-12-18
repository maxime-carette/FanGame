#include "pe/PhaseHelper.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CombatRules.hpp"
#include "pe/EnemyTurn.hpp"
#include "pe/InputLock.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>

namespace pe::PhaseHelper {

namespace {

// Case Soin : les pokemon du camp qui commence sa phase recuperent des PV.
void healOnTiles(entt::registry& registry, bool playerSide)
{
    for (auto [entity, info, stats] : registry.view<PokemonInfo, PokemonStats>().each()) {
        if (info.tile == entt::null || registry.all_of<Playable>(entity) != playerSide) {
            continue;
        }
        if (registry.get<TileInfo>(info.tile).modifier != TileModifier::Heal) {
            continue;
        }
        const int heal = std::max(1, stats.maxHp * CombatRules::kHealPercent / 100);
        stats.hp = std::min(stats.maxHp, stats.hp + heal);
        PortraitHelper::updateFromHealth(registry, entity);
    }
}

} // namespace

void startPlayerPhase(entt::registry& registry)
{
    registry.clear<HasActed>();
    registry.clear<ActionStateMachine>();
    // Une machine a etats neuve (Idle) pour chaque allie present sur la carte.
    for (auto [entity, info] : registry.view<PokemonInfo, Playable>().each()) {
        if (info.tile != entt::null) {
            registry.emplace<ActionStateMachine>(entity);
        }
    }
    healOnTiles(registry, true);
    registry.ctx().get<StageState>().phase = Phase::Player;
}

void startEnemyPhase(entt::registry& registry)
{
    ActionStateHelper::deselect(registry);
    registry.clear<HasActed>();
    registry.clear<ActionStateMachine>();
    // Les memes tuyaux que pour le joueur : une machine a etats neuve (Idle) pour chaque ennemi present.
    for (auto [entity, info] : registry.view<PokemonInfo>(entt::exclude<Playable>).each()) {
        if (info.tile != entt::null) {
            registry.emplace<ActionStateMachine>(entity);
        }
    }
    healOnTiles(registry, false);
    registry.ctx().get<StageState>().phase = Phase::Enemy;
    EnemyTurn::start(registry); // l'IA du niveau se reveille
}

bool allPlayersActed(entt::registry& registry)
{
    bool anyPlayer = false;
    for (auto [entity, info] : registry.view<PokemonInfo, Playable>().each()) {
        if (info.tile == entt::null) {
            continue; // pas deploye ou KO
        }
        anyPlayer = true;
        if (!registry.all_of<HasActed>(entity)) {
            return false;
        }
    }
    return anyPlayer;
}

void update(entt::registry& registry, float dt)
{
    auto& state = registry.ctx().get<StageState>();
    if (state.outcome != Outcome::None) {
        return; // stage termine
    }
    if (InputLock::isLocked(registry)) {
        return; // on attend la fin de ce qui bloque (marche, chute au KO, replique...)
    }
    switch (state.phase) {
    case Phase::Player:
        if (allPlayersActed(registry)) {
            startEnemyPhase(registry);
        }
        break;
    case Phase::Enemy:
        // L'IA joue ses coups un par un (EnemyTurn) ; quand elle a fini, tour suivant.
        if (EnemyTurn::update(registry, dt)) {
            ++state.turn;
            startPlayerPhase(registry);
        }
        break;
    }
}

} // namespace pe::PhaseHelper
