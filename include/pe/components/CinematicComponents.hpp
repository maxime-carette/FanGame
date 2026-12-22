#pragma once

#include "pe/components/AnimationComponents.hpp"
#include "pe/components/PortraitComponents.hpp"
#include "pe/components/PropComponents.hpp"

#include <SFML/System/Vector2.hpp>
#include <entt/entity/entity.hpp>

#include <deque>
#include <string>
#include <vector>

namespace pe {

// Sur chaque pokemon qui joue dans la cinematique : son nom dans le script.
struct ScriptActor {
    std::string id;
};

// Pas dessine (montre / cache par le script).
struct Hidden {};

// Une commande du script, lue dans map.json.
enum class ScriptOp { Wait, WaitAll, Walk, Face, Anim, Expression, Show, Hide, FadeIn, FadeOut, Say, Shake, Prop, MoveProp, RemoveProp, FadeProp, Camera, CameraFollow };

struct ScriptCommand {
    ScriptOp op = ScriptOp::Wait;
    entt::entity actor = entt::null;        // resolu au chargement depuis "actor"
    sf::Vector2i to;                        // walk : case d'arrivee
    float seconds = 0.f;                    // wait, fadeIn, fadeOut
    AnimId anim = AnimId::Idle;             // anim
    Expression expression = Expression::Normal;
    Direction direction = Direction::Down;  // face
    std::string text;                       // say : la replique (UTF-8)
    bool hasExpression = false;             // say : changer l'expression du speaker ?
    float strength = 0.f;                   // shake : amplitude (pixels d'ecran)
    std::string propName;                   // prop : le decor (res/props/<propName>)
    std::string propId;                     // prop, moveProp, removeProp : son nom dans le script
    PropLayer layer = PropLayer::Map;       // prop : carte (en cases) ou ecran (en pixels de la zone de carte)
    sf::Vector2f from;                      // prop : position d'apparition (pixels du calque)
    sf::Vector2f target;                    // prop, moveProp : position d'arrivee (pixels du calque)
    bool moves = false;                     // prop : apparait puis se deplace de from a target
    PropEasing easing = PropEasing::Linear; // prop, moveProp
    std::vector<entt::entity> subjects;     // camera : qui cadrer (vide : aller au point target)
    float zoom = 0.f;                       // camera : 0 = garder le zoom actuel
    float alpha = 1.f;                      // prop : opacite de depart ; fadeProp : opacite d'arrivee
    bool wait = true;                       // le script attend la fin de cette commande
};

// Une commande demarree, pas encore finie.
struct RunningCommand {
    ScriptCommand command;
    float elapsed = 0.f;
};

// Dans registry.ctx() pendant une cinematique : la file et les commandes en cours.
struct CinematicScript {
    std::deque<ScriptCommand> pending;      // la file, dans l'ordre du JSON
    std::vector<RunningCommand> running;    // demarrees, pas encore finies
};

} // namespace pe
