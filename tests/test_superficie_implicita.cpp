#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

#include "core/superficie_implicita.h"

// Malha de uma superfície implícita (f = 0, positivo fora) dentro de uma caixa, por tetraedros.
// O corpo do caçador usa isto na pelve, onde o tronco se funde às coxas.

namespace {
std::map<std::pair<uint32_t, uint32_t>, int> usoDasArestas(const MalhaPele& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> uso;
    for (size_t i = 0; i + 2 < m.idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            uint32_t a = m.idx[i + k], b = m.idx[i + (k + 1) % 3];
            ++uso[{std::min(a, b), std::max(a, b)}];
        }
    return uso;
}

float volumeComSinal(const MalhaPele& m) {
    float v = 0.f;
    for (size_t i = 0; i + 2 < m.idx.size(); i += 3)
        v += dot(m.v[m.idx[i]].pos, cross(m.v[m.idx[i + 1]].pos, m.v[m.idx[i + 2]].pos)) / 6.f;
    return v;
}
}  // namespace

TEST_CASE("implicita: esfera inteira dentro da caixa vira superficie fechada para fora") {
    const float r = .1f;
    MalhaPele m;
    malharImplicita([&](Vec3f p) { return len(p) - r; }, {{-.15f, -.15f, -.15f}, {.15f, .15f, .15f}, .01f}, m);
    REQUIRE(m.triangulos() > 100);
    for (const auto& [aresta, vezes] : usoDasArestas(m)) CHECK(vezes == 2);
    CHECK(volumeComSinal(m) == doctest::Approx(4.f / 3.f * 3.14159265f * r * r * r).epsilon(.05));
    for (const VertPele& v : m.v) CHECK(len(v.pos) == doctest::Approx(r).epsilon(.03));
}

TEST_CASE("implicita: cilindro cortado pela caixa abre so nos planos de cima e de baixo") {
    MalhaPele m;
    const float y0 = -.1f, y1 = .1f;
    malharImplicita([](Vec3f p) { return std::sqrt(p.x * p.x + p.z * p.z) - .06f; }, {{-.1f, y0, -.1f}, {.1f, y1, .1f}, .01f}, m);
    int abertas = 0;
    for (const auto& [aresta, vezes] : usoDasArestas(m)) {
        if (vezes == 2) continue;
        CHECK(vezes == 1);
        ++abertas;
        // borda aberta só nos planos da caixa, exatamente neles
        const float ya = m.v[aresta.first].pos.y, yb = m.v[aresta.second].pos.y;
        CHECK((std::abs(ya - y0) < 1e-5f || std::abs(ya - y1) < 1e-5f));
        CHECK(std::abs(ya - yb) < 1e-5f);
    }
    CHECK(abertas > 20);
}

namespace {
// Menor ângulo de cada triângulo não degenerado (graus), a pior média dos 10% piores.
float piorDecilDeAngulo(const MalhaPele& m) {
    std::vector<float> menores;
    for (size_t i = 0; i + 2 < m.idx.size(); i += 3) {
        const Vec3f p[3] = {m.v[m.idx[i]].pos, m.v[m.idx[i + 1]].pos, m.v[m.idx[i + 2]].pos};
        float menor = 180.f;
        bool degenerado = false;
        for (int k = 0; k < 3; ++k) {
            const Vec3f a = p[(k + 1) % 3] - p[k], b = p[(k + 2) % 3] - p[k];
            if (len(a) < 1e-7f || len(b) < 1e-7f) degenerado = true;
            else menor = std::min(menor, std::acos(std::clamp(dot(a, b) / (len(a) * len(b)), -1.f, 1.f)) * 57.2958f);
        }
        if (!degenerado) menores.push_back(menor);
    }
    std::sort(menores.begin(), menores.end());
    const size_t n = std::max<size_t>(1, menores.size() / 10);
    float soma = 0.f;
    for (size_t i = 0; i < n; ++i) soma += menores[i];
    return soma / float(n);
}
}  // namespace

TEST_CASE("implicita: relaxar melhora os triangulos, fica na superficie e a borda fica no plano") {
    auto cilindro = [](Vec3f p) { return std::sqrt(p.x * p.x + p.z * p.z) - .061f; };
    const GradeImplicita grade{{-.1f, -.1f, -.1f}, {.1f, .1f, .1f}, .02f};
    MalhaPele cru, relaxada;
    malharImplicita(cilindro, grade, cru);
    malharImplicita(cilindro, grade, relaxada, 6);
    REQUIRE(cru.v.size() == relaxada.v.size());
    CHECK(piorDecilDeAngulo(relaxada) > piorDecilDeAngulo(cru) + 5.f);
    for (size_t i = 0; i < relaxada.v.size(); ++i) {
        const Vec3f p = relaxada.v[i].pos;
        CHECK(std::abs(cilindro(p)) < 1e-4f);
        // a borda desliza só dentro do plano dela (o de cima ou o de baixo da caixa)
        if (std::abs(std::abs(cru.v[i].pos.y) - .1f) < 1e-6f) CHECK(p.y == cru.v[i].pos.y);
    }
}

TEST_CASE("implicita: acrescenta sem mexer no que ja havia na malha") {
    MalhaPele m;
    m.v.resize(5);
    m.idx = {0, 1, 2};
    malharImplicita([](Vec3f p) { return len(p) - .05f; }, {{-.1f, -.1f, -.1f}, {.1f, .1f, .1f}, .01f}, m);
    CHECK(m.idx[0] == 0);
    CHECK(m.idx[1] == 1);
    CHECK(m.idx[2] == 2);
    for (size_t i = 3; i < m.idx.size(); ++i) CHECK(m.idx[i] >= 5);
}
