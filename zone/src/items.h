// Предмети, інвентар, навички, професії.
#pragma once
#include "common.h"

enum SkillId : uint8_t {
    SK_FITNESS, SK_STRENGTH, SK_SPRINT, SK_LIGHTFOOT, SK_SNEAK, SK_BLUNT, SK_BLADE, SK_FIREARM,
    SK_CARPENTRY, SK_COOKING, SK_FARMING, SK_FIRSTAID, SK_FORAGING, SK_TAILORING, SK_COUNT, SK_NONE = 255
};
const char* skillName(int s);
const char* skillDesc(int s);

struct Skills {
    std::array<int, SK_COUNT> lvl{};
    std::array<float, SK_COUNT> xp{};
    static float needed(int level);
    bool addXp(int s, float amount);  // true якщо підвищився рівень
    int operator[](int s) const { return lvl[s]; }
};

enum Occupation : uint8_t { OCC_POLICE, OCC_CARPENTER, OCC_NURSE, OCC_FARMER, OCC_BURGLAR, OCC_COUNT };
const char* occName(int o);
const char* occDesc(int o);

enum ItemType : uint8_t { IT_FOOD, IT_DRINK, IT_MED, IT_MELEE, IT_GUN, IT_AMMO, IT_TOOL, IT_MATERIAL, IT_MISC, IT_SEED, IT_CLOTH };
enum Slot : uint8_t { SL_NONE, SL_HEAD, SL_SHIRT, SL_JACKET, SL_VEST, SL_HANDS, SL_PANTS, SL_SHOES, SL_ARMG, SL_LEGG, SL_BACK, SL_COUNT };
enum BodyPart : uint8_t { BP_HEAD, BP_TORSO, BP_ARMS, BP_HANDS, BP_LEGS, BP_FEET, BP_COUNT };
const char* slotName(int s);
const char* partName(int p);
uint8_t slotParts(int slot);   // бітова маска частин тіла, які закриває слот
enum ItemId : uint8_t {
    I_NONE, I_BEANS, I_BREAD, I_APPLE, I_CHIPS, I_MEAL, I_VEG, I_WATER, I_SODA, I_BOTTLE,
    I_BANDAGE, I_PILLS, I_FIRSTAID, I_RAG, I_PLANK, I_NAILS, I_LOG, I_BATTERY,
    I_HAMMER, I_SAW, I_FLASHLIGHT, I_MATCHES, I_SEEDS, I_BACKPACK,
    I_BAT, I_KNIFE, I_AXE, I_PISTOL, I_SHOTGUN, I_RIFLE, I_AMMO9, I_SHELLS, I_AMMOR,
    I_WATER_RAW, I_SOUP, I_MAGAZINE, I_SHEET, I_POT, I_PURITAB, I_ANTISEPTIC, I_ANTIBIO, I_SPIKEBAT,
    I_TSHIRT, I_SHIRT, I_HOODIE, I_JEANS, I_SNEAKERS, I_BOOTS, I_GLOVES, I_CAP, I_HELMET, I_VEST, I_JACKET,
    I_MAGFORE, I_MAGSHIN, I_MAGCHEST, I_COUNT
};

struct ItemDef {
    const char* name;
    ItemType type;
    float weight;
    float food, water, heal;     // їжа/вода/лікування
    float dmgMin, dmgMax, range;  // зброя (range у клітинках)
    float cd, noise;              // перезарядка між ударами, шум (радіус у клітинках)
    SkillId skill;
    int ammoCap;
    ItemId ammoItem;
    bool stack;
    uint8_t slot;            // для одягу
    uint8_t bite, scratch;   // захист від укусу / подряпин, %
    int8_t warm;             // тепло
};
const ItemDef& idef(ItemId id);

struct Item {
    ItemId id = I_NONE;
    int n = 1;
    int ammo = 0;   // для зброї: набої в обоймі
};

struct Inventory {
    std::vector<Item> items;
    float weight() const;
    int count(ItemId id) const;
    void add(ItemId id, int n = 1, int ammo = 0);
    bool take(ItemId id, int n = 1);   // видалити n штук
    void removeAt(int idx, int n = 1);
    bool empty() const { return items.empty(); }
};
