# Tudo por código (0.30) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Trocar texturas do chão, gravações e foto do menu por geração em código e acrescentar uma tela de carregamento com andamento real.

**Architecture:** A lógica pura (síntese de áudio, etapas de carregamento) fica em `src/core/`, sem raylib e com testes doctest. As imagens são desenhadas pela placa uma vez, em `RenderTexture`, por shaders de tela em `src/render/shaders.cpp`. É o mesmo caminho de `Iluminacao::assarMateriais()`.

**Tech Stack:** C++17, raylib 5.5, GLSL 330/100 (macros já existentes em `shaders.cpp`), doctest, CMake.

**Spec:** `docs/superpowers/specs/2026-12-01-tudo-por-codigo-design.md`

## Global Constraints

- Corpo (MakeHuman) e cavalo não mudam. As fontes de `data/fontes` continuam em arquivo.
- Baixo: ≤ 350 mil triângulos e ≤ 350 chamadas em `./build/cacador --benchmark --qualidade baixo`.
- A versão web (WebGL1/GLSL 100) precisa compilar: shaders novos usam os macros `ENTRADA`/`VARY`/`texture`
  já definidos no prefixo de `carregarShaderPos`.
- `carregamento=` no benchmark sobe no máximo +0,5 s em relação aos 4,87 s de hoje (llvmpipe).
- Textos e comentários em português. Commits pequenos no estilo `feat: ...`/`fix: ...`.
- Versão final em `src/versao.h`: `0.30.0`.

## Review Focus

- Sem dispositivo de áudio (`IsAudioDeviceReady()` falso, como em `--screenshot`/`--benchmark`): `Sons` não
  sintetiza nada e não falha. Isso já é garantido pelo `if` de `Sons::carregar`; manter.
- Shader de assar sem compilar (placa antiga): o chão cai para o caminho sem `SOLO_DETALHADO` e o menu cai
  para o fundo liso de hoje, sem tela preta. Teste manual com `--qualidade medio` e um shader quebrado de
  propósito, uma vez.
- Janela redimensionada no menu: a paisagem é refeita no tamanho novo, sem esticar.
- Laço de vento/insetos tocando por minutos: sem estalo na emenda (teste de emenda em `sintese`).
- Abrir o jogo com `--screenshot`/`--benchmark`: a tela de carregamento não desenha e o número de quadros
  não muda (as capturas de `docs/DESEMPENHO.md` continuam iguais).

---

### Task 1: Síntese de áudio pura (`core/sintese`)

**Files:**
- Create: `src/core/sintese.h`, `src/core/sintese.cpp`
- Test: `tests/test_sintese.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace sintese {
  struct Amostras { int taxa = 22050; int canais = 1; std::vector<float> dados; };  // intercalado se estéreo
  enum class Acustica { Externa, Interior, Distante, Obstruida };
  enum class Piso { Terra, Capim, Pedra, Madeira, Agua };
  Amostras tiro(uint32_t semente, Acustica a);
  Amostras passo(uint32_t semente, Piso p);
  Amostras casco(uint32_t semente, Piso p);   // Terra/Capim = macio, Pedra/Madeira = firme, Agua
  Amostras recarga(uint32_t semente);
  Amostras portaRangido(uint32_t semente);
  Amostras portaBatente(uint32_t semente);
  Amostras ave(uint32_t semente);
  Amostras ventoLaco();     // estéreo, 8 s, emenda cruzada
  Amostras insetosLaco();   // estéreo, 6 s, emenda cruzada
  float energiaAcima(const Amostras& a, float hz);  // fração da energia acima de hz (para testes)
  std::vector<uint8_t> paraWav(const Amostras& a);  // RIFF PCM16 em memória (para os laços)
  }
  ```
  A ordem dos enums é a mesma de `PisoSonoro`/`AcusticaTiro` em `src/game/sons.h`, então um `static_cast` basta.

- [ ] **Step 1: Escrever os testes que falham** em `tests/test_sintese.cpp`:
  - `sintese: deterministica pela semente`: `tiro(3, Externa).dados == tiro(3, Externa).dados` e `!= tiro(4, Externa).dados`.
  - `sintese: sem NaN e pico <= 1` para todas as funções e, onde houver, para todos os pisos e acústicas.
  - `sintese: duracoes`: `passo` com menos de 0,3 s, `tiro(Externa)` entre 1 e 2 s, `ventoLaco` com 8 s ± 1 amostra, estéreo.
  - `sintese: ataque do tiro`: o pico absoluto acontece nos primeiros 5 ms.
  - `sintese: interior tem cauda mais curta`: a energia depois de 0,4 s de `Interior` é menor que a de `Externa`.
  - `sintese: abafado perde agudos`: `energiaAcima(tiro(1,Obstruida),2000) < 0.5f * energiaAcima(tiro(1,Externa),2000)`.
  - `sintese: laco sem estalo`: para `ventoLaco` e `insetosLaco`, em cada canal, `|ultima - primeira| < 0.02`.
  - `sintese: wav em memoria`: `paraWav` de 100 amostras mono a 22050 tem 44+200 bytes, começa com "RIFF",
    tem "WAVE"/"fmt "/"data", canais=1, taxa=22050 e 16 bits nos campos do cabeçalho.
  - `sintese: madeira mais grave que pedra`: `energiaAcima(passo(1,Madeira),1500) < energiaAcima(passo(1,Pedra),1500)`.

