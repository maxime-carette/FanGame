#include "pe/Renderer.hpp"

#include "pe/AnimationHelper.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/PropHelper.hpp"
#include "pe/Resources.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/AiComponents.hpp"
#include "pe/components/CinematicComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/PropComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/ConvexShape.hpp>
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
    if (!map) {
        return;
    }

    if (const auto* res = registry.ctx().find<StageResources>(); res && res->background) {
        target.draw(sf::Sprite(*res->background));
        return;
    }

    // Repli : un rectangle de couleur par type de case.
    const float ts = static_cast<float>(map->tileSize);
    for (auto [entity, tile] : registry.view<TileInfo>().each()) {
        sf::Color color{90, 170, 70};
        if (tile.modifier == TileModifier::Wall) {
            color = {130, 95, 60};
        } else if (tile.modifier == TileModifier::Water) {
            color = {60, 130, 220};
        }
        drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, color, sf::Color(0, 0, 0, 40), 1.f);
    }
}

void drawBonusMarkers(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map) {
        return;
    }
    const float ts = static_cast<float>(map->tileSize);
    for (auto [entity, tile] : registry.view<TileInfo>().each()) {
        const sf::Color color = bonusColor(tile.modifier);
        if (color == sf::Color::Transparent) {
            continue;
        }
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
    if (!map) {
        return;
    }
    const float ts = static_cast<float>(map->tileSize);
    // Survol d'abord, environ 40 % de l'opacite de la selection ; la selection par-dessus.
    for (auto [entity, tile, range] : registry.view<TileInfo, TileHoverRange>().each()) {
        const bool move = range.kind == TileRange::Kind::Move;
        const sf::Color fill = move ? sf::Color(40, 110, 255, 45) : sf::Color(255, 50, 50, 45);
        const sf::Color outline = move ? sf::Color(150, 200, 255, 65) : sf::Color(255, 160, 160, 65);
        drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, fill, outline, 1.f);
    }
    for (auto [entity, tile, range] : registry.view<TileInfo, TileRange>().each()) {
        const bool move = range.kind == TileRange::Kind::Move;
        const sf::Color fill = move ? sf::Color(40, 110, 255, 110) : sf::Color(255, 50, 50, 110);
        const sf::Color outline = move ? sf::Color(150, 200, 255, 160) : sf::Color(255, 160, 160, 160);
        drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, fill, outline, 1.f);
    }
}

void drawPathPreview(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    const auto* sprites = registry.ctx().find<ArrowSprites>();
    if (!map || !sprites) {
        return;
    }
    // Une simple vue sur PathPreview : un morceau de fleche par case du chemin.
    for (auto [entity, preview, info] : registry.view<PathPreview, PokemonInfo>().each()) {
        if (preview.path.empty() || info.tile == entt::null) {
            continue;
        }
        for (const auto& [tile, piece] : MovementHelper::arrowPieces(registry, info.tile, preview.path)) {
            const sf::Texture* texture = sprites->textures[static_cast<std::size_t>(piece)];
            if (!texture) {
                continue;
            }
            sf::Sprite sprite(*texture);
            sprite.setPosition(tileOrigin(registry.get<TileInfo>(tile), map->tileSize));
            target.draw(sprite);
        }
    }
}

void drawTileFrames(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map) {
        return;
    }
    const float ts = static_cast<float>(map->tileSize);
    const auto& mouse = CursorHelper::get(registry);

    // Cadre jaune : l'allie selectionne (pas pendant sa marche) ; cadre rouge : la cible verrouillee.
    for (auto [entity, info] : registry.view<PokemonInfo, Selected>(entt::exclude<Walking>).each()) {
        if (info.tile != entt::null) {
            drawTileRect(target, tileOrigin(registry.get<TileInfo>(info.tile), map->tileSize), ts, 0.f,
                         sf::Color::Transparent, sf::Color(255, 220, 60), 2.f);
        }
    }
    for (auto [entity, info] : registry.view<PokemonInfo, Targeted>().each()) {
        if (info.tile != entt::null) {
            drawTileRect(target, tileOrigin(registry.get<TileInfo>(info.tile), map->tileSize), ts, 0.f,
                         sf::Color(255, 40, 40, 60), sf::Color(255, 60, 60), 2.f);
        }
    }
    // Tour ennemi : cadre orange sur l'unite qui joue, rouge sur sa cible pendant qu'elle vise.
    for (auto [entity, info, order] : registry.view<PokemonInfo, AiOrder>(entt::exclude<Walking>).each()) {
        if (info.tile != entt::null) {
            drawTileRect(target, tileOrigin(registry.get<TileInfo>(info.tile), map->tileSize), ts, 0.f,
                         sf::Color::Transparent, sf::Color(255, 150, 40), 2.f);
        }
        const entt::entity aimed = order.decision.target;
        const bool aiming = order.step == AiStep::Aim || order.step == AiStep::Attack;
        if (aiming && registry.valid(aimed) && registry.get<PokemonInfo>(aimed).tile != entt::null) {
            drawTileRect(target, tileOrigin(registry.get<TileInfo>(registry.get<PokemonInfo>(aimed).tile), map->tileSize),
                         ts, 0.f, sf::Color(255, 40, 40, 60), sf::Color(255, 60, 60), 2.f);
        }
    }
    if (mouse.hoveredTile != entt::null) {
        drawTileRect(target, tileOrigin(registry.get<TileInfo>(mouse.hoveredTile), map->tileSize), ts, 0.f,
                     sf::Color(255, 255, 255, 40), sf::Color::White, 1.f);
    }
}

