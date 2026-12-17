#include "pdb.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// PDB je tekstualni format sa FIKSNIM kolonama (brojanje od 1):
//   1-6   "ATOM  "          13-16 ime atoma      17 altLoc
//   18-20 ime aminokiseline 22    lanac          23-26 redni broj
//   31-38 x   39-46 y   47-54 z                  77-78 element
// U kodu su indeksi od 0, pa je kolona K na indeksu K-1.

// Broj iz linije: kopiramo 'length' karaktera od 'first' i pretvorimo u float.
static float read_number(const char* line, int first, int length) {
    char text[16] = {};
    strncpy(text, line + first, length);
    return (float)atof(text);
}

// Tekst iz linije bez razmaka (npr. " CA " -> "CA").
static void read_text(const char* line, int first, int length, char* out) {
    int count = 0;
    for (int i = 0; i < length && line[first + i] != 0; i++) {
        if (line[first + i] != ' ' && line[first + i] != '\n' && line[first + i] != '\r') {
            out[count] = line[first + i];
            count++;
        }
    }
    out[count] = 0;
}

bool pdb_load(const char* path, Protein& protein) {
    FILE* file = fopen(path, "r");
    if (!file) {
        printf("Ne mogu da otvorim PDB fajl: %s\n", path);
        return false;
    }
    protein = {};
    protein.atoms = (Atom*)malloc(MAX_ATOMS * sizeof(Atom));

    char line[256];
    while (fgets(line, sizeof(line), file) && protein.atom_count < MAX_ATOMS) {
        if (strncmp(line, "ENDMDL", 6) == 0) break; // samo prvi model
        if (strncmp(line, "ATOM  ", 6) != 0) continue;
        if (strlen(line) < 54) continue;
        if (line[16] != ' ' && line[16] != 'A') continue; // alternativne pozicije preskacemo

        Atom atom = {};
        read_text(line, 12, 4, atom.name);
        read_text(line, 17, 3, atom.res_name);
        atom.chain = line[21];
        atom.res_seq = (int)read_number(line, 22, 4);
        atom.position = {read_number(line, 30, 8), read_number(line, 38, 8), read_number(line, 46, 8)};

        read_text(line, 76, 2, atom.element);
        if (atom.element[0] == 0) {
            // Ako nema kolone sa elementom, uzmi prvo slovo imena atoma.
            atom.element[0] = atom.name[0];
        }
        // Normalizuj: prvo slovo veliko, drugo malo (npr. "FE" -> "Fe").
        atom.element[0] = (char)toupper(atom.element[0]);
        if (atom.element[1] != 0) atom.element[1] = (char)tolower(atom.element[1]);

        protein.atoms[protein.atom_count] = atom;
        protein.atom_count++;
    }
    fclose(file);

    if (protein.atom_count == 0) {
        printf("PDB fajl nema ATOM linija: %s\n", path);
        pdb_free(protein);
        return false;
    }

    // Centar = prosek koordinata; radijus = najdalji atom + sirina atoma.
    glm::vec3 sum(0.0f);
    for (int i = 0; i < protein.atom_count; i++) sum += protein.atoms[i].position;
    protein.center = sum / (float)protein.atom_count;
    float max_distance = 0.0f;
    for (int i = 0; i < protein.atom_count; i++) {
        float d = glm::length(protein.atoms[i].position - protein.center);
        if (d > max_distance) max_distance = d;
    }
    protein.radius = max_distance + 2.0f;
    return true;
}

void pdb_free(Protein& protein) {
    free(protein.atoms);
    protein = {};
}

glm::vec3 element_color(const char* element) {
    if (strcmp(element, "C") == 0) return {0.60f, 0.60f, 0.60f}; // siva
    if (strcmp(element, "N") == 0) return {0.20f, 0.40f, 1.00f}; // plava
    if (strcmp(element, "O") == 0) return {1.00f, 0.20f, 0.20f}; // crvena
    if (strcmp(element, "S") == 0) return {1.00f, 0.85f, 0.20f}; // zuta
    if (strcmp(element, "H") == 0) return {0.95f, 0.95f, 0.95f}; // bela
    return {0.80f, 0.40f, 0.80f};                                  // ostalo: ljubicasta
}

float element_radius(const char* element) {
    if (strcmp(element, "H") == 0) return 1.10f;
    if (strcmp(element, "C") == 0) return 1.70f;
    if (strcmp(element, "N") == 0) return 1.55f;
    if (strcmp(element, "O") == 0) return 1.52f;
    if (strcmp(element, "S") == 0) return 1.80f;
    return 1.80f;
}