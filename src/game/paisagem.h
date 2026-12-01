#pragma once
#include "raylib.h"

// Paisagem do fim de tarde (FS_PAISAGEM_MENU) pintada uma vez numa textura do tamanho pedido.
// Fundo do menu inicial e da tela de carregamento. Devolve id 0 se a placa não compilar o shader.
// A textura sai de cabeça para baixo, como toda RenderTexture: desenhe com altura negativa na origem.
RenderTexture2D pintarPaisagem(int largura, int altura);
