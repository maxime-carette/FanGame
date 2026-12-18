#pragma once

#include "pe/components/AiComponents.hpp"

#include <entt/entity/registry.hpp>

#include <memory>
#include <optional>

namespace pe {

// L'IA d'un niveau : une classe par niveau, creee au chargement du combat (EnemyAiFactory).
// Elle sert de "script de rencontre" : elle pose ou retire des drapeaux (AiDormant, AiPriorityTarget...)
// ou change des poids (AiWeights). Le choix du coup, lui, est commun : la meilleure note (AiScoreHelper).
// Elle est appelee pendant la phase ennemie seulement, apres chaque action ; elle dort pendant la phase joueur.
class EnemyAi {
public:
    virtual ~EnemyAi() = default;

    // Reveil : debut de la phase ennemie.
    virtual void startTurn(entt::registry& /*registry*/) {}

    // Avant chaque choix : lire le jeu, poser / retirer des drapeaux.
    virtual void beforeDecision(entt::registry& /*registry*/) {}

    // Le prochain coup a jouer ; nullopt = l'IA a fini son tour.
    // Par defaut : beforeDecision, puis le coup le mieux note parmi les unites qui n'ont pas joue.
    virtual std::optional<AiDecision> next(entt::registry& registry);
};

// Ne joue aucun coup : les ennemis passent leur tour (niveaux sans "ai", stages de test).
class IdleAi : public EnemyAi {
public:
    std::optional<AiDecision> next(entt::registry& /*registry*/) override { return std::nullopt; }
};

// L'IA du niveau en cours, dans le ctx. Non copiable : une seule IA par combat.
struct EnemyBrain {
    std::unique_ptr<EnemyAi> ai;
    int actions = 0; // coups joues pendant la phase ennemie en cours (garde-fou : AiRules)
};

} // namespace pe
