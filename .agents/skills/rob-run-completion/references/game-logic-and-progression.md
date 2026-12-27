# Especificação Técnica: Lógica de Jogo, Economia e Progressão (ROB RUN)

Este documento define as regras fechadas, estruturas de dados e máquinas de estado para a migração do repositório atual (`r:\Dev\GameDev`, C++20/ArcaneEngine) para o modelo canônico de **ROB RUN** em modo **Singleplayer com IA/Bots** e grid hexagonal **condensado (10 distritos × 7 hexágonos = 70 assentamentos)**.

---

## 1. Arquitetura Espacial — Overworld e 3 Camadas Instanciadas

O jogo opera em **zonas instanciadas** conectadas por um **Mapa Global (Overworld)** (`ZoneId`). Nenhuma zona é contínua com outra.

### Grafo de Transição
- **Saída por Borda:** Atingir o volume trigger de saída na borda de qualquer zona jogável (rodovias nas extremidades oeste/leste de Looty Bay, saída do perímetro de um assentamento, portão da Prisão, saída do HUB ou do Sales Center) abre o **Overworld**.
  - **Regra Crítica em Looty Bay:** Atravessar a borda de saída como `Criminal` **conclui a extração e limpa o status para `Civilian`**.
- **Atalhos Rápidos (Barra Inferior do Overworld):**
  1. `HOME`: Viaja para o lote/base ativa do jogador (ou desabilitado com tooltip *"Alugue um lote no Deserto"* se o jogador for `Hobo`).
  2. `SALES CENTER`: Viaja para o complexo de hangares de venda no deserto.
  3. `HUB`: Viaja para *Lenny's Motel* (zona segura inicial).
  4. `LOOTY BAY`: Viaja para a arena urbana (sempre entra como `Civilian`).
- **Acesso a Nós Adicionais no Overworld:**
  - `PRISON`: Acessível no tutorial inicial, por captura/morte criminal ou por ação explícita **"Render-se aos Federais"** no Overworld.
  - **Hexágonos do Deserto:** Clicar em um assentamento destrancado (comprado pelo jogador ou por um clã/bot) permite viajar para a cena instanciada daquele hexágono.

---

## 2. Camada 1 — Deserto Hexagonal (Escala Condensada: 10 Distritos / 70 Assentamentos)

### Hierarquia de Dados
`StateServer` → `10 Districts` → `70 Settlements` (`7` hexágonos por distrito: 1 central + 6 vizinhos em anel) → `4 Plots` por assentamento.

| Tier | Distritos Oficiais | Custo do Lote (`Plot`) | Custo do Assentamento (`Settlement Title`) | Bônus Fence (Sales Center) | Papel na Progressão |
| :--- | :--- | ---: | ---: | :---: | :--- |
| **Nível I (Periferia)** | *Rustvale, Fairfield, Dustbowl, Redstone, Loneford, Cascadas* (6 distritos / 42 hexes) | `$100.000` | `$200.000` | `+10%` | Entrada no deserto e primeira base |
| **Nível II (Intermediário)** | *Fallrock, Rivertown, El Peso* (3 distritos / 21 hexes) | `$800.000` | `$2.000.000` | `+20%` | Ponte logística e economia avançada |
| **Nível III (Centro)** | *Highlands* (1 distrito / 7 hexes — destaque verde) | `$2.000.000` | `$6.000.000` | `+30%` | Endgame e sede do governo |

### Regras de Propriedade e Pirâmide de Poder/Impostos
1. **Acesso Condicionado:** Hexágonos sem dono (`ownerId == NONE`) iniciam **trancados**; ninguém entra nem aluga lotes ali até compra com `Settlement Title` (limite máximo de **`5` assentamentos** por jogador).
2. **Hierarquia:**
   - **Hobo:** Sem lote alugado; usa *Lenny's Motel (HUB)* para lavar dinheiro com taxa e guardar dinheiro vivo no cofre limitado.
   - **Settlement Resident:** Aluga 1 `Plot` para construir casa, garagem, bancada de abertura de `Cargo`, `Laundering Desk` e módulos de defesa. Paga **`5%` de imposto** sobre lavagem de dinheiro e compras no Black Market local ao dono do assentamento.
   - **Settlement Owner:** Dono do hexágono; acumula os `5%` de imposto de residentes (incluindo bots residentes simulados) no saldo da **Van de Cobrança** estacionada no assentamento. **Regra crítica:** o saldo só é resgatado indo **fisicamente** à van no hexágono, o que dispara **Alerta Global** e atrai bots invasores durante a coleta (`30s` de canalização/defesa).
   - **District Owner:** Jogador/clã que controla a maioria (`>= 4` de `7` hexágonos) ou a totalidade de um distrito recebe **`2%` adicionais** de fatia tributária sobre todos os assentamentos do distrito e **`+15%` velocidade de lavagem**.
   - **Shadow Governor:** Líder do clã (ou jogador) controlador de *Highlands*; recebe **`1%` de tributo global** sobre a receita tributária dos demais distritos/clãs do mapa.

