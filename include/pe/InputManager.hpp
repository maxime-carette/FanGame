#pragma once

#include "pe/InputEvent.hpp"

#include <SFML/Graphics/RenderWindow.hpp>

#include <deque>
#include <optional>

namespace pe {

// Le clic droit : court, il annule ; maintenu et glisse, il deplace la camera.
// On ne sait lequel des deux qu'apres coup : l'annulation part donc quand on relache.
class RightDrag {
public:
    // En dessous de cette distance (pixels), c'est un clic : la main tremble un peu.
    static constexpr float kThreshold = 6.f;

    void press(sf::Vector2i position);
    void move(sf::Vector2i position);
    bool release();                  // true : c'etait un simple clic
    void stop() { held_ = dragging_ = false; }
    bool dragging() const { return dragging_; }

    // Deplacement de la camera depuis le dernier appel : la carte suit la main, la camera va a l'oppose.
    sf::Vector2f takePan();

private:
    bool held_ = false;
    bool dragging_ = false;
    sf::Vector2i start_;
    sf::Vector2i last_;  // ou en etait la souris au dernier takePan
    sf::Vector2i now_;
};

// Le seul endroit du jeu qui parle au materiel (clavier, souris, manette).
// Il le traduit en InputEvent ; le reste du code les lit avec poll(), comme window.pollEvent().
// Les touches sont dans une table en haut de InputManager.cpp.
class InputManager {
public:
    // Vitesse du curseur pousse par les fleches, la croix ou le stick (pixels / seconde).
    static constexpr float kCursorSpeed = 500.f;
    // Vitesse de la camera poussee par le stick droit (pixels d'ecran / seconde).
    static constexpr float kPanSpeed = 800.f;
    // En dessous de cette inclinaison (sur 1), un stick ne fait rien.
    static constexpr float kStickDeadZone = 0.2f;

    // Lit le materiel de la frame (evenements de la fenetre, fleches tenues, manette) et remplit la file.
    void collect(sf::RenderWindow& window, float dt);

    // Le prochain evenement, ou nullopt quand la file est vide.
    std::optional<InputEvent> poll();

    // Le jeu a deplace le curseur lui-meme (il suit une cible) : la souris repart de la, sans saut.
    void syncCursor(sf::RenderWindow& window, sf::Vector2i pixel);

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
    void collectPan(float dt);
    void pushPan(sf::Vector2f pan);

    std::deque<InputEvent> queue_;
    sf::Vector2f cursor_;
    sf::Vector2i lastSent_{-1, -1};
    bool initialized_ = false;
    RightDrag rightDrag_;
    int triggerState_ = 0; // gachettes : -1 LT tenue, +1 RT tenue, 0 relachees
};

} // namespace pe
