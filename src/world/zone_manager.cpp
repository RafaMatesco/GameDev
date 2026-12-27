#include "zone_manager.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace grimor {

void ZoneManager::AddSolid(engine::Scene &scene, const char *name,
                           Vector3 center, Vector3 size, Color col, bool trim,
                           Color trimCol) {
  engine::Entity e = scene.Create(name);
  scene.Add<engine::Transform3D>(e, engine::Transform3D{center, {}, {1, 1, 1}});
  engine::Collider c;
  c.shape = static_cast<int>(engine::ColliderShape::Box);
  c.size = size;
  c.layer = 1;
  c.mask = -1;
  scene.Add<engine::Collider>(e, c);
  blocks_.push_back({center, size, col, trim, trimCol});
}

void ZoneManager::AddVisualOnly(Vector3 center, Vector3 size, Color col,
                                bool trim, Color trimCol) {
  blocks_.push_back({center, size, col, trim, trimCol});
}

void ZoneManager::SpawnPlayer(engine::Scene &scene, Vector3 pos, float yawDeg,
                              engine::Entity &outPlayer) {
  outPlayer = scene.Create("Player");
  scene.Add<engine::Transform3D>(
      outPlayer, engine::Transform3D{pos, {0.0f, yawDeg, 0.0f}, {1, 1, 1}});
  engine::CharacterController cc;
  cc.radius = 0.38f;
  cc.height = 1.75f;
  cc.stepHeight = 0.4f;
  cc.maxSlopeDeg = 45.0f;
  cc.gravity = -19.62f;
  cc.layer = 2;
  cc.mask = -1;
  scene.Add<engine::CharacterController>(outPlayer, cc);
}

void ZoneManager::SpawnVehicle(engine::Scene &scene, Vector3 pos, float yawDeg,
                               engine::Entity &outVehicle) {
  outVehicle = scene.Create("PlayerVehicle");
  scene.Add<engine::Transform3D>(
      outVehicle, engine::Transform3D{pos, {0.0f, yawDeg, 0.0f}, {1, 1, 1}});
  engine::VehicleComponent vc;
  vc.maxSpeed = 28.0f;
  vc.acceleration = 22.0f;
  vc.brakeForce = 36.0f;
  vc.turnSpeedDeg = 120.0f;
  scene.Add<engine::VehicleComponent>(outVehicle, vc);
  hasVehicle_ = true;
}

bool ZoneManager::TransitionTo(ZoneId target, int hexId,
                               const OverworldGrid &grid, engine::Scene &scene,
                               engine::PhysicsServer *physics,
                               engine::Entity &outPlayer,
                               engine::Entity &outVehicle, PlayerRole &role,
                               bool &outExtractedFromCriminal) {
  outExtractedFromCriminal = false;

  if (target == ZoneId::DesertSettlement) {
    if (!grid.IsSettlementUnlocked(hexId)) {
      return false;
    }
  }

  // Regra critica: sair de Looty Bay para o Overworld como Criminal conclui a
  // extracao e limpa o status para Civilian.
  if (activeZone_ == ZoneId::LootyBay && target == ZoneId::Overworld &&
      role == PlayerRole::Criminal) {
    role = PlayerRole::Civilian;
    outExtractedFromCriminal = true;
  }

  // Entrar em Looty Bay sempre inicia como Civilian.
  if (target == ZoneId::LootyBay) {
    role = PlayerRole::Civilian;
  }

  if (physics) {
    physics->ClearWorld();
  }
  scene.Clear();
  blocks_.clear();
  landmarks_.clear();
  borderTriggers_.clear();
  outPlayer = {};
  outVehicle = {};
  hasVehicle_ = false;

  activeZone_ = target;
  activeHexId_ = (target == ZoneId::DesertSettlement) ? hexId : -1;
  activeSubtitle_.clear();

  switch (target) {
  case ZoneId::Overworld:
    activeSubtitle_ = "10 Distritos | 70 Assentamentos";
    atmosphere_.clearColor = {16, 22, 32, 255};
    return true;
  case ZoneId::LootyBay:
    BuildLootyBay(scene, outPlayer, outVehicle);
    return true;
  case ZoneId::DesertSettlement:
    BuildDesertSettlement(scene, hexId, grid, outPlayer, outVehicle);
    return true;
  case ZoneId::Prison:
    BuildPrison(scene, outPlayer);
    return true;
  case ZoneId::HubMotel:
    BuildHubMotel(scene, outPlayer, outVehicle);
    return true;
  case ZoneId::SalesCenter:
    BuildSalesCenter(scene, outPlayer, outVehicle);
    return true;
  }
  return false;
}

