#include "pe/Renderer.hpp"

#include "pe/Resources.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <algorithm>
#include <vector>

namespace pe::Renderer {

namespace {

const MapInfo* findMap(entt::registry& registry)
{
    auto view = registry.view<MapInfo>();
    return view.empty() ? nullptr : &view.get<MapInfo>(view.front());
}

sf::Vector2f tileOrigin(const TileInfo& tile, int tileSize)
{
    return {static_cast<float>(tile.pos.x * tileSize), static_cast<float>(tile.pos.y * tileSize)};
}

void drawTileRect(sf::RenderTarget& target, sf::Vector2f pos, float size, float inset, sf::Color fill,
                  sf::Color outline, float thickness)
{
    sf::RectangleShape rect({size - 2.f * inset, size - 2.f * inset});
    rect.setPosition(pos + sf::Vector2f{inset, inset});
    rect.setFillColor(fill);
    rect.setOutlineColor(outline);
    rect.setOutlineThickness(-thickness); // contour a l'interieur de la case
    target.draw(rect);
}

sf::Color bonusColor(TileModifier modifier)
{
    switch (modifier) {
    case TileModifier::Attack:   return {255, 140, 40};   // orange
    case TileModifier::SpAttack: return {190, 90, 255};   // violet
    case TileModifier::Defense:  return {120, 170, 220};  // bleu acier
    case TileModifier::Heal:     return {255, 120, 190};  // rose
    default:                     return sf::Color::Transparent;
    }
}

} // namespace

void drawBackground(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map)
        return;

    if (const auto* res = registry.ctx().find<StageResources>(); res && res->background) {
        target.draw(sf::Sprite(*res->background));
        return;
    }

    // Repli : un rectangle de couleur par type de case.
    const float ts = static_cast<float>(map->tileSize);
    for (auto [entity, tile] : registry.view<TileInfo>().each()) {
        sf::Color color{90, 170, 70};
        if (tile.modifier == TileModifier::Wall)
            color = {130, 95, 60};
        else if (tile.modifier == TileModifier::Water)
            color = {60, 130, 220};
        drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, color, sf::Color(0, 0, 0, 40), 1.f);
    }
}

void drawBonusMarkers(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map)
        return;
    const float ts = static_cast<float>(map->tileSize);
    for (auto [entity, tile] : registry.view<TileInfo>().each()) {
        const sf::Color color = bonusColor(tile.modifier);
        if (color == sf::Color::Transparent)
            continue;
        sf::Color fill = color;
        fill.a = 70;
        sf::Color outline = color;
        outline.a = 220;
        drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 2.f, fill, outline, 1.f);
    }
}

void drawTileRanges(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map)
        return;
    const float ts = static_cast<float>(map->tileSize);
    for (auto [entity, tile, range] : registry.view<TileInfo, TileRange>().each()) {
        const bool move = range.kind == TileRange::Kind::Move;
        const sf::Color fill = move ? sf::Color(40, 110, 255, 110) : sf::Color(255, 50, 50, 110);
        const sf::Color outline = move ? sf::Color(150, 200, 255, 160) : sf::Color(255, 160, 160, 160);
        drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, fill, outline, 1.f);
    }
}

void drawCursor(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map)
        return;
    const float ts = static_cast<float>(map->tileSize);
    const auto& mouse = registry.ctx().get<MouseInfo>();

    // Cadre jaune : l'allie selectionne ; cadre rouge epais : la cible verrouillee.
    for (auto [entity, info] : registry.view<PokemonInfo, Selected>().each())
        if (info.tile != entt::null)
            drawTileRect(target, tileOrigin(registry.get<TileInfo>(info.tile), map->tileSize), ts, 0.f,
                         sf::Color::Transparent, sf::Color(255, 220, 60), 2.f);
    for (auto [entity, info] : registry.view<PokemonInfo, Targeted>().each())
        if (info.tile != entt::null)
            drawTileRect(target, tileOrigin(registry.get<TileInfo>(info.tile), map->tileSize), ts, 0.f,
                         sf::Color(255, 40, 40, 60), sf::Color(255, 60, 60), 2.f);
    if (mouse.hoveredTile != entt::null)
        drawTileRect(target, tileOrigin(registry.get<TileInfo>(mouse.hoveredTile), map->tileSize), ts, 0.f,
                     sf::Color(255, 255, 255, 40), sf::Color::White, 1.f);
}