- [ ] **Step 2: Rodar e ver falhar.** `cmake --build build -j4 && ./build/testes --test-case='sintese*'`. Esperado: erro de compilação (`sintese.h` não existe).

- [ ] **Step 3: Implementar `src/core/sintese.cpp`.**
  - Partir de `git show a67c7dc^:src/game/sons.cpp`: tiro com reflexões, passo, casco, recarga e vento.
  - Utilitários internos: gerador LCG, passa-baixa e passa-alta de um polo, biquad passa-banda e
    normalização de pico em 0,9.
  - Modelos por som:
    - **Madeira:** modos 110–300 Hz.
    - **Pedra:** clique agudo + ruído em 2–5 kHz.
    - **Capim:** ruído passa-banda de 3–7 kHz com envelope em rajadas.
    - **Água:** 3–6 bolhas senoidais com frequência subindo (500→1500 Hz) e ruído.
    - **Rangido:** serra de 70–140 Hz com vibrato lento, em formantes.
    - **Ave:** 2–4 trinados de varredura senoidal, 2,5–5 kHz.
    - **Insetos:** pulsos de 4,5 kHz em trens de 30 Hz, vários grilos defasados entre os canais.
  - Emenda de laço: gerar `N + F` amostras e somar o fim ao começo com rampa de igual potência em `F = 0,5 s`.

- [ ] **Step 4: Rodar e ver passar.** `./build/testes --test-case='sintese*'` → todos passam. `./build/testes` → suíte inteira verde.

- [ ] **Step 5: Ouvir pela forma de onda.** Um programa descartável no scratchpad grava WAVs de cada família. Conferir os picos e a duração.

- [ ] **Step 6: Commit** `feat: sintetiza os sons do jogo em código (core/sintese)`.

### Task 2: `Sons` passa a usar a síntese e os OGG saem

**Files:**
- Modify: `src/game/sons.h`, `src/game/sons.cpp`, `CMakeLists.txt` (`SUPPORT_FILEFORMAT_OGG OFF`)
- Delete: `data/sons/`, `tools/preparar_sons.py`

**Interfaces:**
- Consumes: Task 1, `sintese::*`.
- Produces: a interface pública de `Sons` fica **idêntica**; `jogo.cpp` não muda.

- [ ] **Step 1:** `carregarBanco(Banco&, std::vector<sintese::Amostras>)` converte para `Wave` de 16 bits e usa `LoadSoundFromWave`.
  `carregarFaixa(const sintese::Amostras&)` usa `sintese::paraWav`, guardado em `Faixa::wav` (`std::vector<unsigned char>`, que precisa viver enquanto a música existir), e chama
  `LoadMusicStreamFromMemory(".wav", ...)`. As quantidades e sementes de variantes ficam como no design.
- [ ] **Step 2:** apagar `data/sons`, `tools/preparar_sons.py`, desligar OGG no CMake. Conferir com `grep -rn "\.ogg" src CMakeLists.txt` (nada).
- [ ] **Step 3:** `cmake --build build -j4 && ./build/testes` verde. O contêiner não tem placa de som: um programa descartável no
  scratchpad chama `InitAudioDevice()` (o miniaudio cai no dispositivo nulo, se houver) e `Sons::carregar()` e confere que todos os
  bancos têm `IsSoundValid` e as faixas `IsMusicValid`. Sem dispositivo nenhum, registrar isso e confiar no teste de `paraWav`.
- [ ] **Step 4: Commit** `feat: toca os sons sintetizados e remove as gravações`.

### Task 3: Chão assado na placa

**Files:**
- Modify: `src/render/shaders.cpp`/`.h` (novo `FS_ASSAR_SOLO`), `src/render/lighting.cpp`/`.h` (`carregarSolo` → assar)
- Delete: `data/solo/`

**Interfaces:**
- Produces: `extern const char* FS_ASSAR_SOLO;` com `uniform float saida` (0 cor grama, 1 normal grama, 2 cor terra,
  3 normal terra, 4 cor rocha, 5 normal rocha) e `uniform float tamTex`. Saída das cores: sRGB com média ~0,45.
  Saída das normais: `rg = n.xy*0.5+0.5`, no sentido OpenGL que `materialDoSolo` já espera.

