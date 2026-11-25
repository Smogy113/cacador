#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <utility>

#include "core/base_partes.h"

// Cabeça (com o rosto), mãos e pés continuam da malha hm08; o resto do corpo é gerado por código
// (core/corpo_procedural). Aqui: o recorte dessas partes e as bordas onde o corpo novo encaixa.

namespace {
std::map<std::pair<uint32_t, uint32_t>, int> usoDasArestas(const PartesMantidas& p) {
    std::map<std::pair<uint32_t, uint32_t>, int> uso;
    for (size_t i = 0; i + 2 < p.idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            uint32_t a = p.idx[i + k], b = p.idx[i + (k + 1) % 3];
            ++uso[{std::min(a, b), std::max(a, b)}];
        }
    return uso;
}

std::vector<const Borda*> bordas(const PartesMantidas& p) {
    return {&p.pescoco, &p.pulso[0], &p.pulso[1], &p.tornozelo[0], &p.tornozelo[1]};
}
}  // namespace

TEST_CASE("base: partes mantidas fecham nas bordas") {
    const PartesMantidas p = partesMantidasDaBase();
    const auto uso = usoDasArestas(p);
    std::map<std::pair<uint32_t, uint32_t>, bool> naBorda;
    for (const Borda* b : bordas(p))
        for (size_t i = 0; i < b->anel.size(); ++i) {
            uint32_t a = b->anel[i], c = b->anel[(i + 1) % b->anel.size()];
            naBorda[{std::min(a, c), std::max(a, c)}] = true;
        }
    int abertasForaDasBordas = 0;
    for (const auto& [aresta, vezes] : uso) {
        if (naBorda.count(aresta)) CHECK(vezes == 1);
        else if (vezes != 2) ++abertasForaDasBordas;
    }
    CHECK(abertasForaDasBordas == 0);
}

TEST_CASE("base: bordas sao aneis ordenados em volta do proprio centro") {
    const PartesMantidas p = partesMantidasDaBase();
    const auto uso = usoDasArestas(p);
    for (const Borda* b : bordas(p)) {
        REQUIRE(b->anel.size() >= 16);
        float giro = 0.f;  // soma dos ângulos em volta do centro, no plano da borda: uma volta = 2π
        for (size_t i = 0; i < b->anel.size(); ++i) {
            uint32_t a = b->anel[i], c = b->anel[(i + 1) % b->anel.size()];
            CHECK(uso.count({std::min(a, c), std::max(a, c)}) == 1);
            auto noPlano = [&](Vec3f q) { return q - b->normal * dot(q, b->normal); };
            const Vec3f u = noPlano(p.pos[a] - b->centro), v = noPlano(p.pos[c] - b->centro);
            giro += std::atan2(dot(cross(u, v), b->normal), dot(u, v));
        }
        CHECK(giro == doctest::Approx(2.f * 3.14159265f).epsilon(.02));  // anti-horário visto de fora
    }
}

TEST_CASE("base: a esquerda fica em +x e as bordas no lugar das emendas") {
    const PartesMantidas p = partesMantidasDaBase();
    CHECK(p.pulso[0].centro.x > .3f);
    CHECK(p.pulso[1].centro.x < -.3f);
    CHECK(p.tornozelo[0].centro.x > .1f);
    CHECK(p.tornozelo[1].centro.x < -.1f);
    CHECK(p.pescoco.centro.y == doctest::Approx(Y_EMENDA_PESCOCO).epsilon(.01));
    CHECK(p.tornozelo[0].centro.y == doctest::Approx(Y_EMENDA_TORNOZELO).epsilon(.05));
    CHECK(p.pescoco.normal.y < -.9f);     // a normal aponta para o lado que sai (o corpo novo)
    CHECK(p.tornozelo[0].normal.y > .9f);
}

TEST_CASE("base: as partes mantidas usam menos vertices que a malha inteira") {
    const PartesMantidas p = partesMantidasDaBase();
    MESSAGE("vertices mantidos: ", p.pos.size(), " de ", N_VERTICES_HM08);
    CHECK(p.pos.size() < N_VERTICES_HM08);
    CHECK(p.idx.size() % 3 == 0);
}
