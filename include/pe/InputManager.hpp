#pragma once

#include "pe/InputEvent.hpp"

#include <SFML/Graphics/RenderWindow.hpp>

#include <deque>
#include <optional>

namespace pe {

// Le seul endroit du jeu qui parle au materiel (clavier, souris, manette).
// Il le traduit en InputEvent ; le reste du code les lit avec poll(), comme window.pollEvent().
// Les touches sont dans une table en haut de InputManager.cpp.
class InputManager {
public:
    // Vitesse du curseur pousse par les fleches, la croix ou le stick (pixels / seconde).
    static constexpr float kCursorSpeed = 500.f;
    // En dessous de cette inclinaison (sur 1), le stick ne bouge pas le curseur.
    static constexpr float kStickDeadZone = 0.2f;

    // Lit le materiel de la frame (evenements de la fenetre, fleches tenues, manette) et remplit la file.
    void collect(sf::RenderWindow& window, float dt);

    // Le prochain evenement, ou nullopt quand la file est vide.
    std::optional<InputEvent> poll();

    // Ajoute un evenement a la file (tests : simuler une entree sans materiel).
    void push(const InputEvent& event);

    // --- Calculs purs (testes sans fenetre) ---

    // Le curseur glisse dans `direction` (longueur <= 1) pendant dt, sans sortir de la fenetre.
    static sf::Vector2f slide(sf::Vector2f position, sf::Vector2f direction, float dt, sf::Vector2u windowSize);

    // Stick (axes de -100 a 100) -> direction : rien sous la zone morte, longueur bornee a 1.
    static sf::Vector2f stickDirection(float x, float y);

private:
    void moveCursor(sf::Vector2f position); // CursorMove si la position (en pixels entiers) change
    void collectDirections(sf::RenderWindow& window, float dt);
    void collectTriggers();

    std::deque<InputEvent> queue_;
    sf::Vector2f cursor_;
    sf::Vector2i lastSent_{-1, -1};
    bool initialized_ = false;
    int triggerState_ = 0; // gachettes : -1 LT tenue, +1 RT tenue, 0 relachees
};

} // namespace pe
