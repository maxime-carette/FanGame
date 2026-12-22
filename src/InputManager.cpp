#include "pe/InputManager.hpp"

#include <SFML/Window/Event.hpp>
#include <SFML/Window/Joystick.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace pe {

namespace {

// --- Les touches (en dur pour le moment) -----------------------------------------------------

using Key = sf::Keyboard::Key;
using Scan = sf::Keyboard::Scancode;

constexpr std::array kAcceptKeys = {Key::Enter, Key::Space};
constexpr std::array kAcceptScans = {Scan::NumpadEnter};
constexpr std::array kCancelKeys = {Key::Escape, Key::Backspace};
constexpr std::array kZoomInKeys = {Key::Add, Key::Equal};
constexpr std::array kZoomOutKeys = {Key::Subtract, Key::Hyphen};
constexpr Key kDebugKey = Key::F1;

// Manette Xbox (numeros de boutons SFML sous Windows).
constexpr unsigned kPadAccept = 0; // A
constexpr unsigned kPadCancel = 1; // B
constexpr unsigned kPadDebug = 6;  // View (Back)
// Les gachettes sont un seul axe Z : LT le pousse vers +100, RT vers -100.
constexpr float kTriggerThreshold = 50.f;

template <typename Array, typename Value>
bool contains(const Array& array, Value value)
{
    return std::find(array.begin(), array.end(), value) != array.end();
}

InputEvent make(InputEvent::Type type)
{
    InputEvent event;
    event.type = type;
    return event;
}

sf::Vector2f clampToWindow(sf::Vector2f position, sf::Vector2u windowSize)
{
    return {std::clamp(position.x, 0.f, static_cast<float>(windowSize.x) - 1.f),
            std::clamp(position.y, 0.f, static_cast<float>(windowSize.y) - 1.f)};
}

} // namespace

// --- Clic droit --------------------------------------------------------------------------------

void RightDrag::press(sf::Vector2i position)
{
    held_ = true;
    dragging_ = false;
    start_ = last_ = now_ = position;
}

void RightDrag::move(sf::Vector2i position)
{
    if (!held_) {
        return;
    }
    now_ = position;
    if (sf::Vector2f(now_ - start_).length() > kThreshold) {
        dragging_ = true; // le reste meme si on revient au point de depart
    }
}

bool RightDrag::release()
{
    const bool click = held_ && !dragging_;
    stop();
    return click;
}

sf::Vector2f RightDrag::takePan()
{
    const sf::Vector2f pan(last_ - now_);
    last_ = now_;
    return pan;
}

// --- File ------------------------------------------------------------------------------------

std::optional<InputEvent> InputManager::poll()
{
    if (queue_.empty()) {
        return std::nullopt;
    }
    const InputEvent event = queue_.front();
    queue_.pop_front();
    return event;
}

void InputManager::push(const InputEvent& event)
{
    queue_.push_back(event);
}

void InputManager::syncCursor(sf::RenderWindow& window, sf::Vector2i pixel)
{
    if (pixel == lastSent_ || !window.hasFocus()) {
        return;
    }
    cursor_ = sf::Vector2f(pixel);
    lastSent_ = pixel;
    sf::Mouse::setPosition(pixel, window);
}

void InputManager::moveCursor(sf::Vector2f position)
{
    cursor_ = position;
    const sf::Vector2i pixel{static_cast<int>(std::lround(position.x)), static_cast<int>(std::lround(position.y))};
    if (pixel == lastSent_) {
        return;
    }
    lastSent_ = pixel;
    InputEvent event = make(InputEvent::Type::CursorMove);
    event.position = pixel;
    queue_.push_back(event);
}

// --- Lecture du materiel ---------------------------------------------------------------------

void InputManager::collect(sf::RenderWindow& window, float dt)
{
    if (!initialized_) {
        // Le curseur demarre la ou est la souris (au centre si elle est hors de la fenetre).
        initialized_ = true;
        const sf::Vector2u size = window.getSize();
        const sf::Vector2i mouse = sf::Mouse::getPosition(window);
        const bool inside = mouse.x >= 0 && mouse.y >= 0 && mouse.x < static_cast<int>(size.x) &&
                            mouse.y < static_cast<int>(size.y);
        moveCursor(inside ? sf::Vector2f(mouse) : sf::Vector2f(size) / 2.f);
    }

    while (const std::optional event = window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            queue_.push_back(make(InputEvent::Type::Quit));
        } else if (const auto* moved = event->getIf<sf::Event::MouseMoved>()) {
            rightDrag_.move(moved->position);
            // Ignore l'echo de sf::Mouse::setPosition (meme pixel) : on garderait sinon une position
            // arrondie, et un stick a peine incline ne ferait plus avancer le curseur.
            if (moved->position != lastSent_) {
                moveCursor(clampToWindow(sf::Vector2f(moved->position), window.getSize()));
            }
        } else if (const auto* click = event->getIf<sf::Event::MouseButtonPressed>()) {
            moveCursor(sf::Vector2f(click->position)); // d'abord ou, ensuite quoi
            if (click->button == sf::Mouse::Button::Left) {
                queue_.push_back(make(InputEvent::Type::Accept));
            } else if (click->button == sf::Mouse::Button::Right) {
                rightDrag_.press(click->position); // annuler ou deplacer la camera : on le saura plus tard
            }
        } else if (const auto* released = event->getIf<sf::Event::MouseButtonReleased>()) {
            if (released->button == sf::Mouse::Button::Right) {
                if (rightDrag_.dragging()) {
                    pushPan(rightDrag_.takePan()); // la fin du geste
                }
                if (rightDrag_.release()) {
                    queue_.push_back(make(InputEvent::Type::Cancel));
                }
            }
        } else if (event->is<sf::Event::FocusLost>()) {
            rightDrag_.stop(); // le relachement ne nous parviendra pas
        } else if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>()) {
            InputEvent zoom = make(InputEvent::Type::Zoom);
            zoom.zoom = wheel->delta;
            queue_.push_back(zoom);
        } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (contains(kAcceptKeys, key->code) || contains(kAcceptScans, key->scancode)) {
                queue_.push_back(make(InputEvent::Type::Accept));
            } else if (contains(kCancelKeys, key->code)) {
                queue_.push_back(make(InputEvent::Type::Cancel));
            } else if (key->code == kDebugKey) {
                queue_.push_back(make(InputEvent::Type::ToggleDebug));
            } else if (contains(kZoomInKeys, key->code) || contains(kZoomOutKeys, key->code)) {
                InputEvent zoom = make(InputEvent::Type::Zoom);
                zoom.zoom = contains(kZoomInKeys, key->code) ? 1.f : -1.f;
                queue_.push_back(zoom);
            }
        } else if (const auto* pad = event->getIf<sf::Event::JoystickButtonPressed>()) {
            if (pad->button == kPadAccept) {
                queue_.push_back(make(InputEvent::Type::Accept));
            } else if (pad->button == kPadCancel) {
                queue_.push_back(make(InputEvent::Type::Cancel));
            } else if (pad->button == kPadDebug) {
                queue_.push_back(make(InputEvent::Type::ToggleDebug));
            }
        }
    }

    if (window.hasFocus()) {
        collectDirections(window, dt);
        collectTriggers();
        collectPan(dt);
    }
}

