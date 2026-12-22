#include "pe/CinematicStage.hpp"

#include "pe/AnimationHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/DialogueHelper.hpp"
#include "pe/FadeHelper.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/PokemonFactory.hpp"
#include "pe/PropHelper.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/ShakeHelper.hpp"
#include "pe/StageCommon.hpp"
#include "pe/components/CinematicComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/PropComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace pe::CinematicStage {

namespace {

using ActorMap = std::unordered_map<std::string, entt::entity>;
// Les decors connus du script (poses par map.json ou par un "prop" plus haut) et leur calque.
using PropIndex = std::unordered_map<std::string, PropLayer>;

Direction parseDirection(const std::string& name)
{
    static const std::unordered_map<std::string, Direction> kDirections{
        {"down", Direction::Down}, {"downRight", Direction::DownRight}, {"right", Direction::Right},
        {"upRight", Direction::UpRight}, {"up", Direction::Up}, {"upLeft", Direction::UpLeft},
        {"left", Direction::Left}, {"downLeft", Direction::DownLeft}};
    const auto it = kDirections.find(name);
    if (it == kDirections.end()) {
        throw std::runtime_error("direction inconnue '" + name + "' (down, up, left, right, downLeft...)");
    }
    return it->second;
}

AnimId parseAnim(const std::string& name)
{
    if (name == "idle") {
        return AnimId::Idle;
    }
    if (name == "walk") {
        return AnimId::Walk;
    }
    if (name == "hop") {
        return AnimId::Hop;
    }
    if (name == "faint") {
        return AnimId::Faint;
    }
    if (name == "knockedOut") {
        return AnimId::KnockedOut;
    }
    if (name == "sleep") {
        return AnimId::Sleep;
    }
    throw std::runtime_error("animation inconnue '" + name + "' (idle, walk, hop, faint, sleep, knockedOut)");
}

PropLayer parseLayer(const std::string& name)
{
    if (name == "map") {
        return PropLayer::Map;
    }
    if (name == "screen") {
        return PropLayer::Screen;
    }
    throw std::runtime_error("calque de decor inconnu '" + name + "' (map, screen)");
}

PropEasing parseEasing(const std::string& name)
{
    if (name == "linear") {
        return PropEasing::Linear;
    }
    if (name == "fall") {
        return PropEasing::Fall;
    }
    throw std::runtime_error("mouvement inconnu '" + name + "' (linear, fall)");
}

// Un point [x, y] : en cases pour un decor de carte (centre de la case), en pixels pour un decor d'ecran.
sf::Vector2f propPoint(entt::registry& registry, PropLayer layer, const nlohmann::json& point)
{
    if (layer == PropLayer::Map) {
        return PropHelper::cellCenter(registry, {point.at(0).get<int>(), point.at(1).get<int>()});
    }
    return {point.at(0).get<float>(), point.at(1).get<float>()};
}

entt::entity actorNamed(const ActorMap& actors, const std::string& id)
{
    const auto it = actors.find(id);
    if (it == actors.end()) {
        throw std::runtime_error("acteur inconnu dans le script : '" + id + "'");
    }
    return it->second;
}

entt::entity actorOf(const ActorMap& actors, const nlohmann::json& j)
{
    return actorNamed(actors, j.at("actor").get<std::string>());
}

ScriptCommand parseCommand(entt::registry& registry, const ActorMap& actors, PropIndex& props, const nlohmann::json& j)
{
    ScriptCommand command;
    command.wait = j.value("wait", true);
    const auto op = j.at("do").get<std::string>();
    if (op == "wait") {
        command.op = ScriptOp::Wait;
        command.seconds = j.at("seconds").get<float>();
    } else if (op == "waitAll") {
        command.op = ScriptOp::WaitAll;
    } else if (op == "walk") {
        command.op = ScriptOp::Walk;
        command.actor = actorOf(actors, j);
        const auto to = j.at("to");
        command.to = {to.at(0).get<int>(), to.at(1).get<int>()};
        // La case d'arrivee doit exister et etre franchissable.
        StageCommon::walkableTile(registry, nlohmann::json{{"x", command.to.x}, {"y", command.to.y}}, "walk");
    } else if (op == "face") {
        command.op = ScriptOp::Face;
        command.actor = actorOf(actors, j);
        command.direction = parseDirection(j.at("direction").get<std::string>());
    } else if (op == "anim") {
        command.op = ScriptOp::Anim;
        command.actor = actorOf(actors, j);
        command.anim = parseAnim(j.at("name").get<std::string>());
    } else if (op == "expression") {
        command.op = ScriptOp::Expression;
        command.actor = actorOf(actors, j);
        const auto name = j.at("name").get<std::string>();
        const auto expression = PortraitHelper::fromString(name);
        if (!expression) {
            throw std::runtime_error("expression inconnue '" + name + "'");
        }
        command.expression = *expression;
    } else if (op == "show" || op == "hide") {
        command.op = op == "show" ? ScriptOp::Show : ScriptOp::Hide;
        command.actor = actorOf(actors, j);
    } else if (op == "fadeIn" || op == "fadeOut") {
        command.op = op == "fadeIn" ? ScriptOp::FadeIn : ScriptOp::FadeOut;
        command.seconds = j.at("seconds").get<float>();
    } else if (op == "shake") {
        command.op = ScriptOp::Shake;
        command.seconds = j.at("seconds").get<float>();
        command.strength = j.value("strength", 6.f);
    } else if (op == "camera") {
        command.op = ScriptOp::Camera;
        command.seconds = j.at("seconds").get<float>();
        command.zoom = j.value("zoom", 0.f);
        const CameraInfo limits;
        if (j.contains("zoom") && (command.zoom < limits.minZoom || command.zoom > limits.maxZoom)) {
            throw std::runtime_error("camera : zoom entre 1 et 4");
        }
        if (j.contains("on") == j.contains("to")) {
            throw std::runtime_error("camera : \"to\": [x, y] ou \"on\": [acteurs], un seul des deux");
        }
        if (j.contains("on")) {
            for (const auto& id : j.at("on")) {
                command.subjects.push_back(actorNamed(actors, id.get<std::string>()));
            }
            if (command.subjects.empty()) {
                throw std::runtime_error("camera : \"on\" est vide");
            }
        } else {
            command.target = propPoint(registry, PropLayer::Map, j.at("to")); // en cases
        }
    } else if (op == "cameraFollow") {
        command.op = ScriptOp::CameraFollow;
        if (j.contains("actor")) {
            command.actor = actorOf(actors, j); // sans "actor" : arrete le suivi
        }
    } else if (op == "prop") {
        command.op = ScriptOp::Prop;
        command.propId = j.at("id").get<std::string>();
        if (props.contains(command.propId)) {
            throw std::runtime_error("decor en double : '" + command.propId + "'");
        }
        command.propName = j.at("prop").get<std::string>();
        PropHelper::definition(registry, command.propName); // le decor doit exister (res/props/<nom>/prop.json)
        command.layer = parseLayer(j.value("layer", std::string("map")));
        command.easing = parseEasing(j.value("easing", std::string("linear")));
        if (j.contains("from")) {
            command.moves = true;
            command.from = propPoint(registry, command.layer, j.at("from"));
            command.target = propPoint(registry, command.layer, j.at("to"));
            command.seconds = j.at("seconds").get<float>();
        } else {
            command.from = propPoint(registry, command.layer, j.at("at"));
            command.target = command.from;
        }
        command.alpha = j.value("alpha", 1.f); // 0 : invisible, pour le faire apparaitre ensuite avec fadeProp
        props.emplace(command.propId, command.layer);
    } else if (op == "fadeProp") {
        command.op = ScriptOp::FadeProp;
        command.propId = j.at("id").get<std::string>();
        if (!props.contains(command.propId)) {
            throw std::runtime_error("fadeProp : decor inconnu '" + command.propId + "' (cree par un \"prop\" plus haut ?)");
        }
        command.alpha = j.at("alpha").get<float>();
        command.seconds = j.at("seconds").get<float>();
    } else if (op == "moveProp" || op == "removeProp") {
        command.op = op == "moveProp" ? ScriptOp::MoveProp : ScriptOp::RemoveProp;
        command.propId = j.at("id").get<std::string>();
        if (!props.contains(command.propId)) {
            throw std::runtime_error(op + " : decor inconnu '" + command.propId + "' (cree par un \"prop\" plus haut ?)");
        }
        if (command.op == ScriptOp::MoveProp) {
            command.layer = props.at(command.propId);
            command.target = propPoint(registry, command.layer, j.at("to"));
            command.seconds = j.at("seconds").get<float>();
            command.easing = parseEasing(j.value("easing", std::string("linear")));
        }
    } else if (op == "say") {
        command.op = ScriptOp::Say;
        command.wait = true; // une replique bloque toujours le script jusqu'a Entree / clic
        if (j.contains("actor")) {
            command.actor = actorOf(actors, j); // sans "actor" : narrateur
        }
        command.text = j.at("text").get<std::string>();
        if (command.text.empty()) {
            throw std::runtime_error("say : texte vide");
        }
        if (j.contains("expression")) {
            const auto name = j.at("expression").get<std::string>();
            const auto expression = PortraitHelper::fromString(name);
            if (!expression) {
                throw std::runtime_error("expression inconnue '" + name + "'");
            }
            command.expression = *expression;
            command.hasExpression = true;
        }
    } else {
        throw std::runtime_error("commande de script inconnue '" + op +
                                 "' (wait, waitAll, walk, face, anim, expression, show, hide, fadeIn, fadeOut, say, "
                                 "shake, prop, moveProp, removeProp, fadeProp, camera, cameraFollow)");
    }
    return command;
}

// Demarre une commande : pose les composants. Renvoie false si elle est deja finie (instantanee).
bool start(entt::registry& registry, const ScriptCommand& command)
{
    switch (command.op) {
    case ScriptOp::Wait:
        return true;
    case ScriptOp::WaitAll:
        return false;
    case ScriptOp::Walk: {
        const entt::entity from = registry.get<PokemonInfo>(command.actor).tile;
        auto path = RangeHelper::pathBetween(registry, from, RangeHelper::tileAt(registry, command.to));
        if (path.empty()) {
            return false; // deja sur place (ou impossible)
        }
        MovementHelper::startWalk(registry, command.actor, std::move(path));
        return true;
    }
    case ScriptOp::Face:
        registry.get<Animator>(command.actor).facing = command.direction;
        return false;
    case ScriptOp::Anim: {
        AnimationHelper::play(registry, command.actor, command.anim);
        const auto* clip = AnimationHelper::currentClip(registry, command.actor);
        return clip && !clip->loop; // une animation qui boucle ne "finit" pas : instantanee pour le script
    }
    case ScriptOp::Expression:
        PortraitHelper::setExpression(registry, command.actor, command.expression);
        return false;
    case ScriptOp::Show:
        registry.remove<Hidden>(command.actor);
        return false;
    case ScriptOp::Hide:
        registry.emplace_or_replace<Hidden>(command.actor);
        return false;
    case ScriptOp::FadeIn:
        FadeHelper::start(registry, 1.f, 0.f, command.seconds);
        return FadeHelper::isFading(registry);
    case ScriptOp::FadeOut:
        FadeHelper::start(registry, 0.f, 1.f, command.seconds);
        return FadeHelper::isFading(registry);
    case ScriptOp::Shake:
        ShakeHelper::start(registry, command.seconds, command.strength);
        return ShakeHelper::isShaking(registry);
    case ScriptOp::Camera:
        CameraHelper::stopFollow(registry); // sinon la camera repartirait vers le pokemon suivi
        if (command.subjects.empty()) {
            CameraHelper::moveTo(registry, command.target, command.zoom, command.seconds);
        } else {
            CameraHelper::frame(registry, command.subjects, command.zoom, command.seconds);
        }
        return true;
    case ScriptOp::CameraFollow:
        if (command.actor == entt::null) {
            CameraHelper::stopFollow(registry);
        } else {
            CameraHelper::follow(registry, command.actor);
        }
        return false;
    case ScriptOp::Prop: {
        const auto prop = PropHelper::spawn(registry, command.propName, command.from, command.layer, command.propId);
        PropHelper::fadeTo(registry, prop, command.alpha, 0.f);
        if (command.moves) {
            PropHelper::moveTo(registry, prop, command.target, command.seconds, command.easing);
        }
        return PropHelper::isMoving(registry, prop);
    }
    case ScriptOp::MoveProp: {
        const auto prop = PropHelper::find(registry, command.propId);
        PropHelper::moveTo(registry, prop, command.target, command.seconds, command.easing);
        return PropHelper::isMoving(registry, prop);
    }
    case ScriptOp::RemoveProp:
        PropHelper::remove(registry, PropHelper::find(registry, command.propId));
        return false;
    case ScriptOp::FadeProp: {
        const auto prop = PropHelper::find(registry, command.propId);
        PropHelper::fadeTo(registry, prop, command.alpha, command.seconds);
        return PropHelper::isFading(registry, prop);
    }
    case ScriptOp::Say:
        DialogueHelper::open(registry, command.actor, command.text,
                             command.hasExpression ? std::optional<Expression>(command.expression) : std::nullopt);
        return true;
    }
    return false;
}

// Une commande demarree est-elle finie ? On regarde les composants qu'elle a poses.
bool isDone(entt::registry& registry, const RunningCommand& running)
{
    const auto& command = running.command;
    switch (command.op) {
    case ScriptOp::Wait:
        return running.elapsed >= command.seconds;
    case ScriptOp::Walk:
        return !registry.all_of<Walking>(command.actor);
    case ScriptOp::Anim: {
        const auto& animator = registry.get<Animator>(command.actor);
        return animator.current != command.anim || animator.finished; // Hop revient tout seul a Idle
    }
    case ScriptOp::FadeIn:
    case ScriptOp::FadeOut:
        return !FadeHelper::isFading(registry);
    case ScriptOp::Shake:
        return !ShakeHelper::isShaking(registry);
    case ScriptOp::Camera:
        return !CameraHelper::isMoving(registry);
    case ScriptOp::Prop:
    case ScriptOp::MoveProp:
        return !PropHelper::isMoving(registry, PropHelper::find(registry, command.propId));
    case ScriptOp::FadeProp:
        return !PropHelper::isFading(registry, PropHelper::find(registry, command.propId));
    case ScriptOp::Say:
        return !DialogueHelper::isOpen(registry); // fermee par Entree / clic (DialogueHelper::confirm)
    default:
        return true;
    }
}

} // namespace

