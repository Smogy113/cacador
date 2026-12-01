#include <doctest/doctest.h>

#include <set>
#include <string>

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
