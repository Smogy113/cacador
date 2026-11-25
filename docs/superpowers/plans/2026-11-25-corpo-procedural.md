# Corpo procedural do caçador — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** o corpo do caçador (tronco, pescoço, braços, pernas) passa a ser gerado por código a partir
de anéis medidos na escultura do usuário; cabeça, mãos e pés continuam da malha hm08.

**Architecture:** uma ferramenta do Blender (sem janela) mede a escultura e grava os anéis em
`src/core/corpo_perfis.inc` (série de Fourier do raio por ângulo). O core monta tubos com esses
anéis no espaço cru do hm08, costura cada tubo à borda da parte mantida e entrega a malha a
`corpoHumanoBase`, que aplica as mesmas deformações e pesos de hoje. Por fim, os dados embutidos
do hm08 ficam só com cabeça, mãos e pés.

**Tech Stack:** C++17, doctest, Blender 5.3 (`blender.exe --background --python`), raylib (só no jogo).

**Spec:** `docs/superpowers/specs/2026-11-25-corpo-procedural-design.md`

## Global Constraints
- Referência: `C:\Users\renan\Downloads\641141c22b008339f0c7200f3cc87259.glb`; nunca entra no repositório.
- Escultura no Blender: z para cima, pés em z = 0, altura 1,159; normalizar para 1,80 m, y para cima, frente +z.
- Mantidos do hm08: cabeça (acima da emenda do pescoço), mãos (depois do pulso), pés (depois do tornozelo).
- Orçamento do corpo inteiro: ≤ 27 000 triângulos e < 65 535 vértices; bytes embutidos menores que hoje.
- Processamento local; Blender em `C:\Program Files\Blender Foundation\Blender 5.3\blender.exe`.
- Os testes de `test_cabelo_corpo.cpp` e `test_human_base.cpp` continuam passando.

## Review Focus
- Emendas: nenhuma fresta visível no pescoço, pulsos e tornozelos com o personagem andando (o teste
  de arestas abertas pega a malha parada; a captura em movimento pega o resto).
- Axilas e virilha: tubos que nascem por dentro do tronco não podem aparecer por fora em pose de corrida.
- Revólver na mão: `fecharMaoDoRevolver` continua achando os dedos (mãos mantidas, índices novos).
- Escala: com outra altura de personagem (`Proporcoes::altura` 1,6 e 2,0), o corpo e as partes mantidas crescem juntos.
- Sombras e cabelo: os volumes justos do pescoço e do tronco medidos de novo; os testes de cabelo passam.

---

### Task 1: Partes mantidas do hm08 e suas bordas

**Files:**
- Create: `src/core/base_partes.h`, `src/core/base_partes.cpp`
- Test: `tests/test_base_partes.cpp`

**Interfaces:**
- Produces:
  - `struct Borda { std::vector<uint32_t> anel; Vec3f centro, normal; };` — vértices da borda em ordem
    (anti-horário olhando de fora da parte mantida), centro e normal apontando para fora da parte.
  - `struct PartesMantidas { std::vector<Vec3f> pos; std::vector<uint32_t> idx; Borda pescoco, pulso[2], tornozelo[2]; };`
    — índice 0 = esquerda (+x), 1 = direita; posições no espaço cru do hm08 (metros, 1,80 m).
  - `PartesMantidas partesMantidasDaBase();`
  - Constantes das emendas, no espaço cru: `Y_EMENDA_PESCOCO`, e os planos dos pulsos e tornozelos
    (o implementador mede no hm08; ficam documentadas no header).

- [ ] **Step 1: Testes** — `base: partes mantidas fecham nas bordas` (toda aresta usada por 2 triângulos,
  exceto as das 5 bordas, que são usadas por 1); `base: bordas são anéis ordenados` (cada borda tem
  ≥ 16 vértices, vizinhos ligados por aresta de borda, centro dentro do polígono); `base: mãos e pés
  ficam com a esquerda em +x`; `base: menos vértices que a malha inteira` (< `HUMANO_VERTICES`; o número
  real vai para o ledger, para a Task 5 conferir a economia).
- [ ] **Step 2:** rodar `./build/testes.exe --test-case='base:*'` — falha (não compila).
- [ ] **Step 3:** implementar recortando `HUMANO_POS`/`HUMANO_IDX` pelos planos das emendas (triângulo
  fica se os três vértices estão na parte mantida) e extraindo as bordas.
- [ ] **Step 4:** rodar — PASSA. Commit.

### Task 2: Medição da escultura (ferramenta do Blender)

**Files:**
- Create: `tools/medir_referencia.py`, `src/core/corpo_perfis.h`, `src/core/corpo_perfis.inc` (gerado)
- Test: `tests/test_corpo_perfis.cpp`

**Interfaces:**
- Produces (`corpo_perfis.h`):
  - `inline constexpr int HARMONICOS = 12;`
  - `struct AnelMedido { float t; float dx, dz; float a0; float a[HARMONICOS], b[HARMONICOS]; };`
    — `t` 0..1 ao longo do eixo da parte; `dx, dz` desvio do centro do anel no plano dele (m);
    raio(θ) = a0 + Σ aₖ cos kθ + bₖ sin kθ, θ medido a partir do eixo "lado" da parte.
  - `struct ParteMedida { const AnelMedido* aneis; int n; float comprimento; };`
  - `enum class Parte { Tronco, Pescoco, Braco, Antebraco, Coxa, Canela };` e
    `const ParteMedida& parteMedida(Parte p);` — braço e perna são o lado esquerdo (+x), médio dos dois lados.
  - `float raioNoAnel(const AnelMedido& a, float theta);`

