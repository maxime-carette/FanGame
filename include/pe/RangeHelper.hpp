#pragma once

#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

#include <utility>
#include <vector>

namespace pe::RangeHelper {

// Pose les TileRange selon l'etat de l'ActionStateMachine du pokemon :
//   Idle  : bleu = deplacement, rouge = portee de l'attaque equipee depuis ces cases
//   Moved : rouge = portee de l'attaque equipee depuis sa case actuelle
//   End   : rien
void showRanges(entt::registry& registry, entt::entity pokemon);
void clearRanges(entt::registry& registry);

// Survol : pose les TileHoverRange du pokemon, toujours calcules comme en Idle
// (deplacement + portee complete), quel que soit son etat ou son camp. Retient le pokemon dans HoverRange.
void showHoverRanges(entt::registry& registry, entt::entity pokemon);
void clearHoverRanges(entt::registry& registry);              // retire tout, HoverRange::shown = null
entt::entity hoverShown(entt::registry& registry);           // le pokemon affiche (entt::null = aucun)

// A chaque image en combat : affiche la portee du pokemon sous le curseur. Rien pendant un verrou,
// la phase ennemie, ou sur le pokemon selectionne (sa portee est deja affichee).
void updateHover(entt::registry& registry);

// BFS 4 directions limite aux points de mouvement. Inclut la case de depart.
// Murs/eau et ennemis bloquent ; un allie se traverse mais on ne peut pas s'y arreter.
std::vector<entt::entity> reachableTiles(entt::registry& registry, entt::entity pokemon);

// Les memes cases, avec le nombre de cases a parcourir pour y aller (0 pour la case de depart).
std::vector<std::pair<entt::entity, int>> moveCosts(entt::registry& registry, entt::entity pokemon);

// Plus court chemin jusqu'a une case ou il peut s'arreter (memes regles que reachableTiles).
// Cases a traverser dans l'ordre, depart exclu ; vide si la case est inaccessible ou sa propre case.
std::vector<entt::entity> pathTo(entt::registry& registry, entt::entity pokemon, entt::entity tile);

// Plus court chemin pour une choregraphie (cinematique) : sans limite de points de mouvement et
// sans gene des autres pokemon ; murs et eau restent infranchissables. Depart exclu, vide si
// from == to ou si c'est impossible.
std::vector<entt::entity> pathBetween(entt::registry& registry, entt::entity from, entt::entity to);

// Cases a portee de l'attaque `move` depuis une des cases `from` (hors cases `from`).
std::vector<entt::entity> attackTiles(entt::registry& registry, entt::entity pokemon,
                                      const std::vector<entt::entity>& from, entt::entity move);

entt::entity tileAt(entt::registry& registry, sf::Vector2i cell); // entt::null si hors carte
int distance(sf::Vector2i a, sf::Vector2i b);                     // Manhattan

} // namespace pe::RangeHelper
