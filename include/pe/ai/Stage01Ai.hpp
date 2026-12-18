#pragma once

#include "pe/ai/EnemyAi.hpp"

namespace pe {

// Stage 1, la grotte : deux vagues.
//   Vague 1 : les ennemis eveilles (deux Racaillou "brute") foncent des le tour 1.
//   Vague 2 : les ennemis "dormant" (Ramboum et le dernier Racaillou) attendent.
// Quand il ne reste plus aucun ennemi eveille sur la carte, tous les dormants se reveillent.
// La composition des vagues est dans res/stage/01/map.json ("archetype", "dormant").
class Stage01Ai : public EnemyAi {
public:
    void beforeDecision(entt::registry& registry) override;
};

} // namespace pe
