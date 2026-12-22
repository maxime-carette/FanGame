#include "pe/CursorHelper.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/Interface.hpp"
#include "pe/Layout.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <cmath>

namespace pe::CursorHelper {

namespace {

const MapInfo* findMap(entt::registry& registry)
{
    auto maps = registry.view<MapInfo>();
    return maps.empty() ? nullptr : &maps.get<MapInfo>(maps.front());
}

} // namespace

entt::entity create(entt::registry& registry)
{
    const auto entity = registry.create();
    registry.emplace<Cursor>(entity);
    return entity;
}

entt::entity cursor(entt::registry& registry)
{
    auto view = registry.view<Cursor>();
    return view.empty() ? create(registry) : view.front();
}

Cursor& get(entt::registry& registry)
{
    return registry.get<Cursor>(cursor(registry));
}

void moveTo(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel)
{
    get(registry).pixel = pixel;
    refresh(registry, windowSize);
}

void refresh(entt::registry& registry, sf::Vector2u windowSize)
{
    // La camera bouge toute seule : les cases defilent sous le curseur, on ne survole rien.
    if (CameraHelper::isMoving(registry)) {
        clearHover(registry);
        return;
    }
    auto& c = get(registry);
    const auto cell = pixelToCell(registry, windowSize, c.pixel);
    c.hoveredTile = cell ? RangeHelper::tileAt(registry, *cell) : entt::null;
    c.hoveredPokemon = pokemonOnTile(registry, c.hoveredTile);
}

void clearHover(entt::registry& registry)
{
    auto& c = get(registry);
    c.hoveredTile = entt::null;
    c.hoveredPokemon = entt::null;
}

std::optional<sf::Vector2i> pixelToCell(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel)
{
    const MapInfo* map = findMap(registry);
    if (!map) {
        return std::nullopt;
    }
    if (!Layout::isOnMapArea(windowSize, pixel)) {
        return std::nullopt; // curseur sur un panneau d'interface
    }
    const sf::Vector2f world = CameraHelper::pixelToWorld(registry, windowSize, pixel);
    const sf::Vector2i cell{static_cast<int>(std::floor(world.x / map->tileSize)),
                            static_cast<int>(std::floor(world.y / map->tileSize))};
    if (cell.x < 0 || cell.y < 0 || cell.x >= map->width || cell.y >= map->height) {
        return std::nullopt;
    }
    return cell;
}

sf::Vector2i cellToPixel(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i cell)
{
    const MapInfo* map = findMap(registry);
    const float ts = map ? static_cast<float>(map->tileSize) : 0.f;
    const sf::Vector2f center{(static_cast<float>(cell.x) + 0.5f) * ts, (static_cast<float>(cell.y) + 0.5f) * ts};
    return CameraHelper::worldToPixel(registry, windowSize, center);
}

entt::entity hoveredTile(entt::registry& registry)
{
    return get(registry).hoveredTile;
}

entt::entity hoveredPokemon(entt::registry& registry)
{
    return get(registry).hoveredPokemon;
}

entt::entity pokemonOnTile(entt::registry& registry, entt::entity tile)
{
    if (tile == entt::null) {
        return entt::null;
    }
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        if (info.tile == tile) {
            return entity;
        }
    }
    return entt::null;
}

void onAccept(entt::registry& registry, sf::Vector2u windowSize)
{
    const auto& c = get(registry);

    // L'interface d'abord, meme sur la carte : la prevision est posee dessus.
    using Kind = Interface::Hit::Kind;
    const Interface::Hit hit = Interface::hitTest(registry, windowSize, c.pixel);
    switch (hit.kind) {
    case Kind::MoveSlot:
        ActionStateHelper::equipMove(registry, ActionStateHelper::selected(registry), hit.index);
        return;
    case Kind::PassButton:
        ActionStateHelper::confirmEndTurn(registry);
        return;
    case Kind::CancelMoveButton:
        ActionStateHelper::confirmCancelMove(registry);
        return;
    case Kind::AttackButton:
        ActionStateHelper::confirmAttack(registry);
        return;
    case Kind::Panel:
        return;
    case Kind::None:
        break;
    }

    // Rien de l'interface ici : sur la carte, c'est la machine a etats qui decide.
    if (Layout::isOnMapArea(windowSize, c.pixel)) {
        ActionStateHelper::handleClick(registry, c.hoveredTile);
    }
}

} // namespace pe::CursorHelper
