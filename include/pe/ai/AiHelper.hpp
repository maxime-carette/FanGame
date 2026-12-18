#pragma once

#include "pe/AttackHelper.hpp"

#include <entt/entity/registry.hpp>

#include <vector>

// Recolter : tout ce que l'IA a besoin de savoir pour noter un coup (AiScoreHelper).
// Rien n'est decide ici, et les vraies regles du jeu font tous les calculs.
namespace pe::AiHelper {

// Un coup possible : aller sur `tile` (sa propre case = rester), puis attaquer `target` ou non.
struct AiCandidate {
    entt::entity unit = entt::null;
    entt::entity tile = entt::null;
    entt::entity target = entt::null; // entt::null = pas d'attaque
    int moveIndex = -1;               // l'attaque utilisee (index dans PokemonMovePool), -1 sans attaque
    int walk = 0;                     // cases a parcourir pour aller sur `tile`

    bool attacks() const { return target != entt::null; }
};

// Ce que les adversaires d'un camp pourront faire au prochain tour : pour chacun, les cases qu'il
// peut frapper (deplacement + portee de son attaque equipee). Calcule une fois par decision.
struct Threats {
    struct Entry {
        entt::entity opponent = entt::null;
        std::vector<bool> canHit; // par case de la carte (index y * largeur + x)
    };
    std::vector<Entry> entries;
    int width = 0;
};

// Les ennemis (camp de l'IA) sur la carte, dans leur ordre de creation.
std::vector<entt::entity> enemiesOnMap(entt::registry& registry);

// Ceux qui n'ont pas encore joue ce tour (leur machine a etats n'est pas en End).
std::vector<entt::entity> unitsToAct(entt::registry& registry);

// Les pokemon du camp adverse de `unit`, encore sur la carte.
std::vector<entt::entity> opponents(entt::registry& registry, entt::entity unit);

// Tous les coups de `unit` : chaque case atteignable (la sienne comprise), sans attaque,
// puis avec chaque attaque utilisable sur chaque adversaire a portee depuis cette case.
std::vector<AiCandidate> candidates(entt::registry& registry, entt::entity unit);

// La prevision comme si `unit` etait sur `tile` et attaquait `target` avec son attaque `moveIndex`.
// L'unite est posee sur la case le temps du calcul, puis remise a sa place.
AttackHelper::Forecast forecastFrom(entt::registry& registry, entt::entity unit, entt::entity tile, int moveIndex,
                                    entt::entity target);

// Les menaces des adversaires de `unit` pour le prochain tour.
Threats threatsAgainst(entt::registry& registry, entt::entity unit);

// Degats (x chance de toucher) que les adversaires pourront infliger a `unit` s'il finit sur `tile`.
float dangerOn(entt::registry& registry, const Threats& threats, entt::entity unit, entt::entity tile);
float dangerOn(entt::registry& registry, entt::entity unit, entt::entity tile); // calcule les menaces

// Distance a pied (murs et eau contournes, pokemon ignores) entre `tile` et l'adversaire le plus
// proche de `unit`. -1 s'il n'y en a aucun d'atteignable.
int distanceToNearestOpponent(entt::registry& registry, entt::entity unit, entt::entity tile);

// Les distances a pied jusqu'a l'adversaire le plus proche, pour toutes les cases (un seul calcul).
std::vector<int> opponentDistanceField(entt::registry& registry, entt::entity unit);
int fieldAt(entt::registry& registry, const std::vector<int>& field, entt::entity tile);

} // namespace pe::AiHelper
