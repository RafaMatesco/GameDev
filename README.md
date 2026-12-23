# Arcane Heist

**Arcane Heist** é um *Extraction Shooter Mágico* 3D (PvE / Co-op / PvPvE *player-hosted*) escrito em **C++20**, projetado com uma arquitetura estrita em duas camadas: uma **Engine reutilizável e agnóstica de jogo** (`arcane_engine`) e uma **Game Layer orientada a dados e eventos** (`ArcaneHeist`).

> **Nota para Agentes de IA / Revisores (ex.: Gemini Web):** Este `README.md` documenta integralmente a árvore de código, os contratos entre subsistemas, o ciclo de vida determinístico de 7 fases, os fluxos de dados/eventos, o pipeline de renderização e as invariantes de engenharia do repositório.

> **Repositórios separados:** a engine vive em [RafaMatesco/ArcaneEngine](https://github.com/RafaMatesco/ArcaneEngine) (targets rcane_engine, pasta `engine/` naquele repo). Este repo contém apenas o jogo (`src/game/`) e consome a engine via CMake `FetchContent` (ou checkout local irmão em `../ArcaneEngine`). Onde este README citar `src/engine/`, o caminho real é `engine/` no repo da engine.

---

## Sumário
1. [Visão Geral do Jogo](#1-visão-geral-do-jogo)
2. [Stack Tecnológica & Dependências](#2-stack-tecnológica--dependências)
3. [Arquitetura em Duas Camadas (Isolamento via CMake)](#3-arquitetura-em-duas-camadas-isolamento-via-cmake)
4. [Árvore Completa do Projeto](#4-árvore-completa-do-projeto)
5. [Ciclo de Vida Determinístico (7 Fases)](#5-ciclo-de-vida-determinístico-7-fases)
6. [Camada 1 — `arcane_engine` (`src/engine/`)](#6-camada-1--arcane_engine-srcengine)
7. [Camada 2 — `ArcaneHeist` (`src/game/`)](#7-camada-2--arcaneheist-srcgame)
8. [Pipeline Gráfico & Render Passes](#8-pipeline-gráfico--render-passes)
9. [Arquitetura de Rede (Player-Hosted UDP)](#9-arquitetura-de-rede-player-hosted-udp)
10. [Compilação e Execução](#10-compilação-e-execução)
11. [Controles e Atalhos de Debug](#11-controles-e-atalhos-de-debug)
12. [Invariantes de Engenharia (Regras para Contribuição)](#12-invariantes-de-engenharia-regras-para-contribuição)

---

## 1. Visão Geral do Jogo

- **Gênero:** Extraction Shooter Mágico em 1ª e 3ª pessoa (alternância instantânea com colisão de câmera e *shoulder swap*).
- **Direção de Arte:** Fantasia estilizada *low/mid-poly* com **Toon / Cel-Shading suave** em GLSL 330, texturas com mipmaps trilineares e zero sombras dinâmicas pesadas (foco em 144+ FPS em hardware intermediário e ótima performance em *low-end*).
- **Loop Principal:**
  1. **Menu Principal & Perfis:** Seleção/criação de slots de save (`saves/*.sav`), edição de identidade (nome + tag de clã) e código de sala/IP.
  2. **Hub (Esconderijo):** Escolha de Classe/Grimório, Forja de upgrades permanentes (HP, Mana, Dano, Mochila), gerenciamento espacial de inventário (*Stash*, *Backpack*, *Safe Pouch*), bonecos de treino e seleção de Contrato + Modificador.
  3. **Infiltração & Combate (Contratos de 15 minutos):** Mapas modulares 3D em arquipélagos (`Wind Ruins`, `Solar Tower`, `Arcane Abyss`), guardas com IA escalonada por *Power Score* (`Sentry`, `Scout`, `Brute`) e Mini-Boss de 2 fases (`Boss`), eventos dinâmicos (*Eclipse*) e cofres menores + Cofre Principal.
  4. **Extração:** Ativação e defesa de portais de fuga antes do fim do Colapso Arcano. Itens na *Safe Pouch* persistem mesmo em derrota; o restante da mochila precisa ser extraído.

### Classes / Grimórios (`ClassType`)
| Enum | Classe | Papel Tático | Rig / Arma |
|---|---|---|---|
| `FireMage` | Mago de Fogo | Dano à distância e explosões carregadas | `Mage` + `Staff` |
| `GravityWarrior` | Guerreiro da Gravidade | Linha de frente, resistência a dano e controle | `Knight` + `Sword` |
| `ShadowWarlock` | Bruxo das Sombras | Infiltração, mobilidade furtiva e debuffs | `Rogue` + `Dagger` |
| `WindDruid` | Druida do Vento | Alta mobilidade, regeneração e controle aéreo | `Ranger` + `Staff` |
| `SpaceSorcerer` | Feiticeiro Espacial | Manipulação espacial, projéteis perfurantes e portais | `Mage` + `Wand` |

---

## 2. Stack Tecnológica & Dependências

| Componente | Tecnologia | Detalhes |
|---|---|---|
| **Linguagem** | **C++20** | `CMAKE_CXX_STANDARD 20`, sem extensões proprietárias (`CMAKE_CXX_EXTENSIONS OFF`), zero RTTI no barramento de eventos |
| **Build System** | **CMake 3.20+** | Gerenciamento automático de dependências via `FetchContent` (sem submódulos manuais) |
| **Gráficos / RHI / Janela / Áudio** | **raylib 5.5** | Backend OpenGL 3.3 + GLSL 330, `miniaudio` embutido, carregamento de `glTF` / `GLB` |
| **Rede Multiplayer** | **ENet v1.3.18** | Transporte UDP leve com canais confiáveis/não-confiáveis para sessões *player-hosted* (até 12 peers, porta padrão `27015`) |
| **Plataforma** | **Windows / Desktop** | Suporte nativo a Win32 (`ws2_32`, `winmm`) e captura de exceções SEH + sinais POSIX em `arcane_heist.log` |

---

## 3. Arquitetura em Duas Camadas (Isolamento via CMake)

O projeto impõe separação física e em tempo de compilação no `CMakeLists.txt` entre dois targets:

```mermaid
flowchart TD
    subgraph GameLayer["Target EXECUTABLE: ArcaneHeist (src/game/)"]
        App["app/ (ArcaneHeistApp, GameActions, main.cpp)"]
        Data["data/ (GameCatalog, GameTypes, Inventory, Save)"]
        Systems["systems/ (Player, PlayerAnim, Magic, ExtractionState)"]
        WorldCam["world/ (World, Camera)"]
        SceneView["rendering/ (GameSceneView)"]
        AudioDir["audio/ (GameAudioDirector)"]
        UI["ui/ (UIManager, InventoryUI, HudAndMenus)"]
        Net["net/ (NetManager - ENet)"]
        Events["events/ (GameEvents)"]
    end

    subgraph EngineLayer["Target STATIC LIB: arcane_engine (src/engine/)"]
        Core["core/ (EngineLoop, IGameApp, EventBus, DeferredCommandQueue, FlatPool)"]
        Input["input/ (InputManager - ActionId/AxisId + FixedUpdate Latch)"]
        Servers["servers/ (AssetManager, RenderingServer, AudioServer, PhysicsQueries)"]
        Platform["platform/ (PlatformWindow, InputCodes, CrashLog)"]
    end

    GameLayer -->|"Depende unilateralmente"| EngineLayer
    EngineLayer -->|"Backend RHI / Áudio / OS"| Raylib["raylib 5.5 (OpenGL 3.3)"]
    Net -->|"UDP Transporte"| ENet["ENet v1.3.18"]
```

- **`arcane_engine` (`STATIC`)**: Possui `target_include_directories(arcane_engine PRIVATE src/engine)`. **Não tem visibilidade de include para `src/game/`**, tornando estruturalmente impossível acoplar servidores de baixo nível (renderizador, áudio, input, assets, loop) a tipos de gameplay (`Player`, `Enemy`, `ClassType`, `Vault`, etc.).
- **`ArcaneHeist` (`EXECUTABLE`)**: Implementa a interface `engine::IGameApp` (`ArcaneHeistApp`), traduz entidades de gameplay em comandos puros dos servidores da engine e conecta sistemas via `engine::EventBus` e `engine::DeferredCommandQueue`.

---

## 4. Árvore Completa do Projeto

```text
GameDev/
├── CMakeLists.txt                        # Build C++20: FetchContent (raylib 5.5, ENet 1.3.18) + targets arcane_engine e ArcaneHeist
├── GDD.md                                # Game Design Document essencial (visão, arte, classes, loop)
├── README.md                             # Documentação arquitetural e técnica completa do repositório
├── run.bat                               # Script utilitário Windows (git pull -> cmake configure -> build Release -> run)
├── assets/                               # Assets de runtime resolvidos pelo AssetManager
│   ├── animations/                       # Conjuntos de animação esquelética GLB (UAL1/UAL2, Rig_Medium_*)
│   ├── icons/                            # Ícones 2D de inventário e HUD (gold, grimoire, potion, relic, rune)
│   ├── models/                           # Rigs 3D de personagens, cabeças, cabelos e inimigos (glTF/GLB + texturas)
│   ├── props/                            # Props interativos e objetos modulares 3D
│   ├── scenery/                          # Peças arquiteturais das arenas e do Hub (pisos, paredes, árvores, cofres, forja)
│   ├── sfx/                              # Efeitos sonoros WAV (com fallback procedural automático no AudioServer)
│   └── weapons/                          # Modelos 3D acoplados ao osso da mão (dagger, staff, sword, wand)
└── src/
    ├── engine/                           # Camada 1: Engine Agnóstica (namespace engine) — ZERO acesso a src/game/
    │   ├── platform/
    │   │   ├── input_codes.h             # Enums agnósticos de hardware: Key, MouseBtn, KeyMod e Vec2
    │   │   ├── platform_window.h/.cpp    # Janela, VSync/FPS cap, delta time bruto, captura de cursor, fullscreen e clipboard
    │   │   └── crash_log.h/.cpp          # Handler SEH (Windows) / sinais + logger timestamped (arcane_heist.log)
    │   ├── core/
    │   │   ├── command_queue.h           # DeferredCommandQueue (fila double-buffered executada após LateUpdate)
    │   │   ├── event_bus.h               # EventBus Pub/Sub tipado em tempo de compilação (ID estático por template, zero RTTI)
    │   │   ├── object_pool.h             # FlatPool<T> contíguo em memória com remoção O(1) via EraseSwap (swap-and-pop)
    │   │   ├── game_app.h                # EngineContext (injeção dos subsistemas) e interface IGameApp
    │   │   └── engine_loop.h/.cpp        # Loop principal com acumulador físico 60Hz, anti-spiral-of-death, alpha e teardown reverso
    │   ├── input/
    │   │   └── input_manager.h/.cpp      # Mapeamento ActionId/AxisId + fixedPressedLatch para não perder inputs entre ticks 60Hz
    │   └── servers/
    │       ├── asset_manager.h/.cpp      # Cache refcounted com Handles geracionais (RIDs) e slots estáveis (std::deque)
    │       ├── audio_server.h/.cpp       # Reprodução por SoundHandle/MusicHandle, throttling e síntese PCM 16-bit procedural
    │       ├── physics_queries.h         # Primitivas geométricas puras (AABB, colisão Cilindro-Esfera, raycasts simples)
    │       └── rendering_server.h/.cpp   # ViewFrustum 6 planos, Toon Shader GLSL 330, Rig skinning + remapeamento de ossos e 4 Passes 3D
    └── game/                             # Camada 2: Jogo Arcane Heist (depende de arcane_engine)
        ├── data/
        │   ├── game_types.h              # Enums de domínio: ClassType, EnemyKind, ContractId, RunModifier, RunPhase, AnimState, SceneryModelId...
        │   ├── game_catalog.h/.cpp       # Data Assets imutáveis: ClassGrimoireDef, EnemyArchetypeDef, ContractDef e tabelas de paths 3D
        │   ├── inventory.h/.cpp          # Definições de itens, raridades, grade espacial (Stash, Backpack, Safe Pouch) e loot
        │   └── save.h/.cpp               # Serialização/desserialização de perfis, ouro, upgrades da forja, stash e identidade
        ├── events/
        │   └── game_events.h             # Eventos de domínio: EvSpellCast, EvDamageDealt, EvVaultOpened, EvRunEnded, EvConsumableUsed
        ├── audio/
        │   └── game_audio.h/.cpp         # GameAudioDirector: inscreve-se no EventBus e aciona SFX/BGM no AudioServer
        ├── world/
        │   ├── world.h/.cpp              # Construção procedural/modular do Hub e dos 3 Contratos (colisores AABB + instâncias SceneryModelId)
        │   └── camera.h/.cpp             # Câmera 1ª/3ª pessoa com shoulder offset interpolado e prevenção de clipping em paredes
        ├── systems/
        │   ├── player.h/.cpp             # Locomoção física 60Hz (gravidade, jump, sprint, stamina, mana, parry RMB) guiada por ClassGrimoireDef
        │   ├── player_anim.h             # PlayerAnimController determinístico (máquina de estados e fase de animação atualizada em Update)
        │   ├── magic.h/.cpp              # Conjuração normal/carregada, utilitários Q/E, FlatPool de projéteis/partículas e eventos no EventBus
        │   └── extraction_state.h/.cpp   # Estado da run, IA de guardas e Mini-Boss, cofres, portais, Eclipse, números flutuantes e combate
        ├── net/
        │   └── net.h/.cpp                # NetManager (ENet): Host/Client, sincronização de players, magias, PvP hits, pings táticos e mundo
        ├── rendering/
        │   └── game_scene_view.h/.cpp    # Ponte Jogo -> Engine: converte World, Player, RemotePlayers, Enemies e Magic em comandos do RenderingServer
        ├── ui/
        │   ├── ui_manager.h/.cpp         # Primitivas 2D estilizadas, barras, cards, fontes e minimapa/mapa tático orientado a Data Assets
        │   ├── inventory_ui.h/.cpp       # Interface espacial drag-and-drop e menu de contexto para Mochila, Cofres, Stash e Safe Pouch
        │   └── hud_and_menus.h/.cpp      # ScreenSpaceHudPass: Menu Principal, Estações do Hub, HUD de combate, Boss bar, Resumo Pós-Run e Debug [F3]
        └── app/
            ├── game_actions.h            # IDs semânticos (GameAction / GameAxis) e registro declarativo de bindings padrão
            ├── arcane_heist_app.h/.cpp   # Orquestrador central implementando engine::IGameApp
            └── main.cpp                  # Ponto de entrada mínimo: instala CrashLog, configura LoopConfig e executa EngineLoop::Run
```

---

## 5. Ciclo de Vida Determinístico (7 Fases)

O `engine::EngineLoop` (`src/engine/core/engine_loop.cpp`) governa toda a execução do programa em uma ordem estrita e previsível:

```mermaid
sequenceDiagram
    participant Loop as EngineLoop
    participant Input as InputManager
    participant App as IGameApp (ArcaneHeistApp)
    participant Queue as DeferredCommandQueue
    participant Servers as Audio / Rendering / Window

    Note over Loop,Servers: Fase 1 — Inicialização em Duas Etapas
    Loop->>Servers: Window.Init -> Assets.Init -> Audio.Init -> Renderer.Init
    Loop->>App: OnInit(ctx) (carrega saves, mundos, modelos, rigs, bindings)
    Loop->>App: OnStart(ctx) (assina canais do EventBus)
    Loop->>Queue: Flush()

    loop A cada Frame (enquanto !ShouldClose && !quitRequested)
        Note over Loop,App: Fase 2 — Coleta de Entrada
        Loop->>Input: PollHardware() (teclado, mouse, lookDelta, codepoints, latches)
        Loop->>App: ProcessInput(ctx, dt) (rotação 144Hz+, atalhos globais, UI toggles)

        Note over Loop,App: Fase 3 — Simulação Física Determinística (60 Hz)
        loop Enquanto accumulator >= 1/60s (máx. 5 sub-steps)
            Loop->>App: FixedUpdate(ctx, 1/60s) (física do Player, projéteis, colisões, IA)
            Loop->>Input: ClearFixedStepLatches()
        end
        Note over Loop: Calcula alpha = clamp(accumulator / fixedDt, 0, 1)

        Note over Loop,App: Fase 4 — Atualização de Frame
        Loop->>App: Update(ctx, dt) (menus, timers visuais, PlayerAnimController, NetManager)

        Note over Loop,Servers: Fase 5 — Atualização Tardia
        Loop->>App: LateUpdate(ctx, dt, alpha) (interpolação do player e câmera 1P/3P)
        Loop->>Servers: Audio.UpdateStreams()

        Note over Loop,Queue: Fase 6 — Descarga Estrutural Segura
        Loop->>Queue: Flush() (trocas de fase, resets de run, spawns/despawns adiados)

        Note over Loop,Servers: Fase 7 — Renderização
        Loop->>Servers: Window.BeginFrame()
        Loop->>App: Render(ctx, alpha) (RenderingServer 3D Passes + ScreenSpaceHudPass 2D)
        Loop->>Servers: Window.EndFrame()
    end

    Note over Loop,Servers: Teardown Estritamente Reverso
    Loop->>Queue: Clear() & EventBus.Clear()
    Loop->>App: OnShutdown(ctx) (flush de save pendente e desconexão ENet)
    Loop->>Servers: Renderer.Shutdown -> Audio.Release -> Assets.UnloadAll -> Audio.Close -> Window.Shutdown
```

### Detalhes Importantes do Loop
- **Proteção contra *Spiral of Death*:** `rawDt` é limitado a `maxFrameDelta = 0.25f` e no máximo `maxSubSteps = 5` passos físicos por quadro.
- **Input Latching para 60Hz (`fixedPressedLatch`):** Cliques rápidos ou pulos ocorridos em monitores de alta taxa de atualização (144Hz/240Hz) entre dois ticks de `FixedUpdate` ficam retidos em `IsFixedPressed(action)` até que o próximo passo físico os consuma.
- **Interpolação Visual (`alpha`):** A física roda a 60Hz, mas `LateUpdate` e `Render` recebem `alpha` $\in [0, 1]$ para interpolar suavemente posição da entidade e câmera na taxa nativa do monitor.

---

## 6. Camada 1 — `arcane_engine` (`src/engine/`)

### `core/event_bus.h` — `engine::EventBus`
- Barramento Pub/Sub síncrono e **100% tipado em tempo de compilação**, sem `dynamic_cast`, sem `typeid` (zero RTTI) e sem chaves baseadas em `std::string`.
- Cada tipo de struct `EventT` recebe um índice sequencial único via template estático (`TypeId<EventT>()`), indexando diretamente `std::vector<std::unique_ptr<IChannel>>` em $O(1)$.

### `core/command_queue.h` — `engine::DeferredCommandQueue`
- Fila *double-buffered* (`pending_` e `executing_`).
- Permite agendar mutações estruturais (como `ResetEntireRun`, transições Hub $\leftrightarrow$ Partida ou limpeza de pools) durante `FixedUpdate`/`Update` sem invalidar iteradores ativos. Como `Flush()` faz `swap` entre os vetores antes de executar, comandos podem enfileirar novos comandos para o próximo ciclo com segurança.

### `core/object_pool.h` — `engine::FlatPool<T>`
- Container contíguo em memória (cache-friendly para L1/L2) pré-reservado (`Reserve`).
- Remoção em $O(1)$ via `EraseSwap(idx)` (*swap-and-pop*), eliminando realocações no *hot path* e deslocamentos lineares $O(N)$ de `std::vector::erase` em sistemas de alta frequência (projéteis, partículas, ondas de choque, orbes inimigos).

### `servers/asset_manager.h` — `engine::AssetManager`
- Único ponto de I/O de disco e gerenciamento de tempo de vida de `Model`, `Texture2D`, `Sound`, `Music`, `Font`, `Shader` e `ModelAnimation*`.
- **Handles Geracionais (`Handle<Tag>`):** Par `{ uint32_t index, uint32_t generation }`. Ao destruir um recurso, a geração do slot é incrementada, invalidando imediatamente qualquer handle antigo (*anti use-after-free*).
- **Contagem de Referências & Ponteiros Estáveis:** Armazena slots em `std::deque<Slot>`, garantindo estabilidade de endereços e compartilhamento automático quando o mesmo caminho relativo é requisitado mais de uma vez.
- **Resolução Automática de Caminhos:** Busca assets no diretório atual (`cwd`), na raiz do projeto (`../../`) e no diretório do executável, com cache em memória (`resolveCache_`).

### `servers/audio_server.h` — `engine::AudioServer`
- Reproduz clipes `SfxClip` com controle de pitch e *throttling* temporal (`PlayThrottled`) para evitar saturação sonora quando dezenas de projéteis colidem simultaneamente.
- **Fallback Procedural PCM 16-bit:** Se um arquivo `.wav` opcional não existir em `assets/sfx/`, `LoadSfxOrProcedural` sintetiza automaticamente em RAM uma forma de onda com varredura de frequência (`startFreq` $\to$ `endFreq`), envelope e mix de ruído (`ProceduralToneDesc`).

### `servers/physics_queries.h`
- Funções matemáticas/espaciais puras e *header-only* para testes de interseção AABB 3D, resolução de penetração horizontal/vertical e colisão cilindro-esfera para personagens, projéteis e cenário.

---

## 7. Camada 2 — `ArcaneHeist` (`src/game/`)

### Padrão *Data Assets* (`data/game_catalog.h/.cpp`)
Todos os parâmetros de balanceamento, nomes, cores, multiplicadores passivos, escalas visuais e referências a modelos/armas vivem em tabelas estáticas imutáveis (`const ClassGrimoireDef&`, `const EnemyArchetypeDef&`, `const ContractDef&`), inspiradas em *ScriptableObjects* (Unity) / *Resources* (Godot). As structs de runtime (`Player`, `Enemy`, `Projectile`) carregam apenas o estado mutável da partida.

### Comunicação Desacoplada por Eventos (`events/game_events.h`)
A simulação (`MagicSystem`, `ExtractionState`, `ArcaneHeistApp`) nunca chama métodos de áudio diretamente. Em vez disso, publica eventos no `engine::EventBus`:
- `EvSpellCast`: Disparado ao lançar ataque primário ou utilitários (`Q`/`E`). Consumido por `GameAudioDirector` (SFX por classe/pitch) e `PlayerAnimController` (transição para estado `Cast`).
- `EvDamageDealt`: Disparado ao causar dano/abate. Aciona SFX de hit/kill com *throttling* e feedback visual (números de dano flutuantes).
- `EvVaultOpened`: Disparado ao abrir cofres menores ou o Cofre Principal.
- `EvRunEnded`: Disparado na extração bem-sucedida ou derrota por morte/colapso arcano.
- `EvConsumableUsed`: Disparado ao consumir poções/itens rápidos nos slots `1–5`.

### Principais Sistemas de Gameplay (`systems/` & `world/`)
- **`World` (`world/world.h/.cpp`):** Constrói geometricamente o Hub e os 3 mapas de contrato em escala de arquipélago (~360m), separando caixas de colisão física (`Collider`) das instâncias visuais (`SceneryModelId` + transform + raio de culling).
- **`Player` (`systems/player.h/.cpp`):** Simulação a 60Hz com aceleração/atrito ponderados, gravidade customizável por modificador (`LowGravity`), *sprint* baseado em stamina, *Parry* no botão direito do mouse (`RMB`) e atributos derivados dos upgrades da Forja + passivas do `ClassGrimoireDef`.
- **`PlayerAnimController` (`systems/player_anim.h`):** Calcula estado (`Idle`, `Walk`, `Run`, `Jump`, `Cast`, `Hit`) e avanço de quadros exclusivamente durante `Update(dt)` — **nunca dentro do `Render`**, mantendo o passe de desenho puro e livre de mutação de estado.
- **`MagicSystem` (`systems/magic.h/.cpp`):** Suporta conjuração rápida e conjuração carregada ($\ge 75\%$ de carga altera projéteis para a variante `primaryCharged` do catálogo, adicionando splash, perfuração, múltiplos projéteis ou knockback), duas habilidades utilitárias por classe e `FlatPool` para projéteis e partículas.
- **`ExtractionState` (`systems/extraction_state.h/.cpp`):** Gerencia a partida ativa: cronômetro de Colapso Arcano, evento dinâmico de *Eclipse*, escalonamento dinâmico de HP/dano dos inimigos pelo *Power Score* médio do grupo (solo e co-op), IA tática por arquétipo (`Sentry`, `Scout`, `Brute`), Mini-Boss de 2 fases com barra dedicada, abertura animada de cofres com colisão e ativação dos 3 portais de extração.

---

## 8. Pipeline Gráfico & Render Passes

A renderização é dividida entre o tradutor de cena (`GameSceneView` em `src/game/rendering/`) e o servidor gráfico (`RenderingServer` em `src/engine/servers/`), seguidos pelo passe 2D (`HudAndMenus` em `src/game/ui/`):

1. **`ViewFrustum` Culling em $O(1)$:** Na submissão (`SubmitStaticMesh`, `SubmitTranslucentMesh`, `SubmitSkinnedActor`), cada comando é testado imediatamente contra os 6 planos do frustum da câmera e sua distância máxima (`maxDrawDist`). Objetos fora de visão são descartados antes mesmo de entrar nas filas de ordenação.
2. **Pass 1 — `OpaqueSceneryPass`:** Ordena malhas estáticas opacas por `ModelHandle`, minimizando trocas de VAO/textura/material no driver OpenGL, iluminadas pelo **Toon Shader GLSL 330** embutido.
3. **Pass 2 — `SkinnedActorsPass`:** Ordena atores animados (jogador local, jogadores remotos, guardas e Boss) por `RigHandle`. Possui **remapeamento automático de ossos** entre bibliotecas de animação GLB e modelos, **cache de pose por frame** (`AnimateRigIfNeeded` evita recalcular skinning se o mesmo rig já está no mesmo clipe/frame), ocultação automática de submalhas da cabeça/cabelo em 1ª pessoa (`hideIn1P`) e acoplamento da arma 3D diretamente à matriz do osso da mão (`handSlotBoneIdx`).
4. **Pass 3 — `TranslucentMeshPass`:** Ordena malhas translúcidas *back-to-front* pela distância quadrática à câmera (`distSq`).
5. **Pass 4 — `UnlitVfxPass`:** Desenha projéteis mágicos (`VfxOrbCmd`), partículas, anéis/ondas de choque (`VfxWireCylinderCmd`), zonas de extração e marcadores táticos 3D sem custo de iluminação.
6. **Pass 5 — `ScreenSpaceHudPass` (2D):** Executado fora do `Mode3D`, renderiza miras, barras de vida/mana/stamina/carga, indicadores direcionais de dano, barra do Boss, minimapa/mapa expandido, inventário espacial *drag-and-drop*, menus do Hub e o overlay de telemetria de engine (`[F3]`: contadores de `RenderStats` — submetidos, visíveis, descartados por frustum, updates de skinning e primitivas VFX).

---

## 9. Arquitetura de Rede (Player-Hosted UDP)

Implementada em `src/game/net/net.h/.cpp` sobre **ENet**:
- **Topologia:** *Listen Server* (*Player-Hosted*) na porta UDP `27015` (até `12` peers simultâneos), sem necessidade de servidores dedicados externos. Geração automática de código curto de sala/IP local (`GetRoomCode()`, `GetBestLocalIP()`).
- **Autoridade e Sincronização:**
  - Cada cliente simula localmente sua própria movimentação e câmera em 60Hz/144Hz+ e transmite pacotes compactos de estado (`SendLocalState`: posição, yaw/pitch, classe, `animState`, `powerScore`, flag Hub/Run), conjurações (`SendSpellCast`), hits PvP (`SendPvPHit`) e pings táticos 3D (`SendPing`).
  - O **Host** mantém e replica periodicamente o estado autoritativo do mundo da partida (`SendWorldSync`: posições, HP e estado vivo/morto dos inimigos + máscara de bits `vaultOpenedMask` dos cofres abertos).
  - Suporte integrado a **Sistema de Party & Clãs** (`IsFriendly` verifica `partyId` compartilhado ou mesma `clanTag` para distinguir aliados em Co-op de oponentes em PvPvE).

---

## 10. Compilação e Execução

### Pré-requisitos
- **Compilador C++20:** MSVC (Visual Studio 2022), Clang ou GCC.
- **CMake:** Versão `3.20` ou superior.
- **Git & Conexão à Internet (apenas no 1º configure):** Para o CMake baixar automaticamente `raylib 5.5` e `enet v1.3.18` via `FetchContent`.

### Compilando via Linha de Comando (Multiplataforma / Windows)
```powershell
# 1. Configurar o projeto
cmake -B build -S .

# 2. Compilar em modo Release
cmake --build build --config Release

# 3. Executar a partir da raiz do repositório
.\build\Release\ArcaneHeist.exe
```

No Windows, também é possível executar diretamente o script `run.bat` na raiz do repositório (atualiza o repo, configura o CMake se necessário, compila `Release` e inicia o jogo).

---

## 11. Controles e Atalhos de Debug

Definidos declarativamente em `src/game/app/game_actions.h`:

| Tecla / Botão | Ação | Contexto |
|---|---|---|
| `W`, `A`, `S`, `D` | Movimentação espacial | Hub / Partida |
| `Espaço` / `Shift Esq.` | Pular / Correr (consome Stamina) | Hub / Partida |
| `Botão Esq. Mouse (LMB)` | Ataque Mágico Primário (segurar para **Disparo Carregado**) | Hub / Partida |
| `Botão Dir. Mouse (RMB)` | Parry / Bloqueio Arcano | Hub / Partida |
| `Q` / `E` | Habilidade Utilitária 1 / Utilitária 2 | Hub / Partida |
| `F` | Interagir (Estações do Hub, Cofres, Portais de Extração) | Hub / Partida |
| `I` ou `Tab` | Abrir/Fechar Inventário Espacial (*Drag-and-Drop*) | Hub / Partida |
| `1` – `5` | Trocar Classe rápida (no Hub) / Usar Consumível (em Partida) | Hub / Partida |
| `V` / `X` | Alternar Câmera (`1ª Pessoa` $\leftrightarrow$ `3ª Pessoa`) / Trocar Ombro | Hub / Partida (ou Forja) |
| `M` / `G` / `P` | Expandir Mapa Tático / Emitir Ping Tático 3D / Menu de Party | Hub / Partida |
| `F3` | **Telemetria de Engine & Render Passes** (FPS, Frustum Culling, Skinning, VFX) | Global |
| `F5` / `F6` / `F7` | Iniciar Host UDP / Conectar ao Host / Desconectar | Global |
| `F11` ou `Alt + Enter` | Alternar Tela Cheia (*Fullscreen*) | Global |
| `Esc` / `Alt + Q` | Pausar ou Voltar / Encerrar Aplicação | Global |

---

## 12. Invariantes de Engenharia (Regras para Contribuição)

Para manter a estabilidade, o determinismo e a performance do projeto ao evoluir o código:

1. **Isolamento Estrito `engine` vs `game`:** Nenhum arquivo dentro de `src/engine/` pode incluir headers de `src/game/` ou conhecer regras de domínio de *Arcane Heist*.
2. **Determinismo Físico:** Física, movimentação de projéteis, colisões e IA devem rodar em `FixedUpdate(ctx, fixedDt)` a 60Hz; inputs discretos consumidos na física devem usar `ctx.input.IsFixedPressed(...)`.
3. **Pureza do `Render`:** `Render(ctx, alpha)` e `GameSceneView` são estritamente somente-leitura sobre o estado da simulação — jamais mutar timers de gameplay, estados de animação ou coleções durante o desenho.
4. **Proteção do *Hot Path*:** Proibido introduzir I/O de disco (`LoadModel`, `LoadSound`, leitura de arquivos), buscas por string não cacheadas ou alocações dinâmicas recorrentes por frame dentro de `FixedUpdate`, `Update` ou `Render`. Use `AssetManager` Handles na inicialização e `FlatPool<T>` pré-reservado para entidades efêmeras.
5. **Segurança de Iteração:** Mutações estruturais de cena/fase devem ser agendadas em `ctx.commands.Enqueue(...)` (`DeferredCommandQueue`), e notificações entre sistemas (simulação $\to$ áudio/UI) devem trafegar pelo `ctx.events` (`EventBus`).
