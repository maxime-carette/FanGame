#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

namespace pe {

// Le bandeau "Tour 2 - Phase joueur", en haut au milieu, par-dessus la carte.
// Bleu en phase joueur, rouge en phase ennemie.
// Comme les autres classes de l'interface : creee pour l'image en cours, puis jetee.
class StageTitle {
public:
    StageTitle(entt::registry& registry, sf::Vector2u windowSize);
    void draw(sf::RenderTarget& target) const;

private:
    entt::registry& registry_;
    sf::FloatRect box_;
};

} // namespace pe
