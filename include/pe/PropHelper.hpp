#pragma once

#include "pe/components/PropComponents.hpp"

#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

#include <string>

// Les decors (props) : des entites dessinees par-dessus le fond, qui peuvent s'animer et se deplacer.
// Communs aux deux types de stage ; purement visuels (ils ne bloquent aucune case).
namespace pe::PropHelper {

// Le decor `name` (res/props/<name>/prop.json), lu une seule fois. Inconnu ou invalide : exception.
const PropDef& definition(entt::registry& registry, const std::string& name);

// Pose un decor (StageEntity : il disparait avec le stage). `position` selon le calque (voir PropLayer).
entt::entity spawn(entt::registry& registry, const std::string& name, sf::Vector2f position, PropLayer layer,
                   const std::string& id = {});

// Le centre de la case `cell`, en pixels de la carte (la case peut etre hors de la carte).
sf::Vector2f cellCenter(entt::registry& registry, sf::Vector2i cell);

// Le decor qui porte cet id (entt::null s'il n'y en a pas).
entt::entity find(entt::registry& registry, const std::string& id);

// Deplacement de sa position actuelle vers `to`, en `seconds` secondes.
void moveTo(entt::registry& registry, entt::entity prop, sf::Vector2f to, float seconds,
            PropEasing easing = PropEasing::Linear);
bool isMoving(entt::registry& registry, entt::entity prop);

// Fondu de son opacite actuelle vers `alpha` (0 = invisible, 1 = opaque), en `seconds` secondes.
void fadeTo(entt::registry& registry, entt::entity prop, float alpha, float seconds);
bool isFading(entt::registry& registry, entt::entity prop);
void remove(entt::registry& registry, entt::entity prop);

// Fait avancer les images et les deplacements de tous les decors.
void update(entt::registry& registry, float dt);

// L'image courante dans la planche du decor.
sf::IntRect frameRect(const Prop& prop);

// Dessine les decors d'ecran (PropLayer::Screen), decoupes a la zone de carte. Les decors de carte sont
// dessines avec les pokemon (Renderer::drawMapObjects).
void drawScreenProps(entt::registry& registry, sf::RenderTarget& target);

// Dessine un decor avec la vue deja en place.
void drawProp(const Prop& prop, sf::RenderTarget& target);

} // namespace pe::PropHelper