- [ ] **Step 1: Capturas "antes".** Rodar `scripts/screenshot.sh` com os argumentos de chão, encosta e cidade do design, em `--qualidade medio` e `alto`, e salvar no scratchpad.
- [ ] **Step 2:** escrever `FS_ASSAR_SOLO`.
  - Reaproveitar `hashA`/`vp`/`vpf` de `FS_ASSAR_MATERIAL`: mover para uma string comum, `ASSAR_COMUM`, e concatenar nos dois.
  - A altura é uma função `alturaX(uv)` por material. A normal sai de diferenças centrais com passo de 1 texel.
  - Voronoi periódico para cascalho e placas.
- [ ] **Step 3:** `Iluminacao::assarSolo(int tamCor, int tamNormal)` segue o laço de `assarMateriais()`, com
  `RenderTexture` + mipmaps + trilinear + aniso 4× + repeat, e grava nos mesmos slots de `mapas[]` de hoje.
  Os tamanhos são cor 2048 no Alto e 1024 no Médio, e normal 1024 nos dois. Guardar as 6 RTs para liberar no destrutor.
  Se o shader falhar, `matSolo_` não é criado, igual ao caminho de arquivo ausente de hoje.
- [ ] **Step 4:** apagar `data/solo`. Capturas "depois" com os mesmos argumentos. Comparar lado a lado: paleta
  igual e detalhe igual ou melhor, sem emenda visível nem moiré. Ajustar até aprovar.
- [ ] **Step 5:** benchmark do Médio na estrada (`--pos -40 10 --yaw 160 --hora 12 --frames 32`) antes e depois: quadro igual dentro do ruído e `carregamento=` com no máximo +0,2 s.
- [ ] **Step 6: Commit** `feat: desenha as texturas do chão na placa ao abrir o jogo`.

### Task 4: Paisagem do menu por shader

**Files:**
- Modify: `src/render/shaders.cpp`/`.h` (`FS_PAISAGEM_MENU`), `src/game/menu_inicial.{h,cpp}`, `CMakeLists.txt` (`SUPPORT_FILEFORMAT_JPG OFF`)
- Delete: `data/menu/`

**Interfaces:**
- Produces:
  - `extern const char* FS_PAISAGEM_MENU;` com `uniform vec2 resolucao`, desenhado por `carregarShaderPos`.
  - `RenderTexture2D pintarPaisagem(int w, int h);` em `src/game/paisagem.{h,cpp}`, que devolve `id == 0` se o
    shader falhar. A Task 6 usa essa função.

- [ ] **Step 1:** captura "antes" com `--menu --screenshot` e `--menu personagem`.
- [ ] **Step 2:** `FS_PAISAGEM_MENU`, com a composição da foto de hoje: encosta escura à esquerda em
  primeiro plano, rio ao centro e à direita, ponte de tábuas atravessando a um terço da altura, morros
  em 3 planos com névoa, sol baixo atrás da ponte, nuvens em fbm e capim em silhueta no primeiro
  plano. A paleta é a de fim de tarde da foto (rosa-pêssego no céu, verde-oliva nos morros).
- [ ] **Step 3:** `MenuInicial` guarda `RenderTexture2D paisagem_` no lugar de `fundo_`. Em `desenhar`, se o
  tamanho da tela mudou, repinta (o membro vira `mutable`). `fundo()` desenha a textura com o mesmo tom
  sépia, vinheta e grão de hoje. Lembrar que a `RenderTexture` vem invertida em y.
- [ ] **Step 4:** apagar `data/menu` e desligar JPG no CMake. `grep -rn "\.jpg" src CMakeLists.txt` não acha nada. Captura "depois" lado a lado.
- [ ] **Step 5: Commit** `feat: pinta a paisagem do menu com shader`.

### Task 5: Etapas de carregamento (`core/carregamento`)

**Files:**
- Create: `src/core/carregamento.h`, `src/core/carregamento.cpp`
- Test: `tests/test_carregamento.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace carregamento {
  enum class Etapa { Terreno, Cenario, Luz, Mundo, Personagens, Sons, Total };
  const char* nome(Etapa e);           // "Erguendo as serras", "Assentando a cidade", "Pintando o chão",
                                       // "Abrindo as estradas", "Selando os cavalos", "Afinando o vento"
  float fracaoAntes(Etapa e);          // fração já concluída quando a etapa começa
  float fracaoDepois(Etapa e);         // fração ao terminar a etapa
  const char* dica(uint32_t semente);  // uma das dicas de jogo (teclas do README)
  }
  ```
  Os pesos são os tempos medidos no llvmpipe com `GetTime()` em volta de cada fase do construtor de
  `Jogo`. Registrar os números medidos no comentário.

