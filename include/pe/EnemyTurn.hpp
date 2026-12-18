#pragma once

#include <entt/entity/registry.hpp>

// L'execution du tour ennemi, commune a toutes les IA. L'IA ne fait que decider (EnemyAi::next) ;
// ici, chaque decision est jouee sur plusieurs images avec le composant AiOrder :
//   Focus (pause, cadre orange) -> Move (moveTo, attendre la marche) -> Aim (pause, cible encadree)
//   -> Attack (attack, attendre la chute) -> End (endTurn).
// Les memes fonctions que le joueur : ActionStateHelper::moveTo, equipMove, attack, endTurn.
namespace pe::EnemyTurn {

// Debut de la phase ennemie : remet le compteur d'actions a zero et reveille l'IA (startTurn).
void start(entt::registry& registry);

// A appeler a chaque image pendant la phase ennemie, quand rien ne bloque (InputLock).
// Renvoie true quand l'IA a fini son tour : il faut alors passer au tour suivant.
bool update(entt::registry& registry, float dt);

} // namespace pe::EnemyTurn
