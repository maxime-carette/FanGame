#include "pe/Resources.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>

namespace pe::Resources {

const sf::Texture* loadTexture(entt::registry& registry, const std::filesystem::path& path)
{
    auto& cache = registry.ctx().get<TextureCache>();
    const auto key = path.generic_string();

    if (auto it = cache.textures.find(key); it != cache.textures.end()) {
        return it->second.get();
    }

    std::unique_ptr<sf::Texture> texture;
    if (std::filesystem::exists(path)) {
        texture = std::make_unique<sf::Texture>();
        if (!texture->loadFromFile(path)) {
            texture.reset();
        }
    }
    // On memorise aussi les echecs pour ne pas reessayer a chaque fois.
    const sf::Texture* result = texture.get();
    cache.textures.emplace(key, std::move(texture));
    return result;
}

void loadUiFont(entt::registry& registry, const std::filesystem::path& fontDir)
{
    auto& ui = registry.ctx().get<UiResources>();
    ui.font.reset();

    std::error_code ec;
    if (std::filesystem::is_directory(fontDir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(fontDir, ec)) {
            auto ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
            if (ext != ".ttf" && ext != ".otf") {
                continue;
            }
            sf::Font font;
            if (font.openFromFile(entry.path())) {
                ui.font = std::move(font);
                return;
            }
        }
    }
    std::cerr << "Avertissement : aucune police dans " << fontDir.string()
              << " (ajoute un .ttf ou .otf) : l'interface s'affiche sans texte.\n";
}

} // namespace pe::Resources
