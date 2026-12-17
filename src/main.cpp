#include "update.h"
#include "rendering.h"
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <cstdio>

static GLFWwindow* open_window(int width = 1100, int height = 720);
static Input read_input(GLFWwindow* window);
static void show_status(GLFWwindow* window, const State& state, double dt);

// Tockic misa stize preko callback-a, pa ga samo skupljamo.
static float scroll_accumulated = 0.0f;

int main(int argc, char** argv) {
    // PDB fajl: prvi argument ako postoji, inace data/1crn.pdb
    char path[1024];
    if (argc > 1) snprintf(path, sizeof(path), "%s", argv[1]);
    else snprintf(path, sizeof(path), "%s/1crn.pdb", RG_DATA_DIR);

    State state = {};
    initialize_state(state);
    if (!pdb_load(path, state.protein)) return 1;
    reset_camera(state);
    printf("Ucitano %d atoma.\n", state.protein.atom_count);
    printf("Komande: LMB rotacija | tockic zum | 1 spacefill | 2 kuglice | R reset kamere | TAB wireframe | F5 shaderi | ESC izlaz\n");

    GLFWwindow* window = open_window();
    if (!window) return 1;
    if (!rendering_init()) {
        rendering_cleanup();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    double previous = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        double dt = now - previous;
        previous = now;
        glfwPollEvents();
        Input input = read_input(window);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEvents();
            previous = glfwGetTime();
            continue;
        }

        if (input.reload_pressed) rendering_reload();
        update(state, input);
        rendering_draw(state, width, height);
        show_status(window, state, dt);
        glfwSwapBuffers(window);
    }

    rendering_cleanup();
    pdb_free(state.protein);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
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
    for (int i = 1; i <= 2; i++) {
        if (key_pressed(window, GLFW_KEY_0 + i)) input.mode_pressed = i;
    }
    input.wireframe_pressed = key_pressed(window, GLFW_KEY_TAB);
    input.reset_pressed = key_pressed(window, GLFW_KEY_R);
    input.reload_pressed = key_pressed(window, GLFW_KEY_F5);
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);

    // Mis: pomeraj racunamo kao razliku u odnosu na prethodni frejm.
    static double last_x = 0.0, last_y = 0.0;
    static bool was_down = false;
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    input.mouse_down = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    if (input.mouse_down && was_down) {
        input.mouse_dx = (float)(x - last_x);
        input.mouse_dy = (float)(y - last_y);
    }
    was_down = input.mouse_down;
    last_x = x;
    last_y = y;

    input.scroll = scroll_accumulated;
    scroll_accumulated = 0.0f;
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
    char title[200];
    snprintf(title, sizeof(title), "miniPyMol | %d atoma | %s | %.0f FPS",
             state.protein.atom_count, state.atom_scale >= 1.0f ? "spacefill" : "kuglice", 1.0 / dt);
    glfwSetWindowTitle(window, title);
}