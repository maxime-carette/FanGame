#include "pe/Game.hpp"

#include <filesystem>
#include <iostream>

int main(int /*argc*/, char** argv)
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
    } catch (const std::exception& e) {
        std::cerr << "Erreur : " << e.what() << '\n';
        return 1;
    }
    return 0;
}
