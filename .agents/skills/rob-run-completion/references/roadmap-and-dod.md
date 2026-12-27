# Roadmap Mestre, Definition of Done e Checklist de QA (ROB RUN)

---

## 1. Definition of Done (7 Pilares Obrigatórios)

1. **Arquitetura de Camadas e Core Loop Micro:** Overworld funcional com saída pelas bordas e barra de atalhos (`HOME`, `SALES CENTER`, `HUB`, `LOOTY BAY`); Looty Bay com 3 ilhas, 4 bairros e pontes-gargalo; Role System blindado (`Civil`/`Criminoso`/`Policial`, máscara não limpa status); assaltos, *Grand Hotel* (`Jammer`), *Looty Bay Bank* presencial, `Fences` com dinheiro no balcão e `Cargo`/`Smuggler`.
2. **Progressão Macro, Economia e Meta/Wipe:** Deserto hexagonal condensado (`10` distritos × `7` hexes = `70` assentamentos), compra com `Settlement Title` (máx. 5), aluguel de `Plots`, imposto `5%`, van física de coleta com alerta global, 7 bônus de adjacência cumulativos, raids com `Breach Decoders`, nós de suporte (`Prison`, `Lenny's Motel HUB`, `Sales Center`) e `Federal Raid` (7 dias) convertendo patrimônio em `jailYears` permanentes.
3. **Direção de Arte Fechada e Zero Assets Legados:** 100% dos 213 arquivos visuais legados excluídos e substituídos do zero por novos `.glb`, texturas potência-de-2 e ícones unificados no estilo *Stylized Low-Poly Tático / Neo-Noir Limpo*.
4. **Game Feel Visual e Infraestrutura Pronta para Áudio:** Feedbacks claros de estado, partículas, iluminação diurna/tática, tipografia `.ttf` PT-BR limpa + `AudioManager` com sliders e `audio_manifest.json` completo (**zero arquivos de áudio gerados**).
5. **UI/UX e Fluxo Completo de Produto:** Tela de Título, Menu Principal, Tutorial na Prisão, Overworld interativo, Mapa Tático 2D com clustering/filtros sem sobreposição, HUD contextual por papel, Inventário 3 colunas, Black Market (`GEAR`/`VEHICLES`/`CONSTRUCTION`), Pause, Configurações e Créditos.
6. **Persistência, IA/Bots e Estabilidade Técnica:** Save/Load atômico livre de exploits/duplicação, ecossistema de bots estável (polícia em pontes, criminosos, clãs rivais no deserto), adaptação de resolução e 60 FPS sem crashes ou softlocks.
7. **Prontidão de Release:** Build CMake limpa, remoção de cheats/debug (`F9`), zero assets órfãos e checklist binário de QA 100% aprovado.

---

## 2. Plano Mestre em Marcos (`M1` – `M6`)

### `M1` — Arquitetura de Camadas, Overworld e Persistência Base
- **Objetivo:** Substituir o fluxo antigo de portais fixos de Vespera por um controlador de **Overworld + Zonas Instanciadas** e novo schema de persistência (`save_v3.json`).
- **Entregas:**
  - `ZoneManager` com transições assíncronas/limpas para `Overworld`, `LootyBay`, `DesertSettlement(hexId)`, `Prison`, `HubMotel` e `SalesCenter`.
  - Tela do **Overworld** interativa com os 10 distritos (70 hexágonos), destaque verde em *Highlands*, tooltips de Tier/dono/adjacência e barra inferior (`HOME`, `SALES CENTER`, `HUB`, `LOOTY BAY`).
  - Triggers de borda de mapa em todas as zonas jogáveis.
  - Novo `SaveSystem` atômico persistindo `dirtyCash`, `cleanCash`, `bankBalance`, `hasBankAccount`, `jailYears`, `ownedSettlements`, `rentedPlot`, `baseModules`, `wipeDeadline` e inventário `W×H`.
  - Remoção de dependências do antigo `MagicSystem` no loop principal.
- **Critério de Aceite:** Jogador navega entre Overworld e todas as zonas placeholder via borda e barra inferior; save/load preserva estado sem perda; testes unitários de persistência passam.

