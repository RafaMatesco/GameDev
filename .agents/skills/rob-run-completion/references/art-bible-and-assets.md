# Bíblia de Arte, Substituição de Assets e Manifesto de Áudio (ROB RUN)

---

## 1. Bíblia de Estilo Gráfico — Stylized Low-Poly Tático / Neo-Noir Limpo

### Diagnóstico das 4 Prints Atuais (Erros a Eliminar Definitivamente)
Com base nas 4 capturas do build legado (`Grimor Heist — Vespera`), o novo visual corrige explicitamente:
1. **Breu Noturno Excessivo:** Substituir o céu preto e fog escuro por **iluminação solar vibrante/tática** (sol quente no Deserto, luz costeira clara em Looty Bay, com ciclo opcional para entardecer neo-noir bem iluminado e legível).
2. **Tipografia Quebrada (`?` no lugar de acentos/travessões):** Carregar fonte `.ttf` limpa (ex: `Inter`/`Barlow Condensed` ou `Montserrat` via `LoadFontEx` com codepoints Latin-1/PT-BR) em todo o HUD e telas.
3. **Prédios-Cubo + Telhados Medievais + Chão Esticado:** Substituir por kits modulares urbanos contemporâneos com silhuetas claras, beirais, vitrines, marquises e texturas tileables em escala métrica real (`1u = 1m`).
4. **Sobreposição de Rótulos 3D→2D e Poluição no Mapa 2D:** Implementar declustering por distância/zoom no Mapa Tático 2D e prioridade de rótulos 3D→2D no HUD.

### Paleta Oficial (HEX)
- **Deserto & Overworld:** Areia Ocre `#D4A36A`, Rocha Terracota `#9E5B3C`, Sombra Cânion `#4A2E25`, Destaque *Highlands* `#63C74D`, Hex Trancado `#3A3532`, Hex Possuído `#E8B949`.
- **Looty Bay (Costa & Cidade):** Oceano Turquesa `#2E6F7E`, Areia Praia `#EDE0C4`, Asfalto Urbano `#3A3F47`, Concreto Claro `#D8D5CE`, Fachada Vidro/Aço `#4E7B99`.
- **Estados, Papéis & HUD:**
  - Fundo HUD Vidro Escuro `#12161F` (alpha `225`), Borda `#2D3748`.
  - `Civilian`: `#5BC0EB` | `Criminal`: `#E63946` | `Cop`: `#2563EB` | `Bounty/Alerta`: `#F43F5E`.
  - Dinheiro Limpo / Banco: `#22C55E` | Dinheiro Sujo / Risco: `#F59E0B` | Destaque Ação / Black Market: `#B5F23D`.

### Padrões Técnicos Universais
- **Escala:** `1.0` unidade = `1.0` metro (altura do personagem = `1.75m`, pé-direito andar = `3.5m`, largura faixa rodovia = `4.0m`).
- **Pivô e Orientação:** Pivô na base central `(0, 0, 0)` sobre o solo (`Y = 0`), eixo frontal em `+Z`, `Y` para cima.
- **Materiais:** Low-poly facetado/suave limpo com cores base + roughness/metallic embutidos no `.glb` (compatível com o shader do `RenderingServer` da `ArcaneEngine`), emissivos reservados para faróis, sirenes, néons de lojas, terminais `ATM` e alertas de `Jammer`/`Breach`.

---

## 2. Política de Remoção Total de Assets Visuais Legados

