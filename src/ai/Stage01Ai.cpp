#include "pe/ai/Stage01Ai.hpp"

#include "pe/ai/AiHelper.hpp"
#include "pe/components/AiComponents.hpp"

namespace pe {

void Stage01Ai::beforeDecision(entt::registry& registry)
{
    // Vague 1 : tant qu'un ennemi eveille est encore sur la carte, les dormants attendent.
    for (const entt::entity enemy : AiHelper::enemiesOnMap(registry)) {
        if (!registry.all_of<AiDormant>(enemy)) {
            return;
        }
    }
    // Plus personne d'eveille : vague 2, tout le monde se reveille.
    registry.clear<AiDormant>();
}

} // namespace pe
