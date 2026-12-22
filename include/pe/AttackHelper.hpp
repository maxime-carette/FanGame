#pragma once

#include "pe/components/CombatComponents.hpp"

#include <entt/entity/registry.hpp>

namespace pe::AttackHelper {

// Attaque equipee du pokemon (entt::null s'il n'en a pas).
entt::entity equippedMove(entt::registry& registry, entt::entity pokemon);

// Si l'attaque equipee n'a plus de PP, equipe la suivante qui en a.
void ensureUsableEquipped(entt::registry& registry, entt::entity pokemon);

// Le defenseur est-il a portee de `move` depuis la case actuelle de l'attaquant ?
bool inRange(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender);

// Formule des jeux Pokemon, sans hasard ni coup critique (A et D : bonus de case compris) :
//   base   = ((2 x niveau / 5 + 2) x puissance x A / D) / 50 + 2, arrondi en dessous a chaque etape
//   degats = base x 1.5 si l'attaque est du type de l'attaquant, x efficacite (TypeHelper). 1 minimum, 0 si sans effet.
// Physique : Attaque contre Defense. Speciale : Att. spe. contre Def. spe.
int damage(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender);

// Chance de toucher en % (= precision de l'attaque pour l'instant).
int hitChance(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender);

// Prevision affichee avant de valider l'attaque.
struct Forecast {
    int damage = 0;
    int hitChance = 0;
    int defenderHpAfter = 0;      // si l'attaque touche
    bool counter = false;         // riposte possible (si le defenseur survit)
    entt::entity counterMove = entt::null;
    int counterDamage = 0;
    int counterHitChance = 0;
};
Forecast forecast(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender);

// Un echange complet : tirage, PP -1, degats, riposte avec l'attaque equipee du defenseur, KO.
// Met a jour LastCombat. (La fin du stage est decidee par CombatStage::checkConditions.)
AttackResult resolve(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender);

// Ennemi : detruit avec ses attaques. Allie : retire de la carte, tag Fainted.
void knockOut(entt::registry& registry, entt::entity pokemon);

} // namespace pe::AttackHelper
