# Arcane Heist — GDD (Essencial)

## Visão Geral
- **Gênero:** Extraction Shooter Mágico (PvE / Co-op ou Solo, com opção de PvPvE futuro).
- **Câmera:** Alternância entre 1ª pessoa (1P) e 3ª pessoa (3P).
- **Objetivo:** Infiltrar cofres e torres mágicas, roubar relíquias/grimórios e extrair pelo portal antes do colapso arcano.
- **Princípios:**
  - Gráficos muito leves (rodar bem em low-end, 144+ FPS em mid-end).
  - Multiplayer *player-hosted* (sem custo de servidores dedicados).
  - Progressão persistente mantida entre partidas.

## Direção de Arte
- **Estilo:** **Cartoon com cel-shading discreto** (suave, sem contornos ou cortes de sombra exagerados).
- **Técnica leve:** Sombreamento *toon* sutil (transições suaves entre luz e sombra), texturas limpas/estilizadas e VFX/trilhas de magia contrastantes. Sem sombras dinâmicas pesadas.

## Classes & Afinidades (Base: *Black Clover*)
Cada jogador escolhe uma **classe** + **afinidade mágica (grimório)** que define ataque primário, 2 utilitários de roubo/fuga e 1 habilidade de impacto:

| Classe | Papel no Heist | Exemplos de Magia / Afinidade |
|---|---|---|
| **Mago** | Controle e ataque à distância | Fogo, Gelo, Raio, Luz |
| **Bruxo** | Infiltração, debuffs e armadilhas | Sombras, Veneno, Maldição, Névoa |
| **Druida** | Suporte, mobilidade e terreno | Vento, Plantas/Raízes, Terra, Cura |
| **Guerreiro** | Linha de frente e abertura de cofres | Gravidade, Metal/Aço, Reforço Físico |
| **Feiticeiro** | Utilitário avançado e manipulação | Espaço/Portais, Tempo, Ilusão, Espelho |

## Loop Principal
1. **Hub (Esconderijo):** Escolher classe/grimório, organizar inventário e iniciar contrato.
2. **Infiltração:** Entrar no mapa com cofres menores e um Cofre Principal.
3. **Coleta & Combate:** Derrotar guardas, desativar alarmes/selos e coletar saque.
4. **Extração:** Ativar e defender o portal de fuga antes do Colapso Arcano.
5. **Progressão:** Saque extraído vira moeda/essência para desbloquear magias, runas, upgrades do hub e cosméticos.

## Stack Técnica
- **Linguagem:** C++ (C++20)
- **Gráficos / Janela / Input / Áudio:** `raylib`
- **Rede:** `ENet` (UDP confiável/não-confiável para baixa latência)
- **UI de debug (opcional):** `ImGui` (ou UI própria com raylib)

## Arquitetura de Rede (Player-Hosted)
- **Host (Listen Server):** Mantém a autoridade do estado da partida (IA dos guardas, cofres, loot, colapso, vida/dano).
- **Distribuição de processamento:** Clientes processam localmente renderização, shaders toon, partículas/VFX, áudio, animação, interpolação e *client-side prediction* do próprio movimento. (No futuro, pode-se adicionar *host migration* caso o host caia.)