void ZoneManager::BuildLootyBay(engine::Scene &scene, engine::Entity &outPlayer,
                                engine::Entity &outVehicle) {
  activeSubtitle_ = "3 Ilhas | Loraine Hills, Recanto do Sol, Palmside, Centro";

  // Atmosfera costeira diurna azul-turquesa (limpa e legivel)
  atmosphere_.clearColor = {125, 192, 232, 255};
  atmosphere_.atmosphere.fogColor = {155, 208, 238, 255};
  atmosphere_.atmosphere.fogStart = 75.0f;
  atmosphere_.atmosphere.fogEnd = 240.0f;
  atmosphere_.atmosphere.fogDensity = 0.35f;
  atmosphere_.atmosphere.ambientFloor = 0.48f;
  atmosphere_.sun.direction = Vector3Normalize({0.42f, 0.85f, -0.30f});
  atmosphere_.sun.color = {255, 246, 224, 255};
  atmosphere_.sun.intensity = 1.05f;

  // Oceano turquesa visual abaixo das 3 ilhas
  AddVisualOnly({0.0f, -1.6f, 0.0f}, {320.0f, 0.5f, 220.0f},
                {38, 152, 186, 255});

  // 3 Ilhas conectadas por 2 pontes centrais + ponte norte
  // Ilha Oeste (Loraine Hills ao norte + Recanto do Sol ao sul)
  AddSolid(scene, "Island_West", {-64.0f, -0.5f, 0.0f}, {52.0f, 1.0f, 76.0f},
           {218, 206, 178, 255});
  // Ilha Central (Palmside)
  AddSolid(scene, "Island_Center", {0.0f, -0.5f, 0.0f}, {44.0f, 1.0f, 64.0f},
           {212, 204, 182, 255});
  // Ilha Leste (Centro)
  AddSolid(scene, "Island_East", {64.0f, -0.5f, 0.0f}, {52.0f, 1.0f, 76.0f},
           {208, 202, 184, 255});

  // Rodovia Leste-Oeste + 2 Pontes Centrais
  AddSolid(scene, "Bridge_WestCenter", {-30.0f, -0.45f, 0.0f},
           {18.0f, 0.9f, 12.0f}, {72, 78, 92, 255}, true, {245, 195, 65, 255});
  AddSolid(scene, "Bridge_CenterEast", {30.0f, -0.45f, 0.0f},
           {18.0f, 0.9f, 12.0f}, {72, 78, 92, 255}, true, {245, 195, 65, 255});
  // Ponte Norte (atalho Oeste <-> Leste)
  AddSolid(scene, "Bridge_North", {0.0f, -0.45f, -34.0f},
           {82.0f, 0.9f, 8.0f}, {78, 86, 100, 255}, true, {95, 205, 255, 255});

  // Faixa de asfalto principal
  AddVisualOnly({0.0f, 0.02f, 0.0f}, {176.0f, 0.04f, 10.0f},
                {58, 62, 74, 255});

  // Blocos arquitetonicos dos 4 Bairros
  // Palmside (Ilha Central): Delegacia, Hospital, Art Gallery
  AddSolid(scene, "Palmside_PoliceHQ", {-10.0f, 4.0f, -14.0f},
           {14.0f, 8.0f, 10.0f}, {182, 194, 210, 255}, true,
           {55, 130, 245, 255});
  AddSolid(scene, "Palmside_Hospital", {10.0f, 4.5f, -14.0f},
           {12.0f, 9.0f, 10.0f}, {204, 208, 216, 255}, true,
           {235, 75, 85, 255});
  AddSolid(scene, "Palmside_ArtGallery", {0.0f, 3.5f, 16.0f},
           {16.0f, 7.0f, 10.0f}, {202, 190, 174, 255}, true,
           {245, 185, 65, 255});

  // Ilha Oeste: Loraine Hills (mansoes) + Recanto do Sol (Grand Hotel)
  AddSolid(scene, "Loraine_Mansion", {-64.0f, 4.0f, -20.0f},
           {18.0f, 8.0f, 12.0f}, {238, 226, 210, 255}, true,
           {95, 210, 145, 255});
  AddSolid(scene, "Recanto_GrandHotel", {-60.0f, 7.0f, 18.0f},
           {20.0f, 14.0f, 14.0f}, {242, 218, 198, 255}, true,
           {245, 95, 130, 255});

  // Ilha Leste: Centro (Looty Bay Bank + Comercio)
  AddSolid(scene, "Centro_LootyBayBank", {62.0f, 6.5f, -16.0f},
           {20.0f, 13.0f, 14.0f}, {218, 224, 234, 255}, true,
           {80, 225, 135, 255});
  AddSolid(scene, "Centro_Commerce", {62.0f, 5.0f, 16.0f},
           {18.0f, 10.0f, 12.0f}, {214, 218, 228, 255}, true,
           {250, 170, 65, 255});

  landmarks_ = {
      {"DELEGACIA (PALMSIDE)", {-10.0f, 9.5f, -14.0f}, {80, 165, 255, 255}},
      {"ART GALLERY", {0.0f, 8.5f, 16.0f}, {245, 195, 75, 255}},
      {"GRAND HOTEL (JAMMER)", {-60.0f, 15.5f, 18.0f}, {255, 105, 145, 255}},
      {"LORAINE HILLS", {-64.0f, 9.5f, -20.0f}, {110, 230, 160, 255}},
      {"LOOTY BAY BANK (CENTRO)", {62.0f, 14.5f, -16.0f}, {95, 240, 145, 255}},
      {"SMUGGLER (CARGO)", {76.0f, 4.0f, 24.0f}, {250, 175, 70, 255}},
      {"SAIDA OESTE -> OVERWORLD", {-86.0f, 4.0f, 0.0f}, {255, 215, 75, 255}},
      {"SAIDA LESTE -> OVERWORLD", {86.0f, 4.0f, 0.0f}, {255, 215, 75, 255}},
  };

  // Triggers de borda de mapa nas extremidades Oeste e Leste da rodovia
  borderTriggers_ = {
      {"Rodovia Oeste (Extracao -> Overworld)",
       {-91.0f, -2.0f, -9.0f},
       {-83.0f, 6.0f, 9.0f}},
      {"Rodovia Leste (Extracao -> Overworld)",
       {83.0f, -2.0f, -9.0f},
       {91.0f, 6.0f, 9.0f}},
  };

  SpawnPlayer(scene, {0.0f, 0.6f, 2.0f}, 180.0f, outPlayer);
  SpawnVehicle(scene, {6.0f, 0.2f, 0.0f}, 90.0f, outVehicle);
}

