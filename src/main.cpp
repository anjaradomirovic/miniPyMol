#include "update.h"
#include "rendering.h"
#include "gui.h"
#include "picking.h"
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>

static GLFWwindow* open_window(int width = 1280, int height = 720);
static Input read_input(GLFWwindow* window);
static void show_status(GLFWwindow* window, const State& state, double dt);
static void on_drop(GLFWwindow* window, int count, const char** paths);

// Tockic misa stize preko callback-a, pa ga samo skupljamo.
static float scroll_accumulated = 0.0f;

// Fajl prevucen na prozor (i njega pamtimo iz callback-a).
static char dropped_path[MAX_PATH_LENGTH] = "";

// Ucitava novi protein. Ako ne uspe, stari ostaje prikazan.
static void load_protein(State& state, const char* path) {
    Protein loaded = {};
    if (!pdb_load(path, loaded)) {
        snprintf(state.message, sizeof(state.message), "Ne mogu da ucitam: %s", file_name(path));
        return;
    }
    pdb_free(state.protein);
    state.protein = loaded;
    state.selection_atom = -1;
    state.selection_residue = -1;
    state.selection_chain = -1;

    // Windows koristi '\\', a mi svuda '/', da bi putanje mogle da se porede.
    snprintf(state.file_path, sizeof(state.file_path), "%s", path);
    for (char* c = state.file_path; *c != 0; c++) {
        if (*c == '\\') *c = '/';
    }

    rendering_set_protein(state.protein);
    reset_camera(state);
    snprintf(state.message, sizeof(state.message), "Ucitan: %s", file_name(path));
    printf("Ucitan %s: %d atoma, %d veza, %d aminokiselina.\n", file_name(path),
           state.protein.atom_count, state.protein.bond_count, state.protein.residue_count);
}

// Da li je otvoreni fajl vec u data/ folderu projekta.
static bool is_in_project(const State& state) {
    return strncmp(state.file_path, RG_DATA_DIR, strlen(RG_DATA_DIR)) == 0;
}

// Kopira otvoreni fajl u data/ folder. Postojeci fajl ne prepisujemo.
static void save_to_project(State& state, FileList& files) {
    char destination[MAX_PATH_LENGTH];
    snprintf(destination, sizeof(destination), "%s/%s", RG_DATA_DIR, file_name(state.file_path));

    if (file_exists(destination)) {
        snprintf(state.message, sizeof(state.message), "U data/ vec postoji fajl sa ovim imenom.");
    } else if (copy_file(state.file_path, destination)) {
        snprintf(state.file_path, sizeof(state.file_path), "%s", destination);
        list_pdb_files(RG_DATA_DIR, files);
        snprintf(state.message, sizeof(state.message), "Sacuvano u projekat.");
    } else {
        snprintf(state.message, sizeof(state.message), "Cuvanje nije uspelo.");
    }
    printf("%s\n", state.message);
}

