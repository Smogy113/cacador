# Tudo por código (0.30) — design

## Intenção

O usuário definiu no começo do projeto: o Caçador tem que ser **leve e bonito**, e tudo é gerado por
código, sem texturas de arquivo e sem sons de arquivo. As fontes são a única exceção. Desde a 0.20
entraram arquivos prontos: fotos do chão, gravações e a foto do menu. Esta etapa remove esses arquivos.
O resultado precisa ficar pelo menos tão bonito quanto hoje e continuar rodando em "qualquer batata".

## Metas

1. **Chão:** os 6 JPG de `data/solo` (6,7 MB) viram texturas desenhadas pela placa uma vez, ao abrir o
   jogo (grama, terra e rocha, com cor e normal).
2. **Sons:** os 59 OGG de `data/sons` (1,2 MB) viram sons sintetizados em código, com variações, na
   abertura. Os bancos são os mesmos de hoje (tiros com 4 acústicas, passos em 5 pisos, cascos, recarga,
   portas e aves), e vento e insetos seguem em laço contínuo.
3. **Menu:** `data/menu/entrada.jpg` vira uma paisagem pintada por shader, desenhada uma vez numa
   textura: vale ao entardecer, rio, ponte e morros. O sépia, a vinheta e o grão de hoje continuam
   por cima.
4. **Tela de carregamento** (pedido do usuário na aprovação): no lugar do "Carregando o mundo..." fixo,
   uma tela própria que mostra o andamento real, tanto ao abrir o jogo quanto ao entrar numa partida.
5. O executável deixa de ler JPG e OGG (`SUPPORT_FILEFORMAT_JPG/OGG` desligados) e fica menor. `data/`
   passa a conter só `fontes/` e `lugares.txt`.

## Fora do escopo

- Corpo do caçador (MakeHuman) e cavalo: **ficam como estão**, por decisão do usuário.
- Fontes (licença OFL): continuam em arquivo.
- Polir o visual do nível Baixo é uma etapa própria, depois desta (ver "Depois").

## Antimetas (falha mesmo que funcione)

- O chão, o menu ou os sons ficam visivelmente ou audivelmente piores que os arquivos de hoje.
- A abertura do jogo fica perceptivelmente mais lenta (orçamento: +0,5 s no llvmpipe, somando tudo).
- O custo por quadro sobe no Baixo, ou o Baixo passa de 350 mil triângulos ou 350 chamadas.
- A versão web (WebGL1/GLSL 100) para de compilar.

## Abordagens consideradas

**Chão**
- **(escolhida) Assar na placa ao abrir.** Um shader de tela (`FS_ASSAR_SOLO`) desenha cada mapa numa
  textura que repete. É o mesmo caminho de `assarMateriais()`, que já faz paredes e telhados. O shader
  do chão (`SOLO_DETALHADO`) continua igual e só muda a origem das 6 texturas. Leva poucos milissegundos.
- Calcular o ruído em todo pixel, todo quadro: pesa justamente nas placas fracas.
- Gerar na CPU: deixa a abertura mais lenta (segundos para 6 mapas grandes) sem ganho visual.

**Sons**
- **(escolhida) Sintetizar na abertura em buffers.** Funções puras em `src/core/sintese.*`, sem raylib e
  testáveis, devolvem amostras float. `Sons` só as converte em `Sound`/`Music`. O código de 0.19
  (`git show a67c7dc^:src/game/sons.cpp`) é o ponto de partida e ganha modelos melhores: modos
  ressonantes para madeira e metal, ruído filtrado em bandas para cascalho e capim, e respingo por bolhas.
  A interface pública de `Sons` (pisos, acústicas, pan, volume) não muda, então `jogo.cpp` não muda.
- Síntese em tempo real (callback de `AudioStream`): custa CPU todo quadro e não traz ganho para efeitos curtos.

**Laços (vento e insetos)**
- **(escolhida)** Gerar alguns segundos com emenda cruzada no fim, montar um WAV na memória e abrir com
  `LoadMusicStreamFromMemory(".wav", ...)`. Assim `Faixa`/`Music` seguem como hoje.

