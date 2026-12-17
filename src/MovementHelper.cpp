#include "pe/MovementHelper.hpp"

#include "pe/CursorHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/AnimationHelper.hpp"
#include "pe/MovementRules.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/AnimationComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <cmath>

namespace pe::MovementHelper {

namespace {

enum class Side { Top, Bottom, Left, Right };

const MapInfo* findMap(entt::registry& registry)
{
    auto view = registry.view<MapInfo>();
    return view.empty() ? nullptr : &view.get<MapInfo>(view.front());
}

// De quel cote de `from` se trouve la case voisine `to` ?
Side sideOf(entt::registry& registry, entt::entity from, entt::entity to)
{
    const sf::Vector2i a = registry.get<TileInfo>(from).pos;
    const sf::Vector2i b = registry.get<TileInfo>(to).pos;
    if (b.y < a.y) {
        return Side::Top;
    }
    if (b.y > a.y) {
        return Side::Bottom;
    }
    return b.x < a.x ? Side::Left : Side::Right;
}

ArrowPiece headFrom(Side side)
{
    switch (side) {
    case Side::Top:
        return ArrowPiece::HeadFromTop;
    case Side::Bottom:
        return ArrowPiece::HeadFromBottom;
    case Side::Left:
        return ArrowPiece::HeadFromLeft;
    case Side::Right:
        return ArrowPiece::HeadFromRight;
    }
    return ArrowPiece::HeadFromTop;
}

// Morceau qui relie deux cotes de la case.
ArrowPiece link(Side a, Side b)
{
    auto has = [&](Side s) { return a == s || b == s; };
    if (has(Side::Left) && has(Side::Right)) {
        return ArrowPiece::Horizontal;
    }
    if (has(Side::Top) && has(Side::Bottom)) {
        return ArrowPiece::Vertical;
    }
    if (has(Side::Top)) {
        return has(Side::Right) ? ArrowPiece::CornerTopRight : ArrowPiece::CornerTopLeft;
    }
    return has(Side::Right) ? ArrowPiece::CornerBottomRight : ArrowPiece::CornerBottomLeft;
}

Direction facingToward(sf::Vector2f delta)
{
    if (std::abs(delta.x) >= std::abs(delta.y)) {
        return delta.x >= 0.f ? Direction::Right : Direction::Left;
    }
    return delta.y >= 0.f ? Direction::Down : Direction::Up;
}

} // namespace

sf::Vector2f groundPoint(entt::registry& registry, entt::entity tile)
{
    const MapInfo* map = findMap(registry);
    const float ts = map ? static_cast<float>(map->tileSize) : 24.f;
    const sf::Vector2i cell = registry.get<TileInfo>(tile).pos;
    return {cell.x * ts + ts / 2.f, cell.y * ts + ts * 2.f / 3.f};
}

void updatePreview(entt::registry& registry)
{
    const auto& mouse = CursorHelper::get(registry);
    for (auto [entity, preview] : registry.view<PathPreview>().each()) {
        preview.path.clear();
        const entt::entity tile = mouse.hoveredTile;
        if (tile == entt::null) {
            continue;
        }
        const auto* range = registry.try_get<TileRange>(tile);
        if (range && range->kind == TileRange::Kind::Move) {
            preview.path = RangeHelper::pathTo(registry, entity, tile); // vide sur sa propre case
        }
    }
}

std::vector<std::pair<entt::entity, ArrowPiece>> arrowPieces(entt::registry& registry, entt::entity start,
                                                             const std::vector<entt::entity>& path)
{
    std::vector<std::pair<entt::entity, ArrowPiece>> pieces;
    for (std::size_t i = 0; i < path.size(); ++i) {
        const entt::entity here = path[i];
        const entt::entity previous = i == 0 ? start : path[i - 1];
        const Side from = sideOf(registry, here, previous);
        if (i + 1 == path.size()) {
            pieces.emplace_back(here, headFrom(from)); // derniere case : la pointe
        } else {
            pieces.emplace_back(here, link(from, sideOf(registry, here, path[i + 1])));
        }
    }
    return pieces;
}

void startWalk(entt::registry& registry, entt::entity pokemon, std::vector<entt::entity> path)
{
    const MapInfo* map = findMap(registry);
    const entt::entity tile = registry.get<PokemonInfo>(pokemon).tile;
    if (!map || path.empty() || tile == entt::null) {
        return;
    }
    Walking walking;
    walking.path = std::move(path);
    walking.position = groundPoint(registry, tile);
    walking.speed = MovementRules::kWalkTilesPerSecond * static_cast<float>(map->tileSize);
    registry.emplace_or_replace<Walking>(pokemon, std::move(walking));
    InputLock::acquire(registry, pokemon); // le joueur attend la fin de la marche

    AnimationHelper::play(registry, pokemon, AnimId::Walk);
    if (auto* animator = registry.try_get<Animator>(pokemon)) {
        animator->speed = MovementRules::kWalkAnimationSpeed;
    }
}

void update(entt::registry& registry, float dt)
{
    std::vector<entt::entity> arrived;
    for (auto [entity, walking] : registry.view<Walking>().each()) {
        float budget = walking.speed * dt; // distance a parcourir pendant cette image
        while (walking.next < walking.path.size()) {
            const sf::Vector2f target = groundPoint(registry, walking.path[walking.next]);
            const sf::Vector2f delta = target - walking.position;
            const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
            if (auto* animator = registry.try_get<Animator>(entity); animator && length > 0.f) {
                animator->facing = facingToward(delta);
            }
            if (length > budget) {
                walking.position += delta * (budget / length);
                break;
            }
            // Case atteinte : on garde le reste du budget pour la case suivante.
            walking.position = target;
            budget -= length;
            ++walking.next;
        }
        if (walking.next >= walking.path.size()) {
            arrived.push_back(entity);
        }
    }
    // Hors de la boucle : on retire Walking.
    for (const auto entity : arrived) {
        finishWalk(registry, entity);
    }
}

void finishWalk(entt::registry& registry, entt::entity pokemon)
{
    auto* walking = registry.try_get<Walking>(pokemon);
    if (!walking) {
        return;
    }
    // Fin commune a tous les stages : le pokemon est sur sa case d'arrivee, en Idle.
    auto& info = registry.get<PokemonInfo>(pokemon);
    const entt::entity from = info.tile;
    info.tile = walking->path.back();
    registry.remove<Walking>(pokemon);
    InputLock::release(registry, pokemon);

    AnimationHelper::play(registry, pokemon, AnimId::Idle);
    if (auto* animator = registry.try_get<Animator>(pokemon)) {
        animator->speed = 1.f;
    }
    // Le type de stage decide de la suite (combat : passage a Moved).
    registry.emplace_or_replace<WalkFinished>(pokemon, from);
}

} // namespace pe::MovementHelper