int main(int argc, char** argv) {
    // PDB fajl: prvi argument ako postoji, inace data/1CRN.pdb
    char path[MAX_PATH_LENGTH];
    if (argc > 1) snprintf(path, sizeof(path), "%s", argv[1]);
    else snprintf(path, sizeof(path), "%s/1CRN.pdb", RG_DATA_DIR);

    GLFWwindow* window = open_window();
    if (!window) return 1;
    if (!rendering_init()) {
        rendering_cleanup();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    gui_init(window); // posle open_window, da ImGui sacuva nase callback funkcije

    State state = {};
    initialize_state(state);
    FileList files = {};
    list_pdb_files(RG_DATA_DIR, files);
    load_protein(state, path);
    printf("Komande: LMB rotacija | tockic zum | 1 aminokiseline | 2 kuglice i veze | 3 kicma | 4 trake | R reset kamere | TAB wireframe | F5 shaderi | ESC izlaz\n");

    double previous = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        double dt = now - previous;
        previous = now;
        glfwPollEvents();
        Input input = read_input(window);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        int window_width, window_height;
        glfwGetWindowSize(window, &window_width, &window_height);
        if (width == 0 || height == 0 || window_width == 0) {
            glfwWaitEvents();
            previous = glfwGetTime();
            continue;
        }

        if (dropped_path[0] != 0) {
            load_protein(state, dropped_path);
            dropped_path[0] = 0;
        }
        if (input.reload_pressed) rendering_reload();
        update(state, input);

        // Protein crtamo levo od panela. Sirinu panela preracunamo u piksele (HiDPI ekrani).
        int panel_pixels = PANEL_WIDTH * width / window_width;
        int scene_width = width - panel_pixels;
        if (scene_width < 1) scene_width = 1;
        if (input.clicked && input.click_x < (float)(window_width - PANEL_WIDTH)) {
            // Koordinate prozora -> pikseli (isto kao sirina panela iznad).
            float pixel_x = input.click_x * (float)width / (float)window_width;
            float pixel_y = input.click_y * (float)height / (float)window_height;
            pick(state, pixel_x, pixel_y, scene_width, height);
            char info[768];
            describe_selection(state, info, sizeof(info));
            if (info[0] != 0) printf("---- izabrano ----\n%s", info);
        }
        rendering_draw(state, scene_width, height);

        GuiActions actions = gui_draw(state, files, !is_in_project(state));
        if (actions.load_path[0] != 0) load_protein(state, actions.load_path);
        if (actions.save_pressed) save_to_project(state, files);
        if (actions.refresh_pressed) list_pdb_files(RG_DATA_DIR, files);

        show_status(window, state, dt);
        glfwSwapBuffers(window);
    }

    gui_cleanup();
    rendering_cleanup();
    pdb_free(state.protein);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

static void on_drop(GLFWwindow*, int count, const char** paths) {
    if (count > 0) snprintf(dropped_path, sizeof(dropped_path), "%s", paths[0]);
}

static void on_scroll(GLFWwindow*, double, double yoffset) {
    scroll_accumulated += (float)yoffset;
}

static bool key_pressed(GLFWwindow* window, int key) {
    static bool previous[GLFW_KEY_LAST + 1] = {};
    bool down = glfwGetKey(window, key) == GLFW_PRESS;
    bool pressed = down && !previous[key];
    previous[key] = down;
    return pressed;
}

static Input read_input(GLFWwindow* window) {
    Input input = {};
    for (int i = 1; i <= 4; i++) {
        if (key_pressed(window, GLFW_KEY_0 + i)) input.mode_pressed = i;
    }
    input.wireframe_pressed = key_pressed(window, GLFW_KEY_TAB);
    input.reset_pressed = key_pressed(window, GLFW_KEY_R);
    input.reload_pressed = key_pressed(window, GLFW_KEY_F5);
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);

    // Mis: pomeraj racunamo kao razliku u odnosu na prethodni frejm.
    static double last_x = 0.0, last_y = 0.0;
    static bool was_down = false;
    static double press_x = 0.0, press_y = 0.0;
    static bool press_on_panel = false;
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    input.mouse_down = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    if (input.mouse_down && was_down) {
        input.mouse_dx = (float)(x - last_x);
        input.mouse_dy = (float)(y - last_y);
    }

    // Klik = pustanje tastera blizu mesta gde je pritisnut (inace je bilo rotiranje).
    if (input.mouse_down && !was_down) {
        press_x = x;
        press_y = y;
        press_on_panel = gui_wants_mouse();
    }
    if (!input.mouse_down && was_down && !press_on_panel) {
        float moved = (float)(glm::abs(x - press_x) + glm::abs(y - press_y));
        if (moved < 5.0f) {
            input.clicked = true;
            input.click_x = (float)x;
            input.click_y = (float)y;
        }
    }

    was_down = input.mouse_down;
    last_x = x;
    last_y = y;

    input.scroll = scroll_accumulated;
    scroll_accumulated = 0.0f;

    if (gui_wants_mouse()) {
        input.mouse_down = false;
        input.scroll = 0.0f;
    }
    return input;
}

static void on_error(int code, const char* message) {
    printf("GLFW %d: %s\n", code, message);
}

static GLFWwindow* open_window(int width, int height) {
    glfwSetErrorCallback(on_error);
    if (!glfwInit()) return NULL;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, true);
#endif
    glfwWindowHint(GLFW_SAMPLES, 4); // MSAA - glatke ivice sfera
    GLFWwindow* window = glfwCreateWindow(width, height, "miniPyMol", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return NULL;
    }
    glfwMakeContextCurrent(window);
    glfwSetScrollCallback(window, on_scroll);
    glfwSetDropCallback(window, on_drop);
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress) || !GLAD_GL_VERSION_3_3) {
        printf("Potreban je OpenGL 3.3 Core.\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return NULL;
    }
    glfwSwapInterval(1);
    glEnable(GL_MULTISAMPLE);
    return window;
}

static void show_status(GLFWwindow* window, const State& state, double dt) {
    const char* view_name = "aminokiseline";
    if (state.view_mode == VIEW_BALL_AND_STICK) view_name = "kuglice i veze";
    if (state.view_mode == VIEW_BACKBONE) view_name = "kicma";
    if (state.view_mode == VIEW_RIBBON) view_name = "trake";

    char title[200];
    snprintf(title, sizeof(title), "miniPyMol | %d atoma | %s | %.0f FPS",
             state.protein.atom_count, view_name, 1.0 / dt);
    glfwSetWindowTitle(window, title);
}