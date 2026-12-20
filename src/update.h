#pragma once
#include "files.h"
#include "pdb.h"
#include <glm/glm.hpp>

// Nacin prikaza proteina (tasteri 1, 2, 3 i 4).
enum ViewMode {
    VIEW_RESIDUES,       // velike sfere atoma, obojene po aminokiselini
    VIEW_BALL_AND_STICK, // male sfere + veze kao cilindri
    VIEW_BACKBONE,       // kicma: glatka cev kroz C-alfa atome, boja po lancu
    VIEW_RIBBON          // trake: heliks i list kao ravne trake, ostalo tanka cev
};

struct State {
    Protein protein;
    char file_path[MAX_PATH_LENGTH];  // otvoreni PDB fajl
    char message[256];                // poslednja poruka za korisnika
    int selection_atom;               // izabrani atom (-1 = nijedan)
    int selection_residue;            // izabrana aminokiselina (-1 = nijedna)
    int selection_chain;              // izabrani lanac, njegov chain_index (-1 = nijedan)
    ViewMode view_mode;
    bool wireframe;

    // Orbit kamera: kruzi oko tacke camera_target (sferne koordinate)
    glm::vec3 camera_target;
    float camera_distance;
    float camera_yaw;        // horizontalni ugao (radijani)
    float camera_pitch;      // vertikalni ugao (radijani)
};

struct Input {
    int mode_pressed;        // 1, 2, 3 ili 4 (prikaz), 0 ako nista nije pritisnuto
    bool wireframe_pressed;
    bool reset_pressed;
    bool reload_pressed;
    bool mouse_down;         // levi taster misa drzan
    float mouse_dx, mouse_dy; // pomeraj misa u pikselima
    float scroll;            // tockic
    bool clicked;            // kratak klik (bez prevlacenja)
    float click_x, click_y;  // mesto klika u koordinatama prozora
};

void initialize_state(State& state);
void reset_camera(State& state);   // kamera u centar proteina, ceo protein u kadru
void update(State& state, const Input& input);
glm::vec3 camera_position(const State& state);
glm::mat4 view_matrix(const State& state);
glm::mat4 projection_matrix(float aspect);