#pragma once

// Mere koje koriste i crtanje i biranje misem (moraju da se poklapaju).
#define BALL_SCALE 0.3f           // koliko je kuglica manja od van der Waals sfere
#define BOND_RADIUS 0.15f         // poluprecnik cilindra veze u angstremima
#define BACKBONE_RADIUS 0.4f      // poluprecnik cevi kicme
#define BACKBONE_PICK_RADIUS 1.2f // cev je tanka, pa za biranje koristimo siru sferu oko C-alfa
#define SPLINE_STEPS 10           // na koliko delova delimo krivu izmedju dva C-alfa

// Prikaz 4 (trake)
#define RIBBON_HALF_WIDTH 1.3f      // polovina sirine trake (heliks i list)
#define RIBBON_HALF_THICKNESS 0.2f  // polovina debljine trake
#define RIBBON_PICK_RADIUS 1.6f     // zona klika oko C-alfa atoma u prikazu traka
#define COIL_RADIUS 0.28f           // tanka cev za delove bez strukture
