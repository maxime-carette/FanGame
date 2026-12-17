#pragma once

#include "pe/InputEvent.hpp"
#include "pe/InputManager.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/RenderWindow.hpp>
#include <entt/entity/registry.hpp>

#include <filesystem>
#include <vector>

namespace pe {

// Fenetre + donnees du jeu.
void initLibraries(entt::registry& registry, sf::RenderWindow& window);

// Partie sans fenetre (utilisee par initLibraries et par les tests) : base de donnees, ctx.
void initData(entt::registry& registry);

// Cree les pokemon de depart lus dans `starters` (jamais detruits).
// Par defaut res/data/new_game.json ; les tests utilisent res/data/test_new_game.json.
std::vector<entt::entity> createNewGame(entt::registry& registry,
                                        const std::filesystem::path& starters = "res/data/new_game.json");

// Lit res/stage/XX/map.json. Commun : carte, cases, camera, instantane du roster ;
// puis selon "type" : CombatStage::load ou CinematicStage::load.
void loadStage(entt::registry& registry, const std::vector<entt::entity>& roster,
               const std::filesystem::path& mapJson);

// Boucle du stage : input.collect / evenements / update / render (commun + partie du type de stage).
// S'arrete quand StageState::running passe a false (condition de fin, script termine, Quit).
void stageLoop(entt::registry& registry, sf::RenderWindow& window, InputManager& input);

// Reagit a un evenement de jeu. Commun : Quit, ToggleDebug, CursorMove, Accept sur une replique ouverte ;
// le reste va a la partie du type de stage (CombatStage::handleEvent).
void handleInputEvent(entt::registry& registry, sf::Vector2u windowSize, const InputEvent& event);

// Commun : detruit tout ce qui a StageEntity, roster hors carte et en Idle ; puis partie du type.
void unloadStage(entt::registry& registry);

// Ce que le joueur choisit apres un stage.
enum class StageChoice { Continue, Retry, Quit };

// Ecran de fin d'un combat (Victoire / Defaite) : attend Accept sur Continuer ou Recommencer.
StageChoice showStageResult(entt::registry& registry, sf::RenderWindow& window, InputManager& input);

// loadStage + stageLoop (+ ecran de fin pour un combat) + unloadStage.
// Retry : le roster est deja restaure, il suffit de relancer le meme stage.
StageChoice runStage(entt::registry& registry, sf::RenderWindow& window, InputManager& input,
                     const std::vector<entt::entity>& roster,
                     const std::filesystem::path& mapJson);

// Copie du roster (PV, PP, attaque equipee, expression), prise a chaque loadStage.
void takeRosterSnapshot(entt::registry& registry);
void restoreRosterSnapshot(entt::registry& registry);

} // namespace pe
