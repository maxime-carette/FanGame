#pragma once

#include "pe/components/PortraitComponents.hpp"

#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

#include <filesystem>
#include <optional>
#include <string_view>

namespace pe::PortraitHelper {

// Charge la planche portrait*.png du dossier du pokemon et detecte les expressions dessinees.
// Sans planche : sheet == nullptr, aucune expression.
PokemonPortrait load(entt::registry& registry, const std::filesystem::path& pokemonDir);

bool hasExpression(entt::registry& registry, entt::entity pokemon, Expression expression);

// Change l'expression courante. Expression absente de la planche -> Normal, et renvoie false.
bool setExpression(entt::registry& registry, entt::entity pokemon, Expression expression);

// Pain sous un quart des PV max ; retour a Normal au-dessus (seulement si on etait en Pain).
void updateFromHealth(entt::registry& registry, entt::entity pokemon);

// Ce qu'il faut dessiner pour l'expression courante (nullopt sans planche).
struct Face {
    const sf::Texture* sheet;
    sf::IntRect rect;
};
std::optional<Face> currentFace(entt::registry& registry, entt::entity pokemon);

// Dessine la tete courante, coin haut-gauche en `pos`. mirror = regarder vers la gauche.
void draw(entt::registry& registry, entt::entity pokemon, sf::RenderTarget& target, sf::Vector2f pos, float scale,
          bool mirror);

// Noms utilises dans les JSON (ex. "determined", "teary_eyed").
std::optional<Expression> fromString(std::string_view name);
std::string_view toString(Expression expression);

} // namespace pe::PortraitHelper