**Menu**
- **(escolhida) Paisagem pintada por shader, uma vez numa textura do tamanho da janela.** Refeita só
  quando a janela muda de tamanho. Fica independente do mundo e da qualidade escolhida.
- Desenhar o mundo 3D atrás do cartaz: exigiria carregar o mundo (~5 s) antes de mostrar o menu e
  escolher a qualidade antes do próprio menu de qualidade.

## Como fica

### Chão (`src/render/lighting.cpp`, `src/render/shaders.cpp`)
- `carregarSolo()` deixa de ler arquivos e chama `assarSolo()`. Cada mapa é um passe de
  `FS_ASSAR_SOLO` com `uniform float saida` (0..5: cor/normal de grama, terra e rocha), em
  `RenderTexture` com mipmaps, trilinear + anisotrópico 4×, repetindo.
- Tamanhos: cor 1024² e normal 1024² no Médio; cor 2048² e normal 1024² no Alto, igual a hoje.
- Ruído periódico como em `FS_ASSAR_MATERIAL` (`vp`/`vpf`), para não aparecer emenda.
  - **Grama:** folhas curtas em várias camadas de ruído alongado em direções aleatórias, manchas secas,
    trevo/escuro na base.
  - **Terra:** cascalho de Voronoi (pedrinhas com sombra própria), sulcos e poeira.
  - **Rocha:** placas de Voronoi com rachaduras, líquen e grão fino.
  - **Normal:** derivada da altura gerada no mesmo passe, em diferenças centrais.
- O equilíbrio continua em torno de 0,45 sRGB, que é o que `materialDoSolo` espera
  (`pow(detalhe / 0.45, 2.2)`). Assim a paleta do terreno não muda.
- Na web continua igual: não há `SOLO_DETALHADO`.

### Sons (`src/core/sintese.{h,cpp}`, `src/game/sons.cpp`)
- `core/sintese`: `struct Amostras { int taxa; int canais; std::vector<float> dados; }` e uma função por
  família: `tiro(semente, Acustica)`, `passo(semente, Piso)`, `casco(semente, Piso)`, `recarga(semente)`,
  `portaRangido(semente)`, `portaBatente(semente)`, `ave(semente)`, `ventoLaco()`, `insetosLaco()`.
  Utilitários: filtros (passa-baixa/alta de um polo, biquad passa-banda), envelope, normalização de pico,
  emenda de laço.
- Mesmas quantidades de variantes de hoje: tiro 4/4/3/3, passos 4 por piso, cascos 5/4/4, recarga 2,
  porta 3+3, aves 5.
- Taxa: 22 050 Hz mono para efeitos (metade da memória, sem perda audível em efeitos com o corte
  aplicado). Laços em 22 050 Hz estéreo, com 6–8 s.
- `Sons::carregar()` monta os bancos a partir de `sintese`. `carregarBanco`/`carregarFaixa` passam a
  receber amostras em vez de caminhos.

### Menu (`src/game/menu_inicial.cpp`, shader em `src/render/shaders.cpp`)
- `FS_PAISAGEM_MENU` (GLSL compatível com 100/330 pelos mesmos macros dos outros): céu em degradê de fim de
  tarde com sol baixo e halo, nuvens em fbm iluminadas por baixo, três planos de morros com névoa
  atmosférica, rio refletindo o céu com ondulação, ponte de tábuas em silhueta e capim em primeiro plano.
- `MenuInicial::carregar()` desenha numa `RenderTexture` do tamanho da tela, refeita se a tela mudar.
  `fundo()` usa essa textura no lugar da foto. O enquadramento continua com a ponte à vista em telas estreitas.

