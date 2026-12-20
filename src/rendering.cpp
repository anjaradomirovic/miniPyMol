#include "rendering.h"
#include "mesh.h"
#include "settings.h"
#include <glad/gl.h>
#include <cstdio>
#include <cstdlib>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

static GLuint program = 0;

// Objekti za crtanje. Prave se jednom, pre glavne petlje.
static Mesh residue_spheres = {};     // prikaz 1: atomi obojeni po aminokiselini
static Mesh ball_spheres = {};        // prikaz 2: atomi
static Mesh bond_cylinders = {};      // prikaz 2: veze
static Mesh backbone_cylinders = {};  // prikaz 3: kratki delovi krive
static Mesh backbone_spheres = {};    // prikaz 3: popunjavaju spojeve
static Mesh ribbon_cylinders = {};    // prikaz 4: trake
static Mesh chain_highlight = {};     // izabrani lanac u prikazu 4 (veca, svetlija traka)
static int highlighted_chain = -2;    // za koji lanac su instance trenutno napravljene
static Mesh highlight_spheres = {};   // izabrani objekat (instance se prave u svakom frejmu)

#define HIGHLIGHT_COLOR glm::vec3(1.0f, 0.25f, 0.85f)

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

// ---------- Instance (matrica + boja za svaki objekat) ----------

// Upisuje jednu instancu u niz: 16 floatova matrice pa 3 floata boje.
static void write_instance(float* data, int index, const glm::mat4& model, glm::vec3 color) {
    float* out = data + index * INSTANCE_FLOATS;
    const float* m = glm::value_ptr(model);
    for (int k = 0; k < 16; k++) out[k] = m[k];
    out[16] = color.x;
    out[17] = color.y;
    out[18] = color.z;
}

// Za svaki atom: translacija na poziciju atoma * skaliranje na poluprecnik atoma.
// Boja zavisi od elementa ili od aminokiseline kojoj atom pripada.
static void create_atom_instances(Mesh& mesh, const Protein& protein, float scale, bool color_by_residue) {
    float* data = (float*)malloc(protein.atom_count * INSTANCE_FLOATS * sizeof(float));
    for (int i = 0; i < protein.atom_count; i++) {
        const Atom& atom = protein.atoms[i];
        float radius = element_radius(atom.element) * scale;
        glm::mat4 model = glm::translate(glm::mat4(1.0f), atom.position);
        model = glm::scale(model, glm::vec3(radius));

        glm::vec3 color = element_color(atom.element);
        if (color_by_residue) color = residue_color(atom.res_name);
        write_instance(data, i, model, color);
    }
    mesh_set_instances(mesh, data, protein.atom_count);
    free(data);
}

