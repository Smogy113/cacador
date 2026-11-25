#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <utility>

#include "core/base_partes.h"
#include "core/corpo_procedural.h"

// Corpo do caçador montado por código (tubos de anéis medidos na escultura) com a cabeça, as mãos
// e os pés do hm08 costurados nas emendas.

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

float distanciaAteReta(Vec3f p, Vec3f a, Vec3f b) {
    const Vec3f d = normalizar(b - a), q = p - a;
    return len(q - d * dot(q, d));
}

// Centro da pele numa fatia fina perpendicular à reta ab, no meio dela.
Vec3f centroNaFatia(const MalhaPele& m, Vec3f a, Vec3f b, float raio) {
    const Vec3f meio = (a + b) * .5f, d = normalizar(b - a);
    Vec3f soma{};
    int n = 0;
    for (const VertPele& v : m.v)
        if (std::abs(dot(v.pos - meio, d)) < .015f && distanciaAteReta(v.pos, a, b) < raio) {  // > meio passo entre anéis
            soma = soma + v.pos;
            ++n;
        }
    REQUIRE(n > 8);
    return soma * (1.f / float(n));
}
}  // namespace

TEST_CASE("corpo: superficie fechada") {
    const MalhaPele m = corpoProceduralCru(partesMantidasDaBase());
    int abertas = 0;
    for (const auto& [aresta, vezes] : usoDasArestas(m))
        if (vezes != 2) ++abertas;
    CHECK(abertas == 0);
}

TEST_CASE("corpo: dentro do orcamento") {
    const MalhaPele m = corpoProceduralCru(partesMantidasDaBase());
    MESSAGE("triangulos: ", m.triangulos(), " vertices: ", m.v.size());
    CHECK(m.triangulos() <= 27000);
    CHECK(m.v.size() < 65535);
}

TEST_CASE("corpo: as emendas encostam nas partes mantidas") {
    const PartesMantidas base = partesMantidasDaBase();
    const MalhaPele m = corpoProceduralCru(base);
    // As partes mantidas vêm primeiro na malha, com os mesmos índices; os tubos vêm depois.
    std::map<uint32_t, int> trianguloDoTubo;
    for (size_t i = base.idx.size(); i < m.idx.size(); ++i) ++trianguloDoTubo[m.idx[i]];
    for (const Borda* b : {&base.pescoco, &base.pulso[0], &base.pulso[1], &base.tornozelo[0], &base.tornozelo[1]})
        for (uint32_t v : b->anel) CHECK(trianguloDoTubo[v] > 0);
}

TEST_CASE("corpo: bracos e pernas seguem o eixo cru do hm08") {
    const PartesMantidas base = partesMantidasDaBase();
    const MalhaPele m = corpoProceduralCru(base);
    CHECK(distanciaAteReta(centroNaFatia(m, OMBRO_CRU, COTOVELO_CRU, .09f), OMBRO_CRU, COTOVELO_CRU) < .02f);
    CHECK(distanciaAteReta(centroNaFatia(m, COTOVELO_CRU, base.pulso[0].centro, .08f), COTOVELO_CRU, base.pulso[0].centro) < .02f);
    // A panturrilha puxa o centro da seção da canela para trás da linha das juntas.
    CHECK(distanciaAteReta(centroNaFatia(m, JOELHO_CRU, base.tornozelo[0].centro, .09f), JOELHO_CRU, base.tornozelo[0].centro) < .03f);
}

TEST_CASE("corpo: os triangulos apontam para fora") {
    // Volume com sinal (teorema da divergência): positivo se as faces de cada tubo e das partes
    // mantidas estão viradas para fora.
    const MalhaPele m = corpoProceduralCru(partesMantidasDaBase());
    float volume = 0.f;
    for (size_t i = 0; i + 2 < m.idx.size(); i += 3)
        volume += dot(m.v[m.idx[i]].pos, cross(m.v[m.idx[i + 1]].pos, m.v[m.idx[i + 2]].pos)) / 6.f;
    MESSAGE("volume: ", volume, " m3");
    CHECK(volume > .05f);   // um adulto tem ~0,07-0,1 m³ (com os tubos sobrepostos, um pouco mais)
    CHECK(volume < .20f);
}
