#include "pe/CameraHelper.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraRules.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/Interface.hpp"
#include "pe/Layout.hpp"
#include "pe/ShakeHelper.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>
#include <cmath>

namespace pe::CameraHelper {

namespace {

CameraInfo* findCamera(entt::registry& registry)
{
    const entt::entity entity = camera(registry);
    return entity == entt::null ? nullptr : &registry.get<CameraInfo>(entity);
}

const MapInfo* findMap(entt::registry& registry)
{
    auto view = registry.view<MapInfo>();
    return view.empty() ? nullptr : &view.get<MapInfo>(view.front());
}

float tileSize(entt::registry& registry)
{
    const MapInfo* map = findMap(registry);
    return map ? static_cast<float>(map->tileSize) : 24.f;
}

sf::Vector2f mapSize(entt::registry& registry)
{
    const MapInfo* map = findMap(registry);
    if (!map) {
        return {0.f, 0.f};
    }
    return {static_cast<float>(map->width * map->tileSize), static_cast<float>(map->height * map->tileSize)};
}

// Le bord de la carte vient au plus jusqu'au bord de la zone utile ; carte plus petite qu'elle : centree.
float clampAxis(float center, float mapLength, float usableLength)
{
    if (mapLength <= usableLength) {
        return mapLength / 2.f;
    }
    return std::clamp(center, usableLength / 2.f, mapLength - usableLength / 2.f);
}

sf::Vector2f clampedCenter(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2f center, float zoom)
{
    const sf::Vector2f map = mapSize(registry);
    const sf::Vector2f usable = usableArea(registry, windowSize).size / zoom;
    return {clampAxis(center.x, map.x, usable.x), clampAxis(center.y, map.y, usable.y)};
}

// Le centre le plus proche de `center` qui montre [start, start + length] en entier.
float minimalAxis(float center, float start, float length, float usableLength)
{
    const float half = usableLength / 2.f;
    const float low = start + length - half; // sinon la fin depasse
    const float high = start + half;         // sinon le debut depasse
    return low <= high ? std::clamp(center, low, high) : start + length / 2.f;
}

sf::Vector2f minimalCenter(sf::Vector2f center, sf::FloatRect area, sf::Vector2f usable)
{
    return {minimalAxis(center.x, area.position.x, area.size.x, usable.x),
            minimalAxis(center.y, area.position.y, area.size.y, usable.y)};
}

float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

float smooth(float t)
{
    return t * t * (3.f - 2.f * t); // demarre et s'arrete en douceur
}

// Ou finit ce plan, en partant de la vue actuelle.
CameraView goalOf(entt::registry& registry, sf::Vector2u windowSize, const CameraInfo& info,
                               const CameraShot& shot)
{
    const sf::Vector2f usable = usableArea(registry, windowSize).size;
    float zoom = shot.zoom > 0.f ? shot.zoom : info.zoom;
    if (shot.area.size.x > 0.f) {
        zoom = std::min(zoom, usable.x / shot.area.size.x);
    }
    if (shot.area.size.y > 0.f) {
        zoom = std::min(zoom, usable.y / shot.area.size.y);
    }
    zoom = std::clamp(zoom, info.minZoom, info.maxZoom);

    const sf::Vector2f center = shot.fit == CameraFit::Minimal
                                    ? minimalCenter(info.center, shot.area, usable / zoom)
                                    : shot.area.position + shot.area.size / 2.f;
    return {clampedCenter(registry, windowSize, center, zoom), zoom};
}

// Ajoute un plan a la file ; le premier prend le verrou.
void enqueue(entt::registry& registry, const CameraShot& shot)
{
    const entt::entity entity = camera(registry);
    if (entity == entt::null) {
        return;
    }
    if (!registry.all_of<CameraPath>(entity)) {
        registry.emplace<CameraPath>(entity);
        InputLock::acquire(registry, entity);
    }
    registry.get<CameraPath>(entity).shots.push_back(shot);
}

void finishPath(entt::registry& registry, entt::entity entity)
{
    registry.remove<CameraPath>(entity);
    InputLock::release(registry, entity);
}

void advancePath(entt::registry& registry, sf::Vector2u windowSize, entt::entity entity, float dt)
{
    auto& info = registry.get<CameraInfo>(entity);
    auto& path = registry.get<CameraPath>(entity);
    const CameraShot& shot = path.shots.front();

    if (!path.started) {
        const auto goal = goalOf(registry, windowSize, info, shot);
        path.started = true;
        path.elapsed = 0.f;
        path.fromCenter = info.center;
        path.fromZoom = info.zoom;
        path.toCenter = goal.center;
        path.toZoom = goal.zoom;
    }

    path.elapsed += dt;
    const float t = shot.seconds > 0.f ? smooth(std::min(1.f, path.elapsed / shot.seconds)) : 1.f;
    info.center = {lerp(path.fromCenter.x, path.toCenter.x, t), lerp(path.fromCenter.y, path.toCenter.y, t)};
    info.zoom = lerp(path.fromZoom, path.toZoom, t);

    if (path.elapsed >= shot.seconds + shot.hold) {
        path.shots.pop_front(); // le suivant partira d'ici
        path.started = false;
        if (path.shots.empty()) {
            finishPath(registry, entity);
        }
    }
}

} // namespace

entt::entity createCamera(entt::registry& registry)
{
    const auto entity = registry.create();
    CameraInfo info;
    info.center = mapSize(registry) / 2.f;
    registry.emplace<CameraInfo>(entity, info);
    registry.emplace<StageEntity>(entity);
    return entity;
}

entt::entity camera(entt::registry& registry)
{
    auto view = registry.view<CameraInfo>();
    return view.empty() ? entt::null : view.front();
}

// --- A chaque image ---------------------------------------------------------------------

void update(entt::registry& registry, sf::Vector2u windowSize, float dt)
{
    const entt::entity entity = camera(registry);
    if (entity == entt::null) {
        return;
    }
    auto& info = registry.get<CameraInfo>(entity);

    if (registry.all_of<CameraPath>(entity)) {
        advancePath(registry, windowSize, entity, dt);
    } else if (const auto* follow = registry.try_get<CameraFollow>(entity)) {
        const sf::FloatRect area = pokemonArea(registry, follow->subject);
        const sf::Vector2f target = area.position + area.size / 2.f;
        info.center += (target - info.center) * std::min(1.f, CameraRules::kFollowSpeed * dt);
    } else {
        info.center += info.pan / info.zoom; // pixels d'ecran -> pixels de carte
    }
    info.pan = {}; // applique, ou perdu si la camera bouge deja toute seule
    info.center = clampedCenter(registry, windowSize, info.center, info.zoom);
}

void scrollAtEdges(entt::registry& registry, sf::Vector2u windowSize, float dt)
{
    CameraInfo* info = findCamera(registry);
    if (!info) {
        return;
    }
    const sf::Vector2i cursor = CursorHelper::get(registry).pixel;
    sf::Vector2f dir;
    if (Layout::isOnMapArea(windowSize, cursor)) { // pas sur une fiche
        const sf::Vector2f point(cursor);
        if (point.x < Layout::mapAreaLeft() + CameraRules::kEdgeMargin) {
            dir.x = -1.f;
        } else if (point.x > Layout::rightPanelLeft(windowSize) - CameraRules::kEdgeMargin) {
            dir.x = 1.f;
        }
        if (point.y < CameraRules::kEdgeMargin) {
            dir.y = -1.f;
        } else if (point.y > static_cast<float>(windowSize.y) - CameraRules::kEdgeMargin) {
            dir.y = 1.f;
        }
    }
    const bool atEdge = dir != sf::Vector2f{};
    if (!atEdge || !ActionStateHelper::inputEnabled(registry) ||
        Interface::hitTest(registry, windowSize, cursor).kind != Interface::Hit::Kind::None) {
        info->edgeTime = 0.f;
        return;
    }
    info->edgeTime += dt;
    if (info->edgeTime < CameraRules::kEdgeDelay) {
        return; // on ne fait peut-etre que passer, vers une fiche
    }
    info->center += dir * (CameraRules::kScrollSpeed / info->zoom * dt);
    info->center = clampedCenter(registry, windowSize, info->center, info->zoom);
}

void zoomAt(entt::registry& registry, float delta)
{
    if (CameraInfo* info = findCamera(registry)) {
        info->zoom = std::clamp(info->zoom * std::pow(1.1f, delta), info->minZoom, info->maxZoom);
    }
}

void pan(entt::registry& registry, sf::Vector2f offset)
{
    if (CameraInfo* info = findCamera(registry)) {
        info->pan += offset; // plusieurs evenements possibles dans la meme image
        info->edgeTime = 0.f;
    }
}

// --- Mouvements automatiques -------------------------------------------------------------

void moveTo(entt::registry& registry, sf::Vector2f point, float zoom, float seconds)
{
    enqueue(registry, CameraShot{{point, {0.f, 0.f}}, CameraFit::Center, zoom, seconds, 0.f});
}

void frame(entt::registry& registry, const std::vector<entt::entity>& pokemons, float zoom, float seconds, float hold)
{
    enqueue(registry, CameraShot{areaOf(registry, pokemons), CameraFit::Center, zoom, seconds, hold});
}

void ensureVisible(entt::registry& registry, sf::Vector2u windowSize, sf::FloatRect area, float seconds)
{
    if (!isVisible(registry, windowSize, area)) {
        enqueue(registry, CameraShot{area, CameraFit::Minimal, 0.f, seconds, 0.f});
    }
}

bool isMoving(entt::registry& registry)
{
    return !registry.view<CameraPath>().empty();
}

void skip(entt::registry& registry, sf::Vector2u windowSize)
{
    const entt::entity entity = camera(registry);
    if (entity == entt::null || !registry.all_of<CameraPath>(entity)) {
        return;
    }
    auto& info = registry.get<CameraInfo>(entity);
    // Plan par plan : un plan qui garde le zoom, ou minimal, depend de l'arrivee du precedent.
    for (const CameraShot& shot : registry.get<CameraPath>(entity).shots) {
        const auto goal = goalOf(registry, windowSize, info, shot);
        info.center = goal.center;
        info.zoom = goal.zoom;
    }
    finishPath(registry, entity);
}

void keepInside(entt::registry& registry, sf::Vector2u windowSize, sf::FloatRect area)
{
    if (CameraInfo* info = findCamera(registry)) {
        const sf::Vector2f usable = usableArea(registry, windowSize).size / info->zoom;
        info->center = clampedCenter(registry, windowSize, minimalCenter(info->center, area, usable), info->zoom);
    }
}

void follow(entt::registry& registry, entt::entity pokemon)
{
    if (const entt::entity entity = camera(registry); entity != entt::null) {
        registry.emplace_or_replace<CameraFollow>(entity, pokemon);
    }
}

void stopFollow(entt::registry& registry)
{
    registry.clear<CameraFollow>();
}

// --- Zones de la carte --------------------------------------------------------------------

sf::FloatRect tileArea(entt::registry& registry, entt::entity tile, int margin)
{
    const float ts = tileSize(registry);
    const sf::Vector2f map = mapSize(registry);
    const sf::Vector2f pos = sf::Vector2f(registry.get<TileInfo>(tile).pos) * ts;
    const float around = static_cast<float>(margin) * ts;
    const sf::Vector2f a{std::max(0.f, pos.x - around), std::max(0.f, pos.y - around)};
    const sf::Vector2f b{std::min(map.x, pos.x + ts + around), std::min(map.y, pos.y + ts + around)};
    return {a, b - a};
}

sf::FloatRect pokemonArea(entt::registry& registry, entt::entity pokemon)
{
    if (const auto* walking = registry.try_get<Walking>(pokemon)) {
        const float ts = tileSize(registry);
        // position = point au sol (MovementHelper::groundPoint) -> coin de la case
        return {walking->position - sf::Vector2f{ts / 2.f, ts * 2.f / 3.f}, {ts, ts}};
    }
    const entt::entity tile = registry.get<PokemonInfo>(pokemon).tile;
    if (tile == entt::null) {
        return {mapSize(registry) / 2.f, {0.f, 0.f}}; // hors de la carte (KO)
    }
    return tileArea(registry, tile);
}

sf::FloatRect join(sf::FloatRect a, sf::FloatRect b)
{
    const sf::Vector2f low{std::min(a.position.x, b.position.x), std::min(a.position.y, b.position.y)};
    const sf::Vector2f high{std::max(a.position.x + a.size.x, b.position.x + b.size.x),
                            std::max(a.position.y + a.size.y, b.position.y + b.size.y)};
    return {low, high - low};
}

sf::FloatRect areaOf(entt::registry& registry, const std::vector<entt::entity>& pokemons)
{
    if (pokemons.empty()) {
        return {mapSize(registry) / 2.f, {0.f, 0.f}};
    }
    sf::FloatRect area = pokemonArea(registry, pokemons.front());
    for (const entt::entity pokemon : pokemons) {
        area = join(area, pokemonArea(registry, pokemon));
    }
    return area;
}

bool isVisible(entt::registry& registry, sf::Vector2u windowSize, sf::FloatRect area)
{
    const CameraInfo* info = findCamera(registry);
    if (!info) {
        return true;
    }
    constexpr float kTolerance = 0.5f; // arrondis
    const sf::Vector2f half = usableArea(registry, windowSize).size / info->zoom / 2.f;
    const sf::Vector2f center = clampedCenter(registry, windowSize, info->center, info->zoom);
    return area.position.x >= center.x - half.x - kTolerance && area.position.y >= center.y - half.y - kTolerance &&
           area.position.x + area.size.x <= center.x + half.x + kTolerance &&
           area.position.y + area.size.y <= center.y + half.y + kTolerance;
}

// --- Vue --------------------------------------------------------------------------------------

sf::FloatRect usableArea(entt::registry& registry, sf::Vector2u windowSize)
{
    const auto* state = registry.ctx().find<StageState>();
    if (state && state->type == StageType::Combat) {
        return Layout::usableArea(windowSize);
    }
    return Layout::mapArea(windowSize); // cinematique : pas d'interface sur la carte
}

sf::View view(entt::registry& registry, sf::Vector2u windowSize)
{
    const CameraInfo* info = findCamera(registry);
    if (!info) {
        const sf::Vector2f size(windowSize);
        return sf::View(size / 2.f, size);
    }
    // center est au milieu de la zone utile ; la vue, elle, couvre toute la zone de carte.
    const sf::FloatRect area = Layout::mapArea(windowSize);
    const sf::FloatRect usable = usableArea(registry, windowSize);
    const sf::Vector2f shift = (area.position + area.size / 2.f) - (usable.position + usable.size / 2.f);
    const sf::Vector2f center = clampedCenter(registry, windowSize, info->center, info->zoom);
    sf::View result(center + shift / info->zoom, area.size / info->zoom);
    // Tremblement : la vue bouge un peu (pixels d'ecran -> pixels de carte : divise par le zoom).
    if (registry.ctx().contains<ScreenShake>()) {
        result.move(ShakeHelper::offset(registry) / info->zoom);
    }
    // Viewport = la bande centrale de l'ecran, entre les deux panneaux.
    const float width = static_cast<float>(windowSize.x);
    result.setViewport(sf::FloatRect({area.position.x / width, 0.f}, {area.size.x / width, 1.f}));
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
