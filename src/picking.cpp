#include "picking.h"
#include "settings.h"
#include <cstdio>
#include <cstring>

Ray make_ray(const State& state, float pixel_x, float pixel_y, int scene_width, int scene_height) {
    // Piksel -> normalizovane koordinate uredjaja (od -1 do 1, y ide na gore).
    float ndc_x = 2.0f * pixel_x / (float)scene_width - 1.0f;
    float ndc_y = 1.0f - 2.0f * pixel_y / (float)scene_height;

    // Unazad kroz projekciju i pogled: tacka na bliskoj i tacka na dalekoj ravni.
    float aspect = (float)scene_width / (float)scene_height;
    glm::mat4 inverse_matrix = glm::inverse(projection_matrix(aspect) * view_matrix(state));
    glm::vec4 near_point = inverse_matrix * glm::vec4(ndc_x, ndc_y, -1.0f, 1.0f);
    glm::vec4 far_point = inverse_matrix * glm::vec4(ndc_x, ndc_y, 1.0f, 1.0f);
    near_point /= near_point.w;
    far_point /= far_point.w;

    Ray ray;
    ray.origin = glm::vec3(near_point);
    ray.direction = glm::normalize(glm::vec3(far_point) - glm::vec3(near_point));
    return ray;
}

// Rastojanje duz zraka do sfere, ili -1 ako je zrak promasuje.
// Tacka zraka: origin + t * direction. Ona je na sferi kad je |tacka - centar|^2 = r^2,
// sto daje kvadratnu jednacinu po t.
static float ray_sphere(const Ray& ray, glm::vec3 center, float radius) {
    glm::vec3 to_ray = ray.origin - center;
    float b = glm::dot(to_ray, ray.direction);
    float c = glm::dot(to_ray, to_ray) - radius * radius;
    float discriminant = b * b - c;
    if (discriminant < 0.0f) return -1.0f;
    float t = -b - glm::sqrt(discriminant);  // blizi presek
    if (t < 0.0f) return -1.0f;              // sfera je iza kamere
    return t;
}

int residue_of_atom(const Protein& protein, int atom_index) {
    const Atom& atom = protein.atoms[atom_index];
    for (int i = 0; i < protein.residue_count; i++) {
        if (protein.residues[i].chain == atom.chain && protein.residues[i].res_seq == atom.res_seq) return i;
    }
    return -1;
}

// Najblizi atom koji zrak pogadja (-1 ako nijedan). Atomi su sfere date velicine.
static int pick_atom(const Protein& protein, const Ray& ray, float scale) {
    int best = -1;
    float best_distance = 0.0f;
    for (int i = 0; i < protein.atom_count; i++) {
        float radius = element_radius(protein.atoms[i].element) * scale;
        float distance = ray_sphere(ray, protein.atoms[i].position, radius);
        if (distance >= 0.0f && (best == -1 || distance < best_distance)) {
            best = i;
            best_distance = distance;
        }
    }
    return best;
}

// Najbliza aminokiselina (sfera oko C-alfa) koju zrak pogadja.
static int pick_residue(const Protein& protein, const Ray& ray, float radius) {
    int best = -1;
    float best_distance = 0.0f;
    for (int i = 0; i < protein.residue_count; i++) {
        float distance = ray_sphere(ray, protein.residues[i].position, radius);
        if (distance >= 0.0f && (best == -1 || distance < best_distance)) {
            best = i;
            best_distance = distance;
        }
    }
    return best;
}