Todos os **213 arquivos visuais legados** abaixo devem ser **removidos do repositório** em `M4` (com limpeza de todas as referências em `world_assets_manager.cpp`, `character_rig_manager.cpp` e `game_hud.cpp`):
- `assets/animations/UAL1_Standard.glb` (1 arquivo)
- `assets/custom/*.glb` (6 arquivos: `abyssal_obelisk`, `fukurou_runic`, `gothic_lamp`, `mana_canister`, `open_grimoire`, `runic_portal`)
- `assets/models/*` (8 `.gltf`, 8 `.bin`, 19 `.png` — `Superhero_*`, `Peasant`, `Ranger`, `Hair_*`)
- `assets/scenery/*` (61 `.gltf`, 61 `.bin`, 49 `.png` — kit medieval/gótico completo)
- `assets/weapons/*` (3 `.gltf`, 3 `.bin`, 4 `.png` — `dagger`, `staff`, `sword_1handed`)
- `assets/icons/*` (6 `.png`, 4 `.jpg` — `gem`, `gold`, `grimoire`, `potion`, `relic`, `rune`, `icon_antimagic`, `icon_canister`, `icon_fire`, `icon_gravity`)
- *Nota:* Os JSONs de dados mágicos em `assets/data/grimoires/`, `assets/data/runes/` e `assets/data/spells/` também devem ser substituídos pelos novos JSONs de ROB RUN (`assets/data/districts.json`, `assets/data/heists.json`, `assets/data/items.json`, `assets/data/vehicles.json`, `assets/data/audio_manifest.json`).

---

## 3. Pipeline Local de Geração do Zero e Validação

Ferramentas locais detectadas: **Python 3.14.5 (`C:\Python314\python.exe`, `numpy` OK)** e **Node.js**. (`blender` não está instalado.)
- **Setup inicial no `M4`:** `python -m pip install trimesh pygltflib pillow`
- **Modelos 3D (`.glb`):** Gerados por scripts Python modulares em `tools/gen_assets/` usando `trimesh` + `numpy` + `pygltflib` (geometria procedural limpa, normais consistentes, materiais PBR embutidos e nós nomeados).
- **Validação Automática de `.glb`:** Script `tools/validate_glb.py` que verifica cada arquivo em `assets/meshes/`:
  1. Carregamento glTF/GLB sem erros;
  2. Contagem de triângulos dentro do orçamento por categoria;
  3. Pivô na base (`abs(min_y) < 0.05`) e dimensões métricas coerentes;
  4. Materiais embutidos presentes (zero texturas externas quebradas).
- **Texturas e Ícones:** Gerados via scripts procedurais Python (`Pillow`/`numpy`) e/ou ferramenta de geração de imagem do Antigravity, pós-processados em potência-de-2 (`512x512`–`2048x2048`) e ícones `128x128`/`256x256` RGBA com fundo transparente e margem de `12%`.

---

## 4. Catálogo Completo de Novos Assets a Gerar do Zero

### A. Modelos 3D (`.glb`) — `assets/meshes/`

