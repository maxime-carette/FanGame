#pragma once

#include <entt/entity/entity.hpp>

namespace pe {

// Chemins possibles pendant un tour :
//   Idle -> Moved -> (attaque) -> End
//   Idle -> Moved -> End
//   Idle -> (attaque) -> End
//   Idle -> End
// Attaquer n'est pas un etat qui dure : on passe directement a End.
enum class ActionState { Idle, Moved, End };

// Pose sur chaque allie present sur la carte au debut de la phase joueur.
struct ActionStateMachine {
    ActionState state = ActionState::Idle;
    entt::entity originTile = entt::null; // case avant le deplacement, pour l'annuler
};

// Tags d'interface (au plus une entite chacun), poses par ActionStateHelper.
struct Selected {}; // l'allie en cours d'action
struct Targeted {}; // l'ennemi verrouille comme cible

} // namespace pe
