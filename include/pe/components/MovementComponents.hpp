#pragma once

#include <SFML/System/Vector2.hpp>
#include <entt/entity/entity.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace sf { class Texture; }

namespace pe {

// Sur l'allie selectionne qui peut encore bouger : le chemin vers la case bleue survolee.
// Pose a la selection, retire a la deselection ou au debut d'une marche.
struct PathPreview {
    std::vector<entt::entity> path; // cases a traverser, depart exclu ; vide = rien a montrer
};

// Marche en cours : une action qui dure plusieurs images.
// Pose par ActionStateHelper::moveTo, retire par ActionStateHelper::finishMove.
struct Walking {
    std::vector<entt::entity> path; // cases a traverser, depart exclu
    std::size_t next = 0;           // prochaine case visee
    sf::Vector2f position;          // position dessinee (pixels monde, point au sol)
    float speed = 0.f;              // pixels par seconde
};

// Evenement : la marche vient de finir (le pokemon est deja sur sa case d'arrivee).
// Pose par MovementHelper ; consomme par le type de stage (combat : passage a Moved).
struct WalkFinished {
    entt::entity from = entt::null; // case de depart
};

// Morceaux de la fleche de deplacement (un PNG chacun dans res/ui/arrows/).
// HeadFromX : la fleche arrive de ce cote et pointe a l'oppose. CornerAB : relie les cotes A et B.
enum class ArrowPiece {
    HeadFromTop, HeadFromBottom, HeadFromLeft, HeadFromRight,
    Horizontal, Vertical,
    CornerTopRight, CornerTopLeft, CornerBottomRight, CornerBottomLeft,
    Count
};
inline constexpr std::size_t kArrowPieceCount = static_cast<std::size_t>(ArrowPiece::Count);

// Dans registry.ctx() : la texture de chaque morceau (nullptr si le PNG manque).
struct ArrowSprites {
    std::array<const sf::Texture*, kArrowPieceCount> textures{};
};

} // namespace pe
