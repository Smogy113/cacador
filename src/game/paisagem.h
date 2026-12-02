#pragma once
#include "raylib.h"

// Paisagem do fim de tarde (FS_PAISAGEM_MENU), fundo do menu inicial e da tela de carregamento.
// É pintada uma vez numa textura do tamanho da tela e guardada; muda de tamanho junto com a janela.
// A textura vem de cabeça para baixo, como toda RenderTexture: desenhe com altura negativa na origem.
// Sem o shader (placa antiga), devolve id 0 e quem desenha mostra só o fundo liso.
Texture2D paisagem(int largura, int altura);
void liberarPaisagem();  // quando a partida termina de carregar
