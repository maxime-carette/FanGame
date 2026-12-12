#include "pe/MouseHelper.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/Interface.hpp"
#include "pe/Layout.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <cmath>

namespace pe::MouseHelper {

void update(entt::registry& registry, const sf::RenderWindow& window, sf::Vector2i pixel)
{
    auto& mouse = registry.ctx().get<MouseInfo>();
    mouse.pixel = pixel;
    const auto cell = pixelToCell(registry, window, pixel);
    mouse.hoveredTile = cell ? RangeHelper::tileAt(registry, *cell) : entt::null;
    mouse.hoveredPokemon = pokemonOnTile(registry, mouse.hoveredTile);
}

std::optional<sf::Vector2i> pixelToCell(entt::registry& registry, const sf::RenderWindow& window,
                                        sf::Vector2i pixel)
{
    auto maps = registry.view<MapInfo>();
    if (maps.empty()) {
        return std::nullopt;
    }
    const auto& map = maps.get<MapInfo>(maps.front());
    if (!Layout::isOnMapArea(window.getSize(), pixel)) {
        return std::nullopt; // souris sur un panneau d'interface
    }

    const sf::Vector2f world = window.mapPixelToCoords(pixel, CameraHelper::view(registry, window));
    const sf::Vector2i cell{static_cast<int>(std::floor(world.x / map.tileSize)),
                            static_cast<int>(std::floor(world.y / map.tileSize))};
    if (cell.x < 0 || cell.y < 0 || cell.x >= map.width || cell.y >= map.height) {
        return std::nullopt;
    }
    return cell;
}

entt::entity hoveredTile(entt::registry& registry)
{
    return registry.ctx().get<MouseInfo>().hoveredTile;
}

entt::entity hoveredPokemon(entt::registry& registry)
{
    return registry.ctx().get<MouseInfo>().hoveredPokemon;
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

void onLeftClick(entt::registry& registry, const sf::RenderWindow& window)
{
    const auto& mouse = registry.ctx().get<MouseInfo>();

    // Clic sur un panneau : attaque a equiper ou bouton Attaquer.
    if (!Layout::isOnMapArea(window.getSize(), mouse.pixel)) {
        const Interface::Hit hit = Interface::hitTest(registry, window.getSize(), mouse.pixel);
        if (hit.kind == Interface::Hit::Kind::MoveSlot) {
            ActionStateHelper::equipMove(registry, ActionStateHelper::selected(registry), hit.index);
        } else if (hit.kind == Interface::Hit::Kind::AttackButton) {
            ActionStateHelper::confirmAttack(registry);
        }
        return;
    }

    // Clic sur la carte : c'est la machine a etats qui decide.
    ActionStateHelper::handleClick(registry, mouse.hoveredTile);
}

void onRightClick(entt::registry& registry)
{
    ActionStateHelper::handleCancel(registry);
}

} // namespace pe::MouseHelper
