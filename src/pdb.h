#pragma once
#include <glm/glm.hpp>

#define MAX_ATOMS 100000

// Jedan atom iz ATOM linije PDB fajla.
struct Atom {
    glm::vec3 position;  // koordinate u angstremima
    char element[3];     // "C", "N", "O", "S"...
    char name[5];        // ime atoma u aminokiselini, npr. "CA"
    char res_name[4];    // ime aminokiseline, npr. "GLY"
    char chain;          // oznaka lanca
    int res_seq;         // redni broj aminokiseline u lancu
};

// Sekundarna struktura (iz HELIX i SHEET linija PDB fajla).
enum SecondaryStructure {
    STRUCTURE_COIL,   // petlja, bez posebne strukture
    STRUCTURE_HELIX,  // alfa heliks
    STRUCTURE_SHEET   // beta list
};

// Jedna aminokiselina. Polozaj joj je polozaj njenog C-alfa atoma ("CA").
struct Residue {
    glm::vec3 position;
    char name[4];        // npr. "GLY"
    char chain;
    int res_seq;
    int chain_index;     // koji je ovo lanac po redu (0, 1, 2...)
    int structure;       // SecondaryStructure
};

// Kovalentna veza izmedju dva atoma (indeksi u nizu atoms).
struct Bond {
    int first;
    int second;
};

struct Protein {
    Atom* atoms;         // niz atoma (malloc)
    int atom_count;
    Bond* bonds;         // niz veza (malloc)
    int bond_count;
    Residue* residues;   // niz aminokiselina (malloc), redom kao u fajlu
    int residue_count;
    int chain_count;     // broj lanaca
    glm::vec3 center;    // geometrijski centar svih atoma
    float radius;        // poluprecnik sfere koja obuhvata ceo protein
};

// Cita PDB fajl. Vraca false ako fajl ne moze da se otvori ili nema atoma.
bool pdb_load(const char* path, Protein& protein);
void pdb_free(Protein& protein);

// CPK boja i van der Waals poluprecnik (u angstremima) po elementu.
glm::vec3 element_color(const char* element);
float element_radius(const char* element);
// Boja po grupi aminokiselina (ista grupa = ista boja).
glm::vec3 residue_color(const char* res_name);
// Boja lanca po njegovom rednom broju.
glm::vec3 chain_color(int chain_index);
// Imena za prikaz u panelu.
const char* element_name(const char* element);
const char* residue_full_name(const char* res_name);