void InputManager::pushPan(sf::Vector2f pan)
{
    InputEvent event = make(InputEvent::Type::Pan);
    event.pan = pan;
    queue_.push_back(event);
}

// Clic droit glisse et stick droit. Tant que le bouton est tenu, un Pan part a chaque image, meme nul :
// la camera sait que le joueur la tient, et ne defile pas toute seule au bord.
void InputManager::collectPan(float dt)
{
    if (rightDrag_.dragging()) {
        pushPan(rightDrag_.takePan());
    }
    sf::Vector2f direction;
    for (unsigned id = 0; id < sf::Joystick::Count; ++id) {
        if (sf::Joystick::isConnected(id)) {
            // Stick droit d'une manette Xbox sous Windows : axes U et V.
            direction += stickDirection(sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::U),
                                        sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::V));
        }
    }
    if (direction != sf::Vector2f{}) {
        pushPan(direction * kPanSpeed * dt);
    }
}

// Fleches, croix et stick gauche : le curseur glisse tant qu'on tient la direction.
void InputManager::collectDirections(sf::RenderWindow& window, float dt)
{
    sf::Vector2f direction;
    if (sf::Keyboard::isKeyPressed(Key::Left)) {
        direction.x -= 1.f;
    }
    if (sf::Keyboard::isKeyPressed(Key::Right)) {
        direction.x += 1.f;
    }
    if (sf::Keyboard::isKeyPressed(Key::Up)) {
        direction.y -= 1.f;
    }
    if (sf::Keyboard::isKeyPressed(Key::Down)) {
        direction.y += 1.f;
    }

    sf::Joystick::update();
    for (unsigned id = 0; id < sf::Joystick::Count; ++id) {
        if (!sf::Joystick::isConnected(id)) {
            continue;
        }
        // Croix : PovY vaut +100 vers le haut sous Windows, d'ou le signe moins.
        direction.x += sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::PovX) / 100.f;
        direction.y -= sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::PovY) / 100.f;
        direction += stickDirection(sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::X),
                                    sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::Y));
    }

    if (direction == sf::Vector2f{}) {
        return;
    }
    moveCursor(slide(cursor_, direction, dt, window.getSize()));
    // La souris de Windows (cachee) suit : le prochain mouvement de souris repart d'ici, sans saut.
    sf::Mouse::setPosition(lastSent_, window);
}

// Gachettes : un cran de zoom a chaque fois qu'on en enfonce une.
void InputManager::collectTriggers()
{
    int state = 0;
    for (unsigned id = 0; id < sf::Joystick::Count; ++id) {
        if (!sf::Joystick::isConnected(id) || !sf::Joystick::hasAxis(id, sf::Joystick::Axis::Z)) {
            continue;
        }
        const float z = sf::Joystick::getAxisPosition(id, sf::Joystick::Axis::Z);
        if (z > kTriggerThreshold) {
            state = -1; // LT : eloigner
        } else if (z < -kTriggerThreshold) {
            state = 1; // RT : rapprocher
        }
    }
    if (state != 0 && state != triggerState_) {
        InputEvent zoom = make(InputEvent::Type::Zoom);
        zoom.zoom = static_cast<float>(state);
        queue_.push_back(zoom);
    }
    triggerState_ = state;
}

// --- Calculs purs ----------------------------------------------------------------------------

sf::Vector2f InputManager::slide(sf::Vector2f position, sf::Vector2f direction, float dt, sf::Vector2u windowSize)
{
    const float length = direction.length();
    if (length > 1.f) {
        direction /= length; // une diagonale ne va pas plus vite
    }
    return clampToWindow(position + direction * kCursorSpeed * dt, windowSize);
}

sf::Vector2f InputManager::stickDirection(float x, float y)
{
    sf::Vector2f direction{x / 100.f, y / 100.f};
    const float length = direction.length();
    if (length < kStickDeadZone) {
        return {};
    }
    // Au-dela de la zone morte, de 0 a 1 : le curseur demarre doucement.
    const float strength = std::min(1.f, (length - kStickDeadZone) / (1.f - kStickDeadZone));
    return direction / length * strength;
}

} // namespace pe
