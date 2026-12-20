#pragma once
#include "files.h"
#include "update.h"

struct GLFWwindow;

#define PANEL_WIDTH 440  // sirina bocnog panela

// Sta je korisnik zatrazio u panelu u ovom frejmu.
struct GuiActions {
    char load_path[MAX_PATH_LENGTH];  // prazno ako nista ne treba ucitati
    bool save_pressed;                // "Sacuvaj u projekat"
    bool refresh_pressed;             // "Osvezi listu"
};

void gui_init(GLFWwindow* window);
// Crta panel uz desnu ivicu. Dugmad za prikaz menjaju state.view_mode.
GuiActions gui_draw(State& state, const FileList& files, bool can_save);
bool gui_wants_mouse();  // mis je iznad panela
void gui_cleanup();
