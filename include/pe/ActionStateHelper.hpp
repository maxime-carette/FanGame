#pragma once

#include "pe/components/ActionComponents.hpp"
#include "pe/components/CombatComponents.hpp"

#include <entt/entity/registry.hpp>

#include <optional>

// Regles du tour d'un pokemon (machine a etats Idle -> Moved -> End).
// Les actions verifient elles-memes leurs conditions : le joueur (souris) et plus tard l'IA
// passent par les memes fonctions.
namespace pe::ActionStateHelper {

// Etat du pokemon (End s'il n'a pas de machine).
ActionState stateOf(entt::registry& registry, entt::entity pokemon);

// --- Questions -----------------------------------------------------------
bool canMove(entt::registry& registry, entt::entity pokemon);                       // Idle
bool canAttack(entt::registry& registry, entt::entity pokemon);                     // Idle/Moved + attaque equipee avec PP
bool canAttackTarget(entt::registry& registry, entt::entity pokemon, entt::entity target); // + ennemi a portee
bool canEnd(entt::registry& registry, entt::entity pokemon);                        // Idle/Moved

// --- Actions (renvoient false / nullopt si interdites) -------------------
// Lance la marche (Walking) : la case change a l arrivee (MovementHelper::finishWalk), l etat dans finishMove.
bool moveTo(entt::registry& registry, entt::entity pokemon, entt::entity tile);
// Apres une marche de combat (WalkFinished consomme par CombatStage) : Idle -> Moved, originTile, portees.
void finishMove(entt::registry& registry, entt::entity pokemon, entt::entity from);
std::optional<AttackResult> attack(entt::registry& registry, entt::entity pokemon, entt::entity target); // -> End
bool endTurn(entt::registry& registry, entt::entity pokemon);                       // -> End + HasActed
bool cancelMove(entt::registry& registry, entt::entity pokemon);                    // Moved -> Idle
bool equipMove(entt::registry& registry, entt::entity pokemon, int index);

// --- Selection / cible (tags Selected et Targeted, au plus un chacun) ------
entt::entity selected(entt::registry& registry);
entt::entity target(entt::registry& registry);
void select(entt::registry& registry, entt::entity pokemon);
void deselect(entt::registry& registry);
void setTarget(entt::registry& registry, entt::entity pokemon);
void clearTarget(entt::registry& registry);

// --- Entrees du joueur ------------------------------------------------------
bool inputEnabled(entt::registry& registry);      // phase joueur et stage pas termine
void handleClick(entt::registry& registry, entt::entity tile);   // clic gauche sur une case
void handleCancel(entt::registry& registry);                     // clic droit / Echap
void confirmAttack(entt::registry& registry);                    // bouton Attaquer
void confirmEndTurn(entt::registry& registry);                   // bouton Passer
void confirmCancelMove(entt::registry& registry);                // bouton Annuler deplacement

} // namespace pe::ActionStateHelper