void ZoneManager::BuildDesertSettlement(engine::Scene &scene, int hexId,
                                        const OverworldGrid &grid,
                                        engine::Entity &outPlayer,
                                        engine::Entity &outVehicle) {
  const SettlementNode *s = grid.FindSettlement(hexId);
  const DistrictDef *d = s ? grid.FindDistrict(s->districtId) : nullptr;

  const std::string dName = d ? d->name : "Deserto";
  const std::string sCode = s ? s->code : "HEX";
  const bool isHighlands = d && d->isHighlands;
  activeSubtitle_ =
      dName + " (" + sCode + ") | Tier " +
      std::to_string(d ? static_cast<int>(d->tier) : 1) +
      (s && !s->ownerName.empty() ? (" | Dono: " + s->ownerName) : "");

  // Atmosfera desertica ocre/quente (ou verdejante em Highlands)
  atmosphere_.clearColor =
      isHighlands ? Color{155, 205, 185, 255} : Color{232, 188, 138, 255};
  atmosphere_.atmosphere.fogColor =
      isHighlands ? Color{178, 214, 192, 255} : Color{234, 196, 152, 255};
  atmosphere_.atmosphere.fogStart = 65.0f;
  atmosphere_.atmosphere.fogEnd = 210.0f;
  atmosphere_.atmosphere.fogDensity = 0.35f;
  atmosphere_.atmosphere.ambientFloor = 0.46f;
  atmosphere_.sun.direction = Vector3Normalize({0.55f, 0.78f, -0.30f});
  atmosphere_.sun.color = {255, 238, 204, 255};
  atmosphere_.sun.intensity = 1.05f;

  const Color groundCol =
      isHighlands ? Color{122, 168, 108, 255} : Color{206, 164, 112, 255};
  const Color accentCol =
      isHighlands ? Color{80, 235, 135, 255} : Color{245, 165, 65, 255};

  AddSolid(scene, "Desert_Plateau", {0.0f, -0.5f, 0.0f}, {120.0f, 1.0f, 120.0f},
           groundCol);
  // Estrada central
  AddVisualOnly({0.0f, 0.02f, 0.0f}, {116.0f, 0.04f, 8.0f}, {92, 84, 76, 255});

  // 4 Plots do Assentamento
  const Vector3 plotCenters[4] = {
      {-22.0f, 0.05f, -20.0f},
      {22.0f, 0.05f, -20.0f},
      {-22.0f, 0.05f, 20.0f},
      {22.0f, 0.05f, 20.0f},
  };
  for (int i = 0; i < 4; ++i) {
    AddVisualOnly(plotCenters[i], {18.0f, 0.1f, 16.0f}, {158, 144, 126, 255},
                  true, accentCol);
    landmarks_.push_back(
        {"PLOT " + std::to_string(i + 1),
         {plotCenters[i].x, 2.2f, plotCenters[i].z},
         accentCol});
  }

  // Plataforma da Van de Impostos (5%) no centro norte
  AddSolid(scene, "TaxVan_Pad", {0.0f, 0.2f, -14.0f}, {10.0f, 0.4f, 6.0f},
           {115, 120, 128, 255}, true, {245, 210, 75, 255});
  landmarks_.push_back(
      {"VAN DE IMPOSTOS (5%)", {0.0f, 3.0f, -14.0f}, {250, 215, 80, 255}});

  // Rochas/mesas perimetrais low-poly
  AddSolid(scene, "Mesa_North", {0.0f, 6.0f, -52.0f}, {44.0f, 12.0f, 10.0f},
           {172, 118, 82, 255});
  AddSolid(scene, "Mesa_South", {0.0f, 5.0f, 52.0f}, {44.0f, 10.0f, 10.0f},
           {168, 112, 78, 255});

  landmarks_.push_back(
      {"SAIDA OESTE -> OVERWORLD", {-54.0f, 3.5f, 0.0f}, {255, 215, 75, 255}});
  landmarks_.push_back(
      {"SAIDA LESTE -> OVERWORLD", {54.0f, 3.5f, 0.0f}, {255, 215, 75, 255}});

  borderTriggers_ = {
      {"Perimetro Oeste -> Overworld",
       {-59.0f, -2.0f, -9.0f},
       {-51.0f, 6.0f, 9.0f}},
      {"Perimetro Leste -> Overworld",
       {51.0f, -2.0f, -9.0f},
       {59.0f, 6.0f, 9.0f}},
  };

  SpawnPlayer(scene, {0.0f, 0.6f, 6.0f}, 180.0f, outPlayer);
  SpawnVehicle(scene, {6.0f, 0.2f, 2.0f}, 90.0f, outVehicle);
}

