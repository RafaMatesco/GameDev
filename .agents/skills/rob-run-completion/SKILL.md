---
name: rob-run-completion
description: Guia e executa a finalização completa do jogo ROB RUN (migrando o repositório C++20/ArcaneEngine de Grimor Heist para a arquitetura canônica de 3 camadas, Role System, economia sujo/lavado, deserto hexagonal condensado, nós de suporte e Wipe de 7 dias), removendo 100% dos assets visuais legados, gerando novos .glb, texturas e ícones do zero no estilo Stylized Low-Poly Tático e estruturando AudioManager + audio_manifest.json. Não use para gerar arquivos de música/SFX nem para manter assets visuais legados.
---

# ROB RUN Completion — Manual Operacional (Antigravity IDE)

## Contexto do Repositório
- **Workspace:** `r:\Dev\GameDev` (C++20 + CMake + `ArcaneEngine` em `R:/Dev/ArcaneEngine` com raylib 5.5, Jolt Physics 5.2.0, ImGui e `nlohmann_json`).
- **Alvos de Build:** `grimor_heist_core` (a evoluir/renomear para núcleo ROB RUN), executável principal e suíte de testes (`tests/grimor_heist_tests.cpp`).
- **Decisões Aprovadas pelo Usuário:**
  1. **Temática:** Crime/Heist Moderno (**ROB RUN**) — substituir magia/grimórios por armas de fogo, máscaras, `lockpicks`, `jammers` e `Breach Decoders`, preservando `ArcaneEngine`, câmera 1P/3P, inventário multi-célula `W×H` e persistência atômica JSON.
  2. **Modo de Jogo:** **Singleplayer com IA/Bots** simulando policiais em pontes, criminosos e clãs rivais no deserto, mantendo abstrações prontas para multiplayer futuro.
  3. **Escala do Grid Hexagonal:** **Condensada** — `10` Distritos oficiais nos 3 Tiers × `7` assentamentos/distrito = **`70` assentamentos** (mantendo 100% das regras de propriedade, `Settlement Title` máx. 5, imposto `5%`, adjacência cumulativa e *Highlands*).
  4. **Direção de Arte:** **Stylized Low-Poly Tático / Neo-Noir Limpo** (deserto ocre/quente vs. costa azul-turquesa de Looty Bay, 60 FPS estáveis no raylib).
  5. **Ferramentas Locais Detectadas:** `python` 3.14.5 (`C:\Python314\python.exe`, `numpy` OK; instalar `trimesh`, `pygltflib`, `pillow` quando iniciar `M4`), `node`/`npm`/`npx`, `cmake` (`blender` ausente).

## Resumo Executivo das Regras Invioláveis
1. **Arquitetura de 3 Camadas Instanciadas:**
   - Transição obrigatória via **Mapa Global (Overworld)** ao cruzar bordas de qualquer zona ou pela barra inferior (`HOME`, `SALES CENTER`, `HUB`, `LOOTY BAY`).
   - **Camada 1 (Deserto Hexagonal):** 10 distritos, 70 assentamentos, `Plots`, imposto `5%`, van física de coleta com alerta global, 7 bônus de adjacência, lei zero e raids com `Breach Decoders`.
   - **Camada 2 (Looty Bay):** 3 ilhas, 4 bairros (*Loraine Hills*, *Recanto do Sol*, *Palmside*, *Centro*), pontes-gargalo, `Role System` (`Civil`/`Criminoso`/`Policial` — **tirar a máscara não remove o status Criminoso**, apenas extrair pela borda), *Grand Hotel* (`Jammer`), *Looty Bay Bank* presencial vs `ATMs`, `Fences` com dinheiro físico roubável no balcão e `Cargo`/`Smuggler`.
   - **Camada 3 (Nós de Suporte) + Wipe:** `Prison` (tutorial + anos permanentes de prisão), `Lenny's Motel (HUB)` (safezone, roleta, carro grátis, Black Market, lavagem com taxa, cofre só dinheiro vivo), `Sales Center` (bônus por distrito + informantes) e `Federal Raid` a cada 7 dias.