void load(entt::registry& registry, const std::vector<entt::entity>& roster, const nlohmann::json& json)
{
    // Acteurs : un membre du roster ("roster": n Pokedex) ou un figurant ("pokemonId" + "level").
    ActorMap actors;
    for (const auto& a : json.value("actors", nlohmann::json::array())) {
        const auto id = a.at("id").get<std::string>();
        if (actors.contains(id)) {
            throw std::runtime_error("acteur en double : '" + id + "'");
        }
        entt::entity pokemon = entt::null;
        if (a.contains("roster")) {
            const int dex = a.at("roster").get<int>();
            for (const auto member : roster) {
                if (registry.get<PokemonInfo>(member).id == dex) {
                    pokemon = member;
                }
            }
            if (pokemon == entt::null) {
                throw std::runtime_error("acteur '" + id + "' : pas de pokemon " + std::to_string(dex) + " dans le roster");
            }
        } else {
            pokemon = PokemonFactory::createPokemon(registry, a.at("pokemonId").get<int>(), a.value("level", 1));
            PokemonFactory::markStageEntity(registry, pokemon);
        }
        StageCommon::placePokemon(registry, pokemon, StageCommon::walkableTile(registry, a, "acteur " + id),
                                  "acteur " + id);
        registry.emplace_or_replace<ScriptActor>(pokemon, id);
        if (a.contains("facing")) {
            registry.get<Animator>(pokemon).facing = parseDirection(a.at("facing").get<std::string>());
        }
        if (a.value("hidden", false)) {
            registry.emplace_or_replace<Hidden>(pokemon);
        }
        actors.emplace(id, pokemon);
    }

    // Les decors deja poses par map.json ("props") peuvent etre deplaces ou retires par le script.
    PropIndex props;
    for (auto [entity, name, prop] : registry.view<PropName, Prop>().each()) {
        if (!name.id.empty()) {
            props.emplace(name.id, prop.layer);
        }
    }

    // Script : la file, dans l'ordre du JSON.
    CinematicScript script;
    for (const auto& j : json.at("script")) {
        script.pending.push_back(parseCommand(registry, actors, props, j));
    }
    registry.ctx().insert_or_assign(std::move(script));
}

