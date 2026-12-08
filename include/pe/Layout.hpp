#pragma once

#include <SFML/System/Vector2.hpp>

#include <algorithm>

// Ecran : panneau gauche | carte | panneau droit
namespace pe::Layout {

// Largeur (pixels ecran) de chacun des deux panneaux d'interface.
inline constexpr float kPanelWidth = 300.f;

inline float mapAreaLeft() { return kPanelWidth; }

// Largeur de la zone ou la carte est dessinee (entre les deux panneaux).
inline float mapAreaWidth(sf::Vector2u windowSize)
{
    return std::max(1.f, static_cast<float>(windowSize.x) - 2.f * kPanelWidth);
}

inline float rightPanelLeft(sf::Vector2u windowSize)
{
    return mapAreaLeft() + mapAreaWidth(windowSize);
}

inline bool isOnMapArea(sf::Vector2u windowSize, sf::Vector2i pixel)
{
    const float x = static_cast<float>(pixel.x);
    return x >= mapAreaLeft() && x < rightPanelLeft(windowSize) && pixel.y >= 0 &&
           pixel.y < static_cast<int>(windowSize.y);
}

} // namespace pe::Layout
