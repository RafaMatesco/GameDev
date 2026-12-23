#pragma once

#include <cstdint>

enum class ClassType : uint8_t {
    FireMage = 0,
    GravityWarrior = 1,
    ShadowWarlock = 2,
    WindDruid = 3,
    SpaceSorcerer = 4,
    Count = 5
};

enum class EnemyKind : uint8_t {
    Sentry = 0, // equilibrado
    Scout  = 1, // rápido, menor, dá strafe e atira rápido
    Brute  = 2, // grande, lento, resistente, rajada de 3 orbes pesados
    Boss   = 3, // Mini-Boss Guardião do Santuário Norte (2 fases + barra no topo)
    Count  = 4
};

enum class ContractId : uint8_t {
    WindRuins   = 0,
    SolarTower  = 1,
    ArcaneAbyss = 2,
    Count       = 3
};

enum class RunModifier : uint8_t {
    None            = 0,
    LowGravity      = 1, // saltos mais altos
    ArcaneStorm     = 2, // colapso mais rápido + ouro extra
    ColossusAssault = 3, // inimigos extras
    GoldenVaults    = 4, // recompensas de cofre aumentadas
    Count           = 5
};

enum class RunPhase : uint8_t {
    MainMenu = 0,
    Hub,
    Playing,
    Extracted,
    Defeated
};

enum class AnimState : uint8_t {
    Idle  = 0,
    Run   = 1,
    Jump  = 2,
    Cast  = 3,
    Walk  = 4,
    Hit   = 5,
    Count = 6
};

enum class OutfitRigId : uint8_t {
    Mage   = 0,
    Knight = 1,
    Rogue  = 2,
    Ranger = 3,
    Count  = 4
};

enum class WeaponVisualId : uint8_t {
    Staff  = 0,
    Sword  = 1,
    Dagger = 2,
    Wand   = 3,
    Count  = 4
};

enum class SceneryModelId : uint16_t {
    FloorStone = 0,
    FloorBrick,
    FloorWood,
    RockSlabSquare,
    RockSlabRound,
    RockSteppingSmall,
    StairsStone,
    StairsPlatform,
    WallStone,
    WallArch,
    WallDoorRound,
    CornerBrick,
    RoofTower,
    RoofTiles4x4,
    Chimney,
    Chimney2,
    FenceWood,
    FenceMetal,
    BorderStone,
    Vine1,
    Rock1,
    Rock2,
    Rock3,
    TreePine1,
    TreePine3,
    TreeCommon1,
    TreeCommon3,
    TreeTwisted1,
    TreeDead1,
    BushCommon,
    BushFlowers,
    GrassShort,
    FlowerGroup,
    Fern,
    PillarDungeon,
    ColumnDungeon,
    TorchLit,
    TorchMetal,
    Banner1,
    Banner2,
    ChestWood,
    ChestGold,
    Anvil,
    AnvilLog,
    WeaponStand,
    StallTent,
    TableLarge,
    Stool,
    Cauldron,
    Potion1,
    Potion2,
    ShelfBottles,
    Barrel,
    CrateWood,
    CoinPile,
    Chalice,
    Bag,
    Dummy,
    ShieldWood,
    BookStand,
    ChainCoil,
    Count
};
