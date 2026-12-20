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

// Kovalentni poluprecnik (u angstremima): koliko "dalek" moze da bude vezani atom.
static float covalent_radius(const char* element) {
    if (strcmp(element, "H") == 0) return 0.31f;
    if (strcmp(element, "C") == 0) return 0.76f;
    if (strcmp(element, "N") == 0) return 0.71f;
    if (strcmp(element, "O") == 0) return 0.66f;
    if (strcmp(element, "S") == 0) return 1.05f;
    return 1.20f;
}

// PDB ne navodi sve veze, pa ih racunamo iz rastojanja: dva atoma su vezana
// ako su blizi od zbira kovalentnih poluprecnika (plus mala tolerancija).
static bool are_bonded(const Atom& a, const Atom& b) {
    if (strcmp(a.element, "H") == 0 && strcmp(b.element, "H") == 0) return false;
    float distance = glm::length(a.position - b.position);
    float max_distance = covalent_radius(a.element) + covalent_radius(b.element) + 0.45f;
    return distance > 0.4f && distance < max_distance;
}

// Proverava svaki par atoma jednom (j pocinje od i + 1).
static void find_bonds(Protein& protein) {
    int capacity = protein.atom_count * 4;
    protein.bonds = (Bond*)malloc(capacity * sizeof(Bond));
    protein.bond_count = 0;

    for (int i = 0; i < protein.atom_count; i++) {
        for (int j = i + 1; j < protein.atom_count; j++) {
            if (protein.bond_count == capacity) return;
            if (are_bonded(protein.atoms[i], protein.atoms[j])) {
                protein.bonds[protein.bond_count].first = i;
                protein.bonds[protein.bond_count].second = j;
                protein.bond_count++;
            }
        }
    }
}

// Opsezi sekundarne strukture procitani iz HELIX i SHEET linija.
#define MAX_RANGES 2000
struct StructureRange {
    char chain;
    int first;
    int last;
    int structure;
};
static StructureRange ranges[MAX_RANGES];
static int range_count = 0;

static void add_range(char chain, int first, int last, int structure) {
    if (range_count == MAX_RANGES) return;
    ranges[range_count].chain = chain;
    ranges[range_count].first = first;
    ranges[range_count].last = last;
    ranges[range_count].structure = structure;
    range_count++;
}

// Kolone u PDB formatu: HELIX ima lanac na 20 i brojeve na 22 i 34,
// a SHEET ima lanac na 22 i brojeve na 23 i 34 (brojeve kolona citamo od 1).
static void read_structure_line(const char* line) {
    if (strlen(line) < 37) return;
    if (strncmp(line, "HELIX ", 6) == 0) {
        add_range(line[19], (int)read_number(line, 21, 4), (int)read_number(line, 33, 4), STRUCTURE_HELIX);
    } else if (strncmp(line, "SHEET ", 6) == 0) {
        add_range(line[21], (int)read_number(line, 22, 4), (int)read_number(line, 33, 4), STRUCTURE_SHEET);
    }
}

// Sekundarna struktura aminokiseline (petlja ako je nijedan opseg ne obuhvata).
static int structure_of(char chain, int res_seq) {
    for (int i = 0; i < range_count; i++) {
        if (ranges[i].chain == chain && res_seq >= ranges[i].first && res_seq <= ranges[i].last) {
            return ranges[i].structure;
        }
    }
    return STRUCTURE_COIL;
}

// Svaka aminokiselina ima tacno jedan atom "CA", pa za svaki takav atom
// pravimo jednu aminokiselinu.
static void find_residues(Protein& protein) {
    protein.residues = (Residue*)malloc(protein.atom_count * sizeof(Residue));
    protein.residue_count = 0;
    int chain_count = 0;

    for (int i = 0; i < protein.atom_count; i++) {
        const Atom& atom = protein.atoms[i];
        if (strcmp(atom.name, "CA") != 0) continue;

        Residue residue = {};
        residue.position = atom.position;
        strcpy(residue.name, atom.res_name);
        residue.chain = atom.chain;
        residue.res_seq = atom.res_seq;
        residue.structure = structure_of(atom.chain, atom.res_seq);

        // Lanac je "novi" ako ga nijedna ranija aminokiselina nema.
        residue.chain_index = chain_count;
        for (int j = 0; j < protein.residue_count; j++) {
            if (protein.residues[j].chain == atom.chain) residue.chain_index = protein.residues[j].chain_index;
        }
        if (residue.chain_index == chain_count) chain_count++;

        protein.residues[protein.residue_count] = residue;
        protein.residue_count++;
    }
}

