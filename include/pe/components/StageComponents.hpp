#pragma once

#include "pe/components/PokemonComponents.hpp"
#include "pe/components/PortraitComponents.hpp"

#include <SFML/System/Vector2.hpp>
#include <entt/entity/entity.hpp>

#include <vector>

namespace pe {

// Tag : entite creee par le stage, detruite par unloadStage.
struct StageEntity {};

// Tant qu'une entite le porte, le joueur ne peut pas interagir (voir InputLock).
// Compteur : une meme entite peut bloquer pour plusieurs raisons a la fois (marche + animation).
// Ne pas le poser / retirer a la main : InputLock::acquire / release.
struct BlocksInput {
    int count = 0;
};

// --- Etat global, stocke dans registry.ctx() ---

enum class Phase { Player, Enemy };
enum class Outcome { None, Victory, Defeat };
enum class StageType { Combat, Cinematic };

struct StageState {
    StageType type = StageType::Combat;
    bool running = false;
    bool debugOverlay = false;    // ToggleDebug (F1)
    bool quit = false;            // Quit : la fenetre a ete fermee, on arrete tout
    bool skipOpening = false;     // combat recommence : le prochain chargement ne rejoue pas l'ouverture
    Phase phase = Phase::Player;  // combat
    int turn = 1;                 // combat
    Outcome outcome = Outcome::None;
};

// Tremblement de la carte (commun aux deux types de stage) : voir ShakeHelper.
struct ScreenShake {
    float strength = 0.f; // amplitude au debut, en pixels d'ecran
    float duration = 0.f;
    float elapsed = 0.f;
};

// Fondu de l'ecran vers / depuis le noir (commun aux deux types de stage).
struct ScreenFade {
    float alpha = 0.f;            // 0 = transparent, 1 = noir
    float from = 0.f;
    float to = 0.f;
    float duration = 0.f;
    float elapsed = 0.f;
    bool active = false;
};

// Conditions de fin d'un stage de combat (lues dans map.json).
enum class VictoryRule { DefeatAll, SurviveTurns };
enum class DefeatRule { AllAlliesKo, AllyKo };
struct CombatConditions {
    VictoryRule victory = VictoryRule::DefeatAll;
    int surviveTurns = 0;         // SurviveTurns : victoire quand ce nombre de tours est passe
    DefeatRule defeat = DefeatRule::AllAlliesKo;
    int allyId = 0;               // AllyKo : numero de Pokedex de l'allie a proteger
};

// Copie du roster prise au chargement de chaque stage, restauree si on recommence.
// Donnee pure (pas des entites) : aucune vue ne la voit, il n'y a jamais deux roster dans le registre.
struct RosterSnapshot {
    struct Entry {
        entt::entity pokemon = entt::null;
        PokemonStats stats;
        std::vector<int> pp;      // PP de chaque attaque, dans l'ordre du PokemonMovePool
        int equipped = 0;
        Expression expression = Expression::Normal;
    };
    std::vector<Entry> entries;
};

// Tag : ce pokemon a deja joue ce tour-ci.
struct HasActed {};

// Les pokemon du joueur : jamais detruits.
struct Roster {
    std::vector<entt::entity> members;
};

} // namespace pe
