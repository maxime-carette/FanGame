#pragma once

#include <SFML/Graphics/Rect.hpp>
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


inline sf::FloatRect mapArea(sf::Vector2u windowSize)
{
    return {{mapAreaLeft(), 0.f}, {mapAreaWidth(windowSize), static_cast<float>(windowSize.y)}};
}

// --- Interface posee sur la carte ---
inline constexpr float kMapUiMargin = 8.f;        // espace au-dessus et au-dessous de chaque panneau
inline constexpr float kTitleHeight = 34.f;       // bandeau du tour, en haut
inline constexpr float kPrevisionHeight = 98.f;   // prevision avec le bouton Attaquer, en bas

// La carte sans le bandeau ni la prevision : la ou la camera montre l'action.
inline sf::FloatRect usableArea(sf::Vector2u windowSize)
{
    const float top = kTitleHeight + 2.f * kMapUiMargin;
    const float bottom = kPrevisionHeight + 2.f * kMapUiMargin;
    sf::FloatRect area = mapArea(windowSize);
    area.position.y += top;
    area.size.y = std::max(1.f, area.size.y - top - bottom);
    return area;
}

} // namespace pe::Layout
