#pragma once

#include "pe/ui/InterfaceHit.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

#include <optional>

namespace pe {

namespace UiDraw { struct Canvas; }

// La fiche d'UN pokemon : portrait, PV, stats, attaques.
// Allie (Playable) : a gauche, en bleu, avec les boutons. Ennemi : a droite, en rouge, portrait en miroir.
// Au plus deux a l'ecran. Creee pour l'image en cours, puis jetee : elle lit tout dans le registre.
class PokemonCombatInfo {
public:
    PokemonCombatInfo(entt::registry& registry, sf::Vector2u windowSize, entt::entity pokemon);

    void draw(sf::RenderTarget& target) const;

    // Attaques et boutons : seulement ceux de l'allie selectionne.
    Interface::Hit hitTest(sf::Vector2f point) const;

    entt::entity pokemon() const { return pokemon_; }
    sf::FloatRect box() const { return box_; }
    sf::FloatRect moveSlotRect(int index) const;
    std::optional<sf::FloatRect> passButton() const;   // allie selectionne qui n'a pas fini
    std::optional<sf::FloatRect> cancelButton() const; // ... et qui s'est deplace

private:
    float left() const;
    float buttonsTop() const;
    void drawIdentity(const UiDraw::Canvas& c) const;
    void drawStats(const UiDraw::Canvas& c) const;
    void drawMoves(const UiDraw::Canvas& c) const;
    void drawButtons(const UiDraw::Canvas& c) const;
    void drawDebug(const UiDraw::Canvas& c) const;

    entt::registry& registry_;
    entt::entity pokemon_;
    bool ally_;
    bool selected_;
    sf::FloatRect box_;
};

} // namespace pe
