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

        pe::initLibraries(registry, window);
        const auto roster = pe::createNewGame(registry);

        // En dur en attendant un fichier de scenario : une cinematique, puis un combat.
        if (pe::runStage(registry, window, roster, "res/stage/00_intro/map.json") == pe::StageChoice::Quit) {
            return 0;
        }
        // Defaite -> "Recommencer" : le roster est restaure, on relance le meme combat.
        while (pe::runStage(registry, window, roster, "res/stage/01/map.json") == pe::StageChoice::Retry) {
        }
    } catch (const std::exception& e) {
        std::cerr << "Erreur : " << e.what() << '\n';
        return 1;
    }
    return 0;
}