void ZoneManager::BuildPrison(engine::Scene &scene, engine::Entity &outPlayer) {
  activeSubtitle_ = "Prisao Federal | Tutorial & Meta-Progressao (Jail Years)";

  atmosphere_.clearColor = {168, 182, 198, 255};
  atmosphere_.atmosphere.fogColor = {175, 188, 202, 255};
  atmosphere_.atmosphere.fogStart = 45.0f;
  atmosphere_.atmosphere.fogEnd = 140.0f;
  atmosphere_.atmosphere.fogDensity = 0.28f;
  atmosphere_.atmosphere.ambientFloor = 0.50f;
  atmosphere_.sun.direction = Vector3Normalize({0.35f, 0.88f, -0.32f});
  atmosphere_.sun.color = {245, 244, 238, 255};
  atmosphere_.sun.intensity = 0.95f;

  AddSolid(scene, "Prison_Floor", {0.0f, -0.5f, 0.0f}, {44.0f, 1.0f, 44.0f},
           {145, 148, 156, 255});
  AddSolid(scene, "Prison_WallN", {0.0f, 5.0f, -22.0f}, {44.0f, 10.0f, 1.2f},
           {118, 122, 132, 255}, true, {240, 125, 55, 255});
  AddSolid(scene, "Prison_WallW", {-22.0f, 5.0f, 0.0f}, {1.2f, 10.0f, 44.0f},
           {118, 122, 132, 255});
  AddSolid(scene, "Prison_WallE", {22.0f, 5.0f, 0.0f}, {1.2f, 10.0f, 44.0f},
           {118, 122, 132, 255});

  // Passarelas do 2o andar (refeitorio/patio de 2 andares)
  AddSolid(scene, "Catwalk_N", {0.0f, 4.6f, -17.0f}, {36.0f, 0.5f, 5.0f},
           {95, 100, 112, 255}, true, {240, 125, 55, 255});
  AddSolid(scene, "Catwalk_W", {-17.0f, 4.6f, 0.0f}, {5.0f, 0.5f, 34.0f},
           {95, 100, 112, 255});
  AddSolid(scene, "Catwalk_E", {17.0f, 4.6f, 0.0f}, {5.0f, 0.5f, 34.0f},
           {95, 100, 112, 255});

  // Mesas do refeitorio + Estacao do Tatuador
  AddSolid(scene, "Cafeteria_Table1", {-6.0f, 0.45f, -4.0f},
           {5.0f, 0.9f, 1.8f}, {170, 174, 182, 255});
  AddSolid(scene, "Cafeteria_Table2", {6.0f, 0.45f, -4.0f},
           {5.0f, 0.9f, 1.8f}, {170, 174, 182, 255});
  AddSolid(scene, "Tattoo_Booth", {-12.0f, 1.2f, -12.0f},
           {4.0f, 2.4f, 3.0f}, {82, 88, 102, 255}, true, {195, 110, 245, 255});

  landmarks_ = {
      {"NPC TATUADOR (JAIL YEARS)", {-12.0f, 3.6f, -12.0f}, {210, 130, 255, 255}},
      {"PORTAO DE SAIDA -> OVERWORLD", {0.0f, 3.5f, 19.0f}, {255, 215, 75, 255}},
  };

  borderTriggers_ = {
      {"Portao da Prisao -> Overworld",
       {-6.0f, -2.0f, 16.5f},
       {6.0f, 6.0f, 22.5f}},
  };

  SpawnPlayer(scene, {0.0f, 0.6f, 4.0f}, 180.0f, outPlayer);
}

void ZoneManager::BuildHubMotel(engine::Scene &scene, engine::Entity &outPlayer,
                                engine::Entity &outVehicle) {
  activeSubtitle_ = "Lenny's Motel (HUB) | Safezone, Black Market, Roleta & Cofre";

  atmosphere_.clearColor = {225, 182, 134, 255};
  atmosphere_.atmosphere.fogColor = {228, 190, 146, 255};
  atmosphere_.atmosphere.fogStart = 55.0f;
  atmosphere_.atmosphere.fogEnd = 175.0f;
  atmosphere_.atmosphere.fogDensity = 0.32f;
  atmosphere_.atmosphere.ambientFloor = 0.48f;
  atmosphere_.sun.direction = Vector3Normalize({0.50f, 0.80f, -0.32f});
  atmosphere_.sun.color = {255, 232, 195, 255};
  atmosphere_.sun.intensity = 1.0f;

  AddSolid(scene, "Hub_Ground", {0.0f, -0.5f, 0.0f}, {72.0f, 1.0f, 72.0f},
           {194, 158, 116, 255});
  AddVisualOnly({0.0f, 0.02f, 12.0f}, {68.0f, 0.04f, 10.0f}, {66, 68, 76, 255});

  // Edificio principal do Lenny's Motel
  AddSolid(scene, "Motel_Main", {0.0f, 3.5f, -14.0f}, {28.0f, 7.0f, 10.0f},
           {222, 204, 178, 255}, true, {245, 95, 115, 255});
  // Terminais / Estacoes do HUB no patio seguro
  AddSolid(scene, "BlackMarket_Kiosk", {-10.0f, 1.2f, -4.0f},
           {3.0f, 2.4f, 2.0f}, {44, 50, 64, 255}, true, {80, 215, 255, 255});
  AddSolid(scene, "Laundering_Desk", {0.0f, 1.0f, -4.0f},
           {3.2f, 2.0f, 2.0f}, {54, 62, 58, 255}, true, {95, 240, 145, 255});
  AddSolid(scene, "Roulette_Table", {10.0f, 0.6f, -4.0f},
           {3.4f, 1.2f, 2.2f}, {32, 118, 68, 255}, true, {250, 210, 75, 255});
  AddSolid(scene, "Cash_Safe", {-16.0f, 1.1f, -4.0f},
           {2.2f, 2.2f, 2.0f}, {72, 78, 90, 255}, true, {245, 185, 65, 255});

  landmarks_ = {
      {"BLACK MARKET", {-10.0f, 3.4f, -4.0f}, {95, 220, 255, 255}},
      {"LAVAGEM (TAXA 15%)", {0.0f, 3.0f, -4.0f}, {95, 240, 145, 255}},
      {"ROLETA", {10.0f, 2.6f, -4.0f}, {250, 215, 80, 255}},
      {"COFRE (DINHEIRO VIVO)", {-16.0f, 3.2f, -4.0f}, {250, 190, 75, 255}},
      {"SAIDA RODOVIA -> OVERWORLD", {0.0f, 3.5f, 30.0f}, {255, 215, 75, 255}},
  };

  borderTriggers_ = {
      {"Saida do HUB -> Overworld",
       {-8.0f, -2.0f, 26.0f},
       {8.0f, 6.0f, 34.0f}},
  };

  SpawnPlayer(scene, {0.0f, 0.6f, 6.0f}, 180.0f, outPlayer);
  SpawnVehicle(scene, {8.0f, 0.2f, 12.0f}, 270.0f, outVehicle);
}

