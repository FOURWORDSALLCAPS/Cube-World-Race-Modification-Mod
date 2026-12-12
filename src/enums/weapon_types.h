#pragma once

// Item.category == 3 means "weapon". Item.id picks the weapon family below.
namespace WeaponCategory {
    constexpr char Weapons = 3;
}

namespace WeaponId {
    constexpr int Sword = 0;
    constexpr int Axe = 1;
    constexpr int Mace = 2;
    constexpr int Dagger = 3;
    constexpr int Fist = 4;
    constexpr int Longsword = 5;
    constexpr int Bow = 6;
    constexpr int Crossbow = 7;
    constexpr int Boomerang = 8;
    constexpr int Arrow = 9;
    constexpr int Staff = 10;
    constexpr int Wand = 11;
    constexpr int Bracelet = 12;
    constexpr int Shield = 13;
    constexpr int Arrows = 14;
    constexpr int Greatsword = 15;
    constexpr int Greataxe = 16;
    constexpr int Greatmace = 17;
    constexpr int Fork = 18;
    constexpr int Pickaxe = 19;
    constexpr int Torch = 20;
}

// Physical close-range weapons used for vampire melee lifesteal (not bows / magic).
inline bool IsPhysicalMeleeWeaponId(int id) {
    switch (id) {
    case WeaponId::Sword:
    case WeaponId::Axe:
    case WeaponId::Mace:
    case WeaponId::Dagger:
    case WeaponId::Fist:
    case WeaponId::Longsword:
    case WeaponId::Greatsword:
    case WeaponId::Greataxe:
    case WeaponId::Greatmace:
    case WeaponId::Fork:
    case WeaponId::Pickaxe:
    case WeaponId::Torch:
        return true;
    default:
        return false;
    }
}

// Physical projectiles — weaker vampire drain than melee; staff/wand stay out for now.
inline bool IsPhysicalRangedWeaponId(int id) {
    switch (id) {
    case WeaponId::Bow:
    case WeaponId::Crossbow:
    case WeaponId::Boomerang:
        return true;
    default:
        return false;
    }
}

// Quiver / loose arrows sit in a weapon slot but are not the swing itself.
inline bool IsAmmoWeaponId(int id) {
    return id == WeaponId::Arrow || id == WeaponId::Arrows;
}

inline bool IsMagicWeaponId(int id) {
    switch (id) {
    case WeaponId::Staff:
    case WeaponId::Wand:
    case WeaponId::Bracelet:
        return true;
    default:
        return false;
    }
}