// Case ou le pokemon est dessine : sa case, ou celle ou il tombe (Fainting).
static entt::entity drawTile(entt::registry& registry, entt::entity pokemon)
{
    if (const auto* fainting = registry.try_get<Fainting>(pokemon)) {
        return fainting->tile;
    }
    return registry.get<PokemonInfo>(pokemon).tile;
}

void drawPokemon(entt::registry& registry, entt::entity pokemon, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    const entt::entity tile = drawTile(registry, pokemon);
    if (!map || tile == entt::null) {
        return;
    }
    const float ts = static_cast<float>(map->tileSize);
    const bool playable = registry.all_of<Playable>(pokemon);
    const bool acted = registry.all_of<HasActed>(pokemon);

    // 1. Ou : en marche, la position de la marche ; sinon le point au sol de sa case.
    const auto* walking = registry.try_get<Walking>(pokemon);
    const sf::Vector2f ground = walking ? walking->position : MovementHelper::groundPoint(registry, tile);

    // Ombre coloree : bleu = joueur, rouge = ennemi (pas pendant la chute).
    if (!registry.all_of<Fainting>(pokemon)) {
        sf::CircleShape shadow(ts * 0.38f);
        shadow.setOrigin({shadow.getRadius(), shadow.getRadius()});
        shadow.setScale({1.f, 0.45f});
        shadow.setPosition(ground);
        shadow.setFillColor(playable ? sf::Color(40, 90, 255, 150) : sf::Color(230, 40, 40, 150));
        target.draw(shadow);
    }

    // 2. Quelle image : celle que l'Animator indique (colonne = image, ligne = direction).
    const AnimationClip* clip = AnimationHelper::currentClip(registry, pokemon);
    if (clip) {
        const sf::IntRect frame = AnimationHelper::currentFrameRect(registry, pokemon);
        sf::Sprite s(*clip->sheet, frame);
        // 3. Comment : dans les sprites Donjon Mystere, le sol est ~4 px sous le centre de l'image.
        s.setOrigin({frame.size.x / 2.f, frame.size.y / 2.f + 4.f});
        s.setPosition(ground);
        s.setColor(acted ? sf::Color(130, 130, 130) : sf::Color::White); // grise s'il a joue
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

std::vector<entt::entity> mapDrawOrder(entt::registry& registry)
{
    struct Item { entt::entity entity; sf::Vector2f pos; };
    std::vector<Item> items;
    for (auto [entity, info] : registry.view<PokemonInfo>(entt::exclude<Hidden>).each()) { // Hidden : cache par un script
        const entt::entity tile = drawTile(registry, entity);
        if (tile == entt::null) {
            continue;
        }
        // Position reelle (un pokemon qui marche est entre deux cases).
        const auto* walking = registry.try_get<Walking>(entity);
        items.push_back({entity, walking ? walking->position : MovementHelper::groundPoint(registry, tile)});
    }
    // Les decors de carte, a leur position (le bas de l'image, d'apres leur origine).
    for (auto [entity, prop] : registry.view<Prop>().each()) {
        if (prop.layer == PropLayer::Map) {
            items.push_back({entity, prop.position});
        }
    }
    // Du haut vers le bas : ceux du dessous passent devant.
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        return a.pos.y != b.pos.y ? a.pos.y < b.pos.y : a.pos.x < b.pos.x;
    });
    std::vector<entt::entity> order;
    order.reserve(items.size());
    for (const auto& item : items) {
        order.push_back(item.entity);
    }
    return order;
}

void drawMapObjects(entt::registry& registry, sf::RenderTarget& target)
{
    for (const entt::entity entity : mapDrawOrder(registry)) {
        if (const auto* prop = registry.try_get<Prop>(entity)) {
            PropHelper::drawProp(*prop, target);
        } else {
            drawPokemon(registry, entity, target);
        }
    }
}

void drawDebugOverlay(entt::registry& registry, sf::RenderTarget& target)
{
    const MapInfo* map = findMap(registry);
    if (!map) {
        return;
    }
    const float ts = static_cast<float>(map->tileSize);

    for (auto [entity, tile] : registry.view<TileInfo>().each()) {
        if (tile.modifier == TileModifier::Wall) {
            drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, sf::Color(255, 0, 0, 70),
                         sf::Color::Transparent, 0.f);
        } else if (tile.modifier == TileModifier::Water) {
            drawTileRect(target, tileOrigin(tile, map->tileSize), ts, 0.f, sf::Color(0, 255, 255, 70),
                         sf::Color::Transparent, 0.f);
        }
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

void drawCursor(entt::registry& registry, sf::RenderTarget& target)
{
    // Une fleche classique, pointe sur la position du curseur. Elle n'est pas convexe :
    // deux morceaux convexes (la tete, la queue), d'abord avec leur contour sombre, puis en blanc
    // par-dessus pour effacer le contour a la jointure.
    static const std::vector<std::vector<sf::Vector2f>> kParts = {
        {{0.f, 0.f}, {0.f, 17.f}, {4.f, 13.f}, {7.f, 12.f}, {12.f, 12.f}}, // tete
        {{4.f, 13.f}, {7.f, 20.f}, {10.f, 19.f}, {7.f, 12.f}},              // queue
    };
    const sf::Vector2f position(CursorHelper::get(registry).pixel);
    target.setView(target.getDefaultView());
    for (const float outline : {1.5f, 0.f}) {
        for (const auto& points : kParts) {
            sf::ConvexShape part(points.size());
            for (std::size_t i = 0; i < points.size(); ++i) {
                part.setPoint(i, points[i]);
            }
            part.setFillColor(sf::Color::White);
            part.setOutlineColor(sf::Color(20, 20, 28));
            part.setOutlineThickness(outline);
            part.setPosition(position);
            target.draw(part);
        }
    }
}

} // namespace pe::Renderer
