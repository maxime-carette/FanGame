#pragma once

#include "pe/components/CameraComponents.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>
#include <entt/entity/registry.hpp>

#include <vector>

namespace pe::CameraHelper {

entt::entity createCamera(entt::registry& registry);   // centree sur la carte, tag StageEntity
entt::entity camera(entt::registry& registry);         // entt::null sans stage

// --- A chaque image ---

// Commun a tous les stages : avance le plan en cours (CameraPath), suit CameraFollow,
// ou applique le deplacement demande par le joueur (pan) ; puis borne a la carte.
void update(entt::registry& registry, sf::Vector2u windowSize, float dt);

// Combat : defilement quand le curseur du jeu reste pres d'un bord de la zone de carte.
// Pas sur un bouton de l'interface, ni quand le joueur n'a pas la main.
void scrollAtEdges(entt::registry& registry, sf::Vector2u windowSize, float dt);

// delta > 0 : zoom avant (evenement Zoom).
void zoomAt(entt::registry& registry, float delta);

// Le joueur deplace la camera (evenement Pan, pixels d'ecran). Applique au prochain update.
// Meme nul, il suspend le defilement par les bords : le joueur tient deja la camera.
void pan(entt::registry& registry, sf::Vector2f offset);

// --- Mouvements automatiques ---
// Chaque fonction ajoute un plan a la file ; ils s'enchainent. Joueur et IA attendent la fin (InputLock).
// zoom = 0 : garder le zoom actuel. seconds = 0 : tout de suite (a la prochaine image).

void moveTo(entt::registry& registry, sf::Vector2f point, float zoom, float seconds);
// Cadre un ou plusieurs pokemon ; dezoome seulement s'ils ne tiennent pas dans la zone utile.
void frame(entt::registry& registry, const std::vector<entt::entity>& pokemons, float zoom, float seconds,
           float hold = 0.f);
// Deplacement minimal pour rendre cette zone visible ; ne fait rien si elle l'est deja.
void ensureVisible(entt::registry& registry, sf::Vector2u windowSize, sf::FloatRect area, float seconds);

bool isMoving(entt::registry& registry);
void skip(entt::registry& registry, sf::Vector2u windowSize); // tout de suite a l'arrivee du dernier plan

// Sans plan ni attente : decale la vue de ce qui depasse (a appeler a chaque image pour suivre une marche).
void keepInside(entt::registry& registry, sf::Vector2u windowSize, sf::FloatRect area);

// Garde ce pokemon au centre jusqu'a stopFollow (cinematiques).
void follow(entt::registry& registry, entt::entity pokemon);
void stopFollow(entt::registry& registry);

// --- Zones de la carte (pixels de carte) ---

sf::FloatRect tileArea(entt::registry& registry, entt::entity tile, int margin = 0); // coupee aux bords de la carte
sf::FloatRect pokemonArea(entt::registry& registry, entt::entity pokemon);           // suit sa marche
sf::FloatRect join(sf::FloatRect a, sf::FloatRect b);
sf::FloatRect areaOf(entt::registry& registry, const std::vector<entt::entity>& pokemons);
bool isVisible(entt::registry& registry, sf::Vector2u windowSize, sf::FloatRect area); // toute dans la zone utile

// --- Vue ---

// La zone de l'ecran ou montrer l'action : en combat, la carte sans le bandeau ni la prevision.
sf::FloatRect usableArea(entt::registry& registry, sf::Vector2u windowSize);

// La vue de la carte pour une fenetre de cette taille (vue par defaut s'il n'y a pas de camera).
sf::View view(entt::registry& registry, sf::Vector2u windowSize);
sf::View view(entt::registry& registry, const sf::RenderTarget& target);

// Pixel de la fenetre <-> point du monde (pixels de carte), sans avoir besoin d'une fenetre.
sf::Vector2f pixelToWorld(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel);
sf::Vector2i worldToPixel(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2f world);

} // namespace pe::CameraHelper