| Categoria | Caminho Final (`assets/meshes/...`) | Orçamento (Tris) | Escala / Notas |
| :--- | :--- | :---: | :--- |
| **Looty Bay — Infraestrutura** | `city/bridge_segment.glb`, `city/road_straight.glb`, `city/road_intersection.glb`, `city/pier_dock.glb`, `city/street_lamp_modern.glb`, `city/palm_tree.glb` | `200–1.500` | Largura via `8m` (2 faixas), pontes com guarda-corpo e pilares |
| **Looty Bay — Prédios & Alvos** | `city/grand_hotel.glb`, `city/looty_bay_bank.glb`, `city/police_station.glb`, `city/hospital.glb`, `city/art_gallery.glb`, `city/jewelry_store.glb`, `city/shop_commercial.glb`, `city/house_loraine.glb`, `city/gas_station.glb` | `800–3.500` | Fachadas reconhecíveis à distância com letreiros/cores distintas |
| **Deserto & Bases** | `desert/plot_foundation.glb`, `desert/base_house.glb`, `desert/base_garage.glb`, `desert/base_wall_defense.glb`, `desert/desert_rock_01.glb`, `desert/cactus_01.glb` | `300–2.000` | Encaixe modular em grid de `Plot` (`20m × 20m`) |
| **7 Estruturas de Adjacência** | `desert/adj_arms_factory.glb`, `desert/adj_gear_factory.glb`, `desert/adj_bunker.glb`, `desert/adj_laboratory.glb`, `desert/adj_reservoir.glb`, `desert/adj_checkpoint.glb`, `desert/adj_black_market.glb` | `600–2.200` | Silhuetas únicas visíveis no deserto e como miniaturas |
| **Nós de Suporte** | `hubs/prison_hall.glb`, `hubs/lennys_motel_interior.glb`, `hubs/sales_hangar.glb` | `1.200–4.000` | Átrio 2 andares (Prisão), bar/roleta (HUB), hangar (Sales Center) |
| **Veículos** | `vehicles/sedan_starter.glb`, `vehicles/sports_showroom.glb`, `vehicles/police_interceptor.glb`, `vehicles/fence_van.glb`, `vehicles/tax_van.glb` | `1.200–3.200` | Rodas na base `Y=0`, faróis e giroflex emissivos na viatura |
| **Personagens & Equipamentos** | `chars/char_civilian.glb`, `chars/char_criminal_masked.glb`, `chars/char_cop.glb`, `chars/char_prisoner.glb`, `chars/duffel_bag.glb`, `weapons/pistol_9mm.glb`, `weapons/smg_tactical.glb`, `weapons/rifle_carbine.glb` | `1.500–4.000` (chars) / `250–700` (armas) | Altura `1.75m`, articulação/partes limpas compatíveis com `CharacterRigManager` |
| **Props Interativos** | `props/atm_terminal.glb`, `props/vault_door.glb`, `props/laundering_desk.glb`, `props/cargo_workbench.glb`, `props/cargo_crate.glb`, `props/cash_stack.glb`, `props/roulette_table.glb`, `props/jammer_device.glb`, `props/breach_decoder.glb`, `props/nightstand_safe.glb` | `150–800` | Leitura instantânea em 1P/3P com LEDs de estado |

### B. Texturas — `assets/textures/`
- **Terrenos e Materiais (Tileables, `512x512` ou `1024x1024`):** `tex_asphalt.png`, `tex_sidewalk.png`, `tex_beach_sand.png`, `tex_desert_sand.png`, `tex_desert_rock.png`, `tex_concrete_wall.png`, `tex_wood_planks.png`, `tex_metal_panel.png`, `tex_water_surface.png`.
- **Mapas 2D (`2048x1024` / `1024x1024`):** `overworld_desert_map.png` (fundo topográfico do deserto + costa de Looty Bay) e `looty_bay_tactical_map.png` (mapa limpo das 3 ilhas, vias e 4 bairros para o Mapa Tático 2D e minimapa).

### C. Ícones (RGBA Transparente, `128x128` / `256x256`, margem `12%`) — `assets/icons/`
- **Atalhos Overworld (`4`):** `nav_home.png`, `nav_sales_center.png`, `nav_hub.png`, `nav_looty_bay.png`.
- **Mapa Tático 2D de Looty Bay (`12`):** `pin_bank.png`, `pin_hotel.png`, `pin_police.png`, `pin_hospital.png`, `pin_gallery.png`, `pin_jewelry.png`, `pin_shop.png`, `pin_atm.png`, `pin_fence.png`, `pin_cargo.png`, `pin_smuggler.png`, `pin_territory_flag.png`.
- **Papéis & Status (`6`):** `role_civilian.png`, `role_criminal.png`, `role_cop.png`, `status_bounty.png`, `status_mask.png`, `status_jail_years.png`.
- **Estruturas de Adjacência (`7`):** `adj_arms.png`, `adj_gear.png`, `adj_bunker.png`, `adj_lab.png`, `adj_reservoir.png`, `adj_checkpoint.png`, `adj_black_market.png`.
- **Inventário & Black Market (`14`):** `item_pistol.png`, `item_smg.png`, `item_rifle.png`, `item_ammo.png`, `item_vest.png`, `item_bag.png`, `item_medkit.png`, `item_lockpick.png`, `item_jammer.png`, `item_breach_decoder.png`, `item_cargo_box.png`, `item_cash_dirty.png`, `item_cash_clean.png`, `item_settlement_title.png`.