void drawPokemons(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map)
        return;
    const float ts = static_cast<float>(map->tileSize);

    struct Item { entt::entity entity; sf::Vector2i pos; };
    std::vector<Item> items;
    for (auto [entity, info, sprite] : registry.view<PokemonInfo, PokemonSprite>().each())
        if (info.tile != entt::null)
            items.push_back({entity, registry.get<TileInfo>(info.tile).pos});
    // Du haut vers le bas : ceux du dessous passent devant.
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        return a.pos.y != b.pos.y ? a.pos.y < b.pos.y : a.pos.x < b.pos.x;
    });

    for (const auto& item : items) {
        const auto& sprite = registry.get<PokemonSprite>(item.entity);
        const bool playable = registry.all_of<Playable>(item.entity);
        const bool acted = registry.all_of<HasActed>(item.entity);
        const sf::Color tint = acted ? sf::Color(130, 130, 130) : sf::Color::White; // grise s'il a joue
        // Point d'appui au sol : centre horizontal, aux 2/3 de la case.
        const sf::Vector2f ground{item.pos.x * ts + ts / 2.f, item.pos.y * ts + ts * 2.f / 3.f};

        // Ombre coloree : bleu = joueur, rouge = ennemi.
        sf::CircleShape shadow(ts * 0.38f);
        shadow.setOrigin({shadow.getRadius(), shadow.getRadius()});
        shadow.setScale({1.f, 0.45f});
        shadow.setPosition(ground);
        shadow.setFillColor(playable ? sf::Color(40, 90, 255, 150) : sf::Color(230, 40, 40, 150));
        target.draw(shadow);

        if (sprite.texture) {
            sf::Sprite s(*sprite.texture, sprite.frame);
            // Dans les sprites Donjon Mystere, l'ombre est ~4 px sous le centre de la frame.
            s.setOrigin({sprite.frame.size.x / 2.f, sprite.frame.size.y / 2.f + 4.f});
            s.setPosition(ground);
            s.setColor(tint);
            target.draw(s);
        } else {
            sf::RectangleShape body({ts * 0.6f, ts * 0.8f});
            body.setOrigin({ts * 0.3f, ts * 0.8f});
            body.setPosition(ground);
            body.setFillColor(acted ? sf::Color(110, 110, 110)
                              : playable ? sf::Color(70, 120, 255) : sf::Color(230, 70, 70));
            target.draw(body);
        }
    }
}

void drawDebugOverlay(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map)
        return;
    const float ts = static_cast<float>(map->tileSize);

    for (auto [entity, tile] : registry.view<TileInfo>().each()) {
        if (tile.modifier == TileModifier::Wall)
            drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, sf::Color(255, 0, 0, 70),
                         sf::Color::Transparent, 0.f);
        else if (tile.modifier == TileModifier::Water)
            drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, sf::Color(0, 255, 255, 70),
                         sf::Color::Transparent, 0.f);
    }

    sf::VertexArray grid(sf::PrimitiveType::Lines);
    const sf::Color color(255, 255, 255, 90);
    const float w = map->width * ts, h = map->height * ts;
    for (int x = 0; x <= map->width; ++x) {
        grid.append({{x * ts, 0.f}, color});
        grid.append({{x * ts, h}, color});
    }
    for (int y = 0; y <= map->height; ++y) {
        grid.append({{0.f, y * ts}, color});
        grid.append({{w, y * ts}, color});
    }
    target.draw(grid);
}

} // namespace pe::Renderer
