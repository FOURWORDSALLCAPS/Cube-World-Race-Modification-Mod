#pragma once

// From gijsgroenewegen/CWSDK Creature::ClassType (NPC vendors / masters).
// Player classes remain 1–4; these share entity_data.classType on NPCs.
enum class NpcClassType : unsigned char {
    ItemVendor = 128,
    WeaponVendor = 129,
    ArmorVendor = 130,
    Analyzer = 131,
    InnKeeper = 132,
    Smithy = 133,
    Carpenter = 134,
    Tailor = 135,
    Archeologist = 136,
    FlightMaster = 154,
    GuildReceptionist = 155,
    GemTrader = 156,
    ShopSupplier = 157,
    MasterSailor = 159,
    MasterGlider = 160,
    ArenaMaster = 161,
};
