// Recorta os dados embutidos da base humana (src/core/human_base_data.inc) às partes que o corpo do
// caçador mantém do hm08: cabeça, mãos e pés (mantidoNaBase, core/base_partes). O resto do corpo é
// gerado por código (core/corpo_procedural), então não precisa ir no executável.
//
// Fica o mesmo formato, com os vértices na ordem em que aparecem nos triângulos mantidos e os
// triângulos na ordem original: partesMantidasDaBase devolve exatamente a mesma malha de antes.
// Rodar de novo num arquivo já recortado não muda nada.
//
// Uso (na raiz do repositório, depois de cmake --build build):
//   g++ -O2 -std=c++17 -Isrc tools/recortar_base.cpp build/libcore.a -o build/recortar_base.exe
//   build/recortar_base.exe src/core/human_base_data.inc
// Se a base for gerada de novo (tools/generate_human_base.py), recorte de novo depois.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "core/base_partes.h"

namespace {
#include "core/human_base_data.inc"

Vec3f posicao(uint32_t i) { return Vec3f{float(HUMANO_POS[i * 3]), float(HUMANO_POS[i * 3 + 1]), float(HUMANO_POS[i * 3 + 2])} * 1e-4f; }
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "uso: recortar_base <saida.inc>\n");
        return 1;
    }
    std::vector<int64_t> novo(HUMANO_VERTICES, -1);
    std::vector<uint32_t> origem;  // vértice novo -> antigo
    std::vector<uint32_t> idx;
    for (uint32_t t = 0; t + 2 < HUMANO_INDICES; t += 3) {
        const uint32_t tri[3] = {HUMANO_IDX[t], HUMANO_IDX[t + 1], HUMANO_IDX[t + 2]};
        if (!mantidoNaBase(posicao(tri[0])) || !mantidoNaBase(posicao(tri[1])) || !mantidoNaBase(posicao(tri[2]))) continue;
        for (uint32_t i : tri) {
            if (novo[i] < 0) {
                novo[i] = int64_t(origem.size());
                origem.push_back(i);
            }
            idx.push_back(uint32_t(novo[i]));
        }
    }

    FILE* f = std::fopen(argv[1], "wb");
    if (!f) {
        std::fprintf(stderr, "nao consegui abrir %s\n", argv[1]);
        return 1;
    }
    std::fprintf(f, "// Gerado por tools/generate_human_base.py a partir de assets MakeHuman hm08 CC0 e recortado por\n");
    std::fprintf(f, "// tools/recortar_base.cpp: so a cabeca, as maos e os pes (o resto do corpo e procedural).\n");
    std::fprintf(f, "// Nao editar: posicoes XYZ em unidades de 0,1 mm e triangulos uint16.\n");
    std::fprintf(f, "constexpr uint32_t HUMANO_VERTICES = %zu;\n", origem.size());
    std::fprintf(f, "constexpr uint32_t HUMANO_INDICES = %zu;\n", idx.size());
    std::fprintf(f, "constexpr int16_t HUMANO_POS[] = {\n");
    for (size_t i = 0; i < origem.size() * 3; i += 18) {
        std::fprintf(f, "    ");
        for (size_t k = i; k < std::min(i + 18, origem.size() * 3); ++k)
            std::fprintf(f, k + 1 < std::min(i + 18, origem.size() * 3) ? "%d," : "%d,\n", HUMANO_POS[origem[k / 3] * 3 + k % 3]);
    }
    std::fprintf(f, "};\nconstexpr uint16_t HUMANO_IDX[] = {\n");
    for (size_t i = 0; i < idx.size(); i += 24) {
        std::fprintf(f, "    ");
        for (size_t k = i; k < std::min(i + 24, idx.size()); ++k)
            std::fprintf(f, k + 1 < std::min(i + 24, idx.size()) ? "%u," : "%u,\n", idx[k]);
    }
    std::fprintf(f, "};\n");
    std::fclose(f);
    std::printf("%zu de %u vertices, %zu de %u triangulos\n", origem.size(), HUMANO_VERTICES, idx.size() / 3, HUMANO_INDICES / 3);
    return 0;
}