void pick(State& state, float pixel_x, float pixel_y, int scene_width, int scene_height) {
    Ray ray = make_ray(state, pixel_x, pixel_y, scene_width, scene_height);
    state.selection_atom = -1;
    state.selection_residue = -1;
    state.selection_chain = -1;

    if (state.view_mode == VIEW_BACKBONE) {
        state.selection_residue = pick_residue(state.protein, ray, BACKBONE_PICK_RADIUS);
        return;
    }
    if (state.view_mode == VIEW_RIBBON) {
        // Traka predstavlja lanac: klik bira ceo lanac, a ne jednu aminokiselinu.
        int residue = pick_residue(state.protein, ray, RIBBON_PICK_RADIUS);
        if (residue >= 0) state.selection_chain = state.protein.residues[residue].chain_index;
        return;
    }
    float scale = 1.0f;
    if (state.view_mode == VIEW_BALL_AND_STICK) scale = BALL_SCALE;
    state.selection_atom = pick_atom(state.protein, ray, scale);
    if (state.selection_atom >= 0) {
        state.selection_residue = residue_of_atom(state.protein, state.selection_atom);
    }
}

void describe_selection(const State& state, char* text, int text_size) {
    text[0] = 0;
    const Protein& protein = state.protein;
    int length = 0;

    if (state.selection_chain >= 0) {
        char letter = ' ';
        int residues = 0, helix = 0, sheet = 0, atoms = 0;
        for (int i = 0; i < protein.residue_count; i++) {
            const Residue& residue = protein.residues[i];
            if (residue.chain_index != state.selection_chain) continue;
            letter = residue.chain;
            residues++;
            if (residue.structure == STRUCTURE_HELIX) helix++;
            if (residue.structure == STRUCTURE_SHEET) sheet++;
        }
        for (int i = 0; i < protein.atom_count; i++) {
            if (protein.atoms[i].chain == letter) atoms++;
        }
        snprintf(text, text_size,
                 "LANAC %c\naminokiselina: %d\natoma: %d\nu heliksu: %d, u listu: %d\nfajl: %s\n",
                 letter, residues, atoms, helix, sheet, file_name(state.file_path));
        return;
    }

    if (state.selection_atom >= 0) {
        const Atom& atom = protein.atoms[state.selection_atom];
        length += snprintf(text + length, text_size - length,
                           "ATOM %s\nELEMENT %s (%s)\nbroj u fajlu: %d\npozicija: %.2f %.2f %.2f\n",
                           atom.name, atom.element, element_name(atom.element), state.selection_atom + 1,
                           atom.position.x, atom.position.y, atom.position.z);
    }

    // Aminokiselina: iz izabrane aminokiseline, ili iz atoma ako nema C-alfa.
    const char* res_name = NULL;
    int res_seq = 0;
    char chain = ' ';
    if (state.selection_residue >= 0) {
        const Residue& residue = protein.residues[state.selection_residue];
        res_name = residue.name;
        res_seq = residue.res_seq;
        chain = residue.chain;
    } else if (state.selection_atom >= 0) {
        const Atom& atom = protein.atoms[state.selection_atom];
        res_name = atom.res_name;
        res_seq = atom.res_seq;
        chain = atom.chain;
    }
    if (res_name == NULL) return;

    int atoms_in_residue = 0;
    for (int i = 0; i < protein.atom_count; i++) {
        if (protein.atoms[i].chain == chain && protein.atoms[i].res_seq == res_seq) atoms_in_residue++;
    }
    length += snprintf(text + length, text_size - length,
                       "AMINOKISELINA %s %d (%s)\natoma u njoj: %d\n",
                       res_name, res_seq, residue_full_name(res_name), atoms_in_residue);
    if (state.selection_residue >= 0) {
        int structure = protein.residues[state.selection_residue].structure;
        const char* structure_name = "petlja";
        if (structure == STRUCTURE_HELIX) structure_name = "alfa heliks";
        if (structure == STRUCTURE_SHEET) structure_name = "beta list";
        length += snprintf(text + length, text_size - length, "struktura: %s\n", structure_name);
    }

    int residues_in_chain = 0;
    for (int i = 0; i < protein.residue_count; i++) {
        if (protein.residues[i].chain == chain) residues_in_chain++;
    }
    snprintf(text + length, text_size - length,
             "LANAC %c\naminokiselina u lancu: %d\nfajl: %s\n",
             chain, residues_in_chain, file_name(state.file_path));
}