- [ ] **Step 1: Testes que falham.**
  - `fracaoAntes(Terreno) == 0` e `fracaoDepois(Sons) == 1`.
  - Para cada k, `fracaoDepois(k) == fracaoAntes(k+1)` e `fracaoAntes(k) < fracaoDepois(k)`.
  - `nome` e `dica` não vazios. `dica(a) != dica(b)` para pelo menos duas sementes entre 0..20.
- [ ] **Step 2:** ver falhar. **Step 3:** implementar. **Step 4:** ver passar com a suíte inteira.
- [ ] **Step 5: Commit** `feat: etapas e pesos do carregamento`.

### Task 6: Tela de carregamento

**Files:**
- Create: `src/game/tela_carregamento.h`, `src/game/tela_carregamento.cpp`
- Modify: `src/game/jogo.h`/`.cpp` (callback), `src/main.cpp` (abertura, Jogar, `--carregamento F`), `src/game/menu_inicial.cpp` (tira o "Carregando o mundo...")

**Interfaces:**
- Consumes: `carregamento::*` (Task 5) e `pintarPaisagem` (Task 4).
- Produces:
  ```cpp
  class TelaCarregamento {
  public:
      void abrir();                    // pinta a paisagem escurecida e sorteia a dica
      void fechar();
      void etapa(carregamento::Etapa e);   // anima até fracaoAntes(e) e desenha um quadro
      void desenhar(float fracao) const;   // um quadro completo (sem Begin/EndDrawing)
  };
  // OpcoesJogo ganha: std::function<void(carregamento::Etapa)> aoCarregar;
  ```

- [ ] **Step 1:** no construtor de `Jogo`, chamar `if (op.aoCarregar) op.aoCarregar(Etapa::X)` antes de cada fase:
  - Terreno: antes de `carregarMapa`.
  - Cenario: antes de `cenario_.construir`.
  - Luz: antes de `luz_.carregar`.
  - Mundo: antes de `grama_.iniciar`.
  - Personagens: antes de `carregarHeroi`.
  - Sons: antes de `iniciarCombate`.
  Medir cada fase com `GetTime()` e preencher os pesos da Task 5.
- [ ] **Step 2:** `TelaCarregamento::desenhar(fracao)`, com o visual descrito no design:
  - Paisagem escurecida e vinheta.
  - "Caçador" em `Fonte::Titulo`.
  - Tambor de 6 câmaras com cartuchos de latão (círculos, anéis e brilho) e giro de 60° com amortecimento por câmara.
  - Pavio com faísca.
  - Nome da etapa e dica em `estilo`.
  `etapa()` desenha 1 quadro (Begin/EndDrawing), com a fração interpolada do último valor até o novo.
- [ ] **Step 3:** `main.cpp`:
  - Na abertura sem `--direto`, a tela aparece enquanto `g_menu.carregar()` roda (fontes e paisagem).
  - Em `Jogar` e em `--direto`, a tela passa o callback para `OpcoesJogo`.
  - Com `--screenshot` ou `--benchmark` sem `--carregamento`, nenhuma tela é desenhada.
  - `--carregamento F` desenha `desenhar(F)`, salva o print e sai.
- [ ] **Step 4:** capturas `--carregamento 0.1`, `0.55` e `1` no scratchpad. Conferir o tambor, o pavio e o texto em 1280×720 e 1920×1080.
  Rodar `./build/testes` (verde) e o benchmark do Baixo: os mesmos triângulos e chamadas de antes.
- [ ] **Step 5: Commit** `feat: tela de carregamento com tambor e pavio`.

### Task 7: Documentação, versão e verificação final

**Files:**
- Modify: `README.md`, `docs/DESEMPENHO.md`, `src/versao.h`, `CMakeLists.txt` (remover `--exclude-file data/solo`)

- [ ] **Step 1:** `VERSAO_JOGO "0.30.0"`. No README, nova seção **Tudo por código (0.30)**, com onde mexer:
  `core/sintese.cpp`, `FS_ASSAR_SOLO`, `FS_PAISAGEM_MENU` e `tela_carregamento.cpp`. Atualizar o trecho do chão do Médio e do Alto
  ("texturas de 2048×2048") e remover os créditos de Poly Haven e Freesound (os ORIGEM.md saem junto com as pastas).
- [ ] **Step 2:** `DESEMPENHO.md`, seção **Chão**: trocar "mapas de cor de 2048×2048" pelos tamanhos assados novos e
  registrar a tabela de antes/depois de `carregamento=` e do Baixo e do Médio.
- [ ] **Step 3: Verificação.**
  - `cmake --build build -j4 && ./build/testes` verde.
  - `--benchmark --qualidade baixo --frames 3` com triângulos e chamadas iguais aos de antes (152 mil/64 em média).
  - `du -sh data` mostra só as fontes e o `lugares.txt`.
- [ ] **Step 4: Commit** `docs: tudo por código na 0.30.0` e push.
