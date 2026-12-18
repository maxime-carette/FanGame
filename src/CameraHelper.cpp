#include "pe/CameraHelper.hpp"

#include "pe/CursorHelper.hpp"
#include "pe/Layout.hpp"
#include "pe/ShakeHelper.hpp"
#include "pe/components/CameraComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/StageComponents.hpp"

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

    // Defilement quand le curseur du jeu (souris, fleches ou stick) approche d'un bord de la carte.
    if (window.hasFocus()) {
        const sf::Vector2i cursor = CursorHelper::get(registry).pixel;
        const sf::Vector2u size = window.getSize();
        const float left = Layout::mapAreaLeft();
        const float right = Layout::rightPanelLeft(size);
        // Seulement quand le curseur est sur la zone de la carte (pas sur un panneau).
        if (Layout::isOnMapArea(size, cursor)) {
            const float cx = static_cast<float>(cursor.x);
            const float cy = static_cast<float>(cursor.y);
            sf::Vector2f dir;
            if (cx < left + camera->edgeMargin) {
                dir.x = -1.f;
            } else if (cx > right - camera->edgeMargin) {
                dir.x = 1.f;
            }
            if (cy < camera->edgeMargin) {
                dir.y = -1.f;
            } else if (cy > static_cast<float>(size.y) - camera->edgeMargin) {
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

sf::View view(entt::registry& registry, sf::Vector2u windowSize)
{
    const CameraInfo* camera = findCamera(registry);
    if (!camera) {
        const sf::Vector2f size(windowSize);
        return sf::View(size / 2.f, size);
    }
    const sf::Vector2f size = viewSize(*camera, windowSize);
    sf::View result(clampedCenter(*camera, mapSize(registry), size), size);
    // Tremblement : la vue bouge un peu (pixels d'ecran -> pixels de carte : divise par le zoom).
    if (registry.ctx().contains<ScreenShake>()) {
        result.move(ShakeHelper::offset(registry) / camera->zoom);
    }
    // Viewport = la bande centrale de l'ecran, entre les deux panneaux.
    const float width = static_cast<float>(windowSize.x);
    result.setViewport(
        sf::FloatRect({Layout::mapAreaLeft() / width, 0.f}, {Layout::mapAreaWidth(windowSize) / width, 1.f}));
    return result;
}

sf::View view(entt::registry& registry, const sf::RenderTarget& target)
{
    return view(registry, target.getSize());
}

// Memes calculs que sf::RenderTarget::mapPixelToCoords / mapCoordsToPixel, mais sans fenetre :
// les tests peuvent viser une case avec le curseur.
namespace {

sf::FloatRect viewportPixels(const sf::View& v, sf::Vector2u windowSize)
{
    const sf::Vector2f size(windowSize);
    const sf::FloatRect ratio = v.getViewport();
    return {{ratio.position.x * size.x, ratio.position.y * size.y}, {ratio.size.x * size.x, ratio.size.y * size.y}};
}

} // namespace

sf::Vector2f pixelToWorld(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel)
{
    const sf::View v = view(registry, windowSize);
    const sf::FloatRect vp = viewportPixels(v, windowSize);
    const sf::Vector2f normalized{-1.f + 2.f * (static_cast<float>(pixel.x) - vp.position.x) / vp.size.x,
                                  1.f - 2.f * (static_cast<float>(pixel.y) - vp.position.y) / vp.size.y};
    return v.getInverseTransform().transformPoint(normalized);
}

sf::Vector2i worldToPixel(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2f world)
{
    const sf::View v = view(registry, windowSize);
    const sf::FloatRect vp = viewportPixels(v, windowSize);
    const sf::Vector2f normalized = v.getTransform().transformPoint(world);
    return {static_cast<int>(std::floor((normalized.x + 1.f) / 2.f * vp.size.x + vp.position.x)),
            static_cast<int>(std::floor((-normalized.y + 1.f) / 2.f * vp.size.y + vp.position.y))};
}

} // namespace pe::CameraHelper
