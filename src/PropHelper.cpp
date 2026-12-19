#include "pe/PropHelper.hpp"

#include "pe/Layout.hpp"
#include "pe/Resources.hpp"
#include "pe/StageCommon.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <SFML/Graphics/View.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <stdexcept>

namespace pe::PropHelper {

namespace {

std::unique_ptr<PropDef> loadDefinition(entt::registry& registry, const std::string& name)
{
    const auto dir = std::filesystem::path("res") / "props" / name;
    if (!std::filesystem::exists(dir / "prop.json")) {
        throw std::runtime_error("decor inconnu '" + name + "' (pas de " + (dir / "prop.json").generic_string() + ")");
    }
    const auto json = StageCommon::readJson(dir / "prop.json");
    auto def = std::make_unique<PropDef>();
    def->name = name;
    def->sheet = Resources::loadTexture(registry, dir / json.at("image").get<std::string>());
    if (!def->sheet) {
        throw std::runtime_error("decor '" + name + "' : image illisible");
    }
    const sf::Vector2u sheetSize = def->sheet->getSize();
    if (json.contains("frameSize")) {
        def->frameSize = {json.at("frameSize").at(0).get<int>(), json.at("frameSize").at(1).get<int>()};
    } else {
        def->frameSize = sf::Vector2i(sheetSize); // une seule image : toute la planche
    }
    if (def->frameSize.x <= 0 || def->frameSize.y <= 0) {
        throw std::runtime_error("decor '" + name + "' : frameSize invalide");
    }
    for (const auto& d : json.value("durations", nlohmann::json::array())) {
        def->durations.push_back(d.get<float>());
    }
    def->loop = json.value("loop", true);
    if (json.contains("origin")) {
        def->origin = {json.at("origin").at(0).get<float>(), json.at("origin").at(1).get<float>()};
    } else {
        def->origin = {def->frameSize.x / 2.f, def->frameSize.y / 2.f}; // le centre de l'image
    }
    def->scale = json.value("scale", 1.f);
    return def;
}

float eased(PropEasing easing, float t)
{
    switch (easing) {
    case PropEasing::Fall:
        return t * t; // part doucement, accelere
    case PropEasing::Linear:
        break;
    }
    return t;
}

} // namespace

const PropDef& definition(entt::registry& registry, const std::string& name)
{
    auto& library = registry.ctx().get<PropLibrary>();
    auto it = library.byName.find(name);
    if (it == library.byName.end()) {
        it = library.byName.emplace(name, loadDefinition(registry, name)).first;
    }
    return *it->second;
}

entt::entity spawn(entt::registry& registry, const std::string& name, sf::Vector2f position, PropLayer layer,
                   const std::string& id)
{
    const PropDef& def = definition(registry, name);
    const auto entity = registry.create();
    Prop prop;
    prop.def = &def;
    prop.position = position;
    prop.layer = layer;
    registry.emplace<Prop>(entity, prop);
    registry.emplace<PropName>(entity, id);
    registry.emplace<StageEntity>(entity);
    return entity;
}

sf::Vector2f cellCenter(entt::registry& registry, sf::Vector2i cell)
{
    auto maps = registry.view<MapInfo>();
    const float ts = maps.empty() ? 24.f : static_cast<float>(maps.get<MapInfo>(maps.front()).tileSize);
    return {(static_cast<float>(cell.x) + 0.5f) * ts, (static_cast<float>(cell.y) + 0.5f) * ts};
}

entt::entity find(entt::registry& registry, const std::string& id)
{
    for (auto [entity, name] : registry.view<PropName>().each()) {
        if (name.id == id) {
            return entity;
        }
    }
    return entt::null;
}

void moveTo(entt::registry& registry, entt::entity prop, sf::Vector2f to, float seconds, PropEasing easing)
{
    if (!registry.valid(prop) || !registry.all_of<Prop>(prop)) {
        return;
    }
    auto& p = registry.get<Prop>(prop);
    if (seconds <= 0.f) {
        p.position = to;
        registry.remove<PropMotion>(prop);
        return;
    }
    registry.emplace_or_replace<PropMotion>(prop, PropMotion{p.position, to, seconds, 0.f, easing});
}

bool isMoving(entt::registry& registry, entt::entity prop)
{
    return registry.valid(prop) && registry.all_of<PropMotion>(prop);
}

void fadeTo(entt::registry& registry, entt::entity prop, float alpha, float seconds)
{
    if (!registry.valid(prop) || !registry.all_of<Prop>(prop)) {
        return;
    }
    auto& p = registry.get<Prop>(prop);
    alpha = std::clamp(alpha, 0.f, 1.f);
    if (seconds <= 0.f) {
        p.alpha = alpha;
        registry.remove<PropFade>(prop);
        return;
    }
    registry.emplace_or_replace<PropFade>(prop, PropFade{p.alpha, alpha, seconds, 0.f});
}

bool isFading(entt::registry& registry, entt::entity prop)
{
    return registry.valid(prop) && registry.all_of<PropFade>(prop);
}

void remove(entt::registry& registry, entt::entity prop)
{
    if (registry.valid(prop)) {
        registry.destroy(prop);
    }
}

void update(entt::registry& registry, float dt)
{
    // Les images
    for (auto [entity, prop] : registry.view<Prop>().each()) {
        const auto& durations = prop.def->durations;
        if (durations.empty() || prop.finished) {
            continue;
        }
        prop.elapsed += dt;
        while (prop.elapsed >= durations[static_cast<size_t>(prop.frame)]) {
            prop.elapsed -= durations[static_cast<size_t>(prop.frame)];
            if (prop.frame + 1 < static_cast<int>(durations.size())) {
                ++prop.frame;
            } else if (prop.def->loop) {
                prop.frame = 0;
            } else {
                prop.finished = true;
                break;
            }
        }
    }

    // Les deplacements
    std::vector<entt::entity> arrived;
    for (auto [entity, prop, motion] : registry.view<Prop, PropMotion>().each()) {
        motion.elapsed = std::min(motion.duration, motion.elapsed + dt);
        const float t = eased(motion.easing, motion.elapsed / motion.duration);
        prop.position = motion.from + (motion.to - motion.from) * t;
        if (motion.elapsed >= motion.duration) {
            prop.position = motion.to;
            arrived.push_back(entity);
        }
    }
    for (const auto entity : arrived) {
        registry.remove<PropMotion>(entity);
    }

    // Les fondus
    std::vector<entt::entity> faded;
    for (auto [entity, prop, fade] : registry.view<Prop, PropFade>().each()) {
        fade.elapsed = std::min(fade.duration, fade.elapsed + dt);
        prop.alpha = fade.from + (fade.to - fade.from) * (fade.elapsed / fade.duration);
        if (fade.elapsed >= fade.duration) {
            prop.alpha = fade.to;
            faded.push_back(entity);
        }
    }
    for (const auto entity : faded) {
        registry.remove<PropFade>(entity);
    }
}

sf::IntRect frameRect(const Prop& prop)
{
    return sf::IntRect({prop.frame * prop.def->frameSize.x, 0}, prop.def->frameSize);
}

void drawProp(const Prop& prop, sf::RenderTarget& target)
{
    sf::Sprite sprite(*prop.def->sheet, frameRect(prop));
    sprite.setOrigin(prop.def->origin);
    // scale : pour les decors d'ecran. Un decor de carte est en pixels de carte et suit deja le zoom.
    const float scale = prop.layer == PropLayer::Screen ? prop.def->scale : 1.f;
    sprite.setScale({scale, scale});
    sprite.setPosition(prop.position);
    sprite.setColor(sf::Color(255, 255, 255, static_cast<std::uint8_t>(std::clamp(prop.alpha, 0.f, 1.f) * 255.f)));
    target.draw(sprite);
}

void drawScreenProps(entt::registry& registry, sf::RenderTarget& target)
{
    // Une vue en pixels de la zone de carte : (0,0) = son coin haut-gauche, et tout ce qui depasse est coupe.
    const sf::Vector2u windowSize = target.getSize();
    const float width = Layout::mapAreaWidth(windowSize);
    const float height = static_cast<float>(windowSize.y);
    sf::View view(sf::FloatRect({0.f, 0.f}, {width, height}));
    view.setViewport(sf::FloatRect({Layout::mapAreaLeft() / static_cast<float>(windowSize.x), 0.f},
                                   {width / static_cast<float>(windowSize.x), 1.f}));
    target.setView(view);
    for (auto [entity, prop] : registry.view<Prop>().each()) {
        if (prop.layer == PropLayer::Screen) {
            drawProp(prop, target);
        }
    }
}

} // namespace pe::PropHelper
