# Corpo do caçador gerado por código a partir da escultura

**Por quê:** o jogo precisa ser leve. O corpo do caçador deve ter a forma da escultura que o
usuário fez no Blender (`Downloads/641141c22b008339f0c7200f3cc87259.glb`, 1,5 milhão de triângulos),
mas sem embutir essa malha: o corpo é gerado por código, e a escultura é a referência máxima.

## Objetivos
- Tronco, pescoço, braços (até o pulso) e pernas (até o tornozelo) com a forma e o relevo muscular
  da escultura: peitoral, abdômen, deltoides, costas, coxas e panturrilhas.
- Leveza: o corpo não fica mais pesado que o atual (hoje ~27 mil triângulos; o `.exe` carrega
  ~250 KB de malha). Meta: igual ou menos triângulos e menos bytes embutidos.
- Tudo processado na máquina do usuário (Blender 5.3 sem janela, compilação e testes locais).

## Fora do escopo
- Rosto: fica o atual (aprovado pelo usuário).
- Roupas, NPCs, animações.

## Anti-objetivos
- Rachaduras ou degraus visíveis nas emendas (pescoço, pulsos, tornozelos).
- Cabelo voltando a atravessar o corpo (os testes de `test_cabelo_corpo` continuam valendo).
- Jogo mais pesado, em triângulos ou em tamanho.

## Abordagens
- **Anéis ajustados à referência (escolhida pelo usuário):** fatias medidas na escultura, guardadas
  como poucos números por anel; o código monta a malha. Fiel nas formas e no relevo; detalhe fino
  (veias, vincos pequenos) fica de fora.
- **Primitivas posicionadas à mão:** descartada, fica pouco parecida.
- **Malha reduzida embutida:** descartada pelo usuário (o objetivo é não embutir o modelo).

## Design
1. **Partes mantidas da malha atual (decisão do construtor):** cabeça com o rosto (acima da emenda do
   pescoço), mãos (do pulso para baixo) e pés (do tornozelo para baixo). Motivo: o rosto foi aprovado;
   cabelo, olhos e orelhas foram calibrados nessa cabeça; a empunhadura do revólver fecha os dedos
   dessa mão; dedos não cabem em anéis. Os dados embutidos passam a ter só essas partes.
2. **Medição (offline, `tools/medir_referencia.py`, rodado pelo Blender sem janela):** importa a
   escultura, alinha (pés no chão, de frente para +z, altura 1,80 m) e corta fatias perpendiculares ao
   eixo de cada parte: tronco (da pelve à base do pescoço), pescoço, braço, antebraço, coxa e
   canela, a cada ~1,5 cm. Cada fatia vira um contorno em volta do eixo, guardado como poucos
   coeficientes (série de Fourier do raio pelo ângulo). Gera `src/core/corpo_perfis.inc`
   (alguns KB) e um relatório do erro do ajuste, em mm, por parte. A escultura não vai para o repositório.
3. **Montagem (C++, `src/core/corpo_procedural.cpp`):** cada parte vira um tubo de anéis
   (`loft::Construtor`), na resolução escolhida por constantes (anéis e lados). Braços e pernas
   nascem por dentro do tronco, como no corpo dos NPCs. O último anel de cada tubo é o contorno de
   borda da parte mantida (pescoço, pulso, tornozelo), reamostrado, então a emenda fecha sem frestas.
   As mãos e os pés mantidos são levados, como peças rígidas, até a ponta do braço e da perna medidos.
4. **Ossos:** mesmas regras de influência por posição de hoje (`influencias` em `human_base.cpp`).
5. **Integração:** `corpoHumanoBase` passa a montar o corpo procedural mais as partes mantidas; nada
   muda para quem chama. Os volumes justos do cabelo no pescoço e no tronco (`cabelo_corpo.h`) são
   medidos de novo no corpo novo; a orelha continua igual (a cabeça é a mesma).
6. **Testes:** orçamento de triângulos e vértices; emendas sem arestas abertas; ossos válidos; os
   testes de cabelo em repouso e em movimento continuam passando.

## Decisões deixadas ao construtor
- Número de coeficientes por anel e espaçamento das fatias (guiado pelo erro do relatório).
- Proporções do herói no jogo (`Proporcoes` em `jogo.cpp`): começam em 1, já que a escultura é musculosa.
- Altura exata das emendas.
