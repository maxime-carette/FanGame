#include "pe/ui/UiDraw.hpp"

#include "pe/Resources.hpp"

#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <algorithm>

namespace pe::UiDraw {

namespace {

sf::String decode(const std::string& utf8)
{
    return sf::String::fromUtf8(utf8.begin(), utf8.end());
}

std::string encode(const sf::String& value)
{
    const auto bytes = value.toUtf8();
    return std::string(bytes.begin(), bytes.end());
}

std::string tileLabel(TileModifier modifier)
{
    switch (modifier) {
    case TileModifier::None:     return "Sol";
    case TileModifier::Attack:   return "Bonus attaque";
    case TileModifier::SpAttack: return "Bonus attaque spé.";
    case TileModifier::Defense:  return "Bonus défenses";
    case TileModifier::Heal:     return "Soin";
    case TileModifier::Wall:     return "Mur (infranchissable)";
    case TileModifier::Water:    return "Eau (infranchissable)";
    }
    return "";
}

} // namespace

const sf::Font* uiFont(entt::registry& registry)
{
    const auto* ui = registry.ctx().find<UiResources>();
    return ui && ui->font ? &*ui->font : nullptr;
}

Canvas canvas(entt::registry& registry, sf::RenderTarget& target)
{
    return Canvas{target, uiFont(registry)};
}

void rect(const Canvas& c, sf::Vector2f pos, sf::Vector2f size, sf::Color fill, sf::Color outline, float thickness)
{
    sf::RectangleShape shape(size);
    shape.setPosition(pos);
    shape.setFillColor(fill);
    if (outline != sf::Color::Transparent) {
        shape.setOutlineColor(outline);
        shape.setOutlineThickness(-thickness);
    }
    c.target.draw(shape);
}

void gradientRect(const Canvas& c, sf::FloatRect box, sf::Color left, sf::Color right)
{
    const sf::Vector2f a = box.position;
    const sf::Vector2f b = box.position + box.size;
    sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
    quad[0] = sf::Vertex{a, left};
    quad[1] = sf::Vertex{{a.x, b.y}, left};
    quad[2] = sf::Vertex{{b.x, a.y}, right};
    quad[3] = sf::Vertex{b, right};
    c.target.draw(quad);
}

void corners(const Canvas& c, sf::FloatRect box, sf::Color color)
{
    constexpr float kLength = 14.f;
    constexpr float kThickness = 3.f;
    const sf::Vector2f a = box.position;
    const sf::Vector2f b = box.position + box.size;
    for (const float x : {a.x, b.x - kLength}) {
        for (const float y : {a.y, b.y - kThickness}) {
            rect(c, {x, y}, {kLength, kThickness}, color);
        }
    }
    for (const float x : {a.x, b.x - kThickness}) {
        for (const float y : {a.y, b.y - kLength}) {
            rect(c, {x, y}, {kThickness, kLength}, color);
        }
    }
}

void separator(const Canvas& c, sf::Vector2f pos, float width)
{
    rect(c, pos, {width, 1.f}, kLineColor);
}

void text(const Canvas& c, const std::string& utf8, sf::Vector2f pos, unsigned size, sf::Color color)
{
    if (!c.font) {
        return;
    }
    sf::Text t(*c.font, decode(utf8), size);
    t.setPosition(pos);
    t.setFillColor(color);
    c.target.draw(t);
}

void textRight(const Canvas& c, const std::string& utf8, sf::Vector2f rightTop, unsigned size, sf::Color color)
{
    if (!c.font) {
        return;
    }
    const auto bounds = sf::Text(*c.font, decode(utf8), size).getLocalBounds();
    text(c, utf8, {rightTop.x - bounds.size.x - bounds.position.x, rightTop.y}, size, color);
}

void textCenter(const Canvas& c, const std::string& utf8, sf::FloatRect box, unsigned size, sf::Color color)
{
    if (!c.font) {
        return;
    }
    const auto bounds = sf::Text(*c.font, decode(utf8), size).getLocalBounds();
    text(c, utf8,
         {box.position.x + (box.size.x - bounds.size.x) / 2.f - bounds.position.x,
          box.position.y + (box.size.y - bounds.size.y) / 2.f - bounds.position.y},
         size, color);
}

std::string fitText(const sf::Font* font, const std::string& utf8, unsigned size, float maxWidth)
{
    if (!font) {
        return utf8;
    }
    const auto fits = [&](const sf::String& value) {
        return sf::Text(*font, value, size).getLocalBounds().size.x <= maxWidth;
    };
    sf::String shown = decode(utf8);
    if (fits(shown)) {
        return utf8;
    }
    while (!shown.isEmpty()) {
        shown.erase(shown.getSize() - 1);
        if (!shown.isEmpty() && shown[shown.getSize() - 1] == U' ') {
            continue; // pas d'espace avant les points
        }
        if (fits(shown + "...")) {
            break;
        }
    }
    return encode(shown + "...");
}

void icon(const Canvas& c, const sf::Texture* texture, const std::string& label, sf::Vector2f pos)
{
    if (!texture) {
        textCenter(c, fitText(c.font, label, 13, kIconSize.x), sf::FloatRect(pos, kIconSize), 13);
        return;
    }
    sf::Sprite sprite(*texture);
    sprite.setPosition(pos);
    c.target.draw(sprite);
}

void hpBar(const Canvas& c, sf::Vector2f pos, int hp, int maxHp)
{
    const float ratio = maxHp > 0 ? std::clamp(static_cast<float>(hp) / static_cast<float>(maxHp), 0.f, 1.f) : 0.f;
    const sf::Color color = ratio > 0.5f ? sf::Color(80, 210, 110)
                          : ratio > 0.2f ? sf::Color(240, 200, 60) : sf::Color(235, 70, 70);
    const sf::FloatRect bar({pos.x + 28.f, pos.y + 6.f}, {kHpBarWidth, 8.f});

    text(c, "PV", pos, 14, kDimTextColor);
    rect(c, bar.position, bar.size, sf::Color(50, 55, 70)); // ce qui manque = ce fond vide
    rect(c, bar.position, {bar.size.x * ratio, bar.size.y}, color);
    if (hp <= 0) {
        textCenter(c, "KO", bar, 14, kYellowColor);
    }
    textRight(c, std::to_string(hp) + " / " + std::to_string(maxHp), {pos.x + kHpLineWidth, pos.y}, 14);
}

void tileLine(const Canvas& c, entt::registry& registry, entt::entity tile, sf::Vector2f pos, float width)
{
    if (tile == entt::null || !registry.valid(tile) || !registry.all_of<TileInfo>(tile)) {
        return;
    }
    const auto& info = registry.get<TileInfo>(tile);
    text(c, "Case (" + std::to_string(info.pos.x) + ", " + std::to_string(info.pos.y) + ")", pos, 13, kDimTextColor);
    textRight(c, tileLabel(info.modifier), {pos.x + width, pos.y}, 13, kDimTextColor);
}

} // namespace pe::UiDraw
