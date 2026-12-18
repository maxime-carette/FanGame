#pragma once

#include <entt/entity/registry.hpp>

namespace pe::PhaseHelper {

void startPlayerPhase(entt::registry& registry);   // retire HasActed de tous, phase = Player
void startEnemyPhase(entt::registry& registry);    // phase = Enemy : machines sur les ennemis, IA reveillee

// Tous les Playable places sur la carte ont HasActed.
bool allPlayersActed(entt::registry& registry);

// Appele a chaque image par CombatStage::update : enchaine les phases ; en phase ennemie, fait jouer l'IA.
void update(entt::registry& registry, float dt);

} // namespace pe::PhaseHelper