### Bônus por Adjacência no Grid (Cumulativos)
Cada estrutura especial ocupa nós dedicados/adjacentes no grid hexagonal e aplica seu bônus a todos os assentamentos imediatamente vizinhos (empilhando se um assentamento tocar mais de uma estrutura):

| Estrutura (`AdjacencyType`) | Efeito Passivo Cumulativo |
| :--- | :--- |
| `ArmsFactory` | `-15%` custo de armas e munição no Black Market |
| `GearFactory` | `-10%` custo de coletes, mochilas e ferramentas (`Jammer`, `Decoder`) |
| `Bunker` | `+3` pontos de defesa nas estruturas da base do assentamento |
| `Laboratory` | `+20%` velocidade de produção/processamento na bancada |
| `Reservoir` | `+50%` chance de rendimento/colheita extra em operações da base |
| `AbandonedCheckpoint` | Spawna guardas aliados (IA) patrulhando o perímetro do assentamento |
| `BlackMarketHub` | Reembalagem otimizada de contrabando (`+12%` valor em `Cargo` processado) |

### Zona sem Lei e Raids de Base
- **Sem Polícia:** Não existe papel `Cop` nem patrulha policial no deserto.
- **Morte no Deserto:** Perda total do equipamento e saque carregados na mochila/mãos.
- **Sistema de Raid (`Breach Decoders`):**
  - Toda base possui `defenseScore` (base `3` + upgrades + bônus de `Bunker`).
  - Um `Breach Decoder` (custo `$200.000`, poder de `Breaching = 5`) é aplicado no painel de segurança da base alvo, reduzindo `defenseScore` em `5` após canalização (`10s`).
  - Quando `defenseScore <= 0`, a base entra em estado `Breached` por `180s`, liberando acesso ao cofre/nightstand e às mesas de armazenamento.

---

## 3. Camada 2 — Arena Urbana de Assaltos e Extração (Looty Bay)

### Topologia Insular e Gargalos (`Chokepoints`)
3 Ilhas e 4 Bairros conectados por **rodovia principal leste-oeste** (2 pontes centrais) + **ponte norte** (ligando Ilha Oeste diretamente à Ilha Leste):
- **Ilha Oeste (Norte) — Loraine Hills:** Área residencial elevada; alvos de entrada (mansões, cofres domésticos, `Cargo` leve).
- **Ilha Oeste (Sul) — Recanto do Sol:** Comércios, joalherias, cafés e o **Grand Hotel** (alvo de alto valor: exige `Jammer` para neutralizar segurança e roubar o carro de exposição; dispara alerta global em toda Looty Bay).
- **Ilha Central — Palmside:** **Delegacia de Polícia** (alistamento + arsenal + garagem de viaturas), **Hospital** (respawn civil) e **Art Gallery** (alvo de médio-alto valor com alarmes silenciosos).
- **Ilha Leste — Centro:** Núcleo comercial denso com **Looty Bay Bank** (abertura de conta bancária presencial + grande cofre de assalto), posto de gasolina, loja de eletrônicos (`eEmporium`), joalheria e cafés.
- **Mecânica de Gargalos:** Pontes podem ser bloqueadas por barreiras de viaturas da IA policial quando há alerta ativo, forçando fugas táticas (troca de rota pela ponte norte, abandono de veículo ou combate).

### Máquina de Estados Formal — Role System

```text
[Entrada em Looty Bay] ──► Civilian
Civilian ──(Vestir Máscara [J])──► Criminal
Criminal ──(Cruzar Borda de Saída da Cidade)──► Civilian (Extração Concluída)
Criminal ──(Morte)──► Perda total de mochila/equipamento ──► Respawn em HUB ou Prison
Civilian ──(Alistar na Delegacia em Palmside)──► Cop (itens pessoais guardados no armário)
Cop ──(Encerrar Turno na Delegacia)──► Civilian (itens pessoais devolvidos)
```

- **Regras Invioláveis:**
  1. `Civilian`: Não pode sacar armas/ferramentas de assalto; não perde inventário se morrer em Looty Bay; único estado permitido para **abrir conta bancária** presencialmente no *Looty Bay Bank*.
  2. `Criminal`: **Remover a máscara visualmente NÃO remove o status `Criminal`**. Apenas cruzar a borda de saída limpa o status. Atacar/matar um `Civilian` gera `bounty` crescente e revela a posição do criminoso no mapa tático para todos os policiais/bots.
  3. `Cop`: Vagas limitadas (em singleplayer, turno ativo de patrulha com metas de confisco); recebe viatura *Police Interceptor* e loadout padrão; proibido de abater Civis; lucra porcentagem sobre contrabando confiscado de bots criminosos.
  4. **Regra de Grupo (Preparado para Co-op / Bots Aliados):** Esquadrões de até `3` integrantes devem operar todos no mesmo papel (`RoleLock`).