void ZoneManager::BuildSalesCenter(engine::Scene &scene,
                                   engine::Entity &outPlayer,
                                   engine::Entity &outVehicle) {
  activeSubtitle_ = "Sales Center | Hangares de Venda (+10/+20/+30%) & Informantes";

  atmosphere_.clearColor = {216, 186, 148, 255};
  atmosphere_.atmosphere.fogColor = {220, 192, 156, 255};
  atmosphere_.atmosphere.fogStart = 60.0f;
  atmosphere_.atmosphere.fogEnd = 190.0f;
  atmosphere_.atmosphere.fogDensity = 0.30f;
  atmosphere_.atmosphere.ambientFloor = 0.48f;
  atmosphere_.sun.direction = Vector3Normalize({0.48f, 0.82f, -0.32f});
  atmosphere_.sun.color = {255, 240, 210, 255};
  atmosphere_.sun.intensity = 1.0f;

  AddSolid(scene, "Sales_Ground", {0.0f, -0.5f, 0.0f}, {80.0f, 1.0f, 80.0f},
           {182, 158, 128, 255});
  AddVisualOnly({0.0f, 0.02f, 14.0f}, {74.0f, 0.04f, 10.0f}, {64, 68, 76, 255});

  // 3 Hangares de Venda por Tier
  AddSolid(scene, "Hangar_Tier1", {-20.0f, 4.0f, -14.0f}, {14.0f, 8.0f, 14.0f},
           {168, 174, 184, 255}, true, {245, 175, 75, 255});
  AddSolid(scene, "Hangar_Tier2", {0.0f, 4.5f, -14.0f}, {14.0f, 9.0f, 14.0f},
           {158, 168, 184, 255}, true, {90, 180, 255, 255});
  AddSolid(scene, "Hangar_Tier3", {20.0f, 5.0f, -14.0f}, {14.0f, 10.0f, 14.0f},
           {152, 174, 162, 255}, true, {80, 235, 135, 255});

  // Balcao de Informantes
  AddSolid(scene, "Informant_Desk", {0.0f, 1.1f, 2.0f}, {4.5f, 2.2f, 2.2f},
           {54, 60, 74, 255}, true, {245, 210, 80, 255});

  landmarks_ = {
      {"HANGAR TIER I (+10%)", {-20.0f, 9.2f, -14.0f}, {250, 185, 80, 255}},
      {"HANGAR TIER II (+20%)", {0.0f, 10.2f, -14.0f}, {100, 190, 255, 255}},
      {"HANGAR TIER III (+30%)", {20.0f, 11.2f, -14.0f}, {90, 240, 145, 255}},
      {"INFORMANTES", {0.0f, 3.4f, 2.0f}, {250, 220, 85, 255}},
      {"SAIDA -> OVERWORLD", {0.0f, 3.5f, 34.0f}, {255, 215, 75, 255}},
  };

  borderTriggers_ = {
      {"Saida Sales Center -> Overworld",
       {-8.0f, -2.0f, 30.0f},
       {8.0f, 6.0f, 38.0f}},
  };

  SpawnPlayer(scene, {0.0f, 0.6f, 10.0f}, 180.0f, outPlayer);
  SpawnVehicle(scene, {-8.0f, 0.2f, 14.0f}, 90.0f, outVehicle);
}

bool ZoneManager::CheckBorderExit(Vector3 playerPos,
                                  std::string &outTriggerLabel) const {
  if (activeZone_ == ZoneId::Overworld)
    return false;
  for (const auto &bt : borderTriggers_) {
    if (bt.Contains(playerPos)) {
      outTriggerLabel = bt.label;
      return true;
    }
  }
  return false;
}

