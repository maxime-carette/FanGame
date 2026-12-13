#pragma once

#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

// Fondu de l'ecran vers / depuis le noir (ScreenFade en ctx), commun aux deux types de stage.
namespace pe::FadeHelper {

// Fondu de `from` a `to` (0 = transparent, 1 = noir) en `seconds`.
void start(entt::registry& registry, float from, float to, float seconds);
void update(entt::registry& registry, float dt);
bool isFading(entt::registry& registry);
void reset(entt::registry& registry);                         // ecran transparent, pas de fondu
void draw(entt::registry& registry, sf::RenderTarget& target); // rectangle noir plein ecran

} // namespace pe::FadeHelper