// Broji razlicite oznake lanaca.
static int count_chains(const Protein& protein) {
    bool seen[256] = {};
    int count = 0;
    for (int i = 0; i < protein.atom_count; i++) {
        unsigned char chain = (unsigned char)protein.atoms[i].chain;
        if (!seen[chain]) {
            seen[chain] = true;
            count++;
        }
    }
    return count;
}

bool pdb_load(const char* path, Protein& protein) {
    FILE* file = fopen(path, "r");
    if (!file) {
        printf("Ne mogu da otvorim PDB fajl: %s\n", path);
        return false;
    }
    protein = {};
    protein.atoms = (Atom*)malloc(MAX_ATOMS * sizeof(Atom));
    range_count = 0;

    char line[256];
    while (fgets(line, sizeof(line), file) && protein.atom_count < MAX_ATOMS) {
        if (strncmp(line, "ENDMDL", 6) == 0) break; // samo prvi model
        read_structure_line(line);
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

    find_bonds(protein);
    find_residues(protein);
    protein.chain_count = count_chains(protein);
    return true;
}

void pdb_free(Protein& protein) {
    free(protein.atoms);
    free(protein.bonds);
    free(protein.residues);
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

glm::vec3 residue_color(const char* res_name) {
    // Hidrofobne (ne vole vodu): narandzasta
    const char* hydrophobic[] = {"ALA", "VAL", "LEU", "ILE", "MET", "PHE", "TRP", "PRO"};
    for (int i = 0; i < 8; i++) {
        if (strcmp(res_name, hydrophobic[i]) == 0) return {0.95f, 0.60f, 0.15f};
    }
    // Polarne (bez naelektrisanja): zelena
    const char* polar[] = {"SER", "THR", "ASN", "GLN", "TYR", "CYS"};
    for (int i = 0; i < 6; i++) {
        if (strcmp(res_name, polar[i]) == 0) return {0.30f, 0.75f, 0.35f};
    }
    // Pozitivno naelektrisane: plava
    const char* positive[] = {"LYS", "ARG", "HIS"};
    for (int i = 0; i < 3; i++) {
        if (strcmp(res_name, positive[i]) == 0) return {0.20f, 0.40f, 1.00f};
    }
    // Negativno naelektrisane: crvena
    if (strcmp(res_name, "ASP") == 0 || strcmp(res_name, "GLU") == 0) return {1.00f, 0.20f, 0.20f};
    // Glicin (nema bocni lanac): bela
    if (strcmp(res_name, "GLY") == 0) return {0.90f, 0.90f, 0.90f};
    return {0.80f, 0.40f, 0.80f}; // ostalo: ljubicasta
}

glm::vec3 chain_color(int chain_index) {
    const glm::vec3 colors[8] = {
        {0.90f, 0.15f, 0.15f},  // crvena
        {0.15f, 0.25f, 0.90f},  // plava
        {0.20f, 0.75f, 0.30f},  // zelena
        {0.95f, 0.75f, 0.10f},  // zuta
        {0.10f, 0.75f, 0.85f},  // cijan
        {0.85f, 0.30f, 0.85f},  // ljubicasta
        {0.95f, 0.55f, 0.15f},  // narandzasta
        {0.65f, 0.65f, 0.65f}   // siva
    };
    return colors[chain_index % 8];
}

const char* element_name(const char* element) {
    if (strcmp(element, "H") == 0) return "vodonik";
    if (strcmp(element, "C") == 0) return "ugljenik";
    if (strcmp(element, "N") == 0) return "azot";
    if (strcmp(element, "O") == 0) return "kiseonik";
    if (strcmp(element, "S") == 0) return "sumpor";
    if (strcmp(element, "P") == 0) return "fosfor";
    if (strcmp(element, "Fe") == 0) return "gvozdje";
    if (strcmp(element, "Zn") == 0) return "cink";
    if (strcmp(element, "Ca") == 0) return "kalcijum";
    if (strcmp(element, "Mg") == 0) return "magnezijum";
    return "nepoznat element";
}

const char* residue_full_name(const char* res_name) {
    const char* codes[20] = {"ALA", "ARG", "ASN", "ASP", "CYS", "GLN", "GLU", "GLY", "HIS", "ILE",
                             "LEU", "LYS", "MET", "PHE", "PRO", "SER", "THR", "TRP", "TYR", "VAL"};
    const char* names[20] = {"alanin", "arginin", "asparagin", "aspartat", "cistein", "glutamin", "glutamat",
                             "glicin", "histidin", "izoleucin", "leucin", "lizin", "metionin", "fenilalanin",
                             "prolin", "serin", "treonin", "triptofan", "tirozin", "valin"};
    for (int i = 0; i < 20; i++) {
        if (strcmp(res_name, codes[i]) == 0) return names[i];
    }
    return "nepoznata";
}
