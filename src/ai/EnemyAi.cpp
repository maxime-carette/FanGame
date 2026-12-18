#include "pe/ai/EnemyAi.hpp"

#include "pe/ai/AiScoreHelper.hpp"
#include "pe/components/PokemonComponents.hpp"

namespace pe {

std::optional<AiDecision> EnemyAi::next(entt::registry& registry)
{
    beforeDecision(registry);
    const auto best = AiScoreHelper::best(registry);
    if (!best) {
        return std::nullopt;
    }
    AiDecision decision;
    decision.unit = best->unit;
    // Rester sur place n'est pas un deplacement : pas de destination.
    decision.destination = best->tile == registry.get<PokemonInfo>(best->unit).tile ? entt::null : best->tile;
    decision.target = best->target;
    decision.moveIndex = best->moveIndex;
    return decision;
}

} // namespace pe
