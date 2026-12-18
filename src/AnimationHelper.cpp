#include "pe/AnimationHelper.hpp"

#include "pe/InputLock.hpp"
#include "pe/Resources.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/Texture.hpp>
#include <pugixml.hpp>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace pe::AnimationHelper {

namespace {

constexpr float kTick = 1.f / 60.f; // les durees d'AnimData.xml sont en 1/60 s

struct AnimSpec {
    AnimId id;
    const char* name; // nom dans AnimData.xml et prefixe du PNG (<name>-Anim.png)
    bool loop;
};
constexpr AnimSpec kSpecs[] = {
    {AnimId::Idle, "Idle", true},
    {AnimId::Walk, "Walk", true},
    {AnimId::Faint, "Faint", false},
    {AnimId::Hop, "Hop", false},
    {AnimId::Sleep, "Sleep", true},
    {AnimId::KnockedOut, "EventSleep", true}, // assomme : allonge, yeux fermes (sprites "complets" seulement)
};

std::filesystem::path spriteDir(int id)
{
    char folder[8];
    std::snprintf(folder, sizeof(folder), "%04d", id);
    return std::filesystem::path("res") / "pokemon" / folder / "sprite";
}

// Noeud <Anim> de `name`, en suivant les <CopyOf>. Renvoie aussi le nom final (pour le PNG).
pugi::xml_node findAnim(const pugi::xml_document& doc, std::string name, std::string& resolved)
{
    for (int guard = 0; guard < 4; ++guard) {
        pugi::xml_node found;
        for (auto node : doc.child("AnimData").child("Anims").children("Anim")) {
            if (name == node.child_value("Name")) {
                found = node;
                break;
            }
        }
        if (!found) {
            return {};
        }
        if (auto copy = found.child("CopyOf")) {
            name = copy.child_value();
            continue;
        }
        resolved = name;
        return found;
    }
    return {};
}

std::unique_ptr<AnimationCatalog> loadCatalog(entt::registry& registry, int pokemonId)
{
    const auto dir = spriteDir(pokemonId);
    pugi::xml_document doc;
    if (!doc.load_file((dir / "AnimData.xml").c_str())) {
        return nullptr;
    }

    auto catalog = std::make_unique<AnimationCatalog>();
    for (const auto& spec : kSpecs) {
        std::string resolved;
        const auto node = findAnim(doc, spec.name, resolved);
        if (!node) {
            continue;
        }
        AnimationClip clip;
        clip.frameSize = {node.child("FrameWidth").text().as_int(), node.child("FrameHeight").text().as_int()};
        for (auto d : node.child("Durations").children("Duration")) {
            clip.durations.push_back(d.text().as_int() * kTick);
        }
        clip.loop = spec.loop;
        clip.sheet = Resources::loadTexture(registry, dir / (resolved + "-Anim.png"));
        if (clip.sheet && clip.frameSize.y > 0) {
            // Une ligne par direction, sauf certaines planches (Sleep) qui n'en ont qu'une.
            clip.rows = std::max(1, static_cast<int>(clip.sheet->getSize().y) / clip.frameSize.y);
        }
        if (clip.sheet && clip.frameSize.x > 0 && clip.frameSize.y > 0 && !clip.durations.empty()) {
            catalog->clips[static_cast<std::size_t>(spec.id)] = std::move(clip);
        }
    }
    return catalog;
}

const AnimationClip* clipOf(const Animator& animator, AnimId anim)
{
    if (!animator.catalog) {
        return nullptr;
    }
    const auto& clip = animator.catalog->clips[static_cast<std::size_t>(anim)];
    return clip ? &*clip : nullptr;
}

} // namespace

const AnimationCatalog* catalogFor(entt::registry& registry, int pokemonId)
{
    auto& library = registry.ctx().get<AnimationLibrary>();
    auto it = library.bySpecies.find(pokemonId);
    if (it == library.bySpecies.end()) {
        it = library.bySpecies.emplace(pokemonId, loadCatalog(registry, pokemonId)).first;
    }
    return it->second.get();
}

