#pragma once

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/View.hpp>
#include <entt/entity/registry.hpp>

namespace pe::CameraHelper {

entt::entity createCamera(entt::registry& registry);   // centree sur la carte, tag StageEntity

// Defilement quand le curseur du jeu approche d'un bord de la carte, puis bornage a la carte.
void update(entt::registry& registry, const sf::RenderWindow& window, float dt);

// delta > 0 : zoom avant (evenement Zoom).
void zoomAt(entt::registry& registry, float delta);

// La vue de la carte pour une fenetre de cette taille (vue par defaut s'il n'y a pas de camera).
sf::View view(entt::registry& registry, sf::Vector2u windowSize);
sf::View view(entt::registry& registry, const sf::RenderTarget& target);

// Pixel de la fenetre <-> point du monde (pixels de carte), sans avoir besoin d'une fenetre.
sf::Vector2f pixelToWorld(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel);
sf::Vector2i worldToPixel(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2f world);

} // namespace pe::CameraHelper