void update(entt::registry& registry, float dt)
{
    // Pas de machine a etats en cinematique : une marche finie ne declenche rien de plus.
    registry.clear<WalkFinished>();

    auto& script = registry.ctx().get<CinematicScript>();

    // 1. Nettoyer : retirer les commandes finies.
    for (auto& running : script.running) {
        running.elapsed += dt;
    }
    std::erase_if(script.running, [&](const RunningCommand& r) { return isDone(registry, r); });

    // 2. Avancer : demarrer les suivantes tant qu'aucune commande bloquante n'est en cours.
    while (!script.pending.empty()) {
        const bool blocked = std::any_of(script.running.begin(), script.running.end(),
                                         [](const RunningCommand& r) { return r.command.wait; });
        if (blocked) {
            break;
        }
        if (script.pending.front().op == ScriptOp::WaitAll) {
            if (!script.running.empty()) {
                break; // attendre que tout ce qui tourne soit fini
            }
            script.pending.pop_front();
            continue;
        }
        const ScriptCommand command = script.pending.front();
        script.pending.pop_front();
        if (start(registry, command)) {
            script.running.push_back({command, 0.f});
        }
    }

    // 3. Finir : plus rien a lancer ni en cours -> fin du stage.
    if (script.pending.empty() && script.running.empty()) {
        registry.ctx().get<StageState>().running = false;
    }
}

void unload(entt::registry& registry)
{
    // Les expressions donnees par le script ne valent que pour la scene : retour a Normal
    // (ou Pain si le pokemon a peu de PV) pour le stage suivant.
    for (auto actor : registry.view<ScriptActor, PokemonPortrait>()) {
        PortraitHelper::setExpression(registry, actor, Expression::Normal);
        PortraitHelper::updateFromHealth(registry, actor);
    }
    registry.clear<ScriptActor, Hidden>();
    registry.ctx().insert_or_assign(CinematicScript{});
}

} // namespace pe::CinematicStage
