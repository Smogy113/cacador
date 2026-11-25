#include <doctest/doctest.h>

#include <cmath>
#include <initializer_list>

#include "core/corpo_perfis.h"

// Os anéis medidos na escultura (tools/medir_referencia.py) precisam ter cara de corpo humano.

TEST_CASE("perfis: aneis plausiveis em todas as partes") {
    for (Parte parte : {Parte::Tronco, Parte::Pescoco, Parte::Braco, Parte::Antebraco, Parte::Coxa, Parte::Canela}) {
        CAPTURE(int(parte));
        const ParteMedida& p = parteMedida(parte);
        REQUIRE(p.n >= 8);
        CHECK(p.aneis[0].t == doctest::Approx(0.f).epsilon(.001));
        CHECK(p.aneis[p.n - 1].t == doctest::Approx(1.f).epsilon(.001));
        for (int i = 0; i < p.n; ++i) {
            if (i) CHECK(p.aneis[i].t > p.aneis[i - 1].t);
            for (int k = 0; k < 64; ++k) {
                const float r = raioNoAnel(p.aneis[i], k * 2.f * 3.14159265f / 64.f);
                CHECK(r > .01f);  // o centro do anel não é o centro da seção: num lado o raio é curto
                CHECK(r < .30f);
            }
        }
    }
    CHECK(parteMedida(Parte::Tronco).comprimento > .45f);
    CHECK(parteMedida(Parte::Tronco).comprimento < .70f);
}

TEST_CASE("perfis: membros afinam do tronco para a ponta") {
    // Raio médio (a0) perto da raiz maior que perto da ponta.
    // (O braço fica de fora: na escultura, o bíceps deixa o braço tão grosso no cotovelo quanto no ombro.)
    for (Parte parte : {Parte::Antebraco, Parte::Coxa, Parte::Canela}) {
        CAPTURE(int(parte));
        const ParteMedida& p = parteMedida(parte);
        CHECK(p.aneis[1].a0 > p.aneis[p.n - 2].a0);
    }
}
