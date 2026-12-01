#pragma once
#include "raylib.h"

// Shaders embutidos no executavel. Escritos uma vez; um cabecalho por plataforma
// (GLSL 330 no PC, GLSL 100 na web) troca as palavras-chave.
Shader carregarShader(const char* vs, const char* fs);
Shader carregarShaderDef(const char* vs, const char* fs, const char* defs);  // defs = linhas #define extras

Shader carregarShaderPos(const char* fs);  // usa o vertex shader padrao da raylib (tela cheia)

extern const char* VS_PROF;
extern const char* VS_PELE;
extern const char* VS_PROF_PELE;
extern const char* VS_CABECA;
extern const char* FS_PROF;
extern const char* FS_BRILHO;
extern const char* FS_BLUR;
extern const char* FS_BLUR4;
extern const char* FS_ASSAR_MATERIAL;
extern const char* FS_ASSAR_TELHADO;
extern const char* FS_ASSAR_SOLO;
extern const char* FS_PAISAGEM_MENU;  // fundo do menu e da tela de carregamento
extern const char* FS_LUZ_PAREDE;
extern const char* FS_LONGE;
extern const char* FS_RAIOS;
extern const char* FS_RAIOS_VOLUME;
extern const char* FS_JUNTA;
extern const char* FS_SSAO;
extern const char* FS_BLUR_AO;
extern const char* VS_LIT;
extern const char* FS_LIT;
extern const char* VS_CEU;
extern const char* FS_CEU;
