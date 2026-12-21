#pragma once

#include "pe/ui/InterfaceHit.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

#include <optional>

namespace pe {

// La prevision du combat, en bas de la carte. Une ligne par action, notre cote a gauche :
//   notre attaque                 | la barre de PV de l'ennemi apres
//   ----------------------------------------------------------------
//   notre barre de PV apres       | sa riposte
//                       [ Attaquer ]
// locked : l'ennemi est cible -> bouton Attaquer. Sinon il est seulement survole -> les deux lignes.
// Creee pour l'image en cours, puis jetee.
class PrevisionInfo {
public:
    PrevisionInfo(entt::registry& registry, sf::Vector2u windowSize, entt::entity attacker, entt::entity defender,
                  bool locked);

    void draw(sf::RenderTarget& target) const;

    // Cible : le bouton, ou Panel a cote (le clic ne traverse pas vers la carte).
    // Survol : rien, le clic doit pouvoir cibler un ennemi place dessous.
    Interface::Hit hitTest(sf::Vector2f point) const;

    sf::FloatRect box() const { return box_; }
    std::optional<sf::FloatRect> attackButton() const;

private:
    entt::registry& registry_;
    entt::entity attacker_;
    entt::entity defender_;
    bool locked_;
    sf::FloatRect box_;
};

} // namespace pe
