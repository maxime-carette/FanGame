#pragma once

#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

#include <vector>

// Ce que la camera doit montrer pendant un combat. Les actions (selectionner, marcher, annuler, attaquer)
// ne connaissent pas la camera : update regarde l'etat du jeu et en deduit s'il faut bouger.
namespace pe::CombatCamera {

// Au chargement, une fois les pokemon places : zoom de depart, puis l'ouverture.
// stops : les ennemis a montrer, arret par arret. Vide = directement sur nos pokemon.
void start(entt::registry& registry, const std::vector<std::vector<entt::entity>>& stops);

// A chaque image, apres PhaseHelper::update. Ne fait rien pendant un mouvement en cours.
void update(entt::registry& registry, sf::Vector2u windowSize);

} // namespace pe::CombatCamera
