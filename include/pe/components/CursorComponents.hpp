#pragma once

#include <SFML/System/Vector2.hpp>
#include <entt/entity/entity.hpp>

namespace pe {

// Le curseur du jeu : une entite creee par initData et jamais detruite (pas de StageEntity).
// La souris, les fleches et la manette le deplacent (evenement CursorMove) ; le jeu le dessine.
// Uniquement le survol : la selection et la cible sont les tags Selected / Targeted.
struct Cursor {
    sf::Vector2i pixel;                      // ou il est, en pixels de la fenetre
    entt::entity hoveredTile = entt::null;   // case sous le curseur (entt::null sur un panneau)
    entt::entity hoveredPokemon = entt::null;
};

} // namespace pe
