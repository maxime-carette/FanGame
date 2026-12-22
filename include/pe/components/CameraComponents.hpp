#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>
#include <entt/entity/entity.hpp>

#include <deque>
#include <optional>

namespace pe {

struct CameraInfo {
    sf::Vector2f center;          // point du monde (pixels de carte) au milieu de la zone utile
    float zoom = 2.f;             // 2 = une tuile de 24 px fait 48 px a l'ecran
    float minZoom = 1.f;
    float maxZoom = 4.f;
    sf::Vector2f pan;             // demande du joueur (Pan), en pixels d'ecran ; appliquee par CameraHelper::update
    float edgeTime = 0.f;         // depuis combien de temps le curseur est dans la bande du bord
};

// Une position de camera, a retrouver plus tard.
struct CameraView {
    sf::Vector2f center;
    float zoom = 0.f;
};

// Comment montrer une zone.
enum class CameraFit {
    Center, // au milieu de la zone utile
    Minimal // le plus petit deplacement qui la rend visible
};

// Un mouvement de camera : ou aller, en combien de temps.
struct CameraShot {
    sf::FloatRect area;                // zone de la carte a montrer (taille nulle : un point)
    CameraFit fit = CameraFit::Center;
    float zoom = 0.f;                  // 0 = garder le zoom ; reduit si la zone ne tient pas
    float seconds = 0.f;               // 0 = tout de suite
    float hold = 0.f;                  // pause a l'arrivee
};

// Sur la camera tant qu'elle bouge toute seule : la file des plans, joues l'un apres l'autre.
// La camera porte aussi un InputLock pendant ce temps. Pose et retire par CameraHelper.
struct CameraPath {
    std::deque<CameraShot> shots;
    bool started = false;              // depart et arrivee du premier plan calcules ?
    float elapsed = 0.f;
    sf::Vector2f fromCenter;
    sf::Vector2f toCenter;
    float fromZoom = 0.f;
    float toZoom = 0.f;
};

// Sur la camera : garder ce pokemon au centre (cinematiques).
struct CameraFollow {
    entt::entity subject = entt::null;
};

// Sur la camera d'un combat (CombatCamera).
struct CombatCameraState {
    entt::entity target = entt::null;  // derniere cible montree : on ne bouge que si elle change
    bool cursorFollows = false;        // le curseur reste sur la cible pendant le mouvement
    std::optional<CameraView> playerView;   // la vue du joueur, notee au debut de la phase ennemie
};

} // namespace pe