### `M2` — Looty Bay, Role System e Loop Micro de Extração/Assaltos
- **Objetivo:** Implementar a arena insular completa e o Loop Micro sem brechas de estado ou economia.
- **Entregas:**
  - Topologia das **3 Ilhas e 4 Bairros** (*Loraine Hills*, *Recanto do Sol*, *Palmside*, *Centro*) com rodovia leste-oeste e ponte norte.
  - Máquina de estados formal `Civilian` / `Criminal` / `Cop` (remover máscara NÃO limpa `Criminal`; só sair pela borda limpa; atacar Civil gera `bounty` + revelação no mapa; alistamento em *Palmside* guarda itens pessoais e entrega viatura/kit).
  - Sistema de armas de fogo + ferramentas (`lockpick`, `jammer`) substituindo feitiços.
  - Alvos urbanos escalonados: lojas, joalheria, *Art Gallery*, **Grand Hotel** (exige `Jammer`, alerta global, carro de exposição) e **Looty Bay Bank** (conta presencial como Civil + grande assalto).
  - `Fences` com dinheiro físico coletável no balcão, `ATMs` (saque/evento) e `Cargo`/`Smuggler`.
  - IA policial com patrulha e bloqueio de pontes-gargalo + bots civis e criminosos rivais.
- **Critério de Aceite:** Loop completo jogável (Civil abre conta → veste máscara → assalta → vende no Fence coletando dinheiro do balcão → foge pelas pontes → cruza borda e limpa status); testes unitários da FSM de papéis e economia urbana 100% verdes.

### `M3` — Deserto Hexagonal, Impostos, Adjacência, Raids, Nós de Suporte e Wipe
- **Objetivo:** Fechar o Loop Macro territorial, os 3 nós de suporte e o ciclo de meta-progressão (`Federal Raid`).
- **Entregas:**
  - Lógica dos 10 distritos (Tiers I/II/III), trancamento de hexágonos sem dono, compra com `Settlement Title` (máx. 5), aluguel de `Plots` e construção modular de base (casa, garagem, bancada de `Cargo`, `Laundering Desk`, defesas).
  - Pirâmide tributária: imposto `5%` em lavagem/Black Market, **Van de Cobrança física** com alerta global e ondas de bots invasores, `District Owner` (`+2%` / `+15%` lavagem) e `Shadow Governor` em *Highlands*.
  - Aplicação cumulativa dos **7 bônus de adjacência** no grid.
  - Zona sem lei (morte perde tudo carregado) + **Raids** em bases de bots/clãs usando `Breach Decoders` (`Breaching = 5` contra `defenseScore`).
  - **Prison** (tutorial + rendição + conversão em `jailYears` + NPC tatuador), **Lenny's Motel (HUB)** (safezone, Black Market, lavagem `15%`, carro gratuito, roleta, cofre só dinheiro vivo) e **Sales Center** (bônus `+10/+20/+30%` por distrito alugado + informantes).
  - **Federal Raid (Wipe de 7 dias):** reset completo de bens/terrenos/banco convertendo patrimônio em `jailYears` permanentes.
- **Critério de Aceite:** Hobo progride até Tier I → compra assentamento → coleta imposto na van → faz raid com Decoder → dispara ciclo de Wipe e recebe `jailYears` permanentes; testes unitários de fórmulas econômicas e adjacência 100% verdes.

### `M4` — Remoção Total de Assets Legados + Geração do Zero de `.glb`, Texturas e Ícones
- **Objetivo:** Eliminar 100% dos 213 arquivos visuais legados e popular todo o jogo com assets originais *Stylized Low-Poly Tático*.
- **Entregas:**
  - Exclusão física dos arquivos legados em `assets/{animations,custom,models,scenery,weapons,icons}` e remoção de dados mágicos antigos.
  - Scripts Python em `tools/gen_assets/` (`trimesh`, `pygltflib`, `pillow`) gerando todos os `.glb`, texturas potência-de-2 e ícones catalogados em `references/art-bible-and-assets.md`.
  - Execução de `tools/validate_glb.py` com 100% de aprovação.
  - Integração dos novos modelos/texturas/ícones em `WorldAssetsManager`, `CharacterRigManager` e `GameHud`.
  - **Inspeção visual multimodal obrigatória** de screenshots em Looty Bay, Deserto, Prison, HUB, Sales Center e Overworld.
- **Critério de Aceite:** Zero arquivos legados no disco ou referenciados no código; 100% dos `.glb` validados; screenshots aprovadas sem glitches de escala, pivô ou material.

