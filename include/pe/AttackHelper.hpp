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

// Degats = max(1, A + bonus case A + puissance/10 - (D + bonus case D)), sans hasard.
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
// Met a jour LastCombat et l'issue du stage.
AttackResult resolve(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender);

// Ennemi : detruit avec ses attaques. Allie : retire de la carte, tag Fainted.
void knockOut(entt::registry& registry, entt::entity pokemon);

// Plus d'ennemis -> Victoire ; plus d'allies sur la carte -> Defaite.
void checkOutcome(entt::registry& registry);

} // namespace pe::AttackHelper
