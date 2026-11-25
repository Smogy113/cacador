#pragma once
#include <cstdint>
#include <vector>
#include "core/math.h"

// Partes da base humana hm08 que o corpo do caçador mantém: a cabeça (com o rosto, os olhos e as
// orelhas em que o cabelo foi calibrado), as mãos (os dedos fecham no revólver) e os pés. O resto
// do corpo é gerado por código a partir da escultura de referência (core/corpo_procedural).
//
// Tudo no espaço cru do hm08: metros, 1,80 m de altura, A-pose, antes das deformações de
// corpoHumanoBase. Índice 0 = lado esquerdo do personagem (+x), 1 = direito.

// Emendas (planos de corte) no espaço cru, medidas no hm08:
inline constexpr float Y_EMENDA_PESCOCO = 1.55f;    // abaixo do queixo, acima dos ombros
inline constexpr float Y_EMENDA_TORNOZELO = .12f;   // o ponto mais fino acima do pé
// Pulso esquerdo: plano perpendicular ao antebraço, logo antes da mão. O direito é o espelho em x.
inline constexpr Vec3f PULSO_ESQUERDO{.452f, 1.180f, .110f};
inline constexpr Vec3f ANTEBRACO_ESQUERDO{.11f, -.097f, .078f};  // do cotovelo para o pulso (não unitário)

struct Borda {
    std::vector<uint32_t> anel;  // vértices em ordem, anti-horário olhando pelo lado da normal
    Vec3f centro{};
    Vec3f normal{};              // unitária, aponta para fora da parte mantida (para o corpo novo)
};

struct PartesMantidas {
    std::vector<Vec3f> pos;
    std::vector<uint32_t> idx;   // triângulos
    Borda pescoco, pulso[2], tornozelo[2];
};

PartesMantidas partesMantidasDaBase();

// Vértices da malha hm08 inteira, antes do recorte dos dados embutidos (para comparar a economia).
inline constexpr uint32_t N_VERTICES_HM08 = 13380;

// O que fica do hm08 (posição no espaço cru): é o critério de tools/recortar_base.cpp, que deixa nos
// dados embutidos só essas partes. partesMantidasDaBase aplica de novo (não muda nada em dados já
// recortados; com a base inteira, gerada de novo e ainda não recortada, o corpo sai igual).
bool mantidoNaBase(Vec3f p);

// Laços de borda de uma malha (arestas que só um triângulo usa), na ordem dos triângulos.
std::vector<std::vector<uint32_t>> lacosDeBorda(const std::vector<uint32_t>& idx);
// Borda a partir de um laço: centro, normal dada e ordem anti-horária olhando pelo lado da normal.
Borda bordaDe(const std::vector<uint32_t>& laco, const std::vector<Vec3f>& pos, Vec3f normal);
