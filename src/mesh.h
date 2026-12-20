#pragma once
#include <glad/gl.h>

// Po instanci: 16 floatova matrica + 3 floata boja
#define INSTANCE_FLOATS 19

// Jedan oblik (sfera ili cilindar) i sve njegove instance.
struct Mesh {
    GLuint vao;
    GLuint vbo;            // temena: pozicija + normala
    GLuint ebo;            // indeksi trouglova
    GLuint instance_vbo;   // matrica + boja po instanci
    int index_count;
    int instance_count;
};

// Jedinicna sfera (poluprecnik 1, centar u koordinatnom pocetku).
Mesh create_sphere_mesh(int stacks, int slices);
// Jedinicni cilindar: poluprecnik 1, od y = 0 do y = 1.
Mesh create_cylinder_mesh(int slices);

// data ima instance_count * INSTANCE_FLOATS floatova.
void mesh_set_instances(Mesh& mesh, const float* data, int instance_count);
void mesh_draw(const Mesh& mesh);
void mesh_delete(Mesh& mesh);
