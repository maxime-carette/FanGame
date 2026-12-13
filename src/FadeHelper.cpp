#include "pe/FadeHelper.hpp"

#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/RectangleShape.hpp>

#include <algorithm>

namespace pe::FadeHelper {

void start(entt::registry& registry, float from, float to, float seconds)
{
    auto& fade = registry.ctx().get<ScreenFade>();
    fade.from = from;
    fade.to = to;
    fade.duration = std::max(0.f, seconds);
    fade.elapsed = 0.f;
    fade.alpha = from;
    fade.active = true;
    if (fade.duration <= 0.f) {
        fade.alpha = to;
        fade.active = false;
    }
}

void update(entt::registry& registry, float dt)
{
    auto& fade = registry.ctx().get<ScreenFade>();
    if (!fade.active) {
        return;
    }
    fade.elapsed += dt;
    const float t = std::clamp(fade.elapsed / fade.duration, 0.f, 1.f);
    fade.alpha = fade.from + (fade.to - fade.from) * t;
    if (t >= 1.f) {
        fade.active = false;
    }
}

bool isFading(entt::registry& registry)
{
    return registry.ctx().get<ScreenFade>().active;
}

void reset(entt::registry& registry)
{
    registry.ctx().get<ScreenFade>() = {};
}

void draw(entt::registry& registry, sf::RenderTarget& target)
{
    const float alpha = registry.ctx().get<ScreenFade>().alpha;
    if (alpha <= 0.f) {
        return;
    }
    target.setView(target.getDefaultView());
    sf::RectangleShape veil(sf::Vector2f(target.getSize()));
    veil.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(std::clamp(alpha, 0.f, 1.f) * 255.f)));
    target.draw(veil);
}

} // namespace pe::FadeHelper