### Interativos Urbanos e Economia Limpo vs. Sujo
- **Vans de Receptação (`Fences`):** Compram itens roubados pagando em **dinheiro vivo sujo colocado fisicamente sobre o balcão** (o jogador precisa coletar manualmente antes que um bot criminoso próximo roube).
- **Cargas (`Cargo`) e `Smuggler`:** Caixas fechadas de contrabando podem ser vendidas imediatamente ao `Smuggler` por valor base ou transportadas no porta-malas até a bancada da base para abertura/processamento com retorno superior (e chance de desbloquear itens de `SHIPMENTS` no Black Market).
- **Banco vs. ATMs vs. Lavagem:**
  - **Dinheiro Sujo (`dirtyCash`):** Obtido em assaltos e Fences; carregável ou guardável no cofre da base (roubável em morte ou raid). Não pode ser depositado diretamente no banco.
  - **Lavagem (`Laundering Desk` / HUB):** Converte `dirtyCash` em `cleanCash` (taxa de `15%` no HUB ou `5%` de imposto na base de um assentamento).
  - **Conta Bancária (`bankBalance`):** Aberta presencialmente no *Looty Bay Bank* como `Civilian`. Somente `cleanCash` depositado no banco fica **100% protegido contra morte e raids**.
  - **ATMs:** Permitem apenas **saques** de `bankBalance` (e eventos especiais de saque criminal com `lockpick`/`jammer`).

---

## 4. Camada 3 — Nós de Suporte

1. **Prison (Prisão):**
   - Cena de pátio/refeitório de 2 andares (referência: `# JAIL TIME XX YEARS`).
   - Serve como **tutorial jogável inicial** e âncora de **meta-progressão**.
   - **Conversão em Anos de Prisão (`jailYears`):** Ao se render aos federais pelo Overworld ou sofrer confisco no `Federal Raid`, o patrimônio total (`cleanCash + bankBalance + valor de terrenos/bases/estoque`) converte-se em anos permanentes (`1 ano` a cada `$150.000` confiscados, mínimo `+1 ano`).
   - Desbloqueios permanentes por marco de `jailYears`: tatuagens/cosméticos (NPC Tatuador), receitas/itens no Black Market e acesso a contratos de alto risco.
2. **Lenny's Motel (HUB):**
   - Zona segura sem combate (interior de bar/motel no deserto).
   - Serviços: terminal **Black Market** (abas `GEAR`, `VEHICLES`, `CONSTRUCTION` com desbloqueios via `SHIPMENTS`), lavagem com taxa (`15%`), aluguel gratuito de carro básico (evita softlock de `Hobo`), mesa de **Roleta** e cofre pessoal **restrito exclusivamente a dinheiro vivo**.
3. **Sales Center:**
   - Complexo de hangares no deserto vinculado aos 10 distritos.
   - Permite vender saques com bônus territorial (`+10%` Tier I, `+20%` Tier II, `+30%` Tier III) desde que o jogador possua lote alugado no distrito correspondente, além de **Informantes** que revelam alvos ativos, janelas de `Cargo` e vans de impostos vulneráveis no deserto.

---

## 5. Simulação Singleplayer com IA/Bots e Ciclo de Wipe (`Federal Raid`)

### Ecossistema de IA/Bots
- **Bots Policiais (Looty Bay):** Patrulham ruas e fecham pontes quando `alarmActive` ou `bounty > 0`; exigem rendição ou abrem fogo contra `Criminal`.
- **Bots Criminosos & Civis (Looty Bay):** Civis populam calçadas/lojas; bots criminosos disputam `Fences` (podem tentar roubar dinheiro deixado no balcão) e alvos de assalto (permitindo ao jogador jogar como `Cop`).
- **Clãs Rivais (Deserto Hexagonal):** 3 clãs simulados de IA ocupam assentamentos ao longo do ciclo de 7 dias, constroem bases raidáveis com `Breach Decoders`, geram impostos se o jogador for dono de um hexágono e enviam equipes de ataque quando o jogador aciona a van de coleta de impostos.

### Ciclo de Wipe — `Federal Raid` (7 Dias)
- Timer de temporada configurável (padrão: `7` dias reais ou avanço acelerado de dias in-game no modo singleplayer para permitir experimentar ciclos completos).
- Ao disparar o `Federal Raid`:
  - **Resetado:** Terrenos (`Plots`), propriedade de assentamentos, bases construídas, inventários (`Bag`, `Trunk`, `Cargo`, `Nightstand`), `dirtyCash`, `cleanCash` e `bankBalance`.
  - **Preservado e Convertido:** Todo o patrimônio perdido converte-se em **`jailYears` permanentes**; tatuagens, cosméticos, histórico de sentença e desbloqueios permanentes de conta permanecem intactos, reiniciando a corrida territorial rumo a *Highlands*.
