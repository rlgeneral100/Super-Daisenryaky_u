#include <algorithm>
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

enum class Faction : uint8_t {
    US = 0,
    Germany = 1,
    Britain = 2,
    France = 3,
    USSR = 4,
    China = 5,
    Japan = 6,
    Any = 255
};

enum class UnitKind : uint8_t {
    Infantry, Tank, Artillery, Fighter, Helicopter, Bomber, FuelTruck, Engineer, Transport
};

enum UnitAbility : uint32_t {
    ABILITY_NONE      = 0,
    ABILITY_ARMOR_MOD = 1u << 0, // can add/remove armor plates
    ABILITY_FUEL_POOL = 1u << 1, // transfers from its own fuel reserve
    ABILITY_BUILD_FAC = 1u << 2, // can construct cities/factories
    ABILITY_TRANSPORT = 1u << 3, // can embark/disembark cargo
    ABILITY_INDIRECT  = 1u << 4  // ranged non-adjacent fire
};

enum class AmmoType : uint8_t {
    None = 0,
    AP,        // armor-piercing (vs. heavy/medium armor)
    HE,        // high-explosive (vs. infantry, soft targets, fortifications)
    MG,        // light anti-infantry / suppression
    HEAT,      // shaped charge (good penetration, interacts with armor plates)
    AirToAir,
    SAM,
    Smoke
};

struct AmmoSlot {
    AmmoType type = AmmoType::None;
    int max_count = 0;
};

// Country of origin for the equipment (may have more than one tag)
enum OriginTag : uint32_t {
    ORIGIN_NONE   = 0,
    ORIGIN_SHARED = 1u << 0,
    ORIGIN_US     = 1u << 1,
    ORIGIN_GERMANY     = 1u << 2,
    ORIGIN_NATO   = 1u << 3,
    ORIGIN_WARSAW = 1u << 4,
};

// Where the vehicle resides
enum DomainTag : uint32_t {
    DOMAIN_NONE   = 0,
    DOMAIN_GROUND = 1u << 0,
    DOMAIN_AIR    = 1u << 1,
    DOMAIN_NAVAL  = 1u << 2,
};

struct UnitType {
    uint16_t id;        // index into unit_catalog
    std::string name;
    UnitKind kind;

    uint32_t origin_tags = ORIGIN_NONE;
    uint32_t domain_tags = DOMAIN_NONE;

    int base_cost;
    int max_hp;
    int max_fuel;
    AmmoSlot ammo[3];
    int base_move;
    int base_attack;
    int base_defense;

    int max_armor_plates;
    int armor_defense_bonus;
    int armor_move_penalty;
    int armor_fuel_penalty;

    uint32_t abilities;
};

struct Unit {
    uint32_t id;
    uint16_t type_id;   // points to the exact vehicle blueprint in unit_catalog
    Faction faction;    // live ownership (required for combat/supply/capture)
    UnitKind kind;      // cached from UnitType for quick checks
    int x, y;
    int hp;
    int fuel;
    AmmoType ammo_type[3];
    int ammo_count[3];
    int armor_plates;
    uint8_t moves_left;
    bool acted;
    bool alive;
};

namespace UnitIds {
    inline constexpr uint16_t M1A1 = 0;
    inline constexpr uint16_t Leopard_1 = 1;
    inline constexpr uint16_t F16 = 2;
    inline constexpr uint16_t Eurofighter_Typhoon = 3;
    inline constexpr uint16_t GasTruck = 4;
    inline constexpr uint16_t Destroyer_Ship = 5;
    inline constexpr uint16_t Transport_Truck = 6;
    inline constexpr uint16_t Transport_Ship = 7;
    inline constexpr uint16_t AH_64 = 8;
    inline constexpr uint16_t UH_60 = 9;
    inline constexpr uint16_t Infantry = 10;

}

std::vector<UnitType> build_catalog() {
    return {
        {
            .id = UnitIds::M4_Sherman,
            .name = "M4 Sherman",
            .kind = UnitKind::Tank,
            .origin_tags = ORIGIN_US | ORIGIN_NATO,
            .domain_tags = DOMAIN_GROUND,
            .base_cost = 400,
            .max_hp = 10,
            .max_fuel = 70,
            .ammo = {
                AmmoSlot{AmmoType::AP, 12},
                AmmoSlot{AmmoType::HE, 8},
                AmmoSlot{AmmoType::None, 0},
            },
            .base_move = 6,
            .base_attack = 45,
            .base_defense = 35,
            .max_armor_plates = 2,
            .armor_defense_bonus = 6,
            .armor_move_penalty = 1,
            .armor_fuel_penalty = 1,
            .abilities = ABILITY_ARMOR_MOD
        },
        {
            .id = UnitIds::Tiger_I,
            .name = "Tiger I",
            .kind = UnitKind::Tank,
            .origin_tags = ORIGIN_DE,
            .domain_tags = DOMAIN_GROUND,
            .base_cost = 850,
            .max_hp = 10,
            .max_fuel = 50,
            .ammo = {
                AmmoSlot{AmmoType::AP, 8},
                AmmoSlot{AmmoType::HE, 6},
                AmmoSlot{AmmoType::None, 0},
            },
            .base_move = 4,
            .base_attack = 75,
            .base_defense = 60,
            .max_armor_plates = 2,
            .armor_defense_bonus = 8,
            .armor_move_penalty = 1,
            .armor_fuel_penalty = 2,
            .abilities = ABILITY_ARMOR_MOD
        }
    };
}

Unit spawn_unit(uint32_t id, const UnitType& t, Faction faction, int x, int y, int initial_plates = 0) {
    assert(faction != Faction::Any);
    int plates = std::clamp(initial_plates, 0, t.max_armor_plates);
    int move = std::max(1, t.base_move - plates * t.armor_move_penalty);

    Unit u{
        .id = id,
        .type_id = t.id,
        .faction = faction,
        .kind = t.kind,
        .x = x,
        .y = y,
        .hp = t.max_hp,
        .fuel = t.max_fuel,
        .ammo_type = {AmmoType::None, AmmoType::None, AmmoType::None},
        .ammo_count = {0, 0, 0},
        .armor_plates = plates,
        .moves_left = static_cast<uint8_t>(move),
        .acted = false,
        .alive = true
    };

    for (int i = 0; i < 3; ++i) {
        u.ammo_type[i] = t.ammo[i].type;
        u.ammo_count[i] = t.ammo[i].max_count;
    }
    return u;
}