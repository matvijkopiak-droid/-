// Процедурні текстури (атлас 512x512, клітинки 64x64). Файли assets/textures/<назва>.png замінюють процедурні.
#pragma once
#include "raylib.h"

enum TexCell { TX_WHITE, TX_GRASS0, TX_GRASS1, TX_GRASS2, TX_ROAD, TX_SIDEWALK, TX_WOOD, TX_TILE, TX_CONCRETE, TX_CARPET, TX_BRICK, TX_PLASTER, TX_ROOF, TX_PLANKS, TX_DOOR, TX_DIRT, TX_METAL, TX_COUNT };
void texInit();
bool texReady();
bool texUser(int cell);       // чи підставлено текстуру користувача
// чотирикутник a,b,c,d (екранні координати); (u0..u1) — частка ширини клітинки, (v0..v1) — пікселі клітинки (0..64)
void texQuad(int cell, Vector2 a, Vector2 b, Vector2 c, Vector2 d, float u0, float u1, float v0, float v1, Color tint);
