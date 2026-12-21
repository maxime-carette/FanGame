#pragma once

namespace pe::Interface {

// Ce que l'interface a sous un pixel.
struct Hit {
    enum class Kind {
        None,             // rien : le clic va a la carte
        MoveSlot,         // une attaque de l'allie selectionne
        PassButton,       // "Passer"
        CancelMoveButton, // "Annuler deplacement"
        AttackButton,     // "Attaquer"
        Panel             // un panneau pose sur la carte, a cote de ses boutons : le clic s'arrete la
    };
    Kind kind = Kind::None;
    int index = -1; // pour MoveSlot : index de l'attaque
};

} // namespace pe::Interface
