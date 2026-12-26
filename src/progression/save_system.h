#pragma once

#include "../inventory/inventory_system.h"
#include "../magic/magic_system.h"

#include <filesystem>
#include <string>

namespace grimor {

struct PersistentProfile {
  int magicStage = 9; // Estágio 9 -> 0
  int essenceXp = 0;
  int purifiedEther = 12500;
  int bankEther = 0;
  std::string boundGrimoireId = "grimoire_fire";
  std::array<std::string, 4> slotRunes{};
  int cloakStyleIdx = 0; // 0=Sombra, 1=Carmesim, 2=Safira, 3=Esmeralda, 4=Ouro
  int auraStyleIdx = 0;
  int sealedBreaksCompleted = 0;

  // Trilha paralela de Inquisidor (Patentes da Ordem: 0..3)
  int inquisitorRank = 0;
  int inquisitorXp = 0;
  int hideoutTrapsPlaced = 0;
  int eclipseCount = 0;

  const char *InquisitorRankName() const {
    static const char *kRanks[4] = {"Iniciado", "Sentinela", "Caçador do Selo",
                                    "Inquisidor-Chefe"};
    return kRanks[std::clamp(inquisitorRank, 0, 3)];
  }
  int AddInquisitorXp(int amount);

  // Eclipse do Conselho: converte estoque físico/esconderijo em Essência bônus
  // preservando Grimórios, Estágio de Magia, Runas, Banco e Bolso Selado!
  int TriggerCouncilEclipse(PlayerInventoryState &inv, const GameDatabase &db);

  int EssenceForNextStage() const {
    return 350 + (9 - magicStage) * 150;
  }

  // Retorna quantos Estágios subiu (0 se não subiu).
  int AddEssence(int amount);

  bool Save(const std::filesystem::path &path,
            const PlayerInventoryState &inv) const;
  bool Load(const std::filesystem::path &path, PlayerInventoryState &inv,
            const GameDatabase &db);
};

} // namespace grimor