---

## 5. Infraestrutura de Áudio e `assets/data/audio_manifest.json` (Zero Áudio Gerado)

O `AudioManager` lê `assets/data/audio_manifest.json` na inicialização. Caso o arquivo `.ogg`/`.wav` listado em `path` não exista no disco, o slot entra em **modo fallback silencioso seguro** (sem erro/crash), permitindo que o usuário adicione os arquivos de som posteriormente sem alterar uma linha de código.

### Esquema Inicial Obrigatório (`assets/data/audio_manifest.json`)
```json
{
  "version": 1,
  "buses": { "master": 0.85, "music": 0.60, "sfx": 0.85, "ui": 0.75, "ambience": 0.65 },
  "slots": {
    "music_menu": { "bus": "music", "loop": true, "path": "assets/audio/music/menu_theme.ogg" },
    "music_overworld": { "bus": "music", "loop": true, "path": "assets/audio/music/overworld_desert.ogg" },
    "music_looty_bay": { "bus": "music", "loop": true, "path": "assets/audio/music/looty_bay_city.ogg" },
    "music_heist_alert": { "bus": "music", "loop": true, "path": "assets/audio/music/heist_chase.ogg" },
    "music_hub_motel": { "bus": "music", "loop": true, "path": "assets/audio/music/lennys_motel.ogg" },
    "amb_city_coast": { "bus": "ambience", "loop": true, "path": "assets/audio/ambience/city_coast.ogg" },
    "amb_desert_wind": { "bus": "ambience", "loop": true, "path": "assets/audio/ambience/desert_wind.ogg" },
    "amb_prison_hall": { "bus": "ambience", "loop": true, "path": "assets/audio/ambience/prison_hall.ogg" },
    "sfx_mask_equip": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/mask_equip.wav" },
    "sfx_gun_pistol": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/gun_pistol.wav" },
    "sfx_gun_smg": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/gun_smg.wav" },
    "sfx_gun_rifle": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/gun_rifle.wav" },
    "sfx_lockpick_tick": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/lockpick_tick.wav" },
    "sfx_jammer_active": { "bus": "sfx", "loop": true, "path": "assets/audio/sfx/jammer_hum.ogg" },
    "sfx_alarm_grand_hotel": { "bus": "sfx", "loop": true, "path": "assets/audio/sfx/alarm_grand_hotel.ogg" },
    "sfx_alarm_bank": { "bus": "sfx", "loop": true, "path": "assets/audio/sfx/alarm_bank.ogg" },
    "sfx_police_siren": { "bus": "sfx", "loop": true, "path": "assets/audio/sfx/police_siren.ogg" },
    "sfx_fence_cash_drop": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/cash_drop.wav" },
    "sfx_extraction_clear": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/extraction_clear.wav" },
    "sfx_laundering_tick": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/laundering_count.wav" },
    "sfx_breach_decoder": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/breach_decoder.wav" },
    "sfx_tax_van_alert": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/tax_van_global_alert.wav" },
    "sfx_roulette_spin": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/roulette_spin.wav" },
    "sfx_federal_raid_wipe": { "bus": "sfx", "loop": false, "path": "assets/audio/sfx/federal_raid_wipe.wav" },
    "ui_click": { "bus": "ui", "loop": false, "path": "assets/audio/ui/click.wav" },
    "ui_open": { "bus": "ui", "loop": false, "path": "assets/audio/ui/panel_open.wav" },
    "ui_close": { "bus": "ui", "loop": false, "path": "assets/audio/ui/panel_close.wav" },
    "ui_error": { "bus": "ui", "loop": false, "path": "assets/audio/ui/error.wav" },
    "ui_purchase": { "bus": "ui", "loop": false, "path": "assets/audio/ui/purchase.wav" }
  }
}
```
