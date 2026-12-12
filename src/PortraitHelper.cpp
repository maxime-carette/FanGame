#include "pe/PortraitHelper.hpp"

#include "pe/Resources.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Sprite.hpp>

namespace pe::PortraitHelper {

namespace {

constexpr int kFaceSize = 40;   // une expression = 40x40 px
constexpr int kColumns = 5;

constexpr std::array<std::string_view, kExpressionCount> kNames{
    "normal", "happy", "pain", "angry", "worried",
    "sad", "crying", "shouting", "teary_eyed", "determined",
    "joyous", "inspired", "surprised", "dizzy", "special0",
    "special1", "sigh", "stunned", "special2", "special3"};

std::size_t indexOf(Expression expression)
{
    return static_cast<std::size_t>(expression);
}

// Premier fichier portrait*.png du dossier (portrait.png ou portrait-0390.png).
std::optional<std::filesystem::path> findSheet(const std::filesystem::path& pokemonDir)
{
    std::error_code ec;
    if (!std::filesystem::is_directory(pokemonDir, ec)) {
        return std::nullopt;
    }
    for (const auto& entry : std::filesystem::directory_iterator(pokemonDir, ec)) {
        const auto name = entry.path().filename().string();
        if (name.rfind("portrait", 0) == 0 && entry.path().extension() == ".png") {
            return entry.path();
        }
    }
    return std::nullopt;
}

bool cellHasPixels(const sf::Image& image, const sf::IntRect& cell)
{
    for (int y = cell.position.y; y < cell.position.y + cell.size.y; ++y) {
        for (int x = cell.position.x; x < cell.position.x + cell.size.x; ++x) {
            if (image.getPixel({static_cast<unsigned>(x), static_cast<unsigned>(y)}).a > 0) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

PokemonPortrait load(entt::registry& registry, const std::filesystem::path& pokemonDir)
{
    PokemonPortrait portrait;
    const auto path = findSheet(pokemonDir);
    if (!path) {
        return portrait;
    }

    sf::Image image;
    if (!image.loadFromFile(*path)) {
        return portrait;
    }
    portrait.sheet = Resources::loadTexture(registry, *path);
    if (!portrait.sheet) {
        return portrait;
    }

    // Lignes 0-3 seulement (regard vers la droite). Une case transparente = expression non dessinee.
    const sf::Vector2u size = image.getSize();
    for (std::size_t i = 0; i < kExpressionCount; ++i) {
        const sf::IntRect cell({static_cast<int>(i % kColumns) * kFaceSize, static_cast<int>(i / kColumns) * kFaceSize},
                               {kFaceSize, kFaceSize});
        if (cell.position.x + kFaceSize > static_cast<int>(size.x) || cell.position.y + kFaceSize > static_cast<int>(size.y)) {
            continue;
        }
        if (cellHasPixels(image, cell)) {
            portrait.faces[i] = cell;
        }
    }
    return portrait;
}

bool hasExpression(entt::registry& registry, entt::entity pokemon, Expression expression)
{
    const auto* portrait = registry.try_get<PokemonPortrait>(pokemon);
    return portrait && expression != Expression::Count && portrait->faces[indexOf(expression)].has_value();
}

bool setExpression(entt::registry& registry, entt::entity pokemon, Expression expression)
{
    auto* portrait = registry.try_get<PokemonPortrait>(pokemon);
    if (!portrait) {
        return false;
    }
    if (hasExpression(registry, pokemon, expression)) {
        portrait->current = expression;
        return true;
    }
    portrait->current = Expression::Normal; // expression non dessinee : tete neutre
    return false;
}

void updateFromHealth(entt::registry& registry, entt::entity pokemon)
{
    const auto* stats = registry.try_get<PokemonStats>(pokemon);
    const auto* portrait = registry.try_get<PokemonPortrait>(pokemon);
    if (!stats || !portrait) {
        return;
    }
    if (stats->hp * 4 < stats->maxHp) {
        setExpression(registry, pokemon, Expression::Pain);
    } else if (portrait->current == Expression::Pain) {
        setExpression(registry, pokemon, Expression::Normal);
    }
}

std::optional<Face> currentFace(entt::registry& registry, entt::entity pokemon)
{
    const auto* portrait = registry.try_get<PokemonPortrait>(pokemon);
    if (!portrait || !portrait->sheet) {
        return std::nullopt;
    }
    const auto& face = portrait->faces[indexOf(portrait->current)];
    const auto& fallback = portrait->faces[indexOf(Expression::Normal)];
    if (face) {
        return Face{portrait->sheet, *face};
    }
    if (fallback) {
        return Face{portrait->sheet, *fallback};
    }
    return std::nullopt;
}

void draw(entt::registry& registry, entt::entity pokemon, sf::RenderTarget& target, sf::Vector2f pos, float scale,
          bool mirror)
{
    const auto face = currentFace(registry, pokemon);
    if (!face) {
        return;
    }
    sf::Sprite sprite(*face->sheet, face->rect);
    if (mirror) {
        // Miroir horizontal : on retourne autour du bord droit de l'image.
        sprite.setOrigin({static_cast<float>(face->rect.size.x), 0.f});
        sprite.setScale({-scale, scale});
    } else {
        sprite.setScale({scale, scale});
    }
    sprite.setPosition(pos);
    target.draw(sprite);
}

std::optional<Expression> fromString(std::string_view name)
{
    for (std::size_t i = 0; i < kExpressionCount; ++i) {
        if (kNames[i] == name) {
            return static_cast<Expression>(i);
        }
    }
    return std::nullopt;
}

std::string_view toString(Expression expression)
{
    return expression == Expression::Count ? std::string_view{} : kNames[indexOf(expression)];
}

} // namespace pe::PortraitHelper
