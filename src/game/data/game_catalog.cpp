#include "game_catalog.h"
#include <array>

namespace {

constexpr std::array<ClassGrimoireDef, static_cast<size_t>(ClassType::Count)> kClassCatalog = {{
    // 0: FireMage (Passiva: +12% dano base nos orbes explosivos)
    {
        ClassType::FireMage,
        "Mago de Fogo", "[1] Fogo",
        "Orbe de Fogo", "Dash Flamejante", "Ponte de Luz",
        1.0f, 1.0f, 1.0f, 1.0f,
        OutfitRigId::Mage, WeaponVisualId::Staff, false, true,
        Color{ 255, 225, 210, 255 }, Color{ 165, 68, 38, 240 },
        false, 0.88f,
        SpellVariantDef{ 9.0f,  0.30f, 34.0f, 0.22f, 22.4f, 2.2f, 1.5f, 1, 0.0f, false, Color{ 255, 128, 40, 255 } },
        SpellVariantDef{ 16.0f, 0.50f, 28.0f, 0.42f, 22.4f, 4.5f, 4.5f, 1, 0.0f, false, Color{ 255,  78, 25, 255 } }
    },
    // 1: GravityWarrior (Passiva: -15% dano recebido + forte empurrão gravitacional)
    {
        ClassType::GravityWarrior,
        "Guerreiro de Gravidade", "[2] Gravidade",
        "Esfera Gravitacional", "Salto Gravitacional", "Pulso Gravitacional",
        1.0f, 1.0f, 1.0f, 0.85f,
        OutfitRigId::Knight, WeaponVisualId::Sword, false, false,
        Color{ 225, 210, 255, 255 }, Color{ 102, 58, 170, 240 },
        true, 0.68f,
        SpellVariantDef{ 13.0f, 0.55f, 22.0f, 0.34f, 34.0f, 2.5f, 5.2f, 1, 0.0f, false, Color{ 165,  92, 255, 255 } },
        SpellVariantDef{ 20.0f, 0.72f, 17.0f, 0.52f, 34.0f, 5.0f, 9.0f, 1, 0.0f, false, Color{ 210, 110, 255, 255 } }
    },
    // 2: ShadowWarlock (Passiva: +10% velocidade de movimento + rajada de lanças)
    {
        ClassType::ShadowWarlock,
        "Bruxo das Sombras", "[3] Sombras",
        "Lanca Sombria", "Passo das Sombras", "Manto Sombrio",
        1.0f, 1.0f, 1.10f, 1.0f,
        OutfitRigId::Rogue, WeaponVisualId::Dagger, true, false,
        Color{ 195, 180, 230, 255 }, Color{ 68, 48, 118, 240 },
        false, 1.38f,
        SpellVariantDef{ 10.0f, 0.34f, 42.0f, 0.16f, 14.0f, 0.0f, 0.0f, 2, 0.05f, false, Color{ 118, 66, 178, 255 } },
        SpellVariantDef{ 16.0f, 0.48f, 42.0f, 0.22f, 14.0f, 0.0f, 0.0f, 3, 0.08f, true,  Color{ 175, 85, 245, 255 } }
    },
    // 3: WindDruid (Passiva: +60% regeneração de estamina + cadência rápida)
    {
        ClassType::WindDruid,
        "Druida do Vento", "[4] Vento",
        "Lamina de Vento", "Impulso de Vento", "Ponte Eolica",
        1.0f, 1.60f, 1.0f, 1.0f,
        OutfitRigId::Ranger, WeaponVisualId::Staff, true, true,
        Color{ 255, 255, 255, 255 }, Color{ 46, 132, 88, 240 },
        true, 1.25f,
        SpellVariantDef{ 6.0f,  0.22f, 44.0f, 0.18f, 15.0f, 0.0f, 1.0f, 1, 0.0f, false, Color{  92, 230, 155, 255 } },
        SpellVariantDef{ 14.0f, 0.42f, 50.0f, 0.38f, 15.0f, 0.0f, 4.0f, 1, 0.0f, true,  Color{ 140, 255, 195, 255 } }
    },
    // 4: SpaceSorcerer (Passiva: +35% regeneração de mana + disparo perfurante)
    {
        ClassType::SpaceSorcerer,
        "Feiticeiro Espacial", "[5] Espaco",
        "Dardo Espacial", "Blink Espacial", "Ruptura Espacial",
        1.35f, 1.0f, 1.0f, 1.0f,
        OutfitRigId::Mage, WeaponVisualId::Wand, false, true,
        Color{ 195, 232, 255, 255 }, Color{ 42, 108, 182, 240 },
        false, 1.60f,
        SpellVariantDef{ 11.0f, 0.38f, 52.0f, 0.20f, 27.0f, 0.0f, 0.0f, 1, 0.0f, true, Color{  82, 215, 255, 255 } },
        SpellVariantDef{ 18.0f, 0.56f, 68.0f, 0.30f, 27.0f, 0.0f, 0.0f, 1, 0.0f, true, Color{ 150, 245, 255, 255 } }
    }
}};

constexpr std::array<EnemyArchetypeDef, static_cast<size_t>(EnemyKind::Count)> kEnemyCatalog = {{
    // Sentry (puglin @ 1.45)
    {
        EnemyKind::Sentry, "Sentinela",
        65.0f, 0.46f, 1.35f, 2.30f, 6.5f, 45, 1.0f, 2.6f, 0.45f,
        false, 1.45f, 28.0f,
        Color{ 255, 255, 255, 255 }, Color{ 240, 72, 78, 255 }
    },
    // Scout (imp @ 0.95)
    {
        EnemyKind::Scout, "Batedor",
        40.0f, 0.36f, 1.60f, 3.80f, 8.0f, 60, 1.0f, 1.4f, 1.00f,
        true, 0.95f, 28.0f,
        Color{ 255, 255, 255, 255 }, Color{ 255, 165, 55, 255 }
    },
    // Brute (puglin @ 2.15)
    {
        EnemyKind::Brute, "Colosso",
        135.0f, 0.72f, 2.00f, 1.55f, 5.5f, 110, 0.35f, 2.6f, 0.45f,
        false, 2.15f, 20.0f,
        Color{ 215, 175, 255, 255 }, Color{ 195, 85, 225, 255 }
    },
    // Boss (puglin @ 2.85)
    {
        EnemyKind::Boss, "Guardiao da Reliquia",
        420.0f, 0.96f, 2.65f, 1.85f, 7.0f, 500, 0.30f, 2.6f, 0.45f,
        false, 2.85f, 24.0f,
        Color{ 255, 218, 125, 255 }, Color{ 255, 215, 65, 255 }
    }
}};

constexpr std::array<ContractDef, static_cast<size_t>(ContractId::Count)> kContractCatalog = {{
    {
        ContractId::WindRuins,
        "Ruinas do Vento",
        "Ruinas do Vento  —  FACIL  |  3 Ilhas  |  15:00",
        900.0f, 1.00f,
        Color{ 148, 194, 236, 255 },
        Color{ 36, 62, 58, 238 },
        Color{ 95, 220, 165, 220 }
    },
    {
        ContractId::SolarTower,
        "Torre Solar",
        "Torre Solar  —  MEDIO  |  Vertical  |  20:00",
        1200.0f, 1.35f,
        Color{ 232, 178, 128, 255 },
        Color{ 72, 58, 34, 238 },
        Color{ 255, 203, 0, 255 }
    },
    {
        ContractId::ArcaneAbyss,
        "Abismo Arcano",
        "Abismo Arcano  —  DIFICIL  |  Vaos + Lendarios  |  25:00",
        1500.0f, 1.75f,
        Color{ 38, 30, 62, 255 },
        Color{ 58, 34, 76, 238 },
        Color{ 195, 110, 255, 220 }
    }
}};

constexpr std::array<const char*, static_cast<size_t>(SceneryModelId::Count)> kSceneryPaths = {{
    "assets/scenery/Floor_UnevenBrick.gltf",
    "assets/scenery/Floor_Brick.gltf",
    "assets/scenery/Floor_WoodDark.gltf",
    "assets/scenery/RockPath_Square_Wide.gltf",
    "assets/scenery/RockPath_Round_Wide.gltf",
    "assets/scenery/RockPath_Round_Small_1.gltf",
    "assets/scenery/Stairs_Exterior_Straight.gltf",
    "assets/scenery/Stairs_Exterior_Platform.gltf",
    "assets/scenery/Wall_UnevenBrick_Straight.gltf",
    "assets/scenery/Wall_Arch.gltf",
    "assets/scenery/Wall_UnevenBrick_Door_Round.gltf",
    "assets/scenery/Corner_Exterior_Brick.gltf",
    "assets/scenery/Roof_Tower_RoundTiles.gltf",
    "assets/scenery/Roof_RoundTiles_4x4.gltf",
    "assets/scenery/Prop_Chimney.gltf",
    "assets/scenery/Prop_Chimney2.gltf",
    "assets/scenery/Prop_WoodenFence_Single.gltf",
    "assets/scenery/Prop_MetalFence_Ornament.gltf",
    "assets/scenery/Prop_ExteriorBorder_Straight1.gltf",
    "assets/scenery/Prop_Vine1.gltf",
    "assets/scenery/Rock_Medium_1.gltf",
    "assets/scenery/Rock_Medium_2.gltf",
    "assets/scenery/Rock_Medium_3.gltf",
    "assets/scenery/Pine_1.gltf",
    "assets/scenery/Pine_3.gltf",
    "assets/scenery/CommonTree_1.gltf",
    "assets/scenery/CommonTree_3.gltf",
    "assets/scenery/TwistedTree_1.gltf",
    "assets/scenery/DeadTree_1.gltf",
    "assets/scenery/Bush_Common.gltf",
    "assets/scenery/Bush_Common_Flowers.gltf",
    "assets/scenery/Grass_Common_Short.gltf",
    "assets/scenery/Flower_3_Group.gltf",
    "assets/scenery/Fern_1.gltf",
    "assets/scenery/pillar_decorated.gltf",
    "assets/scenery/column.gltf",
    "assets/scenery/torch_lit.gltf",
    "assets/scenery/Torch_Metal.gltf",
    "assets/scenery/Banner_1.gltf",
    "assets/scenery/Banner_2.gltf",
    "assets/scenery/Chest_Wood.gltf",
    "assets/scenery/chest_gold.gltf",
    "assets/scenery/Anvil.gltf",
    "assets/scenery/Anvil_Log.gltf",
    "assets/scenery/WeaponStand.gltf",
    "assets/scenery/Stall_Empty.gltf",
    "assets/scenery/Table_Large.gltf",
    "assets/scenery/Stool.gltf",
    "assets/scenery/Cauldron.gltf",
    "assets/scenery/Potion_1.gltf",
    "assets/scenery/Potion_2.gltf",
    "assets/scenery/Shelf_Small_Bottles.gltf",
    "assets/scenery/Barrel.gltf",
    "assets/scenery/Crate_Wooden.gltf",
    "assets/scenery/Coin_Pile_2.gltf",
    "assets/scenery/Chalice.gltf",
    "assets/scenery/Bag.gltf",
    "assets/scenery/Dummy.gltf",
    "assets/scenery/Shield_Wooden.gltf",
    "assets/scenery/BookStand.gltf",
    "assets/scenery/Chain_Coil.gltf"
}};

} // namespace

