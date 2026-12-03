#include "../src/ui.h"
#include "../src/textures.h"
#include <cstdio>
int main(int argc, char** argv) {
    int seed = argc > 1 ? atoi(argv[1]) : 777; int mode = argc > 2 ? atoi(argv[2]) : 0;
    stub_resize(1280, 720);
    texInit();
    Game g; g.newGame(seed, OCC_POLICE, "T"); g.minutes = 12 * 60;
    Renderer r; UI ui; ui.r = &r;
    Colonist& c = g.cols[0];
    c.worn[SL_ARMG] = {I_MAGFORE, 1, 0}; c.worn[SL_VEST] = {I_MAGCHEST, 1, 0}; c.worn[SL_HEAD] = {I_CAP, 1, 0};
    c.wounds.push_back(Wound{BP_ARMS, W_SCRATCH});
    if (mode == 1) { g.possess(c.cid); }
    for (int i = 0; i < 6; i++) { g.update(0.05f); r.update(g, 0.05f); }
    r.snapCamera(g); r.zoom = r.zoomTarget = 1.f;
    ClearBackground(Color{0, 0, 0, 255});
    r.draw(g); ui.begin(); ui.hud(g);
    if (mode >= 2) { ui.panel = PN_INV; ui.invOwner = c.cid; ui.inventory(g); }
    if (mode == 3) ui.worldMap(g);
    stub_dump("/tmp/frame.ppm", "/tmp/frame.txt");
    return 0;
}
