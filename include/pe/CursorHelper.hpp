#pragma once

#include "pe/components/CursorComponents.hpp"

#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

#include <optional>

// Le curseur du jeu (une entite Cursor). N'importe quel code peut demander ou il est et ce qu'il survole.
namespace pe::CursorHelper {

// Cree l'entite curseur (initData). Une seule, jamais detruite.
entt::entity create(entt::registry& registry);

entt::entity cursor(entt::registry& registry);
Cursor& get(entt::registry& registry);

// CursorMove : nouvelle position, puis case et pokemon survoles.
void moveTo(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel);

// Recalcule la case et le pokemon survoles depuis la position (la camera peut bouger sous un curseur immobile).
void refresh(entt::registry& registry, sf::Vector2u windowSize);

// Oublie le survol (fin de stage : les cases n'existent plus). La position reste.
void clearHover(entt::registry& registry);

// Pixel de la fenetre -> case de la carte, via la vue de la camera (nullopt sur un panneau ou hors carte).
std::optional<sf::Vector2i> pixelToCell(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel);

// Centre d'une case, en pixels de la fenetre (inverse de pixelToCell).
sf::Vector2i cellToPixel(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i cell);

entt::entity hoveredTile(entt::registry& registry);
entt::entity hoveredPokemon(entt::registry& registry);
entt::entity pokemonOnTile(entt::registry& registry, entt::entity tile);

// Accept en combat : l'interface d'abord (Interface::hitTest), sinon la carte (ActionStateHelper::handleClick).
void onAccept(entt::registry& registry, sf::Vector2u windowSize);

} // namespace pe::CursorHelper
