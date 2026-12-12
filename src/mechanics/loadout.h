#pragma once
#include "../../CWSDK/cwsdk.h"
#include "../enums/classes.h"
#include "../enums/weapon_types.h"

// What the vampire actually hits with. Ammo in one hand must not hide the weapon in the other.
enum class VampireAttack {
    None,
    Melee,
    Ranged,
};

inline bool IsWeaponItem(const cube::Item& item) {
    return item.category == WeaponCategory::Weapons;
}

inline VampireAttack VampireAttackFor(cube::Creature* player) {
    if (!player) {
        return VampireAttack::None;
    }

    const cube::Item& right = player->entity_data.equipment.weapon_right;
    const cube::Item& left = player->entity_data.equipment.weapon_left;

    bool melee = false;
    bool ranged = false;
    bool magic = false;
    bool unknown = false;
    bool ammo = false;

    auto consider = [&](const cube::Item& item) {
        if (!IsWeaponItem(item)) {
            return;
        }
        // A quiver in the main hand used to abort the scan and skip the bow or dagger.
        if (IsAmmoWeaponId(item.id)) {
            ammo = true;
            return;
        }
        if (IsPhysicalMeleeWeaponId(item.id)) {
            melee = true;
        } else if (IsPhysicalRangedWeaponId(item.id)) {
            ranged = true;
        } else if (IsMagicWeaponId(item.id)) {
            magic = true;
        } else {
            unknown = true;
        }
    };
    consider(right);
    consider(left);

    if (ranged) {
        return VampireAttack::Ranged;
    }
    if (melee) {
        return VampireAttack::Melee;
    }
    if (magic) {
        return VampireAttack::None;
    }

    const unsigned char classType = player->entity_data.classType;
    // Weapon id we don't list, or only a quiver: the class still tells us the swing.
    if (unknown || ammo) {
        if (classType == (unsigned char)Class::RANGER) {
            return VampireAttack::Ranged;
        }
        if (classType == (unsigned char)Class::WARRIOR
            || classType == (unsigned char)Class::ROGUE) {
            return VampireAttack::Melee;
        }
        return VampireAttack::None;
    }

    // Nothing equipped: fists, same as a melee connect.
    return VampireAttack::Melee;
}

// Elf mana-on-hit stays melee-only. Bows and staves do not qualify; fists do.
inline bool IsPhysicalMeleeLoadout(cube::Creature* player) {
    return VampireAttackFor(player) == VampireAttack::Melee;
}