### `M5` — Game Feel Visual, Mapa Tático/Overworld Polidos, UI/UX Completa e Infraestrutura de Áudio
- **Objetivo:** Elevar o acabamento a nível de produto comercial e deixar toda a camada de áudio pronta para receber sons futuros.
- **Entregas:**
  - Iluminação diurna/costeira/desértica calibrada (eliminando o breu das prints antigas) + fonte `.ttf` limpa com suporte total a acentos PT-BR.
  - **Mapa Tático 2D de Looty Bay** com zoom, filtros por categoria e **clustering automático** (resolvendo a poluição visual da referência).
  - Telas completas: Título, Menu Principal, Pause, Configurações (vídeo, controles, sliders de áudio), Créditos, Black Market (`GEAR`/`VEHICLES`/`CONSTRUCTION` + `SHIPMENTS`), Inventário 3 colunas com tooltips ricos.
  - Feedback visual de game feel: vinheta de máscara/alerta, barras de progresso de `Jammer`/`Breach`/`Laundering`, partículas de impacto/dinheiro, banners de alerta global e anti-sobreposição de rótulos 3D→2D.
  - `AudioManager` completo lendo `assets/data/audio_manifest.json` com todos os hooks conectados e fallback silencioso seguro (**zero arquivos de som gerados**).
- **Critério de Aceite:** Fluxo completo Título → Tutorial Prisão → HUB → Looty Bay → Deserto → Configurações → Pause validado visualmente por screenshots; zero warnings de áudio ausente.

### `M6` — Balanceamento, Otimização, Anti-Exploit, Build e QA de Release
- **Objetivo:** Blindar o jogo contra exploits, garantir 60 FPS e fechar a build de lançamento.
- **Entregas:**
  - Auditoria anti-exploit (sem duplicação no inventário/banco/Fence, sem burla de `Criminal`, sem dinheiro negativo, sem softlock de `Hobo`).
  - Remoção de teclas de debug/cheats (`F9` de wipe instantâneo) e limpeza de logs excessivos.
  - Profiling de renderização/física visando `>= 60 FPS` estáveis em `1280x720` e `1920x1080`.
  - Execução completa da suíte de testes unitários e build Release limpa via CMake.
- **Critério de Aceite:** Checklist Final abaixo 100% `PASSA`.

---

## 3. Checklist Final de Lançamento (Passa / Falha)

| # | Critério Verificável | Status |
| :---: | :--- | :---: |
| 1 | Overworld transita corretamente para todas as zonas via bordas e barra inferior (`HOME`, `SALES CENTER`, `HUB`, `LOOTY BAY`) | `[ ]` |
| 2 | Looty Bay possui 3 ilhas, 4 bairros, pontes-gargalo bloqueáveis por polícia, *Grand Hotel* (`Jammer`) e *Looty Bay Bank* presencial | `[ ]` |
| 3 | Tirar máscara NÃO remove status `Criminal`; apenas cruzar a borda conclui extração | `[ ]` |
| 4 | Dinheiro de `Fence` surge no balcão (roubável); apenas dinheiro lavado na `Laundering Desk` e depositado no Banco é protegido | `[ ]` |
| 5 | Grid hexagonal condensado (`10` distritos × `7` hexes = `70` assentamentos) respeita trancamento, `Settlement Title` (máx. 5), imposto `5%`, van física com alerta e 7 bônus de adjacência | `[ ]` |
| 6 | Raids com `Breach Decoders` zeram `defenseScore` e liberam saque; `Prison`, `HUB` e `Sales Center` funcionam integralmente | `[ ]` |
| 7 | `Federal Raid` (Wipe) reseta terrenos, bases, inventários e banco convertendo patrimônio em `jailYears` permanentes | `[ ]` |
| 8 | 100% dos 213 assets visuais legados removidos; novos `.glb`, texturas e ícones validados por script e inspeção visual multimodal | `[ ]` |
| 9 | Mapa Tático 2D e rótulos 3D→2D sem sobreposição caótica; fonte `.ttf` renderiza PT-BR sem `?` | `[ ]` |
| 10 | `AudioManager` + `audio_manifest.json` conectados a todos os eventos com sliders e fallback silencioso (zero `.wav`/`.ogg`/`.mp3` gerados) | `[ ]` |
| 11 | Build CMake Release limpa, testes 100% verdes, zero cheats/debug ativos e 60 FPS estáveis sem crashes | `[ ]` |
