#include "rendering.h"
#include <glad/gl.h>
#include <cstdio>
#include <cstdlib>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

static GLuint program = 0;

// Sfera (jedna, zajednicka za sve atome)
static GLuint sphere_vao = 0, sphere_vbo = 0, sphere_ebo = 0;
static int sphere_index_count = 0;

// Podaci po instanci (jedan atom = jedna instanca): 16 floatova matrica + 3 floata boja
static GLuint instance_vbo = 0;
static int instance_count = 0;
static float built_scale = -1.0f; // za koju skalu su trenutno napravljene instance
#define INSTANCE_FLOATS 19

// ---------- Ucitavanje i kompajliranje shadera (isto kao na vezbama) ----------

static GLuint compile_shader(GLenum type, const char* filename) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", RG_SHADER_DIR, filename);
    FILE* file = fopen(path, "rb");
    if (!file) {
        printf("Ne mogu da otvorim shader: %s\n", path);
        return 0;
    }
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    rewind(file);
    char* source = (char*)malloc((size_t)length + 1);
    size_t count = fread(source, 1, (size_t)length, file);
    fclose(file);
    source[count] = 0;

    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    free(source);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        printf("%s\n%s\n", path, log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static GLuint make_program() {
    GLuint vertex = compile_shader(GL_VERTEX_SHADER, "atoms.vert");
    GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, "atoms.frag");
    if (!vertex || !fragment) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return 0;
    }
    GLuint result = glCreateProgram();
    glAttachShader(result, vertex);
    glAttachShader(result, fragment);
    glLinkProgram(result);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint ok = 0;
    glGetProgramiv(result, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(result, sizeof(log), NULL, log);
        printf("Povezivanje programa: %s\n", log);
        glDeleteProgram(result);
        return 0;
    }
    return result;
}

static void set_vector(const char* name, glm::vec3 v) {
    glUniform3f(glGetUniformLocation(program, name), v.x, v.y, v.z);
}
static void set_matrix(const char* name, const glm::mat4& m) {
    glUniformMatrix4fv(glGetUniformLocation(program, name), 1, GL_FALSE, glm::value_ptr(m));
}

// ---------- Sfera ----------

// Jedinicna sfera. Svako teme ima 6 floatova: pozicija (x, y, z) i normala (nx, ny, nz).
// theta ide od 0 (severni pol) do pi (juzni pol), phi oko Y ose:
//   x = sin(theta) * cos(phi),  y = cos(theta),  z = sin(theta) * sin(phi)
static void create_sphere(int stacks, int slices) {
    const float pi = 3.14159265358979f;
    int vertex_count = (stacks + 1) * (slices + 1);
    sphere_index_count = stacks * slices * 6;
    float* vertices = (float*)malloc(vertex_count * 6 * sizeof(float));
    unsigned int* indices = (unsigned int*)malloc(sphere_index_count * sizeof(unsigned int));

    int v = 0;
    for (int i = 0; i <= stacks; i++) {
        float theta = pi * (float)i / (float)stacks;
        for (int j = 0; j <= slices; j++) {
            float phi = 2.0f * pi * (float)j / (float)slices;
            float x = glm::sin(theta) * glm::cos(phi);
            float y = glm::cos(theta);
            float z = glm::sin(theta) * glm::sin(phi);
            vertices[v++] = x; vertices[v++] = y; vertices[v++] = z; // pozicija
            vertices[v++] = x; vertices[v++] = y; vertices[v++] = z; // normala (za jedinicnu sferu ista)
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

    glGenVertexArrays(1, &sphere_vao);
    glGenBuffers(1, &sphere_vbo);
    glGenBuffers(1, &sphere_ebo);
    glBindVertexArray(sphere_vao);
    glBindBuffer(GL_ARRAY_BUFFER, sphere_vbo);
    glBufferData(GL_ARRAY_BUFFER, vertex_count * 6 * sizeof(float), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphere_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sphere_index_count * sizeof(unsigned int), indices, GL_STATIC_DRAW);
    // location 0 = pozicija, location 1 = normala
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    free(vertices);
    free(indices);
}

// ---------- Instance (po jedna za svaki atom) ----------

static void create_instance_buffer() {
    glGenBuffers(1, &instance_vbo);
    glBindVertexArray(sphere_vao);
    glBindBuffer(GL_ARRAY_BUFFER, instance_vbo);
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
}

// Za svaki atom pravimo matricu: translacija na poziciju atoma * skaliranje na radijus atoma.
static void rebuild_instances(const Protein& protein, float scale) {
    float* data = (float*)malloc(protein.atom_count * INSTANCE_FLOATS * sizeof(float));
    for (int i = 0; i < protein.atom_count; i++) {
        const Atom& atom = protein.atoms[i];
        float radius = element_radius(atom.element) * scale;
        glm::mat4 model = glm::translate(glm::mat4(1.0f), atom.position);
        model = glm::scale(model, glm::vec3(radius));
        glm::vec3 color = element_color(atom.element);

        float* out = data + i * INSTANCE_FLOATS;
        const float* m = glm::value_ptr(model);
        for (int k = 0; k < 16; k++) out[k] = m[k];
        out[16] = color.x; out[17] = color.y; out[18] = color.z;
    }
    glBindBuffer(GL_ARRAY_BUFFER, instance_vbo);
    glBufferData(GL_ARRAY_BUFFER, protein.atom_count * INSTANCE_FLOATS * sizeof(float), data, GL_DYNAMIC_DRAW);
    instance_count = protein.atom_count;
    built_scale = scale;
    free(data);
}

// ---------- Inicijalizacija ----------

bool rendering_init() {
    program = make_program();
    if (!program) return false;
    create_sphere(20, 28);
    create_instance_buffer();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
    return glGetError() == GL_NO_ERROR;
}

void rendering_reload() {
    GLuint fresh = make_program();
    if (!fresh) return; // ostaje stari program ako novi ne prolazi
    glDeleteProgram(program);
    program = fresh;
}

void rendering_cleanup() {
    glDeleteBuffers(1, &sphere_vbo);
    glDeleteBuffers(1, &sphere_ebo);
    glDeleteBuffers(1, &instance_vbo);
    glDeleteVertexArrays(1, &sphere_vao);
    glDeleteProgram(program);
}

// ---------- Crtanje ----------

void rendering_draw(const State& state, int width, int height) {
    // Ako se skala promenila (taster 1/2), ponovo napunimo bafer instanci.
    if (state.atom_scale != built_scale) rebuild_instances(state.protein, state.atom_scale);

    glViewport(0, 0, width, height);
    glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, state.wireframe ? GL_LINE : GL_FILL);

    glUseProgram(program);
    float aspect = (float)width / (float)height;
    // Protein je velik desetak do stotinak angstrema, pa je far plane veliki.
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspect, 1.0f, 2000.0f);
    glm::vec3 camera_pos = camera_position(state);
    glm::mat4 view = glm::lookAt(camera_pos, state.camera_target, glm::vec3(0, 1, 0));
    set_matrix("uProjection", projection);
    set_matrix("uView", view);

    // Svetlo je pomereno u odnosu na kameru srazmerno rastojanju.
    glm::vec3 light = camera_pos + state.camera_distance * glm::vec3(0.3f, 0.5f, 0.0f);
    set_vector("uCameraPosition", camera_pos);
    set_vector("uLightPosition", light);

    // Svi atomi jednim pozivom.
    glBindVertexArray(sphere_vao);
    glDrawElementsInstanced(GL_TRIANGLES, sphere_index_count, GL_UNSIGNED_INT, 0, instance_count);
}