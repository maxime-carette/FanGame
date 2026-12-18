#pragma once

#include <entt/entity/entity.hpp>

namespace pe {

// Les poids de la note d'une unite pilotee par l'IA : son "archetype" (voir AiArchetypes).
// Tous les criteres sont en PV : un poids se lit "un KO vaut 30 PV".
// Une copie par unite : la classe du niveau peut en changer en cours de combat (registry.replace).
struct AiWeights {
    float damage = 1.f;   // par PV inflige (degats x chance de toucher)
    float kill = 30.f;    // la cible tombe
    float attack = 5.f;   // bonus fixe pour tout coup qui contient une attaque : l'envie de frapper
    float approach = 0.5f; // par case gagnee vers l'adversaire le plus proche
    float counter = 1.f;  // par PV de riposte subie (cout)
    float death = 20.f;   // la riposte peut me mettre KO (cout)
    float danger = 0.5f;  // par PV que les adversaires pourront m'infliger sur ma case au prochain tour (cout)
    float walk = 0.1f;    // par case parcourue (cout : a note egale, le chemin le plus court)
    float priority = 20.f; // bonus si la cible porte AiPriorityTarget
};

// Drapeau : l'unite dort. Seul "rester sur place sans attaquer" est permis.
// La classe du niveau le retire pour la reveiller (Stage01Ai : vague suivante).
struct AiDormant {};

// Drapeau sur une cible : l'IA la vise en priorite (bonus AiWeights::priority).
struct AiPriorityTarget {};

// Une decision de l'IA : quelle unite, ou aller, qui attaquer et avec quelle attaque.
struct AiDecision {
    entt::entity unit = entt::null;
    entt::entity destination = entt::null; // entt::null = rester sur place
    entt::entity target = entt::null;      // entt::null = pas d'attaque
    int moveIndex = -1;                    // attaque a equiper avant de frapper (-1 = celle deja equipee)
};

// Les etapes de l'execution d'une decision (EnemyTurn), une par image ou plus.
enum class AiStep { Focus, Move, Aim, Attack, End };

// Pose sur l'unite qui joue une decision de l'IA ; retire a la fin de son action.
// Si l'unite est mise KO (riposte), il disparait avec elle.
struct AiOrder {
    AiDecision decision;
    AiStep step = AiStep::Focus;
    float wait = 0.f; // temps ecoule dans l'etape (pauses)
};

} // namespace pe
