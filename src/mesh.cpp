#include "mesh.h"
#include <cstdlib>
#include <glm/glm.hpp>

static const float PI = 3.14159265358979f;

// Salje temena i indekse na GPU i podesava sve atribute.
// Svako teme ima 6 floatova: pozicija (x, y, z) i normala (nx, ny, nz).
static Mesh upload_mesh(const float* vertices, int vertex_count, const unsigned int* indices, int index_count) {
    Mesh mesh = {};
    mesh.index_count = index_count;

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glGenBuffers(1, &mesh.instance_vbo);
    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertex_count * 6 * sizeof(float), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, index_count * sizeof(unsigned int), indices, GL_STATIC_DRAW);
    // location 0 = pozicija, location 1 = normala
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.instance_vbo);
    int stride = INSTANCE_FLOATS * sizeof(float);
    // mat4 ne moze u jedan atribut (najvise vec4), pa zauzima 4 lokacije: 2, 3, 4, 5.
    // Svaka lokacija je jedna kolona matrice.
    for (int i = 0; i < 4; i++) {
        glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, stride, (void*)(i * 4 * sizeof(float)));
        glEnableVertexAttribArray(2 + i);
        glVertexAttribDivisor(2 + i, 1); // 1 = menja se po INSTANCI, a ne po temenu
    }
    // boja: lokacija 6, nalazi se posle 16 floatova matrice
    glVertexAttribPointer(6, 3, GL_FLOAT, GL_FALSE, stride, (void*)(16 * sizeof(float)));
    glEnableVertexAttribArray(6);
    glVertexAttribDivisor(6, 1);

    glBindVertexArray(0);
    return mesh;
}

// Upisuje jedno teme (pozicija + normala) i pomera brojac v.
static void add_vertex(float* vertices, int& v, glm::vec3 position, glm::vec3 normal) {
    vertices[v++] = position.x; vertices[v++] = position.y; vertices[v++] = position.z;
    vertices[v++] = normal.x;   vertices[v++] = normal.y;   vertices[v++] = normal.z;
}

// theta ide od 0 (severni pol) do pi (juzni pol), phi oko Y ose:
//   x = sin(theta) * cos(phi),  y = cos(theta),  z = sin(theta) * sin(phi)
Mesh create_sphere_mesh(int stacks, int slices) {
    int vertex_count = (stacks + 1) * (slices + 1);
    int index_count = stacks * slices * 6;
    float* vertices = (float*)malloc(vertex_count * 6 * sizeof(float));
    unsigned int* indices = (unsigned int*)malloc(index_count * sizeof(unsigned int));

    int v = 0;
    for (int i = 0; i <= stacks; i++) {
        float theta = PI * (float)i / (float)stacks;
        for (int j = 0; j <= slices; j++) {
            float phi = 2.0f * PI * (float)j / (float)slices;
            glm::vec3 point(glm::sin(theta) * glm::cos(phi),
                            glm::cos(theta),
                            glm::sin(theta) * glm::sin(phi));
            add_vertex(vertices, v, point, point); // za jedinicnu sferu normala = pozicija
        }
    }

    // Svaki "cetvorougao" izmedju dva susedna pojasa = 2 trougla (CCW gledano spolja).
    int row = slices + 1;
    int k = 0;
    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < slices; j++) {
            unsigned int a = i * row + j;   // gore-levo
            unsigned int b = a + row;       // dole-levo
            unsigned int c = a + 1;         // gore-desno
            unsigned int d = b + 1;         // dole-desno
            indices[k++] = a; indices[k++] = c; indices[k++] = b;
            indices[k++] = c; indices[k++] = d; indices[k++] = b;
        }
    }

    Mesh mesh = upload_mesh(vertices, vertex_count, indices, index_count);
    free(vertices);
    free(indices);
    return mesh;
}

// Samo omotac, bez poklopaca: krajevi veza su sakriveni unutar kuglica.
Mesh create_cylinder_mesh(int slices) {
    int vertex_count = (slices + 1) * 2;
    int index_count = slices * 6;
    float* vertices = (float*)malloc(vertex_count * 6 * sizeof(float));
    unsigned int* indices = (unsigned int*)malloc(index_count * sizeof(unsigned int));

    // Za svaki ugao dva temena: donje (y = 0) i gornje (y = 1).
    int v = 0;
    for (int j = 0; j <= slices; j++) {
        float phi = 2.0f * PI * (float)j / (float)slices;
        glm::vec3 normal(glm::cos(phi), 0.0f, glm::sin(phi));
        add_vertex(vertices, v, normal, normal);
        add_vertex(vertices, v, normal + glm::vec3(0.0f, 1.0f, 0.0f), normal);
    }

    int k = 0;
    for (int j = 0; j < slices; j++) {
        unsigned int bottom = j * 2;
        unsigned int top = bottom + 1;
        unsigned int next_bottom = bottom + 2;
        unsigned int next_top = bottom + 3;
        indices[k++] = bottom; indices[k++] = top; indices[k++] = next_bottom;
        indices[k++] = next_bottom; indices[k++] = top; indices[k++] = next_top;
    }

    Mesh mesh = upload_mesh(vertices, vertex_count, indices, index_count);
    free(vertices);
    free(indices);
    return mesh;
}

void mesh_set_instances(Mesh& mesh, const float* data, int instance_count) {
    glBindBuffer(GL_ARRAY_BUFFER, mesh.instance_vbo);
    glBufferData(GL_ARRAY_BUFFER, instance_count * INSTANCE_FLOATS * sizeof(float), data, GL_STATIC_DRAW);
    mesh.instance_count = instance_count;
}

void mesh_draw(const Mesh& mesh) {
    glBindVertexArray(mesh.vao);
    glDrawElementsInstanced(GL_TRIANGLES, mesh.index_count, GL_UNSIGNED_INT, 0, mesh.instance_count);
}

void mesh_delete(Mesh& mesh) {
    glDeleteBuffers(1, &mesh.vbo);
    glDeleteBuffers(1, &mesh.ebo);
    glDeleteBuffers(1, &mesh.instance_vbo);
    glDeleteVertexArrays(1, &mesh.vao);
    mesh = {};
}
