#include "pe/CameraHelper.hpp"

#include "pe/Layout.hpp"
#include "pe/components/CameraComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Window/Mouse.hpp>

#include <algorithm>
#include <cmath>

namespace pe::CameraHelper {

namespace {

CameraInfo* findCamera(entt::registry& registry)
{
    auto view = registry.view<CameraInfo>();
    return view.empty() ? nullptr : &view.get<CameraInfo>(view.front());
}

sf::Vector2f mapSize(entt::registry& registry)
{
    auto view = registry.view<MapInfo>();
    if (view.empty()) {
        return {0.f, 0.f};
    }
    const auto& map = view.get<MapInfo>(view.front());
    return {static_cast<float>(map.width * map.tileSize), static_cast<float>(map.height * map.tileSize)};
}

sf::Vector2f viewSize(const CameraInfo& camera, sf::Vector2u size)
{
    // La carte n'occupe que la zone entre les deux panneaux d'interface.
    return {Layout::mapAreaWidth(size) / camera.zoom, static_cast<float>(size.y) / camera.zoom};
}

// Ne jamais montrer hors de la carte ; si la carte est plus petite que la vue, on la centre.
float clampAxis(float center, float mapLength, float viewLength)
{
    if (mapLength <= viewLength) {
        return mapLength / 2.f;
    }
    return std::clamp(center, viewLength / 2.f, mapLength - viewLength / 2.f);
}

sf::Vector2f clampedCenter(const CameraInfo& camera, sf::Vector2f map, sf::Vector2f view)
{
    return {clampAxis(camera.center.x, map.x, view.x), clampAxis(camera.center.y, map.y, view.y)};
}

} // namespace

entt::entity createCamera(entt::registry& registry)
{
    const auto entity = registry.create();
    CameraInfo camera;
    camera.center = mapSize(registry) / 2.f;
    registry.emplace<CameraInfo>(entity, camera);
    registry.emplace<StageEntity>(entity);
    return entity;
}

void update(entt::registry& registry, const sf::RenderWindow& window, float dt)
{
    CameraInfo* camera = findCamera(registry);
    if (!camera) {
        return;
    }

    if (window.hasFocus()) {
        const sf::Vector2i mouse = sf::Mouse::getPosition(window);
        const sf::Vector2u size = window.getSize();
        const float left = Layout::mapAreaLeft();
        const float right = Layout::rightPanelLeft(size);
        // Seulement quand la souris est sur la zone de la carte (pas sur un panneau).
        if (Layout::isOnMapArea(size, mouse)) {
            const float mx = static_cast<float>(mouse.x);
            sf::Vector2f dir;
            if (mx < left + camera->edgeMargin) {
                dir.x = -1.f;
            } else if (mx > right - camera->edgeMargin) {
                dir.x = 1.f;
            }
            if (mouse.y < camera->edgeMargin) {
                dir.y = -1.f;
            } else if (mouse.y > static_cast<float>(size.y) - camera->edgeMargin) {
                dir.y = 1.f;
            }
            camera->center += dir * camera->scrollSpeed * dt;
        }
    }

    camera->center = clampedCenter(*camera, mapSize(registry), viewSize(*camera, window.getSize()));
}

void zoomAt(entt::registry& registry, float delta)
{
    if (CameraInfo* camera = findCamera(registry)) {
        camera->zoom = std::clamp(camera->zoom * std::pow(1.1f, delta), camera->minZoom, camera->maxZoom);
    }
}

sf::View view(entt::registry& registry, const sf::RenderTarget& target)
{
    const CameraInfo* camera = findCamera(registry);
    if (!camera) {
        return target.getDefaultView();
    }
    const sf::Vector2u windowSize = target.getSize();
    const sf::Vector2f size = viewSize(*camera, windowSize);
    sf::View result(clampedCenter(*camera, mapSize(registry), size), size);
    // Viewport = la bande centrale de l'ecran, entre les deux panneaux.
    const float width = static_cast<float>(windowSize.x);
    result.setViewport(
        sf::FloatRect({Layout::mapAreaLeft() / width, 0.f}, {Layout::mapAreaWidth(windowSize) / width, 1.f}));
    return result;
}

} // namespace pe::CameraHelper
