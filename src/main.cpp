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

        pe::loadStage(registry, roster, "res/stage/01/map.json");
        pe::stageLoop(registry, window);
        pe::unloadStage(registry);
    } catch (const std::exception& e) {
        std::cerr << "Erreur : " << e.what() << '\n';
        return 1;
    }
    return 0;
}