bool has(entt::registry& registry, entt::entity pokemon, AnimId anim)
{
    const auto* animator = registry.try_get<Animator>(pokemon);
    return animator && clipOf(*animator, anim) != nullptr;
}

void play(entt::registry& registry, entt::entity pokemon, AnimId anim, AnimWait wait)
{
    auto* animator = registry.try_get<Animator>(pokemon);
    if (!animator) {
        return;
    }
    // Une animation bloquante interrompue libere son verrou.
    if (animator->blocking) {
        animator->blocking = false;
        InputLock::release(registry, pokemon);
    }
    animator->current = clipOf(*animator, anim) ? anim : AnimId::Idle; // absente -> Idle
    animator->frame = 0;
    animator->elapsed = 0.f;
    animator->finished = false;

    const AnimationClip* clip = clipOf(*animator, animator->current);
    if (wait == AnimWait::Yes && clip && !clip->loop) {
        animator->blocking = true;
        InputLock::acquire(registry, pokemon);
    }
}

const AnimationClip* currentClip(entt::registry& registry, entt::entity pokemon)
{
    const auto* animator = registry.try_get<Animator>(pokemon);
    return animator ? clipOf(*animator, animator->current) : nullptr;
}

sf::IntRect currentFrameRect(entt::registry& registry, entt::entity pokemon)
{
    const auto* clip = currentClip(registry, pokemon);
    if (!clip) {
        return {};
    }
    const auto& animator = registry.get<Animator>(pokemon);
    // Colonne = image, ligne = direction. Une planche d'une seule ligne (Sleep) sert pour toutes les directions.
    const int direction = static_cast<int>(animator.facing);
    const int row = direction < clip->rows ? direction : 0;
    return sf::IntRect({animator.frame * clip->frameSize.x, row * clip->frameSize.y}, clip->frameSize);
}

void update(entt::registry& registry, float dt)
{
    // 1. Faire avancer les images
    for (auto [entity, animator] : registry.view<Animator>().each()) {
        const AnimationClip* clip = clipOf(animator, animator.current);
        if (!clip || animator.finished) {
            continue;
        }
        animator.elapsed += dt * animator.speed;
        const int count = static_cast<int>(clip->durations.size());
        while (!animator.finished && animator.elapsed >= clip->durations[animator.frame]) {
            animator.elapsed -= clip->durations[animator.frame];
            if (animator.frame + 1 < count) {
                ++animator.frame;
            } else if (clip->loop) {
                animator.frame = 0;
            } else {
                animator.finished = true; // reste sur la derniere image
                animator.elapsed = 0.f;
            }
        }
        // Animation bloquante terminee : on rend la main.
        if (animator.finished && animator.blocking) {
            animator.blocking = false;
            InputLock::release(registry, entity);
        }
        // Le saut est un petit effet : une fois fini, on revient a Idle.
        if (animator.finished && animator.current == AnimId::Hop) {
            animator.current = AnimId::Idle;
            animator.frame = 0;
            animator.elapsed = 0.f;
            animator.finished = false;
        }
    }

    // 2. Terminer les chutes : ennemi detruit, allie masque.
    //    (Faint est jouee avec AnimWait::Yes : son verrou a ete libere a l'etape 1.)
    std::vector<entt::entity> done;
    for (auto [entity, fainting] : registry.view<Fainting>().each()) {
        const auto* animator = registry.try_get<Animator>(entity);
        if (!animator || animator->current != AnimId::Faint || animator->finished) {
            done.push_back(entity);
        }
    }
    for (const auto entity : done) {
        registry.remove<Fainting>(entity);
        if (!registry.all_of<Playable>(entity)) {
            const auto& pool = registry.get<PokemonMovePool>(entity);
            std::vector<entt::entity> moves(pool.moves.begin(), pool.moves.begin() + pool.count);
            registry.destroy(moves.begin(), moves.end());
            registry.destroy(entity);
        } else {
            play(registry, entity, AnimId::Idle); // pret pour le prochain stage
        }
    }
}

} // namespace pe::AnimationHelper