void ZoneManager::SubmitVisuals(engine::RenderingServer &renderer,
                                const engine::Scene &scene,
                                engine::Entity playerEnt,
                                engine::Entity vehicleEnt, bool inVehicle,
                                bool firstPerson, PlayerRole role,
                                const RobRunAssets *assets) const {
  if (activeZone_ == ZoneId::Overworld)
    return;

  const bool useMeshes = (assets && assets->IsReady());

  for (const auto &b : blocks_) {
    // Quando os .glb novos estao ativos, mantemos os pisos/estradas/agua e
    // deixamos os predios/props serem desenhados pelos .glb gerados do zero!
    if (useMeshes && b.size.y >= 1.5f && activeZone_ != ZoneId::Prison) {
      continue;
    }
    renderer.SubmitVfxBox({b.center, b.size, b.color, false});

    if (b.emissiveTrim) {
      renderer.SubmitVfxBox(
          {{b.center.x, b.center.y + b.size.y * 0.5f + 0.08f, b.center.z},
           {b.size.x + 0.12f, 0.16f, b.size.z + 0.12f},
           b.trimColor,
           false});
    }
  }

  // Modelos 3D .glb gerados do zero por zona (M4)
  if (useMeshes) {
    if (activeZone_ == ZoneId::LootyBay) {
      assets->Submit(renderer, "city/police_station.glb", {-10.0f, 0.0f, -14.0f}, 0.0f);
      assets->Submit(renderer, "city/hospital.glb", {10.0f, 0.0f, -14.0f}, 0.0f);
      assets->Submit(renderer, "city/art_gallery.glb", {0.0f, 0.0f, 16.0f}, 180.0f);
      assets->Submit(renderer, "city/house_loraine.glb", {-64.0f, 0.0f, -20.0f}, 0.0f);
      assets->Submit(renderer, "city/grand_hotel.glb", {-60.0f, 0.0f, 18.0f}, 180.0f);
      assets->Submit(renderer, "city/looty_bay_bank.glb", {62.0f, 0.0f, -16.0f}, 0.0f);
      assets->Submit(renderer, "city/shop_commercial.glb", {62.0f, 0.0f, 16.0f}, 180.0f);
      // Palmeiras e postes modernos na costa
      const Vector3 palms[] = {{-18, 0, 8}, {18, 0, 8}, {-44, 0, 8}, {44, 0, 8}, {-44, 0, -8}, {44, 0, -8}};
      for (const auto &pp : palms) {
        assets->Submit(renderer, "city/palm_tree.glb", pp, 25.0f);
      }
      const Vector3 lamps[] = {{-12, 0, -5}, {12, 0, -5}, {-50, 0, -5}, {50, 0, -5}};
      for (const auto &lp : lamps) {
        assets->Submit(renderer, "city/street_lamp_modern.glb", lp, 0.0f);
      }
    } else if (activeZone_ == ZoneId::DesertSettlement) {
      assets->Submit(renderer, "desert/plot_foundation.glb", {-22.0f, 0.0f, -20.0f});
      assets->Submit(renderer, "desert/plot_foundation.glb", {22.0f, 0.0f, -20.0f});
      assets->Submit(renderer, "desert/plot_foundation.glb", {-22.0f, 0.0f, 20.0f});
      assets->Submit(renderer, "desert/plot_foundation.glb", {22.0f, 0.0f, 20.0f});
      assets->Submit(renderer, "desert/desert_rock_01.glb", {-12.0f, 0.0f, -46.0f}, 15.0f, {2.5f, 2.5f, 2.5f});
      assets->Submit(renderer, "desert/desert_rock_01.glb", {14.0f, 0.0f, -48.0f}, 60.0f, {2.8f, 2.2f, 2.4f});
      assets->Submit(renderer, "desert/cactus_01.glb", {-10.0f, 0.0f, 12.0f});
      assets->Submit(renderer, "desert/cactus_01.glb", {12.0f, 0.0f, 14.0f}, 40.0f);
    } else if (activeZone_ == ZoneId::HubMotel) {
      assets->Submit(renderer, "hubs/lennys_motel_interior.glb", {0.0f, 0.0f, -14.0f});
      assets->Submit(renderer, "props/laundering_desk.glb", {0.0f, 0.0f, -4.0f});
      assets->Submit(renderer, "props/roulette_table.glb", {10.0f, 0.0f, -4.0f});
      assets->Submit(renderer, "props/nightstand_safe.glb", {-16.0f, 0.0f, -4.0f});
      assets->Submit(renderer, "props/atm_terminal.glb", {-10.0f, 0.0f, -4.0f});
      assets->Submit(renderer, "desert/cactus_01.glb", {-22.0f, 0.0f, 6.0f});
      assets->Submit(renderer, "desert/cactus_01.glb", {22.0f, 0.0f, 6.0f});
    } else if (activeZone_ == ZoneId::SalesCenter) {
      assets->Submit(renderer, "hubs/sales_hangar.glb", {-20.0f, 0.0f, -14.0f});
      assets->Submit(renderer, "hubs/sales_hangar.glb", {0.0f, 0.0f, -14.0f});
      assets->Submit(renderer, "hubs/sales_hangar.glb", {20.0f, 0.0f, -14.0f});
      assets->Submit(renderer, "props/cargo_crate.glb", {-6.0f, 0.0f, 2.0f});
      assets->Submit(renderer, "props/cargo_crate.glb", {6.0f, 0.0f, 2.0f});
      assets->Submit(renderer, "props/laundering_desk.glb", {0.0f, 0.0f, 2.0f});
    }
  }

  // Portais/barreiras luminosas visiveis nos triggers de borda de mapa
  for (const auto &bt : borderTriggers_) {
    const Vector3 c = bt.Center();
    const Vector3 s = bt.Size();
    renderer.SubmitVfxBox(
        {{c.x, 0.08f, c.z}, {s.x, 0.12f, s.z}, {250, 210, 75, 255}, false});

    // Dois pilares de sinalizacao na borda
    const float offX = (s.x > s.z) ? s.x * 0.45f : 0.0f;
    const float offZ = (s.z >= s.x) ? s.z * 0.45f : 0.0f;
    for (int side = -1; side <= 1; side += 2) {
      renderer.SubmitVfxBox({{c.x + offX * static_cast<float>(side), 2.2f,
                              c.z + offZ * static_cast<float>(side)},
                             {0.5f, 4.4f, 0.5f},
                             {250, 200, 65, 255},
                             false});
    }
  }

  // Veiculo tatico (.glb gerado do zero ou fallback)
  if (hasVehicle_) {
    if (const auto *vt = scene.Get<engine::Transform3D>(vehicleEnt)) {
      if (useMeshes) {
        const char *vehMesh = (role == PlayerRole::Cop)
                                  ? "vehicles/police_interceptor.glb"
                                  : "vehicles/sedan_starter.glb";
        assets->Submit(renderer, vehMesh, vt->position, vt->rotationDeg.y);
      } else {
        renderer.SubmitVfxBox({{vt->position.x, vt->position.y + 0.65f,
                                vt->position.z},
                               {2.1f, 0.9f, 4.3f},
                               {46, 56, 74, 255},
                               false});
        renderer.SubmitVfxBox({{vt->position.x, vt->position.y + 1.32f,
                                vt->position.z - 0.2f},
                               {1.85f, 0.62f, 2.2f},
                               {75, 130, 175, 255},
                               false});
      }
    }
  }

  // Jogador 3P (1.75m de altura — .glb gerado do zero ou fallback)
  if (!inVehicle && !firstPerson) {
    if (const auto *pt = scene.Get<engine::Transform3D>(playerEnt)) {
      if (useMeshes) {
        const char *charMesh = "chars/char_civilian.glb";
        if (activeZone_ == ZoneId::Prison)
          charMesh = "chars/char_prisoner.glb";
        else if (role == PlayerRole::Criminal)
          charMesh = "chars/char_criminal_masked.glb";
        else if (role == PlayerRole::Cop)
          charMesh = "chars/char_cop.glb";
        assets->Submit(renderer, charMesh, pt->position, pt->rotationDeg.y);
      } else {
        Color torsoCol = {58, 128, 198, 255};
        if (role == PlayerRole::Criminal)
          torsoCol = {215, 58, 72, 255};
        else if (role == PlayerRole::Cop)
          torsoCol = {38, 76, 168, 255};

        renderer.SubmitVfxBox({{pt->position.x, pt->position.y + 0.45f,
                                pt->position.z},
                               {0.52f, 0.90f, 0.34f},
                               {42, 46, 56, 255},
                               false});
        renderer.SubmitVfxBox({{pt->position.x, pt->position.y + 1.18f,
                                pt->position.z},
                               {0.58f, 0.60f, 0.36f},
                               torsoCol,
                               false});
        renderer.SubmitVfxBox({{pt->position.x, pt->position.y + 1.62f,
                                pt->position.z},
                               {0.32f, 0.32f, 0.32f},
                               (role == PlayerRole::Criminal)
                                   ? Color{30, 32, 38, 255}
                                   : Color{226, 192, 164, 255},
                               false});
      }
    }
  }
}