- [ ] **Step 1: Teste** — `perfis: anéis plausíveis` para cada parte: n ≥ 8, `t` crescente de 0 a 1,
  raio(θ) entre 2 cm e 25 cm em 64 ângulos, comprimento do tronco entre 0,45 e 0,70 m.
- [ ] **Step 2:** rodar — falha.
- [ ] **Step 3:** escrever `tools/medir_referencia.py`: importa o `.glb`, normaliza (altura 1,80, y para cima,
  frente +z achada pelo nariz), acha as juntas da escultura (ombro, cotovelo, pulso, quadril, joelho,
  tornozelo; pulso e tornozelo pelo corte de menor área antes da mão/pé), corta fatias a cada 1,5 cm
  perpendiculares ao eixo de cada parte (`bmesh.ops.bisect_plane`), fica com o laço que envolve o eixo,
  ajusta a série de Fourier e grava o `.inc`; imprime o erro RMS e o máximo por parte, em mm.
- [ ] **Step 4:** rodar `blender.exe --background --python tools/medir_referencia.py -- <glb> src/core/corpo_perfis.inc`;
  Expected: relatório com erro RMS ≤ 3 mm em todas as partes (senão, aumentar `HARMONICOS` ou afinar as fatias).
- [ ] **Step 5:** rodar os testes — PASSA. Commit (o `.inc` gerado entra; o `.glb`, não).

### Task 3: Montagem do corpo procedural

**Files:**
- Create: `src/core/corpo_procedural.h`, `src/core/corpo_procedural.cpp`
- Test: `tests/test_corpo_procedural.cpp`

**Interfaces:**
- Consumes: Task 1 (`PartesMantidas`, `Borda`), Task 2 (`parteMedida`, `raioNoAnel`).
- Produces: `MalhaPele corpoProceduralCru(const PartesMantidas& base, int lados);` — partes mantidas
  mais os tubos, no espaço cru do hm08 (antes das deformações de `corpoHumanoBase`), material `MAT_PELE`.

- [ ] **Step 1: Testes** — `corpo: superfície fechada` (toda aresta em exatamente 2 triângulos);
  `corpo: dentro do orçamento` (≤ 27 000 triângulos, < 65 535 vértices com `lados` padrão);
  `corpo: emendas encostam` (cada vértice de cada borda é usado por triângulos dos dois lados da emenda);
  `corpo: membros seguem o eixo do hm08` (centro dos anéis do braço a < 2 cm da linha ombro→pulso cru).
- [ ] **Step 2:** rodar — falha.
- [ ] **Step 3:** implementar: tronco e pescoço verticais em x = 0; braço e antebraço do ombro ao pulso e
  coxa e canela do quadril ao tornozelo, seguindo as juntas cruas do hm08 (pulso e tornozelo = centro
  das bordas; ombro, cotovelo, quadril e joelho medidos no hm08 e documentados); anéis esticados ao
  longo do eixo, raios em metros. Braços e pernas nascem tampados por dentro do tronco. A ponta de cada
  tubo vira o anel da borda mantida: nos últimos 3 anéis o contorno medido passa suavemente para o
  da borda, e a costura liga o último anel aos vértices da borda pelo ângulo (zíper).
- [ ] **Step 4:** rodar — PASSA. Commit.

### Task 4: Integração no jogo e volumes do cabelo

**Files:**
- Modify: `src/core/human_base.cpp`, `src/core/cabelo_corpo.h`, `src/game/jogo.cpp` (proporções do herói)
- Test: `tests/test_human_base.cpp`, `tests/test_cabelo_corpo.cpp`

- [ ] **Step 1:** `corpoHumanoBase` passa a usar `corpoProceduralCru` no lugar de `HUMANO_POS`/`HUMANO_IDX`,
  com o mesmo laço de deformação e pesos; `fecharMaoDoRevolver` continua funcionando (Review Focus).
  Ajustar `test_human_base` (contagem de triângulos agora ≤ 27 000) e acrescentar `base humana: escala`
  (altura 1,6 e 2,0: mínimo y = 0, máximo y = altura ± 2 mm).
- [ ] **Step 2:** medir de novo `PESCOCO_BASE_*` e `TRONCO_BASE_*` na malha nova (mesmo método da
  sessão anterior: menor volume que contém 99,5% da pele da região); rodar `--test-case='cabelo*'` — PASSA.
- [ ] **Step 3:** proporções do herói em `jogo.cpp` para `{ALTURA_CACADOR, 1, 1, 1}`.
- [ ] **Step 4:** capturas lado a lado: o jogo (`--estudio --retrato 2.2 --girar-camera 0/90/180`) e a
  escultura renderizada pelo Blender nos mesmos ângulos; conferir silhueta e relevo; captura correndo
  (`--correr`) para as emendas. Rodar a suíte inteira — PASSA. Commit.

### Task 5: Dados embutidos só com as partes mantidas

**Files:**
- Create: `tools/recortar_base.cpp`
- Modify: `src/core/human_base_data.inc` (regerado), `src/core/base_partes.cpp`, `README.md`

- [ ] **Step 1:** `tools/recortar_base.cpp` (compilado na hora com g++) lê o `.inc` atual e grava só os
  vértices e triângulos das partes mantidas, reindexados, com o mesmo formato.
- [ ] **Step 2:** `partesMantidasDaBase` passa a ler os dados já recortados (o recorte vira só a
  extração das bordas); `base: menos vértices…` agora compara com o número antigo fixo (13 380).
- [ ] **Step 3:** README: seção "Corpo do caçador" (como medir de novo a escultura e regerar os perfis).
- [ ] **Step 4:** suíte inteira — PASSA; tamanho do `.exe` menor que antes. Commit.
