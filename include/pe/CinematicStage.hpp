#pragma once

#include <entt/entity/registry.hpp>
#include <nlohmann/json.hpp>

#include <vector>

// Ce qui est propre a un stage cinematique : les acteurs et la file du script.
// Le script ne fait rien bouger lui-meme : chaque commande pose les memes composants que le
// combat (Walking, Animator, ScreenFade...) et ce sont les systemes communs de la boucle qui
// les font avancer. Le script regarde ensuite si c'est fini.
namespace pe::CinematicStage {

// "actors" (membres du roster ou figurants) et "script" (la file de commandes).
void load(entt::registry& registry, const std::vector<entt::entity>& roster, const nlohmann::json& json);

// Fait avancer la file ; quand tout est joue, la boucle du stage s'arrete.
void update(entt::registry& registry, float dt);

// Retire ScriptActor / Hidden et vide le script.
void unload(entt::registry& registry);

} // namespace pe::CinematicStage
