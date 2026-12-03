#include "textures.h"
#include "rlgl.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace {
const int CELL = 64, ATL = 512;
Texture2D g_atlas{}; bool g_ok = false; bool g_user[TX_COUNT] = {};
const char* NAMES[TX_COUNT] = {"white", "grass", "grass2", "grass3", "road", "sidewalk", "wood", "tile", "concrete", "carpet", "brick", "plaster", "roof", "planks", "door", "dirt", "metal"};

float hash2(int x, int y, int s) {
    unsigned h = (unsigned)(x * 374761393) + (unsigned)(y * 668265263) + (unsigned)(s * 2147483647u);
    h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 0xFFFF) / 65535.f;
}
float vnoise(float x, float y, int period, int seed) {
    int x0 = (int)std::floor(x), y0 = (int)std::floor(y); float fx = x - x0, fy = y - y0;
    auto h = [&](int i, int j) { return hash2(((i % period) + period) % period, ((j % period) + period) % period, seed); };
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = h(x0, y0), b = h(x0 + 1, y0), c = h(x0, y0 + 1), d = h(x0 + 1, y0 + 1);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
float pat(int cell, int px, int py) {
    switch (cell) {
        case TX_GRASS0: case TX_GRASS1: case TX_GRASS2: {
            int s = cell * 7; float v = .74f + .18f * vnoise(px / 8.f, py / 8.f, 8, s) + .06f * vnoise(px / 3.f, py / 3.f, 21, s + 1);
            float b = hash2(px / 2, py / 3, s + 5); if (b > .93f) v += .16f; else if (b < .06f) v -= .16f;
            return v;
        }
        case TX_ROAD: { float v = .80f + .10f * hash2(px, py, 3) + .06f * vnoise(px / 6.f, py / 6.f, 11, 4); if (hash2(px / 4, py / 4, 9) > .985f) v -= .22f; return v; }
        case TX_SIDEWALK: { float v = .90f + .08f * vnoise(px / 9.f, py / 9.f, 7, 2) + .04f * hash2(px, py, 8); if (px % 32 == 0 || py % 32 == 0) v = .70f; return v; }
        case TX_WOOD: {
            int row = py / 16; float v = .86f + .14f * hash2(row, 0, 11); v *= .95f + .05f * std::sin(px * .35f + row * 5.f + vnoise(px / 6.f, py / 6.f, 11, 3) * 6.f);
            if (py % 16 == 0) v = .48f; if (px == (row * 29) % 64) v = .60f; return v;
        }
        case TX_TILE: { int tx = px / 16, ty = py / 16; float v = ((tx + ty) & 1) ? .96f : .80f; v += .03f * hash2(px, py, 6); if (px % 16 == 0 || py % 16 == 0) v = .62f; return v; }
        case TX_CONCRETE: { float v = .72f + .20f * vnoise(px / 10.f, py / 10.f, 6, 5) + .07f * hash2(px, py, 2); if (hash2(px / 5, py / 5, 17) > .992f) v -= .3f; return v; }
        case TX_CARPET: return .84f + .14f * hash2(px, py, 12) * hash2(px / 2, py / 2, 14);
        case TX_BRICK: {
            int row = py / 8, off = (row & 1) * 8, bx = (px + off) % 16;
            if (py % 8 == 0 || bx == 0) return .72f;
            return .80f + .20f * hash2((px + off) / 16, row, 13) - (py % 8 == 7 ? .06f : 0.f);
        }
        case TX_PLASTER: return .90f + .08f * vnoise(px / 12.f, py / 12.f, 5, 9) + .03f * hash2(px, py, 1);
        case TX_ROOF: {
            int row = py / 8, off = (row & 1) * 8; float v = .72f + .22f * hash2((px + off) / 16, row, 21);
            v *= .78f + .22f * (float)(py % 8) / 8.f; if ((px + off) % 16 == 0) v *= .70f; return v;
        }
        case TX_PLANKS: { float v = .80f + .20f * hash2(px / 8, 0, 31); if (px % 8 == 0) v = .52f; if ((px % 8 == 4) && (py % 16 == 3)) v = .45f; return v * (.96f + .04f * std::sin(py * .4f + px)); }
        case TX_DOOR: {
            float v = .82f + .16f * hash2(px / 16, 0, 41); if (px % 16 == 0) v = .55f;
            if (px < 4 || px > 59 || py < 3 || py > 60) v = .58f; if ((py > 20 && py < 24) && px > 4 && px < 60) v *= .8f; return v;
        }
        case TX_DIRT: return .70f + .25f * vnoise(px / 7.f, py / 7.f, 9, 7) + .10f * hash2(px, py, 15);
        case TX_METAL: return .72f + .20f * std::sin(px * .8f) * .5f + .06f * hash2(px, py, 4) + (px % 16 == 0 ? -.2f : 0.f);
        default: return 1.f;
    }
}
}

