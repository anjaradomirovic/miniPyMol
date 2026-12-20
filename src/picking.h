#pragma once
#include "update.h"

// Zrak iz kamere kroz tacku na ekranu.
struct Ray {
    glm::vec3 origin;
    glm::vec3 direction;  // jedinicni vektor
};

// Pretvara tacku na ekranu (u pikselima scene, (0, 0) je gore levo) u zrak.
Ray make_ray(const State& state, float pixel_x, float pixel_y, int scene_width, int scene_height);

// Bira objekat ispod pokazivaca i upisuje ga u state.selection_atom / state.selection_residue.
// Sta se bira zavisi od prikaza. Ako nista nije pogodjeno, izbor se ponistava.
void pick(State& state, float pixel_x, float pixel_y, int scene_width, int scene_height);

// Indeks aminokiseline kojoj atom pripada (-1 ako je nema).
int residue_of_atom(const Protein& protein, int atom_index);

// Tekst sa informacijama o izabranom objektu (vise redova). Prazan ako nista nije izabrano.
void describe_selection(const State& state, char* text, int text_size);
