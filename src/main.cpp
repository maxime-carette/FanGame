#include "pe/Game.hpp"

#include <filesystem>
#include <iostream>

int main([[maybe_unused]] int argc, char** argv) // argc ne sert qu'en Debug (stage en parametre)
{
    try {
        // Les chemins sont relatifs au dossier qui contient res/ (dossier courant ou celui de l'exe).
        namespace fs = std::filesystem;
        if (!fs::exists("res")) {
            const auto exeDir = fs::absolute(argv[0]).parent_path();
            if (fs::exists(exeDir / "res")) {
                fs::current_path(exeDir);
            }
        }

        sf::RenderWindow window;
        entt::registry registry;
        pe::InputManager input; // clavier, souris, manette -> nos evenements (Accept, Cancel, CursorMove...)

        pe::initLibraries(registry, window);

        const auto roster = pe::createNewGame(registry);

#ifndef NDEBUG // Debug seulement : lancer directement un stage. Pour retirer, supprimer jusqu'au #endif.
        // PokemonEmblem.exe 01_outro  ->  res/stage/01_outro/map.json
        if (argc > 1 && fs::exists(fs::path("res") / "stage" / argv[1] / "map.json")) {
            pe::StageChoice choice = pe::StageChoice::Retry;
            while (choice == pe::StageChoice::Retry) {
                choice = pe::runStage(registry, window, input, roster, fs::path("res") / "stage" / argv[1] / "map.json");
            }
            return 0;
        }
#endif

        // En dur en attendant un fichier de scenario.
        // (res/stage/test_intro et res/stage/test_combat ne servent qu'aux tests.)
        // Stage 1 : la grotte. La cinematique d'entree, puis le combat contre Ramboum.
        if (pe::runStage(registry, window, input, roster, "res/stage/01_intro/map.json") == pe::StageChoice::Quit) {
            return 0;
        }
        // Defaite -> "Recommencer" : le roster est restaure, on relance le meme combat.
        pe::StageChoice choice = pe::StageChoice::Retry;
        while (choice == pe::StageChoice::Retry) {
            choice = pe::runStage(registry, window, input, roster, "res/stage/01/map.json");
        }
        if (choice == pe::StageChoice::Quit) {
            return 0;
        }
        // Victoire : Ramboum se releve et la grotte s'effondre.
        if (pe::runStage(registry, window, input, roster, "res/stage/01_outro/map.json") == pe::StageChoice::Quit) {
            return 0;
        }
        // Stage 2 : le sous-sol cache, le cristal et l'arrivee d'Embrylex.
        if (pe::runStage(registry, window, input, roster, "res/stage/02_intro/map.json") == pe::StageChoice::Quit) {
            return 0;
        }
    } catch (const std::exception& e) {
        std::cerr << "Erreur : " << e.what() << '\n';
        return 1;
    }
    return 0;
}