void ZoneManager::SubmitLootyBayEntities(engine::RenderingServer &renderer,
                                         const LootyBaySim &sim,
                                         const RobRunAssets *assets) const {
  if (activeZone_ != ZoneId::LootyBay)
    return;
  const bool useMeshes = (assets && assets->IsReady());

  // 1. Alvos de assalto (aneis de interacao)
  for (const auto &t : sim.Targets()) {
    const Color col = t.looted
                          ? Color{110, 115, 125, 160}
                          : (t.requiresJammer ? Color{245, 75, 115, 255}
                                              : Color{250, 195, 70, 255});
    renderer.SubmitVfxRing({{t.position.x, 0.12f, t.position.z}, 2.2f, col, 24});
    if (!t.looted && t.id == "grand_hotel") {
      if (useMeshes) {
        assets->Submit(renderer, "vehicles/sports_showroom.glb", t.position, 45.0f);
      } else {
        renderer.SubmitVfxBox({{t.position.x, 0.6f, t.position.z},
                               {2.0f, 0.8f, 4.1f},
                               {220, 48, 68, 255},
                               false});
      }
    }
  }

  // 2. Vans Fence + pilha fisica de dinheiro verde no balcao quando counterCash > 0
  for (const auto &f : sim.Fences()) {
    if (useMeshes) {
      assets->Submit(renderer, "vehicles/fence_van.glb",
                     {f.position.x, 0.0f, f.position.z - 1.6f}, 90.0f);
    } else {
      renderer.SubmitVfxBox({{f.position.x, 1.1f, f.position.z - 1.6f},
                             {2.3f, 2.2f, 4.6f},
                             {44, 52, 48, 255},
                             false});
    }
    renderer.SubmitVfxBox({{f.position.x, 0.55f, f.position.z + 1.1f},
                           {2.2f, 1.1f, 0.9f},
                           {118, 92, 68, 255},
                           false});
    renderer.SubmitVfxRing(
        {{f.position.x, 0.1f, f.position.z + 1.1f}, 2.0f, {80, 235, 140, 255}, 20});
    if (f.counterCash > 0) {
      if (useMeshes) {
        assets->Submit(renderer, "props/cash_stack.glb",
                       {f.position.x, 1.12f, f.position.z + 1.1f});
      } else {
        renderer.SubmitVfxBox({{f.position.x, 1.25f, f.position.z + 1.1f},
                               {0.9f, 0.28f, 0.5f},
                               {65, 235, 110, 255},
                               false});
      }
    }
  }

  // 3. ATMs
  for (const auto &a : sim.Atms()) {
    if (useMeshes) {
      assets->Submit(renderer, "props/atm_terminal.glb", a.position, 0.0f);
    } else {
      renderer.SubmitVfxBox({{a.position.x, 1.0f, a.position.z},
                             {0.9f, 2.0f, 0.7f},
                             a.hacked ? Color{85, 88, 96, 255}
                                      : Color{55, 135, 215, 255},
                             false});
    }
  }

  // 4. Balcao do Looty Bay Bank, Delegacia (Palmside) e Smuggler
  renderer.SubmitVfxRing({{sim.BankCounterPos().x, 0.12f, sim.BankCounterPos().z},
                          2.0f,
                          {85, 235, 145, 255},
                          22});
  renderer.SubmitVfxRing(
      {{sim.PoliceStationPos().x, 0.12f, sim.PoliceStationPos().z},
       2.2f,
       {65, 145, 245, 255},
       22});
  if (useMeshes) {
    assets->Submit(renderer, "vehicles/police_interceptor.glb",
                   {sim.PoliceStationPos().x - 5.0f, 0.0f,
                    sim.PoliceStationPos().z + 3.0f},
                   0.0f);
    assets->Submit(renderer, "props/cargo_crate.glb", sim.SmugglerPos());
  } else {
    renderer.SubmitVfxBox({{sim.PoliceStationPos().x - 5.0f, 0.65f,
                            sim.PoliceStationPos().z + 3.0f},
                           {2.1f, 0.9f, 4.3f},
                           {32, 46, 74, 255},
                           false});
    renderer.SubmitVfxBox({{sim.PoliceStationPos().x - 5.0f, 1.32f,
                            sim.PoliceStationPos().z + 2.8f},
                           {1.8f, 0.55f, 2.0f},
                           {235, 240, 248, 255},
                           false});
    renderer.SubmitVfxBox({{sim.SmugglerPos().x, 0.9f, sim.SmugglerPos().z},
                           {2.8f, 1.8f, 2.2f},
                           {168, 118, 62, 255},
                           false});
  }
  renderer.SubmitVfxRing({{sim.SmugglerPos().x, 0.12f, sim.SmugglerPos().z},
                          2.2f,
                          {250, 175, 70, 255},
                          22});

  // 5. Bloqueios Policiais nas 2 pontes centrais quando alerta ativo
  for (const auto &rb : sim.Roadblocks()) {
    if (!rb.active)
      continue;
    for (int side = -1; side <= 1; side += 2) {
      const float zOff = static_cast<float>(side) * 2.6f;
      if (useMeshes) {
        assets->Submit(renderer, "vehicles/police_interceptor.glb",
                       {rb.position.x, 0.0f, rb.position.z + zOff}, 0.0f);
      } else {
        renderer.SubmitVfxBox({{rb.position.x, 0.65f, rb.position.z + zOff},
                               {2.1f, 0.9f, 4.1f},
                               {28, 42, 72, 255},
                               false});
      }
    }
    renderer.SubmitVfxBox({{rb.position.x, 0.6f, rb.position.z},
                           {0.5f, 1.1f, 10.5f},
                           {235, 85, 65, 255},
                           false});
  }

  // 6. Bots Urbanos (Policia, Civis, Criminosos Rivais)
  for (const auto &b : sim.Bots()) {
    if (!b.alive)
      continue;
    if (useMeshes) {
      const char *m = "chars/char_civilian.glb";
      if (b.kind == BotKind::Police) m = "chars/char_cop.glb";
      else if (b.kind == BotKind::RivalCriminal) m = "chars/char_criminal_masked.glb";
      assets->Submit(renderer, m, b.position, b.yawDeg);
      continue;
    }
    Color torso{155, 175, 145, 255};
    Color head{224, 190, 162, 255};
    if (b.kind == BotKind::Police) {
      torso = {38, 86, 185, 255};
      head = {45, 62, 105, 255};
    } else if (b.kind == BotKind::RivalCriminal) {
      torso = {175, 48, 62, 255};
      head = {32, 34, 42, 255};
    }

    renderer.SubmitVfxBox({{b.position.x, b.position.y + 0.45f, b.position.z},
                           {0.48f, 0.90f, 0.32f},
                           {44, 48, 58, 255},
                           false});
    renderer.SubmitVfxBox({{b.position.x, b.position.y + 1.18f, b.position.z},
                           {0.54f, 0.58f, 0.34f},
                           torso,
                           false});
    renderer.SubmitVfxBox({{b.position.x, b.position.y + 1.60f, b.position.z},
                           {0.30f, 0.30f, 0.30f},
                           head,
                           false});
  }

  // 7. Tracers de disparos
  for (const auto &tr : sim.Tracers()) {
    renderer.SubmitVfxBeam({tr.start, tr.end, 0.05f, tr.color});
  }
}

