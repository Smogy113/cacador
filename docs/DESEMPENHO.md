# Desempenho do Caçador

Compile em `Release` e execute na raiz do projeto, com a mesma resolução, qualidade gráfica,
mapa e driver nas duas versões. O benchmark imprime o renderizador OpenGL e a resolução.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/testes
./build/cacador --benchmark --qualidade alto
./build/cacador --benchmark --qualidade alto --pos 320 345 --yaw 90 --hora 12 --frames 120
```

No Windows, rode o executável na pasta que contém `data/`. O PowerShell pode gravar o resultado em um arquivo.

```powershell
Start-Process .\cacador.exe -ArgumentList '--benchmark --qualidade alto' -Wait -NoNewWindow -RedirectStandardOutput benchmark-alto.txt
```

- O trajeto padrão passa por 12 pontos em quatro horários e mede o tiroteio em separado.
  `--pos X Z` ou `--tiroteio` mede uma cena específica. `--frames N` define o número de amostras
  por cena. O padrão é 12, com três quadros de aquecimento antes de cada ponto do trajeto.
- Compare a média e o **p95 do tempo de quadro**. O p95 é o tempo que 95% das amostras cumprem.
  Para referência, 60 FPS correspondem a 16,7 ms por quadro e 20 FPS a 50 ms. O benchmark
  desliga VSync e o limite de FPS e avança a simulação em passos de 1/60 s.
- Rode pelo menos três vezes na mesma máquina para avaliar a variação. O Mesa llvmpipe
  renderiza na CPU. Use a GPU do jogador para medir o ganho em jogo.
- Use **F1** em outra execução para localizar os passes mais caros. Os contadores de geometria
  do benchmark cobrem o passe principal. O painel mede sombras, luz das paredes e efeitos
  de tela separadamente.

## Medição de referência

A comparação da etapa de otimização até o commit `80ccaec` usou
`--benchmark --frames 3 --qualidade alto`, Mesa llvmpipe, 1280×720 e 144 amostras por versão.
A base contém o mesmo código de medição aplicado à versão 0.26.0.

| Trajeto no Alto | Base | Otimizado |
| --- | ---: | ---: |
| Tempo de quadro médio | 291,03 ms | 260,47 ms |
| Tempo de quadro p95 | 398,40 ms | 366,58 ms |
| Triângulos por quadro, média | 289.239 | 216.786 |
| Chamadas de desenho por quadro, média | 212 | 149 |

## Verificar o visual

Use os mesmos argumentos nas duas versões e compare a cidade e o vilarejo de dia e o interior
à noite com uma porta aberta. `--screenshot` fixa a hora e usa o quadro simulado para
animar vento e granulação.

```bash
./build/cacador --screenshot cidade.png --qualidade alto --pos 320 345 --yaw 90 --hora 12 --frames 16
./build/cacador --screenshot vilarejo.png --qualidade alto --pos -51 56.3 --yaw 97.6 --hora 12 --frames 16
./build/cacador --screenshot interior.png --qualidade alto --pos -214.38 122.61 --yaw -15 --hora 22 --portas-abertas --frames 16
```

O ponto do interior fica na casa da Fazenda dos Moura, no mapa padrão. Ao mudar a implantação
da fazenda em `gerarFazenda`, confira se a câmera ainda começa dentro da casa e olha para a porta.

## Circuitos de Queima

A regra é barata. Cada projétil encantado faz um `lancarTiro` curto por quadro, só do tamanho do
passo. As zonas e os bonecos são O(n) com n pequeno, e as faíscas têm teto de 220. No desenho
(`src/game/circuitos_jogo.cpp`), a arena (fogueira, chuva, corredor, Ferro Frio e bonecos) só é
montada com a câmera a menos de 90 m. As cápsulas aparecem até 60 m. A luz da fogueira acende
junto com as tochas, porque uma luz pontual a mais pesa em cada pixel do shader.

Para medir e capturar, use a entrada de Pedrabranca. `--roteiro-circuito 1..5` mira sozinho e atira
no quadro 25. Com `--qualidade baixo` o log mostra cada ricochete e impacto (`circuitos: ...`).

```bash
./build/cacador --benchmark --qualidade alto --pos -40 10 --yaw 160 --hora 16 --frames 120
./build/cacador --benchmark --qualidade alto --pos -40 10 --yaw 160 --hora 16 --frames 120 --roteiro-circuito 2
./build/cacador --screenshot espiral.png --qualidade medio --hora 16 --roteiro-circuito 1 --frames 31
./build/cacador --screenshot grade.png --qualidade medio --hora 16 --roteiro-circuito 2 --frames 42
./build/cacador --screenshot gelo.png --qualidade medio --hora 16 --roteiro-circuito 3 --frames 70
./build/cacador --screenshot fogueira.png --qualidade medio --hora 16 --abrir-fogueira --frames 10
```

Na 0.28.0, a medição usou uma Intel UHD Graphics 770 no Windows, em 1280×720, nível Alto, com
120 quadros por rodada e duas rodadas. A comparação é com a 0.27.0 (`51a162c`). Neste PC o p95 da
arena variou bastante entre rodadas, de 62 a 102 ms. Por isso a referência é o p50.

| Cena | p50 antes → depois | Média antes → depois |
| --- | ---: | ---: |
| Arena, parada (`--pos -40 10 --yaw 160 --hora 16`) | 16,94–16,97 → 17,15–17,45 ms | 27,86–28,10 → 28,30–29,30 ms |
| Arena, atirando (`--roteiro-circuito 2`) | — → 18,33–18,46 ms | — → 25,73–29,46 ms |
| Cidade (`--pos 320 345 --yaw 90 --hora 12`) | 98,70–99,38 → 98,50–100,35 ms | 95,29–98,75 → 97,61–100,76 ms |

O custo extra na arena vem das primitivas desenhadas no modo imediato da raylib, como esferas,
cilindros e as linhas da chuva. Quando os modelos finais entrarem, troque a arena por malhas
estáticas.

### Combate reativo (0.29)

A lógica dos quatro inimigos de teste é O(inimigos × cápsulas) por quadro. São no máximo 4 × 24
testes de percepção, e cada um só faz o `raioLivre` quando a cápsula está no raio e no cone. O
ricochete passou a pedir a normal exata a `MundoColisao::primeiroContato`, que é um segmento curto
por quadricada e só roda quando o projétil bate em algo. No desenho, cada manequim custa cerca de 12
primitivas, e a depuração (F3) soma as linhas do cone de visão e da rota. Tudo some além de 90 m. Os
rótulos 2D só aparecem até 45 m.

A 0.29 não foi medida no executável nativo, porque o PC da entrega tem o Smart App Control ligado e
ele bloqueia o `cacador.exe` recém-compilado. Na versão web, no navegador do app (Radeon do Ryzen 7
5700G, nível Baixo), o pátio rodou entre 30 e 60 FPS. Ao medir no nativo, use as mesmas cenas dos
roteiros:

```bash
./build/cacador --benchmark --qualidade alto --pos -40 10 --yaw 160 --hora 16 --frames 120 --roteiro-circuito 6
./build/cacador --screenshot dupla.png --qualidade medio --hora 16 --roteiro-circuito 6 --frames 45
./build/cacador --screenshot gelo-patrulheiro.png --qualidade medio --hora 16 --roteiro-circuito 7 --frames 100
./build/cacador --screenshot ricochete-baia.png --qualidade medio --hora 16 --roteiro-circuito 8 --frames 40
./build/cacador --screenshot rebote.png --qualidade medio --hora 16 --roteiro-circuito 9 --frames 32
./build/cacador --screenshot vestigio.png --qualidade medio --hora 16 --roteiro-circuito 10 --frames 150
```

Na versão web, as mesmas cenas vão na URL, por exemplo
`index.html?--direto&--qualidade&baixo&--sem-entrada&--hora&16&--roteiro-circuito&8&--congelar-no-quadro&40`.

## Onde atuar nos gargalos

- Geometria em `src/render/terrain_mesh.cpp`, `props.cpp` e `grama.cpp`. Reaproveite os
  vértices quando posição, normal, cor e material coincidirem. O descarte por volume de visão
  usa as matrizes do passe atual. Inclua o deslocamento máximo do shader nos limites de malhas
  que se movem, como a grama.
- Luz das paredes em `src/render/lighting.cpp`. A geometria estática alimenta o atlas por face.
  Ao mudar o cache, confira a primeira visita, o retorno à área e as trocas de qualidade,
  com sol e à noite. Os quadros logo após um teleporte mostram o custo de atualizar o atlas.
- Sombras e materiais em `src/render/shaders.cpp`. Preserve as amostras, distâncias e fórmulas
  dos efeitos. Procure primeiro operações repetidas e cálculos cujo peso na imagem seja zero.

## Profundidade das construções

No Alto do PC, a profundidade das construções visíveis é preenchida antes do terreno.
O renderizador pode rejeitar os fragmentos encobertos antes do cálculo de iluminação e texturas.
Os passes de profundidade e cor usam a mesma seleção de malhas e o mesmo nível de detalhe.
A posição de cada vértice precisa coincidir entre os shaders para o teste `GL_LEQUAL` aceitar
o desenho de cor. As chamas são desenhadas no passe de cor quando estão acesas.

O mapa de sombras usa uma variante de profundidade para terreno e vegetação opacos. Ao adicionar
um material com recorte a essas malhas, mantenha sua condição de recorte no passe de profundidade.
No F1, o pré-passe entra no tempo de **Terreno**. Os triângulos e as chamadas impressos pelo
benchmark continuam contando os desenhos de cor do passe principal.

Comparação com `9ac6c568` em 1280×720, nível Alto, cabelo ondulado e Mesa llvmpipe
(LLVM 19.1.7, duas threads). Os valores são as medianas de três rodadas de 24 quadros
por cena. A cidade usa `--pos 320 345 --yaw 90 --hora 12`. O interior usa
`--pos -219.94 143.38 --yaw 165 --hora 22 --portas-abertas`.
Essas são as coordenadas do interior antes da ampliação das casas.

| Cena | Média antes → depois | p95 antes → depois |
| --- | ---: | ---: |
| Cidade | 482,24 → 394,58 ms | 611,79 → 426,29 ms |
| Interior | 434,23 → 296,60 ms | 494,53 → 330,50 ms |

Na floresta (`--pos -382 -249 --yaw 85 --hora 7.25 --pitch 6`), as médias de rodada
variaram de 327 a 344 ms na base e de 313 a 395 ms com a mudança. Em duas rodadas adicionais
de 36 quadros, com o processo fixado a um núcleo e `LP_NUM_THREADS=1`, a mediana dos tempos
médios foi de 667,47 para 641,14 ms e a dos p95 foi de 752,72 para 720,08 ms.

## Iluminação do nível Alto

- O mapa de sombras é compartilhado por terreno, construções, personagens e grama. As
  leituras de profundidade localizam os bloqueadores e o filtro de comparação da GPU suaviza
  as bordas. O custo da grama fica em uma leitura filtrada por fragmento. O atlas de paredes
  fornece oclusão e luz rebatida.
- Os fachos reaproveitam o mapa de sombras e marcham em meia resolução até a profundidade da
  primeira superfície. A oclusão em tela também usa a profundidade para preservar silhuetas.
  Use as seções **Sombras**, **Pós: raios de sol** e **Pós: oclusão** do F1 ao comparar custos.
- Para conferir a contraluz na floresta no Alto, use
  `--pos -382 -249 --yaw 85 --hora 7.25 --pitch 6`. Na cidade, use
  `--pos 320 345 --yaw 90 --hora 12` para ver sombras de bancas e personagens na grama.
  Na margem do rio, use `--pos 83 -100 --yaw -120 --hora 18.25 --pitch 14`.

Com `--benchmark --frames 40 --qualidade alto`, em 1280×720 no llvmpipe, a cidade passou de
303,82 para 305,70 ms em média por quadro. A floresta passou de 259,24 para 238,69 ms.

## Tudo por código (0.30)

O chão assado, os sons sintetizados e a paisagem do menu entram uma vez, ao abrir, e não custam nada
por quadro. As medições abaixo usaram Mesa llvmpipe em 1280×720.

| Medida | 0.29 (arquivos) | 0.30 (código) |
| --- | ---: | ---: |
| Baixo, trajeto: quadro médio / triângulos / chamadas | 54,3 ms / 151.549 / 64 | 50,9 ms / 151.549 / 64 |
| Médio, estrada (`--pos -40 10 --yaw 160 --hora 12 --frames 32`): quadro médio | 90–97 ms | 97–99 ms |
| Carregamento no Médio (`carregamento=`) | 4,5–5,0 s | 4,6–5,1 s |
| Síntese de todos os sons | — | 0,08 s |
| Paisagem do menu 1280×720 | — | 0,43 s |
| Executável Linux | 4,32 MB | 3,89 MB |
| Pasta `data/` | 8,2 MB | 0,2 MB |

## Grama

- `src/render/grama.cpp` monta uma malha indexada por bloco de 8 m. A ordem dos índices mantém
  as folhas principais primeiro, para desenhar o mesmo bloco à distância com menos triângulos.
  A semente de cada tufo conserva as folhas principais quando o bloco recebe folhas curvas.
- As folhas extras desaparecem gradualmente até 12 m no `FS_LIT`. Ao alterar esse raio,
  ajuste também `RAIO_DETALHE` no C++. Se mudar o vento, revise a folga da caixa da malha.
- Para comparar silhueta e cobertura no Alto, use
  `--pos 315 346 --yaw 90 --hora 12 --pitch 39 --dist-camera 2.6`. Confira também a margem
  do rio, as bordas das trilhas e a seção **Grama** do F1.

Em 32 quadros por cena no Alto, a 1280×720 no llvmpipe, o tempo médio passou de 262,04 para
280,99 ms na cidade de perto e de 273,65 para 259,39 ms na floresta.

## Chão

- No Médio e no Alto do PC, `SOLO_DETALHADO` usa mapas de cor (1024×1024 no Médio e 2048×2048 no
  Alto) e normais de 1024×1024, desenhados por `FS_ASSAR_SOLO` ao abrir o jogo, com mipmaps trilineares.
- Não há filtro anisotrópico. Na raylib, cada `SetTextureWrap`/`SetTextureFilter` volta a anisotropia
  para 1, e antes da 0.30 o 4× nunca chegava ao chão. Ativo de verdade, ele custou de 98 para 120 ms no
  quadro do Médio no llvmpipe. Para ligá-lo, chame `SetTextureFilter(..., TEXTURE_FILTER_ANISOTROPIC_4X)`
  por último, depois do wrap.
  O shader só amostra os materiais presentes no fragmento e reduz o detalhe entre 45 e 100 m.
- O LOD de 1 m fica nos pedaços mais próximos no Alto, fora da linha da água. A altura vem da grade
  existente, compartilhada com o restante do jogo. Ao ajustar os raios em `terrain_mesh.cpp`, confira
  o custo dos passes **Terreno** e **Sombras** no F1 e caminhe entre pedaços para ver a transição.
- Para comparar texturas e relevo, use `--pos -40 10 --yaw 160 --hora 12 --pitch 36 --dist-camera 3`
  na estrada e `--pos -420 -230 --yaw 120 --hora 8 --pitch 24 --dist-camera 3.2` na encosta.

Com 32 quadros por cena no Alto, a 1280×720 no llvmpipe, o tempo médio passou de 209,65
para 229,02 ms na estrada e de 194,60 para 214,37 ms na encosta. A contagem de chamadas de
desenho permaneceu igual nas duas cenas.

## Física do cabelo

Cada corte descreve suas fitas do couro cabeludo até as pontas com `loft::ConstrutorCabelo`.
Os pontos fornecem a posição em repouso e a flexibilidade crescente ao longo da fita.
A parte livre começa onde a flexibilidade ultrapassa o limiar de fixação. A posição da
dobra e a parametrização no shader usam o comprimento de arco dessa parte. `finalizar()`
seleciona até 96 guias no desktop e 32 no WebGL 1. Cada fita distinta recebe seu próprio
guia quando há espaço na paleta. As demais usam os dois guias mais próximos.
No ondulado, cada mecha fina do contorno usa três trechos de fita plana, com duas faces.
O limiar de fixação do ondulado libera parte do arco lateral e da franja. Perto da raiz,
o shader deixa a fita deslizar sobre a cabeça e libera gradualmente o afastamento.

Até oito guias principais simulam a dobra e a ponta com subpassos de até 1/120 s e colisores
aproximados para cabeça, nuca e ombros. Cada guia secundário herda a dobra de dois principais
e resolve uma única ponta com inércia, vento e colisão em um passo implícito por quadro.
O comprimento e a flexibilidade determinam quanto ela pode se mover. Entre 5 e 12 m da câmera,
o deslocamento das pontas volta gradualmente ao movimento dos guias principais. Além de 12 m,
os secundários são interpolados sem simular a ponta.

Os passes de cor e de sombra compartilham a curva de deformação na GPU. No passe de cor,
a inclinação da curva também altera a direção do brilho. O empacotamento envia até 2.304
bytes de curvas por passe no desktop e 768 bytes no WebGL 1, sem reenviar a malha ou
acrescentar chamadas de desenho.

Ao ajustar rigidez, amortecimento ou colisão, use `--cabelo ondulado --retrato .65 --girar-camera 75 --direto`
para observar uma corrida, uma parada e uma virada de perto. Confira também o movimento a cavalo.

## Modelo do cavalo

No passe de cor, o cavalo selado usa 8.910 triângulos até 22 m da câmera na horizontal.
A partir daí e no mapa de sombras, são 2.760. Cada versão desenha a pelagem, a crina
e o equipamento em uma chamada, com os mesmos ossos para a deformação na GPU.

Para conferir o encaixe da sela e a sombra no chão no mapa padrão, use uma captura montada.

```bash
./build/cacador --screenshot cavalo.png --montado --pos -40 10 --yaw 160 --hora 10 \
  --retrato 4.3 --girar-camera 70 --qualidade alto --frames 8
```

A escultura e as superfícies apoiadas nela são editadas em `tools/generate_horse_base.py`.
Execute o gerador para atualizar `src/core/horse_base_data.inc`. Os pivôs, os pesos da
pele e as peças montadas no mesmo espaço em metros ficam em `src/core/horse_model.cpp`.
