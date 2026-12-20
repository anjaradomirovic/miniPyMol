#pragma once
#include "update.h"

bool rendering_init();
// Pravi sve objekte za ucitani protein (poziva se posle svakog ucitavanja fajla).
void rendering_set_protein(const Protein& protein);
void rendering_draw(const State& state, int width, int height);
void rendering_reload();
void rendering_cleanup();