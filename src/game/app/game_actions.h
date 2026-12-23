#pragma once

#include "engine/input/input_manager.h"

// Camada de Jogo (Game Layer): Mapeamento semântico de ações e eixos de Arcane Heist.
// Mantém a camada engine/ 100% agnóstica às regras deste jogo.
namespace GameAction {
    constexpr engine::ActionId Jump             = 0;
    constexpr engine::ActionId Sprint           = 1;
    constexpr engine::ActionId Interact         = 2;
    constexpr engine::ActionId PrimaryFire      = 3;
    constexpr engine::ActionId SecondaryParry   = 4;
    constexpr engine::ActionId CastUtility1     = 5;
    constexpr engine::ActionId CastUtility2     = 6;
    constexpr engine::ActionId ToggleCameraView = 7;
    constexpr engine::ActionId SwapShoulder     = 8;
    constexpr engine::ActionId TacticalPing     = 9;
    constexpr engine::ActionId ToggleInventory  = 10;
    constexpr engine::ActionId ToggleMap        = 11;
    constexpr engine::ActionId ToggleParty      = 12;
    constexpr engine::ActionId PauseBack        = 13;

    // Slots rápidos (Classes no Hub / Consumíveis em Partida)
    constexpr engine::ActionId Slot1            = 14;
    constexpr engine::ActionId Slot2            = 15;
    constexpr engine::ActionId Slot3            = 16;
    constexpr engine::ActionId Slot4            = 17;
    constexpr engine::ActionId Slot5            = 18;

    // Atalhos de estação (Forja) e Pós-Run
    constexpr engine::ActionId ForgeUpgradeHp   = 19;
    constexpr engine::ActionId ForgeUpgradeMana = 20;
    constexpr engine::ActionId ForgeUpgradeDmg  = 21;
    constexpr engine::ActionId ForgeUpgradeBag  = 22;
    constexpr engine::ActionId RetryRun         = 23;
    constexpr engine::ActionId ReturnToHub      = 24;

    // Sistema, Rede e Edição de Texto
    constexpr engine::ActionId QuitApp          = 25;
    constexpr engine::ActionId ToggleFullscreen = 26;
    constexpr engine::ActionId ToggleDebugHud   = 27;
    constexpr engine::ActionId NetStartHost     = 28;
    constexpr engine::ActionId NetConnect       = 29;
    constexpr engine::ActionId NetDisconnect    = 30;
    constexpr engine::ActionId TextBackspace    = 31;
    constexpr engine::ActionId TextConfirm      = 32;
}

namespace GameAxis {
    constexpr engine::AxisId MoveX = 0; // A (-1) / D (+1)
    constexpr engine::AxisId MoveY = 1; // S (-1) / W (+1)
}

inline void RegisterDefaultGameBindings(engine::InputManager& input) {
    using engine::Key;
    using engine::KeyMod;
    using engine::MouseBtn;

    input.ClearBindings();

    // Eixos de movimentação espacial
    input.BindAxisKeys(GameAxis::MoveX, Key::A, Key::D);
    input.BindAxisKeys(GameAxis::MoveY, Key::S, Key::W);

    // Locomoção e interação
    input.BindKey(GameAction::Jump,             Key::Space);
    input.BindKey(GameAction::Sprint,           Key::LeftShift);
    input.BindKey(GameAction::Interact,         Key::F);

    // Combate e habilidades
    input.BindMouseButton(GameAction::PrimaryFire,    MouseBtn::Left);
    input.BindMouseButton(GameAction::SecondaryParry, MouseBtn::Right);
    input.BindKey(GameAction::CastUtility1,     Key::Q, KeyMod::NoAlt);
    input.BindKey(GameAction::CastUtility2,     Key::E);

    // Câmera, tática e HUD
    input.BindKey(GameAction::ToggleCameraView, Key::V);
    input.BindKey(GameAction::SwapShoulder,     Key::X);
    input.BindKey(GameAction::TacticalPing,     Key::G);
    input.BindKey(GameAction::ToggleInventory,  Key::I);
    input.BindKey(GameAction::ToggleInventory,  Key::Tab);
    input.BindKey(GameAction::ToggleMap,        Key::M);
    input.BindKey(GameAction::ToggleParty,      Key::P);
    input.BindKey(GameAction::PauseBack,        Key::Escape);

    // Slots numéricos
    input.BindKey(GameAction::Slot1,            Key::Num1);
    input.BindKey(GameAction::Slot2,            Key::Num2);
    input.BindKey(GameAction::Slot3,            Key::Num3);
    input.BindKey(GameAction::Slot4,            Key::Num4);
    input.BindKey(GameAction::Slot5,            Key::Num5);

    // Atalhos de Forja e Fim de Run
    input.BindKey(GameAction::ForgeUpgradeHp,   Key::Z);
    input.BindKey(GameAction::ForgeUpgradeMana, Key::X);
    input.BindKey(GameAction::ForgeUpgradeDmg,  Key::C);
    input.BindKey(GameAction::ForgeUpgradeBag,  Key::B);
    input.BindKey(GameAction::RetryRun,         Key::R);
    input.BindKey(GameAction::ReturnToHub,      Key::H);

    // Sistema, Rede e Texto
    input.BindKey(GameAction::QuitApp,          Key::Q,     KeyMod::RequireAlt);
    input.BindKey(GameAction::ToggleFullscreen, Key::F11);
    input.BindKey(GameAction::ToggleFullscreen, Key::Enter, KeyMod::RequireAlt);
    input.BindKey(GameAction::ToggleDebugHud,   Key::F3);
    input.BindKey(GameAction::NetStartHost,     Key::F5);
    input.BindKey(GameAction::NetConnect,       Key::F6);
    input.BindKey(GameAction::NetDisconnect,    Key::F7);
    input.BindKey(GameAction::TextBackspace,    Key::Backspace);
    input.BindKey(GameAction::TextConfirm,      Key::Enter, KeyMod::NoAlt);
}
