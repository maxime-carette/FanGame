#include "pe/ai/AiScoreHelper.hpp"

#include "pe/components/AiComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <algorithm>
#include <limits>
#include <tuple>
#include <utility>

namespace pe::AiScoreHelper {

namespace {

// Cle de departage pour les egalites de note : plus petite = preferee.
auto tieKey(entt::registry& registry, const AiHelper::AiCandidate& c)
{
    const sf::Vector2i pos = registry.get<TileInfo>(c.tile).pos;
    const auto target = c.target == entt::null ? std::numeric_limits<entt::id_type>::max() : entt::to_integral(c.target);
    return std::make_tuple(entt::to_integral(c.unit), pos.y, pos.x, target, c.moveIndex);
}

// a est-il meilleur que b ?
bool better(entt::registry& registry, const AiHelper::AiCandidate& a, float scoreA, const AiHelper::AiCandidate& b,
            float scoreB)
{
    if (scoreA != scoreB) {
        return scoreA > scoreB;
    }
    return tieKey(registry, a) < tieKey(registry, b);
}

} // namespace

UnitContext contextFor(entt::registry& registry, entt::entity unit)
{
    UnitContext context;
    context.unit = unit;
    context.threats = AiHelper::threatsAgainst(registry, unit);
    context.distanceField = AiHelper::opponentDistanceField(registry, unit);
    context.currentDistance =
        AiHelper::fieldAt(registry, context.distanceField, registry.get<PokemonInfo>(unit).tile);
    return context;
}

AiScore score(entt::registry& registry, const UnitContext& context, const AiHelper::AiCandidate& c)
{
    AiScore s;
    const entt::entity current = registry.get<PokemonInfo>(c.unit).tile;

    // Drapeau AiDormant : seul "rester sur place sans attaquer" est permis.
    if (registry.all_of<AiDormant>(c.unit) && (c.tile != current || c.attacks())) {
        s.forbidden = true;
        s.total = -std::numeric_limits<float>::infinity();
        return s;
    }

    // Les consequences du coup, en PV (ou en chance de 0 a 1).
    if (c.attacks()) {
        const auto f = AiHelper::forecastFrom(registry, c.unit, c.tile, c.moveIndex, c.target);
        const float hit = static_cast<float>(f.hitChance) / 100.f;
        const int targetHp = registry.get<PokemonStats>(c.target).hp;
        s.attack = 1.f;
        s.damage = static_cast<float>(std::min(f.damage, targetHp)) * hit;
        s.kill = f.defenderHpAfter == 0 ? hit : 0.f;
        if (f.counter) {
            const float survives = 1.f - s.kill; // une cible KO ne riposte pas
            const float counterHit = static_cast<float>(f.counterHitChance) / 100.f;
            s.counter = static_cast<float>(f.counterDamage) * counterHit * survives;
            if (f.counterDamage >= registry.get<PokemonStats>(c.unit).hp) {
                s.death = counterHit * survives;
            }
        }
        s.priority = registry.all_of<AiPriorityTarget>(c.target) ? 1.f : 0.f;
    }
    const int after = AiHelper::fieldAt(registry, context.distanceField, c.tile);
    if (context.currentDistance >= 0 && after >= 0) {
        s.approach = static_cast<float>(context.currentDistance - after);
    }
    s.danger = AiHelper::dangerOn(registry, context.threats, c.unit, c.tile);
    s.walk = static_cast<float>(c.walk);

    // La somme ponderee : les poids sont ceux de l'unite (son archetype).
    const auto* weights = registry.try_get<AiWeights>(c.unit);
    const AiWeights w = weights ? *weights : AiWeights{};
    s.total = w.damage * s.damage + w.kill * s.kill + w.attack * s.attack + w.approach * s.approach +
              w.priority * s.priority - w.counter * s.counter - w.death * s.death - w.danger * s.danger -
              w.walk * s.walk;
    return s;
}

AiScore score(entt::registry& registry, const AiHelper::AiCandidate& candidate)
{
    return score(registry, contextFor(registry, candidate.unit), candidate);
}

namespace {

// Le meilleur coup d'une unite, avec sa note.
std::optional<std::pair<AiHelper::AiCandidate, float>> bestWithScore(entt::registry& registry, entt::entity unit)
{
    const UnitContext context = contextFor(registry, unit);
    std::optional<std::pair<AiHelper::AiCandidate, float>> result;
    for (const auto& candidate : AiHelper::candidates(registry, unit)) {
        const AiScore s = score(registry, context, candidate);
        if (s.forbidden) {
            continue;
        }
        if (!result || better(registry, candidate, s.total, result->first, result->second)) {
            result = std::make_pair(candidate, s.total);
        }
    }
    return result;
}

} // namespace

std::optional<AiHelper::AiCandidate> bestFor(entt::registry& registry, entt::entity unit)
{
    const auto found = bestWithScore(registry, unit);
    return found ? std::optional(found->first) : std::nullopt;
}

std::optional<AiHelper::AiCandidate> best(entt::registry& registry)
{
    std::optional<std::pair<AiHelper::AiCandidate, float>> result;
    for (const entt::entity unit : AiHelper::unitsToAct(registry)) {
        const auto found = bestWithScore(registry, unit);
        if (found && (!result || better(registry, found->first, found->second, result->first, result->second))) {
            result = found;
        }
    }
    return result ? std::optional(result->first) : std::nullopt;
}

} // namespace pe::AiScoreHelper
