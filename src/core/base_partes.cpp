#include "core/base_partes.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

namespace {
#include "core/human_base_data.inc"

Vec3f posicaoCrua(uint32_t i) { return Vec3f{float(HUMANO_POS[i * 3]), float(HUMANO_POS[i * 3 + 1]), float(HUMANO_POS[i * 3 + 2])} * 1e-4f; }

// Lado do pulso (0 esquerdo, 1 direito): ponto e direção do antebraço espelhados em x.
Vec3f pontoDoPulso(int lado) { return {lado ? -PULSO_ESQUERDO.x : PULSO_ESQUERDO.x, PULSO_ESQUERDO.y, PULSO_ESQUERDO.z}; }
Vec3f eixoDoAntebraco(int lado) {
    const Vec3f e = normalizar(ANTEBRACO_ESQUERDO);
    return {lado ? -e.x : e.x, e.y, e.z};
}

bool naMao(Vec3f p, int lado) {
    if (lado == 0 ? p.x < .3f : p.x > -.3f) return false;
    return dot(p - pontoDoPulso(lado), eixoDoAntebraco(lado)) > 0.f;
}

}  // namespace

// Cabeça (acima da emenda do pescoço), pés (abaixo do tornozelo) e mãos (além do plano do pulso).
bool mantidoNaBase(Vec3f p) {
    if (p.y >= Y_EMENDA_PESCOCO && std::abs(p.x) < .2f) return true;  // cabeça
    if (p.y <= Y_EMENDA_TORNOZELO) return true;                       // pés
    return naMao(p, 0) || naMao(p, 1);
}

// Laços de borda: arestas que só um triângulo usa, seguidas na ordem dos triângulos.
std::vector<std::vector<uint32_t>> lacosDeBorda(const std::vector<uint32_t>& idx) {
    std::map<std::pair<uint32_t, uint32_t>, int> uso;
    for (size_t i = 0; i + 2 < idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = idx[i + k], b = idx[i + (k + 1) % 3];
            ++uso[{std::min(a, b), std::max(a, b)}];
        }
    std::unordered_map<uint32_t, uint32_t> proximo;
    for (size_t i = 0; i + 2 < idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = idx[i + k], b = idx[i + (k + 1) % 3];
            if (uso[{std::min(a, b), std::max(a, b)}] == 1) proximo[a] = b;
        }
    std::vector<std::vector<uint32_t>> lacos;
    while (!proximo.empty()) {
        std::vector<uint32_t> laco;
        uint32_t v = proximo.begin()->first;
        while (proximo.count(v)) {
            laco.push_back(v);
            const uint32_t seguinte = proximo[v];
            proximo.erase(v);
            v = seguinte;
        }
        lacos.push_back(laco);
    }
    return lacos;
}

Borda bordaDe(const std::vector<uint32_t>& laco, const std::vector<Vec3f>& pos, Vec3f normal) {
    Borda b;
    b.anel = laco;
    b.normal = normalizar(normal);
    for (uint32_t v : laco) b.centro = b.centro + pos[v];
    b.centro = b.centro * (1.f / float(laco.size()));
    // Anti-horário olhando pelo lado da normal: a área com sinal no plano da borda é positiva.
    float area = 0.f;
    for (size_t i = 0; i < laco.size(); ++i)
        area += dot(cross(pos[laco[i]] - b.centro, pos[laco[(i + 1) % laco.size()]] - b.centro), b.normal);
    if (area < 0.f) std::reverse(b.anel.begin(), b.anel.end());
    return b;
}


PartesMantidas partesMantidasDaBase() {
    PartesMantidas p;
    std::vector<int64_t> novo(HUMANO_VERTICES, -1);
    for (uint32_t t = 0; t + 2 < HUMANO_INDICES; t += 3) {
        const uint32_t tri[3] = {HUMANO_IDX[t], HUMANO_IDX[t + 1], HUMANO_IDX[t + 2]};
        if (!std::all_of(tri, tri + 3, [](uint32_t i) { return mantidoNaBase(posicaoCrua(i)); })) continue;
        for (uint32_t i : tri) {
            if (novo[i] < 0) {
                novo[i] = int64_t(p.pos.size());
                p.pos.push_back(posicaoCrua(i));
            }
            p.idx.push_back(uint32_t(novo[i]));
        }
    }
    // Cada laço novo é uma emenda; os furos que a malha já tinha (olhos, boca) ficam como estão.
    for (const auto& laco : lacosDeBorda(p.idx)) {
        Vec3f c{};
        for (uint32_t v : laco) c = c + p.pos[v];
        c = c * (1.f / float(laco.size()));
        if (std::abs(c.y - Y_EMENDA_PESCOCO) < .03f && std::abs(c.x) < .1f) {
            p.pescoco = bordaDe(laco, p.pos, {0, -1, 0});
        } else if (std::abs(c.y - Y_EMENDA_TORNOZELO) < .03f) {
            p.tornozelo[c.x > 0 ? 0 : 1] = bordaDe(laco, p.pos, {0, 1, 0});
        } else if (std::abs(c.x) > .3f) {
            const int lado = c.x > 0 ? 0 : 1;
            p.pulso[lado] = bordaDe(laco, p.pos, eixoDoAntebraco(lado) * -1.f);
        }
    }
    return p;
}
