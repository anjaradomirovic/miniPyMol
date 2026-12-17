#pragma once
#include "pdb.h"
#include <glm/glm.hpp>

struct State {
    Protein protein;
    float atom_scale;        // 1.0 = spacefill, manje = kuglice
    bool wireframe;

    // Orbit kamera: kruzi oko tacke camera_target (sferne koordinate)
    glm::vec3 camera_target;
    float camera_distance;
    float camera_yaw;        // horizontalni ugao (radijani)
    float camera_pitch;      // vertikalni ugao (radijani)
};

struct Input {
    int mode_pressed;        // 1 ili 2 (prikaz), 0 ako nista nije pritisnuto
    bool wireframe_pressed;
    bool reset_pressed;
    bool reload_pressed;
    bool mouse_down;         // levi taster misa drzan
    float mouse_dx, mouse_dy; // pomeraj misa u pikselima
    float scroll;            // tockic
};

void initialize_state(State& state);
void reset_camera(State& state);   // kamera u centar proteina, ceo protein u kadru
void update(State& state, const Input& input);
glm::vec3 camera_position(const State& state);