void ZoneManager::SubmitDesertEntities(engine::RenderingServer &renderer,
                                       const DesertMacroSim &sim,
                                       const RobRunAssets *assets) const {
  if (activeZone_ != ZoneId::DesertSettlement)
    return;
  const bool useMeshes = (assets && assets->IsReady());

  // 1. Van fisica de cobranca de impostos (5%)
  const Vector3 vp = sim.TaxVanPos();
  const auto &van = sim.ActiveTaxVan();
  if (useMeshes) {
    assets->Submit(renderer, "vehicles/tax_van.glb", vp, 90.0f);
  } else {
    renderer.SubmitVfxBox({{vp.x, 1.25f, vp.z},
                           {2.6f, 2.3f, 5.2f},
                           van.collecting ? Color{245, 195, 55, 255}
                                          : Color{52, 62, 76, 255},
                           false});
  }
  renderer.SubmitVfxRing(
      {{vp.x, 0.14f, vp.z},
       3.2f,
       van.collecting ? Color{250, 85, 75, 255} : Color{250, 215, 80, 255},
       24});

  // 2. Painel de seguranca da Base Rival (Raid com Breach Decoders)
  const auto &rb = sim.ActiveRivalBase();
  if (useMeshes) {
    assets->Submit(renderer, "desert/base_house.glb",
                   {rb.panelPos.x, 0.0f, rb.panelPos.z - 2.5f}, 0.0f);
  } else {
    renderer.SubmitVfxBox({{rb.panelPos.x, 1.5f, rb.panelPos.z - 2.0f},
                           {8.0f, 3.0f, 6.0f},
                           {132, 114, 96, 255},
                           false});
  }
  renderer.SubmitVfxBox({{rb.panelPos.x, 1.2f, rb.panelPos.z + 1.5f},
                         {1.0f, 1.4f, 0.4f},
                         rb.breached ? Color{75, 240, 135, 255}
                                     : Color{235, 65, 80, 255},
                         false});
  renderer.SubmitVfxRing(
      {{rb.panelPos.x, 0.14f, rb.panelPos.z + 1.5f},
       2.4f,
       rb.breached ? Color{75, 240, 135, 255} : Color{240, 80, 95, 255},
       22});

  // 3. Bots do Deserto
  for (const auto &b : sim.Bots()) {
    if (!b.alive)
      continue;
    if (useMeshes) {
      assets->Submit(renderer,
                     b.allied ? "chars/char_cop.glb"
                              : "chars/char_criminal_masked.glb",
                     b.position, 0.0f);
      continue;
    }
    const Color torso = b.allied ? Color{75, 195, 130, 255}
                                 : Color{215, 65, 75, 255};
    renderer.SubmitVfxBox({{b.position.x, b.position.y + 0.45f, b.position.z},
                           {0.48f, 0.90f, 0.32f},
                           {48, 46, 44, 255},
                           false});
    renderer.SubmitVfxBox({{b.position.x, b.position.y + 1.18f, b.position.z},
                           {0.54f, 0.58f, 0.34f},
                           torso,
                           false});
    renderer.SubmitVfxBox({{b.position.x, b.position.y + 1.60f, b.position.z},
                           {0.30f, 0.30f, 0.30f},
                           {36, 36, 40, 255},
                           false});
  }
}

} // namespace grimor