// Matrica koja jedinicni cilindar (od y = 0 do y = 1) postavlja od tacke start do tacke end.
// Redosled primene na teme: skaliranje, pa rotacija, pa translacija.
static glm::mat4 cylinder_matrix(glm::vec3 start, glm::vec3 end, float radius) {
    glm::vec3 up(0.0f, 1.0f, 0.0f);
    float length = glm::length(end - start);
    glm::vec3 direction = (end - start) / length;

    glm::mat4 model = glm::translate(glm::mat4(1.0f), start);

    // Osa rotacije je normalna na "gore" i na pravac veze, a ugao je ugao izmedju njih.
    glm::vec3 axis = glm::cross(up, direction);
    float cosine = glm::clamp(glm::dot(up, direction), -1.0f, 1.0f);
    if (glm::length(axis) > 0.0001f) {
        model = glm::rotate(model, glm::acos(cosine), glm::normalize(axis));
    } else if (cosine < 0.0f) {
        // Veza gleda tacno nadole: vektorski proizvod je nula, pa rucno biramo osu.
        model = glm::rotate(model, glm::radians(180.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    return glm::scale(model, glm::vec3(radius, length, radius));
}

// Svaka veza su DVA cilindra: svaka polovina ima boju svog atoma.
static void create_bond_instances(Mesh& mesh, const Protein& protein) {
    int count = protein.bond_count * 2;
    float* data = (float*)malloc(count * INSTANCE_FLOATS * sizeof(float));
    for (int i = 0; i < protein.bond_count; i++) {
        const Atom& first = protein.atoms[protein.bonds[i].first];
        const Atom& second = protein.atoms[protein.bonds[i].second];
        glm::vec3 middle = 0.5f * (first.position + second.position);

        glm::mat4 first_half = cylinder_matrix(first.position, middle, BOND_RADIUS);
        glm::mat4 second_half = cylinder_matrix(middle, second.position, BOND_RADIUS);
        write_instance(data, 2 * i, first_half, element_color(first.element));
        write_instance(data, 2 * i + 1, second_half, element_color(second.element));
    }
    mesh_set_instances(mesh, data, count);
    free(data);
}

// ---------- Kicma (Catmull-Rom spline) ----------

// Tacka na krivoj izmedju p1 i p2, za t od 0 do 1. Kriva prolazi kroz p1 i p2,
// a susedne tacke p0 i p3 odredjuju pravac u kome ulazi i izlazi.
static glm::vec3 catmull_rom(glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    return 0.5f * (2.0f * p1
                   + (p2 - p0) * t
                   + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2
                   + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t3);
}

// Da li su aminokiseline i i i + 1 susedne u istom lancu?
// Susedni C-alfa atomi su na oko 3.8 angstrema; veci razmak znaci prekid.
static bool is_connected(const Protein& protein, int i) {
    if (i < 0 || i + 1 >= protein.residue_count) return false;
    const Residue& a = protein.residues[i];
    const Residue& b = protein.residues[i + 1];
    return a.chain == b.chain && glm::length(b.position - a.position) < 4.5f;
}

// Krivu aproksimiramo kratkim cilindrima, a na spojeve stavljamo sfere.
static void create_backbone_instances(Mesh& cylinders, Mesh& spheres, const Protein& protein) {
    int max_pieces = protein.residue_count * SPLINE_STEPS;
    float* cylinder_data = (float*)malloc(max_pieces * INSTANCE_FLOATS * sizeof(float));
    float* sphere_data = (float*)malloc(max_pieces * 2 * INSTANCE_FLOATS * sizeof(float));
    int cylinder_count = 0;
    int sphere_count = 0;

    for (int i = 0; i < protein.residue_count; i++) {
        if (!is_connected(protein, i)) continue;

        // Cetiri kontrolne tacke. Na kraju lanca ponavljamo krajnju tacku.
        glm::vec3 p1 = protein.residues[i].position;
        glm::vec3 p2 = protein.residues[i + 1].position;
        glm::vec3 p0 = p1;
        glm::vec3 p3 = p2;
        if (is_connected(protein, i - 1)) p0 = protein.residues[i - 1].position;
        if (is_connected(protein, i + 1)) p3 = protein.residues[i + 2].position;

        glm::vec3 start = p1;
        for (int step = 1; step <= SPLINE_STEPS; step++) {
            float t = (float)step / (float)SPLINE_STEPS;
            glm::vec3 end = catmull_rom(p0, p1, p2, p3, t);

            // Prva polovina segmenta ima boju prve aminokiseline, druga polovina druge.
            const Residue& residue = protein.residues[step <= SPLINE_STEPS / 2 ? i : i + 1];
            glm::vec3 color = chain_color(residue.chain_index);

            glm::mat4 cylinder = cylinder_matrix(start, end, BACKBONE_RADIUS);
            write_instance(cylinder_data, cylinder_count, cylinder, color);
            cylinder_count++;

            // Sfere na oba kraja dela: popunjavaju spojeve i zatvaraju krajeve cevi.
            glm::mat4 ball = glm::scale(glm::translate(glm::mat4(1.0f), end), glm::vec3(BACKBONE_RADIUS));
            write_instance(sphere_data, sphere_count, ball, color);
            sphere_count++;
            if (step == 1) {
                ball = glm::scale(glm::translate(glm::mat4(1.0f), start), glm::vec3(BACKBONE_RADIUS));
                write_instance(sphere_data, sphere_count, ball, chain_color(protein.residues[i].chain_index));
                sphere_count++;
            }
            start = end;
        }
    }

    mesh_set_instances(cylinders, cylinder_data, cylinder_count);
    mesh_set_instances(spheres, sphere_data, sphere_count);
    free(cylinder_data);
    free(sphere_data);
}

// ---------- Trake (prikaz 4) ----------

// Za svaku aminokiselinu racunamo "stranu" trake: pravac u kome je traka siroka.
// To je binormala krive kroz C-alfa atome (vektorski proizvod dva susedna segmenta).
// U heliksu pokazuje duz ose heliksa, a u listu je u ravni lista, normalno na lanac.
static void compute_ribbon_sides(const Protein& protein, glm::vec3* sides) {
    int count = protein.residue_count;

    for (int i = 0; i < count; i++) {
        sides[i] = glm::vec3(0.0f);
        if (is_connected(protein, i - 1) && is_connected(protein, i)) {
            glm::vec3 before = protein.residues[i].position - protein.residues[i - 1].position;
            glm::vec3 after = protein.residues[i + 1].position - protein.residues[i].position;
            glm::vec3 side = glm::cross(before, after);
            if (glm::length(side) > 0.0001f) sides[i] = glm::normalize(side);
        }
    }

    // Unapred: prazna mesta popunjavamo prethodnom, a znak izjednacavamo sa prethodnom
    // (u listu bi se strana inace okretala naizmenicno, pa bi se traka uvrtala).
    for (int i = 1; i < count; i++) {
        if (!is_connected(protein, i - 1)) continue;
        if (glm::length(sides[i]) == 0.0f) {
            sides[i] = sides[i - 1];
        } else if (glm::dot(sides[i], sides[i - 1]) < 0.0f) {
            sides[i] = -sides[i];
        }
    }
    // Unazad: pocetak lanca prazna mesta uzima od sledeceg.
    for (int i = count - 2; i >= 0; i--) {
        if (is_connected(protein, i) && glm::length(sides[i]) == 0.0f) sides[i] = sides[i + 1];
    }

    // Jedno ublazavanje: prosek sa susedima, da traka ne "drhti" od sumova u koordinatama.
    glm::vec3* smooth = (glm::vec3*)malloc(count * sizeof(glm::vec3));
    for (int i = 0; i < count; i++) {
        glm::vec3 sum = 2.0f * sides[i];
        if (is_connected(protein, i - 1)) sum += sides[i - 1];
        if (is_connected(protein, i)) sum += sides[i + 1];
        smooth[i] = glm::length(sum) > 0.0001f ? glm::normalize(sum) : sides[i];
    }
    for (int i = 0; i < count; i++) sides[i] = smooth[i];
    free(smooth);
}

// Polusirina i poludebljina trake u aminokiselini: heliks i list su ravna traka,
// ostalo je tanka okrugla cev.
static void ribbon_size(const Residue& residue, float& half_width, float& half_thickness) {
    if (residue.structure == STRUCTURE_COIL) {
        half_width = COIL_RADIUS;
        half_thickness = COIL_RADIUS;
    } else {
        half_width = RIBBON_HALF_WIDTH;
        half_thickness = RIBBON_HALF_THICKNESS;
    }
}

// Isti spline kao u kicmi, ali je svaki deo spljosten cilindar. Matrica se pravi direktno
// iz tri ose: x = strana * sirina, y = pravac segmenta, z = normala trake * debljina.
// only_chain: chain_index lanca koji se pravi (-1 = svi lanci).
// grow: za koliko je traka deblja, whiten: koliko su boje pomesane sa belom (0 = prave boje).
static void create_ribbon_instances(Mesh& mesh, const Protein& protein, int only_chain, float grow, float whiten) {
    int max_pieces = protein.residue_count * SPLINE_STEPS;
    float* data = (float*)malloc(max_pieces * INSTANCE_FLOATS * sizeof(float));
    glm::vec3* sides = (glm::vec3*)malloc(protein.residue_count * sizeof(glm::vec3));
    compute_ribbon_sides(protein, sides);
    int count = 0;

    for (int i = 0; i < protein.residue_count; i++) {
        if (!is_connected(protein, i)) continue;
        if (only_chain >= 0 && protein.residues[i].chain_index != only_chain) continue;

        glm::vec3 p1 = protein.residues[i].position;
        glm::vec3 p2 = protein.residues[i + 1].position;
        glm::vec3 p0 = p1;
        glm::vec3 p3 = p2;
        if (is_connected(protein, i - 1)) p0 = protein.residues[i - 1].position;
        if (is_connected(protein, i + 1)) p3 = protein.residues[i + 2].position;

        float width_a, thickness_a, width_b, thickness_b;
        ribbon_size(protein.residues[i], width_a, thickness_a);
        ribbon_size(protein.residues[i + 1], width_b, thickness_b);

        glm::vec3 start = p1;
        for (int step = 1; step <= SPLINE_STEPS; step++) {
            float t = (float)step / (float)SPLINE_STEPS;
            float middle = t - 0.5f / (float)SPLINE_STEPS;  // sredina ovog dela
            glm::vec3 end = catmull_rom(p0, p1, p2, p3, t);

            glm::vec3 direction = end - start;
            glm::vec3 forward = glm::normalize(direction);

            // Strana: mesavina strana dve aminokiseline, normalna na pravac segmenta.
            glm::vec3 side = glm::mix(sides[i], sides[i + 1], middle);
            side = side - forward * glm::dot(side, forward);
            if (glm::length(side) < 0.0001f) {
                // Strana je paralelna sa segmentom: uzmi bilo koji normalan vektor.
                side = glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f));
                if (glm::length(side) < 0.0001f) side = glm::cross(forward, glm::vec3(1.0f, 0.0f, 0.0f));
            }
            side = glm::normalize(side);
            glm::vec3 normal = glm::cross(side, forward);

            float half_width = glm::mix(width_a, width_b, middle) + grow;
            float half_thickness = glm::mix(thickness_a, thickness_b, middle) + grow;

            // Segment produzavamo za pola duzine: susedni delovi se preklapaju,
            // pa na krivinama nema pukotina.
            glm::mat4 model(1.0f);
            model[0] = glm::vec4(side * half_width, 0.0f);
            model[1] = glm::vec4(direction * 1.5f, 0.0f);
            model[2] = glm::vec4(normal * half_thickness, 0.0f);
            model[3] = glm::vec4(start, 1.0f);

            const Residue& residue = protein.residues[step <= SPLINE_STEPS / 2 ? i : i + 1];
            glm::vec3 color = glm::mix(chain_color(residue.chain_index), glm::vec3(1.0f), whiten);
            write_instance(data, count, model, color);
            count++;
            start = end;
        }
    }

    mesh_set_instances(mesh, data, count);
    free(data);
    free(sides);
}

// ---------- Inicijalizacija ----------

static void delete_meshes() {
    mesh_delete(residue_spheres);
    mesh_delete(ball_spheres);
    mesh_delete(bond_cylinders);
    mesh_delete(backbone_cylinders);
    mesh_delete(backbone_spheres);
    mesh_delete(ribbon_cylinders);
    mesh_delete(chain_highlight);
}

void rendering_set_protein(const Protein& protein) {
    delete_meshes(); // objekti prethodnog proteina

    residue_spheres = create_sphere_mesh(20, 28);
    create_atom_instances(residue_spheres, protein, 1.0f, true);

    ball_spheres = create_sphere_mesh(20, 28);
    create_atom_instances(ball_spheres, protein, BALL_SCALE, false);

    bond_cylinders = create_cylinder_mesh(16);
    create_bond_instances(bond_cylinders, protein);

    backbone_cylinders = create_cylinder_mesh(16);
    backbone_spheres = create_sphere_mesh(12, 16);
    create_backbone_instances(backbone_cylinders, backbone_spheres, protein);

    ribbon_cylinders = create_cylinder_mesh(20);
    create_ribbon_instances(ribbon_cylinders, protein, -1, 0.0f, 0.0f);

    chain_highlight = create_cylinder_mesh(20);
    highlighted_chain = -2;  // instance se prave tek kad se neki lanac izabere
}

bool rendering_init() {
    program = make_program();
    if (!program) return false;
    highlight_spheres = create_sphere_mesh(12, 16);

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
    delete_meshes();
    mesh_delete(highlight_spheres);
    glDeleteProgram(program);
}

// ---------- Isticanje izabranog objekta ----------

static void write_highlight(float* data, int index, glm::vec3 position, float radius) {
    glm::mat4 model = glm::scale(glm::translate(glm::mat4(1.0f), position), glm::vec3(radius));
    write_instance(data, index, model, HIGHLIGHT_COLOR);
}

// Pravi sfere koje se crtaju preko izabranog objekta, malo vece od originalnih.
static void update_highlight(const State& state) {
    const Protein& protein = state.protein;
    float* data = (float*)malloc((protein.atom_count + 1) * INSTANCE_FLOATS * sizeof(float));
    int count = 0;

    if (state.view_mode == VIEW_BACKBONE || state.view_mode == VIEW_RIBBON) {
        if (state.selection_residue >= 0) {
            // Traka je siroka, pa sfera mora da bude veca od nje da bi se videla.
            float radius = BACKBONE_RADIUS * 2.0f;
            if (state.view_mode == VIEW_RIBBON) radius = RIBBON_HALF_WIDTH * 1.25f;
            write_highlight(data, count, protein.residues[state.selection_residue].position, radius);
            count++;
        }
    } else if (state.view_mode == VIEW_BALL_AND_STICK) {
        if (state.selection_atom >= 0) {
            const Atom& atom = protein.atoms[state.selection_atom];
            write_highlight(data, count, atom.position, element_radius(atom.element) * BALL_SCALE * 1.4f);
            count++;
        }
    } else if (state.selection_residue >= 0) {
        // Prikaz 1: istice se cela aminokiselina (svi njeni atomi).
        const Residue& residue = protein.residues[state.selection_residue];
        for (int i = 0; i < protein.atom_count; i++) {
            const Atom& atom = protein.atoms[i];
            if (atom.chain == residue.chain && atom.res_seq == residue.res_seq) {
                write_highlight(data, count, atom.position, element_radius(atom.element) * 1.04f);
                count++;
            }
        }
    } else if (state.selection_atom >= 0) {
        const Atom& atom = protein.atoms[state.selection_atom];
        write_highlight(data, count, atom.position, element_radius(atom.element) * 1.04f);
        count++;
    }

    mesh_set_instances(highlight_spheres, data, count);
    free(data);
}

// ---------- Crtanje ----------

void rendering_draw(const State& state, int width, int height) {
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, state.wireframe ? GL_LINE : GL_FILL);

    glUseProgram(program);
    float aspect = (float)width / (float)height;
    glm::mat4 projection = projection_matrix(aspect);
    glm::vec3 camera_pos = camera_position(state);
    glm::mat4 view = view_matrix(state);
    set_matrix("uProjection", projection);
    set_matrix("uView", view);

    // Svetlo je pomereno u odnosu na kameru srazmerno rastojanju.
    glm::vec3 light = camera_pos + state.camera_distance * glm::vec3(0.3f, 0.5f, 0.0f);
    set_vector("uCameraPosition", camera_pos);
    set_vector("uLightPosition", light);

    // Svaki skup objekata crtamo jednim pozivom (instancing).
    if (state.view_mode == VIEW_RESIDUES) {
        mesh_draw(residue_spheres);
    } else if (state.view_mode == VIEW_BALL_AND_STICK) {
        mesh_draw(ball_spheres);
        mesh_draw(bond_cylinders);
    } else if (state.view_mode == VIEW_BACKBONE) {
        mesh_draw(backbone_cylinders);
        mesh_draw(backbone_spheres);
    } else {
        mesh_draw(ribbon_cylinders);
        if (state.selection_chain >= 0) {
            // Izabrani lanac: malo deblja i svetlija traka preko originalne.
            if (highlighted_chain != state.selection_chain) {
                create_ribbon_instances(chain_highlight, state.protein, state.selection_chain, 0.12f, 0.6f);
                highlighted_chain = state.selection_chain;
            }
            mesh_draw(chain_highlight);
        }
    }

    update_highlight(state);
    mesh_draw(highlight_spheres);
}
