#include "pe/PhaseHelper.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CombatRules.hpp"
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
    registry.clear<ActionStateMachine>();
    healOnTiles(registry, false);
    registry.ctx().get<StageState>().phase = Phase::Enemy;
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

void update(entt::registry& registry)
{
    auto& state = registry.ctx().get<StageState>();
    if (state.outcome != Outcome::None) {
        return; // stage termine
    }
    if (InputLock::isLocked(registry)) {
        return; // on attend la fin de ce qui bloque (chute au KO...)
    }
    switch (state.phase) {
    case Phase::Player:
        if (allPlayersActed(registry)) {
            startEnemyPhase(registry);
        }
        break;
    case Phase::Enemy:
        // Pas encore d'IA : les ennemis ne font rien, on rend la main au joueur.
        ++state.turn;
        startPlayerPhase(registry);
        break;
    }
}

} // namespace pe::PhaseHelper
