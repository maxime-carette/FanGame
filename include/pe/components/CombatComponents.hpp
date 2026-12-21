#pragma once

#include <random>
#include <string>

namespace pe {

// Resultat d'un echange (attaque + riposte eventuelle).
struct AttackResult {
    bool hit = false;
    int damage = 0;
    bool defenderKo = false;

    bool countered = false;   // le defenseur a riposte
    bool counterHit = false;
    int counterDamage = 0;
    bool attackerKo = false;
};

// Tag : pokemon KO (allie retire de la carte pour le reste du stage).
struct Fainted {};

// --- Etat global, dans registry.ctx() ---

// Dernier combat (les noms sont copies : l'ennemi KO est detruit).
// Plus affiche pour le moment : servira au "-7" / "Rate" et a l'historique.
struct LastCombat {
    bool valid = false;
    std::string attacker;
    std::string defender;
    std::string move;
    std::string counterMove;
    AttackResult result;
};

// Generateur pour les tirages de precision (graine fixable pour les tests).
struct CombatRng {
    std::mt19937 engine{std::random_device{}()};
};

} // namespace pe
