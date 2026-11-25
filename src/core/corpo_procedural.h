#pragma once
#include "core/base_partes.h"
#include "core/body.h"

// Corpo do caçador gerado por código: tronco com pescoço, braços e pernas são tubos de anéis
// medidos na escultura de referência (core/corpo_perfis), costurados à cabeça, às mãos e aos pés
// do hm08 (core/base_partes). Na pelve, onde o tronco se divide nas coxas, o corpo é uma superfície
// implícita (core/superficie_implicita) costurada aos tubos. Fica no espaço cru do hm08 (A-pose,
// 1,80 m), antes das deformações de corpoHumanoBase, que aplica as mesmas regras de ossos de sempre.
//
// Juntas cruas do hm08 por onde os tubos passam (lado esquerdo, +x; o direito é o espelho). Os
// braços nascem tampados por dentro do ombro; tronco e coxas nascem na faixa da pelve. Todos
// terminam no anel de borda da parte mantida. Do quadril, as coxas usam a largura e a altura da
// escultura (ReferenciaDoTronco), onde os anéis delas foram medidos; a profundidade é esta.
inline constexpr Vec3f OMBRO_CRU{.194f, 1.441f, .020f};
inline constexpr Vec3f COTOVELO_CRU{.366f, 1.244f, .020f};
inline constexpr Vec3f QUADRIL_CRU{.095f, .930f, .020f};
inline constexpr Vec3f JOELHO_CRU{.160f, .500f, .005f};

// Lados de cada anel nos membros e no tronco (com o pescoço). Assim o corpo inteiro (com as partes
// mantidas e a pelve) fica abaixo dos 27 mil triângulos da malha hm08 completa.
inline constexpr int LADOS_DOS_MEMBROS = 16, LADOS_DO_TRONCO = 32;

// Malha com as partes mantidas primeiro (mesmos índices de PartesMantidas) e os tubos depois.
// Só posições e índices: material, cor e normais ficam para quem monta o personagem.
MalhaPele corpoProceduralCru(const PartesMantidas& base);
