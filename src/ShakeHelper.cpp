#include "pe/ShakeHelper.hpp"

#include "pe/components/StageComponents.hpp"

#include <algorithm>
#include <cmath>

namespace pe::ShakeHelper {

void start(entt::registry& registry, float seconds, float strength)
{
    auto& shake = registry.ctx().get<ScreenShake>();
    shake.duration = std::max(seconds, 0.f);
    shake.strength = strength;
    shake.elapsed = 0.f;
}

void update(entt::registry& registry, float dt)
{
    auto& shake = registry.ctx().get<ScreenShake>();
    if (shake.elapsed < shake.duration) {
        shake.elapsed = std::min(shake.duration, shake.elapsed + dt);
    }
}

bool isShaking(entt::registry& registry)
{
    const auto& shake = registry.ctx().get<ScreenShake>();
    return shake.elapsed < shake.duration;
}

void reset(entt::registry& registry)
{
    registry.ctx().get<ScreenShake>() = {};
}

sf::Vector2f offset(entt::registry& registry)
{
    const auto& shake = registry.ctx().get<ScreenShake>();
    if (shake.elapsed >= shake.duration || shake.duration <= 0.f) {
        return {0.f, 0.f};
    }
    // Amplitude qui diminue jusqu'a 0 ; deux sinus de frequences sans rapport par axe : ca a l'air
    // aleatoire, mais c'est toujours le meme tremblement (tests reproductibles).
    const float t = shake.elapsed;
    const float amplitude = shake.strength * (1.f - t / shake.duration);
    const float x = 0.6f * std::sin(t * 71.f) + 0.4f * std::sin(t * 113.f + 1.3f);
    const float y = 0.6f * std::sin(t * 89.f + 0.7f) + 0.4f * std::sin(t * 131.f + 2.1f);
    return {amplitude * x, amplitude * y};
}

} // namespace pe::ShakeHelper