bool texReady() { return g_ok; }
bool texUser(int c) { return c >= 0 && c < TX_COUNT && g_user[c]; }

static bool fileOk(const std::string& p) { FILE* f = fopen(p.c_str(), "rb"); if (f) fclose(f); return f != nullptr; }

void texInit() {
    Image atlas = GenImageColor(ATL, ATL, Color{255, 255, 255, 255});
    for (int c = 0; c < TX_COUNT; c++) {
        int cx = (c % 8) * CELL, cy = (c / 8) * CELL;
        for (int y = 0; y < CELL; y++) for (int x = 0; x < CELL; x++) {
            float v = std::fmax(0.f, std::fmin(1.f, pat(c, x, y)));
            unsigned char g = (unsigned char)(v * 255);
            ImageDrawPixel(&atlas, cx + x, cy + y, Color{g, g, g, 255});
        }
        // користувацька текстура
        const char* dirs[] = {"assets/textures/", "../assets/textures/", "../../assets/textures/"};
        for (auto* d : dirs) {
            std::string p = std::string(d) + NAMES[c] + ".png";
            if (!fileOk(p)) continue;
            Image im = LoadImage(p.c_str());
            if (IsImageReady(im)) { ImageResize(&im, CELL, CELL); ImageDraw(&atlas, im, Rectangle{0, 0, (float)CELL, (float)CELL}, Rectangle{(float)cx, (float)cy, (float)CELL, (float)CELL}, Color{255, 255, 255, 255}); g_user[c] = true; }
            UnloadImage(im);
            break;
        }
    }
    g_atlas = LoadTextureFromImage(atlas); UnloadImage(atlas);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_BILINEAR);
    // усі примітиви (трикутники, кола) теж малюємо з атласу: один batch на кадр
    SetShapesTexture(g_atlas, Rectangle{2, 2, 4, 4});
    g_ok = true;
}

void texQuad(int cell, Vector2 a, Vector2 b, Vector2 c, Vector2 d, float u0, float u1, float v0, float v1, Color tint) {
    if (!g_ok) return;
    float cx = (float)((cell % 8) * CELL), cy = (float)((cell / 8) * CELL);
    auto U = [&](float u) { return (cx + .5f + u * (CELL - 1.f)) / ATL; };
    auto V = [&](float v) { return (cy + .5f + std::fmax(0.f, std::fmin(CELL - 1.f, v))) / ATL; };
    Vector2 p[4] = {a, b, c, d}; Vector2 t[4] = {{U(u0), V(v0)}, {U(u1), V(v0)}, {U(u1), V(v1)}, {U(u0), V(v1)}};
    float cr = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cr == 0) return;
    if (cr > 0) { std::swap(p[1], p[3]); std::swap(t[1], t[3]); }
    rlSetTexture(g_atlas.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);
    for (int i = 0; i < 4; i++) { rlTexCoord2f(t[i].x, t[i].y); rlVertex2f(p[i].x, p[i].y); }
    rlEnd();
}
