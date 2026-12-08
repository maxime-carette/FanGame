#pragma once

#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/View.hpp>
#include <entt/entity/registry.hpp>

namespace pe::CameraHelper {

entt::entity createCamera(entt::registry& registry);   // centree sur la carte, tag StageEntity

// Defilement quand la souris approche d'un bord, puis bornage a la carte.
void update(entt::registry& registry, const sf::RenderWindow& window, float dt);

// delta > 0 : zoom avant (molette).
void zoomAt(entt::registry& registry, float delta);

sf::View view(entt::registry& registry, const sf::RenderTarget& target);

} // namespace pe::CameraHelper
