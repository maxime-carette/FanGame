#pragma once

#include <SFML/Graphics/RenderWindow.hpp>
#include <entt/entity/registry.hpp>

#include <optional>

namespace pe::MouseHelper {

// Met a jour MouseInfo (ctx) : case et pokemon survoles.
void update(entt::registry& registry, const sf::RenderWindow& window, sf::Vector2i pixel);

// Pixel ecran -> case de la carte, via la vue de la camera.
std::optional<sf::Vector2i> pixelToCell(entt::registry& registry, const sf::RenderWindow& window,
                                        sf::Vector2i pixel);

entt::entity hoveredTile(entt::registry& registry);
entt::entity hoveredPokemon(entt::registry& registry);
entt::entity pokemonOnTile(entt::registry& registry, entt::entity tile);

// Clic gauche : sur un panneau -> Interface::hitTest ; sur la carte -> ActionStateHelper::handleClick.
void onLeftClick(entt::registry& registry, const sf::RenderWindow& window);
// Clic droit / Echap -> ActionStateHelper::handleCancel.
void onRightClick(entt::registry& registry);

} // namespace pe::MouseHelper