const ClassGrimoireDef& GetClassDef(ClassType type) {
    const size_t idx = static_cast<size_t>(type);
    return (idx < kClassCatalog.size()) ? kClassCatalog[idx] : kClassCatalog[0];
}

const EnemyArchetypeDef& GetEnemyArchetype(EnemyKind kind) {
    const size_t idx = static_cast<size_t>(kind);
    return (idx < kEnemyCatalog.size()) ? kEnemyCatalog[idx] : kEnemyCatalog[0];
}

const ContractDef& GetContractDef(ContractId id) {
    const size_t idx = static_cast<size_t>(id);
    return (idx < kContractCatalog.size()) ? kContractCatalog[idx] : kContractCatalog[0];
}

const char* GetModifierName(RunModifier mod) {
    switch (mod) {
        case RunModifier::LowGravity:      return "Gravidade Baixa";
        case RunModifier::ArcaneStorm:     return "Tempestade Arcana (+Ouro)";
        case RunModifier::ColossusAssault: return "Invasao de Colossos";
        case RunModifier::GoldenVaults:    return "Cofres Dourados";
        default:                           return "Padrao";
    }
}

const char* GetSceneryModelPath(SceneryModelId id) {
    const size_t idx = static_cast<size_t>(id);
    return (idx < kSceneryPaths.size()) ? kSceneryPaths[idx] : nullptr;
}

const char* GetWeaponModelPath(WeaponVisualId id) {
    switch (id) {
        case WeaponVisualId::Staff:  return "assets/weapons/staff_A.gltf";
        case WeaponVisualId::Sword:  return "assets/weapons/sword_A.gltf";
        case WeaponVisualId::Dagger: return "assets/weapons/dagger_A.gltf";
        case WeaponVisualId::Wand:   return "assets/weapons/wand_A.gltf";
        default:                     return nullptr;
    }
}

const char* GetOutfitModelPath(OutfitRigId id) {
    switch (id) {
        case OutfitRigId::Mage:   return "assets/models/Male_Ranger.gltf";
        case OutfitRigId::Knight: return "assets/models/Male_Peasant.gltf";
        case OutfitRigId::Rogue:  return "assets/models/Female_Peasant.gltf";
        case OutfitRigId::Ranger: return "assets/models/Female_Ranger.gltf";
        default:                  return nullptr;
    }
}
