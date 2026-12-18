#pragma once

#include "pe/components/AiComponents.hpp"

#include <string>

// Les archetypes : des jeux de poids prets a l'emploi, choisis par ennemi dans map.json ("archetype").
// Changer le comportement d'un ennemi = changer des nombres, pas de code.
namespace pe::AiArchetypes {

// Prudent : tape a distance, evite la riposte et les cases exposees, avance peu.
AiWeights guard();

// Fonce sur l'adversaire, frappe des qu'il peut, cherche la case bonus, ignore le danger.
AiWeights brute();

// Ne prend pas de risque (riposte, danger tres couteux), mais acheve volontiers.
AiWeights coward();

// "guard" -> guard()... Nom inconnu : exception avec la liste des noms connus.
AiWeights byName(const std::string& name);

} // namespace pe::AiArchetypes
