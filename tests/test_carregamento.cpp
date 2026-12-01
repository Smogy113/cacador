#include <doctest/doctest.h>

#include <set>
#include <string>
#include <vector>

#include "core/carregamento.h"

// A tela de carregamento mostra o andamento real: cada etapa do Jogo vale a fração do tempo que leva.

using carregamento::Etapa;

TEST_CASE("carregamento: comeca em 0 e termina em 1") {
    CHECK(carregamento::fracaoAntes(Etapa::Terreno) == 0.f);
    CHECK(carregamento::fracaoDepois(Etapa::Sons) == doctest::Approx(1.f));
}

TEST_CASE("carregamento: etapas encadeadas e crescentes") {
    for (int k = 0; k < int(Etapa::Total); ++k) {
        CAPTURE(k);
        const Etapa e = Etapa(k);
        CHECK(carregamento::fracaoAntes(e) < carregamento::fracaoDepois(e));
        if (k + 1 < int(Etapa::Total)) CHECK(carregamento::fracaoDepois(e) == carregamento::fracaoAntes(Etapa(k + 1)));
    }
}

TEST_CASE("carregamento: nomes e dicas") {
    for (int k = 0; k < int(Etapa::Total); ++k) CHECK(std::string(carregamento::nome(Etapa(k))).size() > 3);
    std::set<std::string> dicas;
    for (uint32_t s = 0; s <= 20; ++s) {
        const std::string d = carregamento::dica(s);
        CHECK(d.size() > 10);
        dicas.insert(d);
    }
    CHECK(dicas.size() >= 2);
}

TEST_CASE("carregamento: veu que esmaece da tela inicial para o menu") {
    CHECK(carregamento::veuDoMenu(0.f) == doctest::Approx(1.f));
    CHECK(carregamento::veuDoMenu(-1.f) == doctest::Approx(1.f));
    CHECK(carregamento::veuDoMenu(carregamento::ESMAECER_MENU) == doctest::Approx(0.f));
    CHECK(carregamento::veuDoMenu(5.f) == doctest::Approx(0.f));
    float antes = 2.f;
    for (float t = 0.f; t <= carregamento::ESMAECER_MENU; t += 0.01f) {
        const float v = carregamento::veuDoMenu(t);
        CHECK(v <= antes);
        antes = v;
    }
}

namespace {
std::vector<float> g_pulsos;
void anotar(float f) { g_pulsos.push_back(f); }
}  // namespace

TEST_CASE("carregamento: pulso dentro da etapa chega a quem escuta") {
    g_pulsos.clear();
    carregamento::pulso(0.5f);  // sem ouvinte: não faz nada
    carregamento::definirPulso(anotar);
    carregamento::pulso(0.25f);
    carregamento::pulso(2.f);  // limitado a 0..1
    carregamento::definirPulso(nullptr);
    carregamento::pulso(0.75f);
    REQUIRE(g_pulsos.size() == 2);
    CHECK(g_pulsos[0] == doctest::Approx(0.25f));
    CHECK(g_pulsos[1] == doctest::Approx(1.f));
}
