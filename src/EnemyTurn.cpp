#include "pe/EnemyTurn.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/AiRules.hpp"
#include "pe/ai/EnemyAi.hpp"
#include "pe/components/AiComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

namespace pe::EnemyTurn {

namespace {

EnemyAi* brainAi(entt::registry& registry)
{
    auto* brain = registry.ctx().find<EnemyBrain>();
    return brain && brain->ai ? brain->ai.get() : nullptr;
}

// Une etape de la decision en cours. Renvoie l'etape suivante.
AiStep advance(entt::registry& registry, entt::entity unit, AiOrder& order, float dt)
{
    const AiDecision& d = order.decision;
    switch (order.step) {
    case AiStep::Focus:
        // Rester sur place sans attaquer : rien a montrer, on passe tout de suite.
        if (d.destination == entt::null && d.target == entt::null) {
            return AiStep::End;
        }
        order.wait += dt;
        return order.wait >= AiRules::kFocusPause ? AiStep::Move : AiStep::Focus;

    case AiStep::Move:
        if (d.destination != entt::null && !ActionStateHelper::moveTo(registry, unit, d.destination)) {
            return AiStep::End; // decision impossible : on ne bloque pas le tour
        }
        return AiStep::Aim; // la marche prend le verrou : update attend qu'elle finisse

    case AiStep::Aim:
        if (d.target == entt::null || !registry.valid(d.target)) {
            return AiStep::End;
        }
        order.wait += dt;
        return order.wait >= AiRules::kAimPause ? AiStep::Attack : AiStep::Aim;

    case AiStep::Attack:
        if (d.moveIndex >= 0) {
            ActionStateHelper::equipMove(registry, unit, d.moveIndex);
        }
        ActionStateHelper::attack(registry, unit, d.target); // -> End (ou rien si impossible)
        return AiStep::End;

    case AiStep::End:
        break;
    }
    return AiStep::End;
}

} // namespace

void start(entt::registry& registry)
{
    if (auto* brain = registry.ctx().find<EnemyBrain>()) {
        brain->actions = 0;
    }
    if (EnemyAi* ai = brainAi(registry)) {
        ai->startTurn(registry);
    }
}

bool update(entt::registry& registry, float dt)
{
    auto orders = registry.view<AiOrder>();

    // Pas de decision en cours : on demande la suivante a l'IA.
    if (orders.empty()) {
        EnemyAi* ai = brainAi(registry);
        auto& brain = registry.ctx().get<EnemyBrain>();
        if (!ai || brain.actions >= AiRules::kMaxActionsPerPhase) {
            return true;
        }
        const auto decision = ai->next(registry);
        if (!decision || !registry.valid(decision->unit)) {
            return true;
        }
        ++brain.actions;
        registry.emplace_or_replace<AiOrder>(decision->unit, AiOrder{*decision});
        return false;
    }

    // Une decision en cours : une etape (l'unite KO par une riposte a disparu avec son AiOrder).
    const entt::entity unit = orders.front();
    const AiStep next = advance(registry, unit, registry.get<AiOrder>(unit), dt);
    if (!registry.valid(unit)) {
        return false; // KO par la riposte : detruit avec son AiOrder, on passe a la decision suivante
    }
    auto& order = registry.get<AiOrder>(unit);
    if (next != order.step) {
        order.step = next;
        order.wait = 0.f;
    }
    if (order.step == AiStep::End) {
        ActionStateHelper::endTurn(registry, unit); // End + HasActed (sans effet si deja en End)
        registry.remove<AiOrder>(unit);
    }
    return false;
}

} // namespace pe::EnemyTurn
