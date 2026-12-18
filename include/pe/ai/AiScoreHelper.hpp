#pragma once

#include "pe/ai/AiHelper.hpp"

#include <entt/entity/registry.hpp>

#include <optional>
#include <vector>

// Noter : chaque coup recoit une note, la somme ponderee de ses consequences (en PV).
// Les poids viennent des composants de l'unite qui agit (AiWeights), les drapeaux (AiDormant,
// AiPriorityTarget) des composants de l'unite et de sa cible.
namespace pe::AiScoreHelper {

// Le detail d'une note : chaque critere avant ponderation, puis le total. Pour les tests et le reglage.
struct AiScore {
    float damage = 0.f;    // degats prevus x chance de toucher (bornes aux PV de la cible)
    float kill = 0.f;      // chance que la cible tombe (0 a 1)
    float attack = 0.f;    // 1 si le coup contient une attaque
    float counter = 0.f;   // riposte prevue x sa chance de toucher (si la cible survit)
    float death = 0.f;     // chance que la riposte me mette KO
    float approach = 0.f;  // cases gagnees vers l'adversaire le plus proche (negatif = on recule)
    float danger = 0.f;    // degats possibles sur la case d'arrivee au prochain tour
    float walk = 0.f;      // cases parcourues
    float priority = 0.f;  // 1 si la cible porte AiPriorityTarget
    bool forbidden = false; // coup interdit par un drapeau (AiDormant) : total = -infini
    float total = 0.f;
};

// Ce qu'on calcule une fois par unite et par decision (menaces, distances).
struct UnitContext {
    entt::entity unit = entt::null;
    AiHelper::Threats threats;
    std::vector<int> distanceField;
    int currentDistance = -1;
};
UnitContext contextFor(entt::registry& registry, entt::entity unit);

AiScore score(entt::registry& registry, const UnitContext& context, const AiHelper::AiCandidate& candidate);
AiScore score(entt::registry& registry, const AiHelper::AiCandidate& candidate); // calcule le contexte

// Le coup le mieux note d'une unite (nullopt si elle n'a aucun coup).
std::optional<AiHelper::AiCandidate> bestFor(entt::registry& registry, entt::entity unit);

// Le coup le mieux note parmi toutes les unites qui n'ont pas encore joue (AiHelper::unitsToAct).
// Egalites : la premiere unite creee, puis la case la plus en haut a gauche, puis la cible la plus ancienne.
std::optional<AiHelper::AiCandidate> best(entt::registry& registry);

} // namespace pe::AiScoreHelper