### Tela de carregamento (`src/game/tela_carregamento.{h,cpp}`, `src/core/carregamento.{h,cpp}`)
- **Visual:** a mesma paisagem pintada do menu, escurecida para o fim do crepúsculo, com vinheta e grão.
  - No centro, o tambor de um revolver de seis câmaras visto de frente, desenhado com primitivas. A cada
    sexto do progresso, uma câmara recebe um cartucho de latão e o tambor gira 60° com um tranco suave.
  - Embaixo, um pavio que queima da esquerda para a direita, com uma faísca na ponta, e o nome da etapa
    em EB Garamond ("Erguendo as serras", "Assentando a cidade", "Pintando o chão", "Afinando o vento",
    "Selando os cavalos", "Acendendo as tochas").
  - Um título "Caçador" em Rye no alto e, no rodapé, uma dica de jogo sorteada entre as teclas do README.
- **Andamento real:** `core/carregamento` guarda a lista de etapas com pesos (pura, testável) e converte
  "etapa k concluída" em fração 0..1 monotônica.
  - `Jogo` recebe um `std::function<void(int etapa)>` opcional e o chama entre as fases do construtor:
    mapa/terreno, cenário, luz e texturas assadas, grama/navegação/mapa, personagens e cavalos,
    sons/combate.
  - A tela desenha um quadro completo (`BeginDrawing`/`EndDrawing`) em cada chamada. A animação entre
    etapas é interpolada pelo tempo do relógio, para o tambor não pular.
- **Ao abrir o jogo:** a tela aparece enquanto as fontes carregam e a paisagem do menu é pintada. Depois
  passa para o menu com um esmaecimento curto.
- **Prints e benchmark:** a tela não desenha quando há `--screenshot` ou `--benchmark` (sem mudar a
  contagem de quadros). `--carregamento F` tira o print da tela na fração F, para conferência.
- **Web:** sem ASYNCIFY os quadros intermediários não aparecem. Fica o primeiro quadro da tela, o que já é
  melhor que hoje.

### Limpeza
- Apagar `data/solo/`, `data/sons/`, `data/menu/` e `tools/preparar_sons.py`.
- CMake: `SUPPORT_FILEFORMAT_JPG`/`OGG` em `OFF` e tirar o `--exclude-file data/solo` da web.
- README e `docs/DESEMPENHO.md`: créditos removidos; seção "Tudo por código" com onde mexer.
- `src/versao.h` → 0.30.0.

## Verificação

- Testes (doctest) para `core/sintese`:
  - Determinismo pela semente e variantes diferentes entre si.
  - Sem NaN e pico ≤ 1.
  - Duração e envelope esperados: tiro com ataque < 5 ms, passo < 0,3 s.
  - Laço sem estalo na emenda (diferença entre a última e a primeira amostra abaixo de um limiar).
  - Interior com cauda mais curta que externa, abafado com menos energia acima de 2 kHz que externa.
- Testes para `core/carregamento`: frações crescentes, começam em 0 e terminam em 1, nomes não vazios.
- Capturas antes/depois, com os mesmos argumentos:
  - Chão: `--pos -40 10 --yaw 160 --hora 12 --pitch 36 --dist-camera 3`.
  - Encosta: `--pos -420 -230 --yaw 120 --hora 8 --pitch 24 --dist-camera 3.2`.
  - Cidade no Médio e no Alto.
  - Menu: `--menu --screenshot`.
- Benchmark Baixo e Médio antes/depois: tempo de quadro igual dentro do ruído e `carregamento=` com no máximo +0,5 s.
- Os sons não podem ser ouvidos aqui. Gerar WAVs de amostra numa pasta de rascunho e conferir as formas
  de onda e espectros. A audição final fica com o usuário.

## Depois (etapa seguinte, a combinar)

Nível Baixo mais bonito sem custo extra: o Baixo também lê uma textura de chão pequena assada, mais
barata que os 3 ruídos por pixel de hoje. Ficam a combinar também a gradação de cor de fim de tarde e
o céu.

## Decisões do builder (minhas, para conferir)

- 22 050 Hz nos efeitos, em vez de 44 100.
- O tamanho das texturas do chão no Médio cai de 2048 para 1024 na cor. O Médio é o nível de placas
  integradas, e assim usa menos memória de vídeo.
- Menu pintado em vez de 3D ao vivo.
