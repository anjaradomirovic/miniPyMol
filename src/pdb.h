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

struct Protein {
    Atom* atoms;         // niz atoma (malloc)
    int atom_count;
    glm::vec3 center;    // geometrijski centar svih atoma
    float radius;        // poluprecnik sfere koja obuhvata ceo protein
};

// Cita PDB fajl. Vraca false ako fajl ne moze da se otvori ili nema atoma.
bool pdb_load(const char* path, Protein& protein);
void pdb_free(Protein& protein);

// CPK boja i van der Waals poluprecnik (u angstremima) po elementu.
glm::vec3 element_color(const char* element);
float element_radius(const char* element);