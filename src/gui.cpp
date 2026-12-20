#include "gui.h"
#include "picking.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>
#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

void gui_init(GLFWwindow* window) {
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = NULL; // ne pravi imgui.ini fajl
    ImGui::GetIO().FontGlobalScale = 1.5f; // veci tekst u panelu
    ImGui::StyleColorsDark();
    // true = ImGui sam prati mis i tastaturu, a nase callback funkcije i dalje rade.
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
}

static void draw_protein_info(const State& state) {
    ImGui::Text("Otvoren fajl:");
    ImGui::TextWrapped("%s", file_name(state.file_path));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", state.file_path);
    ImGui::Text("Atoma: %d", state.protein.atom_count);
    ImGui::Text("Veza: %d", state.protein.bond_count);
    ImGui::Text("Aminokiselina: %d", state.protein.residue_count);
    ImGui::Text("Lanaca: %d", state.protein.chain_count);
}

// Spisak lanaca u boji kojom su nacrtani.
static void draw_chain_legend(const State& state) {
    ImGui::Text("Lanci:");
    for (int i = 0; i < state.protein.residue_count; i++) {
        const Residue& residue = state.protein.residues[i];
        bool first = true;  // prva aminokiselina ovog lanca?
        for (int j = 0; j < i; j++) {
            if (state.protein.residues[j].chain_index == residue.chain_index) first = false;
        }
        if (!first) continue;
        glm::vec3 color = chain_color(residue.chain_index);
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(color.x, color.y, color.z, 1.0f), "%c", residue.chain);
    }
}

static void draw_view_buttons(State& state) {
    ImGui::Text("Prikaz:");
    if (ImGui::RadioButton("1 - aminokiseline", state.view_mode == VIEW_RESIDUES)) state.view_mode = VIEW_RESIDUES;
    if (ImGui::RadioButton("2 - atomi i veze", state.view_mode == VIEW_BALL_AND_STICK)) state.view_mode = VIEW_BALL_AND_STICK;
    if (ImGui::RadioButton("3 - kicma (boja po lancu)", state.view_mode == VIEW_BACKBONE)) state.view_mode = VIEW_BACKBONE;
    if (ImGui::RadioButton("4 - trake", state.view_mode == VIEW_RIBBON)) state.view_mode = VIEW_RIBBON;
}

static void draw_file_list(const State& state, const FileList& files, bool can_save, GuiActions& actions) {
    ImGui::Text("Fajlovi u data/:");
    for (int i = 0; i < files.count; i++) {
        bool selected = strcmp(files.names[i], file_name(state.file_path)) == 0;
        if (ImGui::Selectable(files.names[i], selected)) {
            snprintf(actions.load_path, sizeof(actions.load_path), "%s/%s", RG_DATA_DIR, files.names[i]);
        }
    }
    if (ImGui::Button("Osvezi listu")) actions.refresh_pressed = true;

    ImGui::Spacing();
    ImGui::TextWrapped("Novi fajl prevuci misem na prozor.");
    if (can_save && ImGui::Button("Sacuvaj u projekat")) actions.save_pressed = true;
}

GuiActions gui_draw(State& state, const FileList& files, bool can_save) {
    GuiActions actions = {};

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(screen.x - PANEL_WIDTH, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(PANEL_WIDTH, screen.y));
    ImGui::Begin("miniPyMol", NULL, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    draw_protein_info(state);
    if (state.view_mode == VIEW_BACKBONE || state.view_mode == VIEW_RIBBON) draw_chain_legend(state);
    ImGui::Separator();
    draw_view_buttons(state);
    ImGui::Separator();
    draw_file_list(state, files, can_save, actions);

    ImGui::Separator();
    ImGui::Text("Izabrano (klik na protein):");
    char info[768];
    describe_selection(state, info, sizeof(info));
    if (info[0] == 0) ImGui::TextWrapped("nista");
    else ImGui::TextWrapped("%s", info);

    if (state.message[0] != 0) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", state.message);
    }

    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    return actions;
}

bool gui_wants_mouse() {
    return ImGui::GetIO().WantCaptureMouse;
}

void gui_cleanup() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}