2. **Política de Zero Assets Legados:**
   - Excluir 100% dos **213 arquivos visuais legados** (`assets/animations`, `assets/custom`, `assets/models`, `assets/scenery`, `assets/weapons`, `assets/icons`) e limpar todas as referências órfãs em `world_assets_manager.cpp`, `character_rig_manager.cpp` e `game_hud.cpp`.
   - Gerar do zero todos os novos `.glb`, texturas potência-de-2 e ícones (Overworld, Mapa Tático 2D, HUD, papéis, adjacência e inventário).
3. **Política de Zero Geração de Áudio:**
   - **Nunca** gerar `.wav`, `.ogg` ou `.mp3`.
   - Implementar `AudioManager` completo (sliders Master/SFX/UI/Ambience/Music, hooks de eventos de gameplay e fallback silencioso seguro) guiado por `assets/data/audio_manifest.json`.
4. **Fronteira Engine vs. Game:**
   - Toda lógica de domínio permanece em `src/` do jogo; nunca acoplar regras de ROB RUN dentro de `R:/Dev/ArcaneEngine`.

## Documentação de Referência (Consultar Sob Demanda)
Leia o arquivo de referência correspondente antes de iniciar cada marco:
- **Sistemas, Estados, Economia, IA e Wipe:** [references/game-logic-and-progression.md](references/game-logic-and-progression.md)
- **Direção de Arte, Remoção de Legado, Catálogo `.glb`/Texturas/Ícones e `audio_manifest.json`:** [references/art-bible-and-assets.md](references/art-bible-and-assets.md)
- **Definition of Done (7 Pilares), Marcos `M1`–`M6` e Checklist de QA:** [references/roadmap-and-dod.md](references/roadmap-and-dod.md)

## Protocolo de Execução Marco a Marco

Execute estritamente na ordem `M1` → `M2` → `M3` → `M4` → `M5` → `M6`. **Nunca avance de marco sem cumprir o critério de aceite e passar os testes.**

1. **Preparação do Marco:**
   - Abra o trecho correspondente em `references/roadmap-and-dod.md` e a especificação técnica em `references/game-logic-and-progression.md` ou `references/art-bible-and-assets.md`.
   - Atualize a lista de passos visível ao usuário antes de editar código.
2. **Implementação Disciplinada:**
   - Mantenha a máquina de estados de papéis, regras de extração e fórmulas econômicas (`5%`, bônus Fence, lavagem, banco presencial, Wipe) centralizadas em módulos testáveis sem lógica duplicada na UI.
   - Escreva/atualize testes unitários em `tests/` para cada regra econômica ou de estado implementada.
3. **Pipeline e Validação de Assets (`M4`):**
   - Instale dependências Python seguras se ausentes (`python -m pip install trimesh pygltflib pillow`).
   - Remova os 213 arquivos legados e limpe referências órfãs antes ou junto da integração dos novos `.glb`/texturas/ícones.
   - Todo `.glb` gerado deve passar por script automático de validação (carregamento glTF válido, contagem de triângulos dentro do orçamento, pivô na base, bounding box métrica e materiais embutidos).
   - Toda textura deve ser potência-de-2 e todo ícone deve ter fundo transparente e margem uniforme (`12%`).
4. **Build, Testes e Inspeção Visual Multimodal Obrigatória:**
   - Compile com CMake (`cmake --build build --config Release` ou preset ativo) e execute `ctest` / `grimor_heist_tests`.
   - Em qualquer marco que altere cena 3D, iluminação, Overworld, Mapa Tático 2D, `.glb`, texturas, ícones ou HUD (`M1`, `M2`, `M3`, `M4`, `M5`), capture screenshots reais do executável e faça **inspeção visual multimodal** no Antigravity verificando:
     - Zero regressão de iluminação escura/breu ou fonte bitmap quebrando acentos PT-BR.
     - Zero sobreposição caótica de rótulos 3D→2D ou ícones no Mapa Tático 2D.
     - Escala coerente entre personagens (`1.75m`), veículos, portas, pontes e prédios.
5. **Fechamento do Marco:**
   - Reporte o que foi entregue, evidências de testes/build e resultados da inspeção visual antes de iniciar o marco seguinte.
