#include "update.h"
#include <glm/gtc/matrix_transform.hpp>

void initialize_state(State& state) {
    state = {};
    state.view_mode = VIEW_RESIDUES;
    state.selection_atom = -1;
    state.selection_residue = -1;
    state.selection_chain = -1;
    state.camera_yaw = 0.0f;
    state.camera_pitch = glm::radians(20.0f);
    state.camera_distance = 10.0f;
}

void reset_camera(State& state) {
    state.camera_target = state.protein.center;
    // Vidno polje je 45 stepeni, pa je polovina 22.5. Sfera poluprecnika r stane u kadar
    // kad je kamera na rastojanju r / sin(22.5 deg). Dodamo 10% rezerve.
    state.camera_distance = 1.1f * state.protein.radius / glm::sin(glm::radians(22.5f));
}

// Sferne koordinate -> kartezijanske:
//   x = d * cos(pitch) * sin(yaw)
//   y = d * sin(pitch)
//   z = d * cos(pitch) * cos(yaw)
// Za yaw = 0 i pitch = 0 kamera je na +Z osi i gleda ka meti.
glm::vec3 camera_position(const State& state) {
    float cp = glm::cos(state.camera_pitch);
    glm::vec3 offset = {cp * glm::sin(state.camera_yaw),
                        glm::sin(state.camera_pitch),
                        cp * glm::cos(state.camera_yaw)};
    return state.camera_target + state.camera_distance * offset;
}

glm::mat4 view_matrix(const State& state) {
    return glm::lookAt(camera_position(state), state.camera_target, glm::vec3(0, 1, 0));
}

glm::mat4 projection_matrix(float aspect) {
    // Protein je velik desetak do stotinak angstrema, pa je far plane veliki.
    return glm::perspective(glm::radians(45.0f), aspect, 1.0f, 2000.0f);
}

void update(State& state, const Input& input) {
    if (input.mode_pressed == 1) state.view_mode = VIEW_RESIDUES;
    if (input.mode_pressed == 2) state.view_mode = VIEW_BALL_AND_STICK;
    if (input.mode_pressed == 3) state.view_mode = VIEW_BACKBONE;
    if (input.mode_pressed == 4) state.view_mode = VIEW_RIBBON;
    if (input.wireframe_pressed) state.wireframe = !state.wireframe;
    if (input.reset_pressed) reset_camera(state);

    // Rotacija: levi taster + pomeraj misa.
    if (input.mouse_down) {
        float sensitivity = 0.005f; // radijana po pikselu
        state.camera_yaw -= input.mouse_dx * sensitivity;
        state.camera_pitch += input.mouse_dy * sensitivity;
        // Pitch ogranicavamo da lookAt ne "pukne" (pogled paralelan sa "gore").
        float limit = glm::radians(89.0f);
        state.camera_pitch = glm::clamp(state.camera_pitch, -limit, limit);
    }

    // Zum: svaki "klik" tockica menja rastojanje za 10% (isto i kad smo blizu i kad smo daleko).
    state.camera_distance *= (1.0f - 0.1f * input.scroll);
    state.camera_distance = glm::clamp(state.camera_distance, 2.0f, 1500.0f);
}