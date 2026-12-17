#pragma once
#include "update.h"

bool rendering_init();
void rendering_draw(const State& state, int width, int height);
void rendering_reload();
void rendering_cleanup();