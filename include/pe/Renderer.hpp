#pragma once

#include <SFML/Graphics/RenderTarget.hpp>
#include "pe/components/StageComponents.hpp"

#include <entt/entity/registry.hpp>

#include <vector>

namespace pe::Renderer {

void drawBackground(entt::registry& registry, sf::RenderTarget& target);   // fond (ou repli colore)
void drawBonusMarkers(entt::registry& registry, sf::RenderTarget& target); // cases bonus
void drawTileRanges(entt::registry& registry, sf::RenderTarget& target);   // bleu / rouge (survol transparent, puis selection)
void drawPathPreview(entt::registry& registry, sf::RenderTarget& target);  // fleche du chemin (PathPreview)
void drawTileFrames(entt::registry& registry, sf::RenderTarget& target);   // cadres : case survolee, selection, cible
// Un pokemon : position, image de son Animator, ombre de camp, grise s il a joue.
void drawPokemon(entt::registry& registry, entt::entity pokemon, sf::RenderTarget& target);
// Les pokemon et les decors de carte (PropLayer::Map), ensemble, tries du haut vers le bas :
// un pokemon plus bas qu'un decor passe devant lui. mapDrawOrder donne cet ordre (teste sans dessiner).
std::vector<entt::entity> mapDrawOrder(entt::registry& registry);
void drawMapObjects(entt::registry& registry, sf::RenderTarget& target);
// Calque d'interface de combat (bandeau, fiches, prevision), en coordonnees ecran. Defini dans Interface.cpp.
void renderInterface(entt::registry& registry, sf::RenderTarget& target);

// Ecran de fin de combat par-dessus le stage : titre Victoire / Defaite et bouton. Dans Interface.cpp.
void drawStageResult(entt::registry& registry, sf::RenderTarget& target, Outcome outcome, bool hover);

// La replique ouverte (portrait, nom, texte qui defile), en bas entre les panneaux. Dans Interface.cpp.
void drawDialogue(entt::registry& registry, sf::RenderTarget& target);

void drawDebugOverlay(entt::registry& registry, sf::RenderTarget& target); // ToggleDebug (F1)

// Le curseur du jeu (une fleche), en coordonnees ecran, par-dessus tout. Deplace par CursorMove.
void drawCursor(entt::registry& registry, sf::RenderTarget& target);

} // namespace pe::Renderer
