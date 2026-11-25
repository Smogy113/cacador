#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include "core/anim.h"
#include "core/body.h"
#include "core/corpo_procedural.h"

TEST_CASE("base humana compacta: anatomia completa dentro do orçamento") {
    Visual v;
    v.corpoBase=true;
    v.semCabelo=true;
    MalhaPele m=corpoHumano({1.8f,1.f,1.f,1.f},v);
    CHECK(m.triangulos() >= 20000);  // corpo procedural + cabeça, mãos e pés do hm08 (core/corpo_procedural)
    CHECK(m.triangulos() <= 27000);
    CHECK(m.v.size() < 15000);
    CHECK(m.v.size() < 65535);

    float minimo=10.f,maximo=-10.f;
    for (const VertPele& p:m.v) {
        minimo=std::min(minimo,p.pos.y);
        maximo=std::max(maximo,p.pos.y);
        CHECK(p.osso[0] < N_OSSOS_HUMANO);
        CHECK(p.osso[1] < N_OSSOS_HUMANO);
        CHECK(p.peso >= 0.f);
        CHECK(p.peso <= 1.f);
    }
    CHECK(minimo == doctest::Approx(0.f).epsilon(.002));
    CHECK(maximo == doctest::Approx(1.8f).epsilon(.002));
}

TEST_CASE("base humana: os penteados acrescentam uma camada presa a cabeca") {
    // Orçamento de triângulos de cada penteado. Os trechos rentes à orelha, ao pescoço e aos ombros
    // são subdivididos para nenhuma aresta cortar a pele (ConstrutorCabelo::respeitarCorpo).
    const std::pair<Penteado, size_t> orcamentos[] = {{Penteado::Ondulado, 9000}, {Penteado::Longo, 11500}};
    Visual visual;
    const MalhaPele base = corpoHumanoBase({}, visual);
    for (const auto& [qual, orcamento] : orcamentos) {
        CAPTURE(std::string(nomePenteado(qual)));
        visual.penteado = qual;
        const MalhaPele penteado = corpoHumanoBase({}, visual);
        REQUIRE(penteado.v.size() > base.v.size());
        CHECK(penteado.triangulos() > base.triangulos());
        CHECK(penteado.triangulos() - base.triangulos() <= orcamento);
        CHECK(penteado.v.size() < 65535);
        CHECK(std::equal(base.idx.begin(), base.idx.end(), penteado.idx.begin()));
        for (size_t i = base.v.size(); i < penteado.v.size(); ++i) {
            const auto& v = penteado.v[i];
            CHECK(v.osso[0] == CABECA);
            CHECK(v.osso[1] == CABECA);
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
        }
    }
}

TEST_CASE("base humana: o cabelo longo chega aos ombros e cai por tras deles") {
    Visual visual;
    visual.penteado = Penteado::Longo;
    const MalhaPele m = corpoHumanoBase({}, visual);
    float pontaMaisBaixa = 2.f, pontaMaisNaFrente = -1.f;
    for (const auto& v : m.v) {
        if (v.guiaCabelo[0] == SEM_GUIA_CABELO || v.tv < 1.f) continue;
        pontaMaisBaixa = std::min(pontaMaisBaixa, v.pos.y);
        if (std::abs(v.pos.x) > .09f) pontaMaisNaFrente = std::max(pontaMaisNaFrente, v.pos.z);  // pontas laterais
    }
    CHECK(pontaMaisBaixa < 1.46f);       // altura dos ombros (o ondulado para no queixo, ~1,60 m)
    CHECK(pontaMaisNaFrente < .07f);     // nenhuma ponta lateral pendurada na frente do peito
}

TEST_CASE("base humana: A-pose no estúdio e braços baixos na animação") {
    Esqueleto comum=esqueletoHumano({});
    Esqueleto base=esqueletoHumanoBase({});
    CHECK_FALSE(comum.poseA);
    CHECK(base.poseA);

    std::vector<Mat4> matrizes;
    calcularMatrizes(base,poseRepouso(base),matrizes);
    Vec3f aberto=matrizes[MAO_E].ponto(base.ossos[MAO_E].fim);
    CHECK(aberto.x > .55f);

    calcularMatrizes(base,poseParado(base,0.f),matrizes);
    Vec3f baixo=matrizes[MAO_E].ponto(base.ossos[MAO_E].fim);
    CHECK(std::abs(baixo.x) < .32f);
    CHECK(baixo.y < 1.20f);
}

TEST_CASE("base humana: topo do deltoide acompanha o braco ao baixar") {
    const Proporcoes proporcoes{1.82f, 1.07f, 1.f, 1.10f};
    MalhaPele malha = corpoHumanoBase(proporcoes, {});
    Esqueleto esqueleto = esqueletoHumanoBase(proporcoes);
    std::vector<Mat4> matrizes;
    calcularMatrizes(esqueleto, poseParado(esqueleto, 0.f), matrizes);

    for (float lado : {-1.f, 1.f}) {
        float queda = 0.f;
        int vertices = 0;
        static const MalhaPele cru = corpoProceduralCru(partesMantidasDaBase());  // mesmos índices, espaço cru
        for (size_t i = 0; i < cru.v.size(); ++i) {
            // Seleciona o topo do ombro na malha crua, antes dos ajustes de proporcao.
            float x = lado * cru.v[i].pos.x;
            float y = cru.v[i].pos.y;
            if (x < .214f || x > .26f || y < 1.455f) continue;
            const VertPele& v = malha.v[i];
            Vec3f animado = matrizes[v.osso[0]].ponto(v.pos) * v.peso
                          + matrizes[v.osso[1]].ponto(v.pos) * (1.f - v.peso);
            queda += matrizes[PEITO].ponto(v.pos).y - animado.y;
            ++vertices;
        }
        REQUIRE(vertices > 0);
        CHECK(queda / vertices > .015f);
    }
}

TEST_CASE("base humana: ombros nao esticam nas poses de jogo") {
    Visual visual;
    visual.corpoBase = true;
    for (const Proporcoes& proporcoes : {Proporcoes{}, Proporcoes{1.82f, 1.07f, 1.f, 1.10f}}) {
        MalhaPele malha = corpoHumanoBase(proporcoes, visual);
        Esqueleto esqueleto = esqueletoHumanoBase(proporcoes);
        for (const Pose& pose : {poseParado(esqueleto, 0.f), poseAndar(esqueleto, 1.3f, 1.6f), poseMirar(esqueleto, 0.f, 0.f)}) {
            std::vector<Mat4> matrizes;
            calcularMatrizes(esqueleto, pose, matrizes);
            float maiorAlongamento = 0.f;
            for (size_t i = 0; i < malha.idx.size(); i += 3) {
                for (int lado = 0; lado < 3; ++lado) {
                    const VertPele& a = malha.v[malha.idx[i + lado]];
                    const VertPele& b = malha.v[malha.idx[i + (lado + 1) % 3]];
                    Vec3f meio = (a.pos + b.pos) * 0.5f;
                    float escala = proporcoes.altura / 1.8f;
                    if (std::abs(meio.x) > .35f * escala || meio.y < 1.18f * escala || meio.y > 1.52f * escala) continue;
                    auto deformar = [&](const VertPele& v) {
                        return matrizes[v.osso[0]].ponto(v.pos) * v.peso + matrizes[v.osso[1]].ponto(v.pos) * (1.f - v.peso);
                    };
                    maiorAlongamento = std::max(maiorAlongamento, len(deformar(a) - deformar(b)) - len(a.pos - b.pos));
                }
            }
            // 9 cm: o tronco procedural tem triângulos maiores cruzando a passagem do peso do peito para o braço.
            CHECK(maiorAlongamento < .09f * (proporcoes.altura / 1.8f));
        }
    }
}

TEST_CASE("base humana: transicao das pernas permanece continua ao andar") {
    Visual visual;
    visual.corpoBase = true;
    MalhaPele malha = corpoHumanoBase({}, visual);
    Esqueleto esqueleto = esqueletoHumanoBase({});
    std::vector<Mat4> matrizes;
    calcularMatrizes(esqueleto, poseAndar(esqueleto, 1.3f, 1.6f), matrizes);
    float maiorAlongamento = 0.f;
    for (size_t i = 0; i < malha.idx.size(); i += 3) {
        for (int lado = 0; lado < 3; ++lado) {
            const VertPele& a = malha.v[malha.idx[i + lado]];
            const VertPele& b = malha.v[malha.idx[i + (lado + 1) % 3]];
            Vec3f meio = (a.pos + b.pos) * 0.5f;
            if (std::abs(meio.x) > .08f || meio.y < .70f || meio.y > 1.02f) continue;
            auto deformar = [&](const VertPele& v) {
                return matrizes[v.osso[0]].ponto(v.pos) * v.peso + matrizes[v.osso[1]].ponto(v.pos) * (1.f - v.peso);
            };
            maiorAlongamento = std::max(maiorAlongamento, len(deformar(a) - deformar(b)) - len(a.pos - b.pos));
        }
    }
    CHECK(maiorAlongamento < .045f);
}

TEST_CASE("base humana: escala acompanha a altura") {
    Visual visual;
    visual.corpoBase = true;
    for (float altura : {1.6f, 2.0f}) {
        const MalhaPele m = corpoHumanoBase({altura, 1.f, 1.f, 1.f}, visual);
        float minimo = 10.f, maximo = -10.f;
        for (const VertPele& v : m.v) minimo = std::min(minimo, v.pos.y), maximo = std::max(maximo, v.pos.y);
        CHECK(minimo == doctest::Approx(0.f).epsilon(.002));
        CHECK(maximo == doctest::Approx(altura).epsilon(.002));
    }
}

TEST_CASE("base humana: proporcoes nao alteram os pesos do rig") {
    Visual visual;
    visual.corpoBase = true;
    MalhaPele normal = corpoHumanoBase({}, visual);
    MalhaPele larga = corpoHumanoBase({1.82f, 1.12f, 1.08f, 1.15f}, visual);
    REQUIRE(normal.v.size() == larga.v.size());
    for (size_t i = 0; i < normal.v.size(); ++i) {
        CHECK(normal.v[i].osso[0] == larga.v[i].osso[0]);
        CHECK(normal.v[i].osso[1] == larga.v[i].osso[1]);
        CHECK(normal.v[i].peso == doctest::Approx(larga.v[i].peso));
    }
}

TEST_CASE("base humana: punhos preservam a geometria nas poses") {
    Visual visual;
    visual.corpoBase = true;
    MalhaPele malha = corpoHumanoBase({}, visual);
    Esqueleto esqueleto = esqueletoHumanoBase({});
    for (const Pose& pose : {poseRepouso(esqueleto), poseParado(esqueleto, 0.f),
                             poseAndar(esqueleto, 1.3f, 1.6f), poseMirar(esqueleto, 0.f, 0.f)}) {
        std::vector<Mat4> matrizes;
        calcularMatrizes(esqueleto, pose, matrizes);
        float maiorAlongamento = 0.f;
        float maiorRazao = 0.f;
        // Mesmos índices da malha montada, antes das deformações (o espaço cru, em A-pose).
        static const MalhaPele cru = corpoProceduralCru(partesMantidasDaBase());
        for (size_t i = 0; i < cru.idx.size(); i += 3) {
            for (int lado = 0; lado < 3; ++lado) {
                uint16_t ia = cru.idx[i + lado], ib = cru.idx[i + (lado + 1) % 3];
                Vec3f a = cru.v[ia].pos, b = cru.v[ib].pos, meio = (a + b) * .5f;
                if (std::abs(meio.x) < .38f || meio.y < .90f || meio.y > 1.22f) continue;
                auto deformar = [&](const VertPele& v) {
                    return matrizes[v.osso[0]].ponto(v.pos) * v.peso + matrizes[v.osso[1]].ponto(v.pos) * (1.f - v.peso);
                };
                float comprimentoOriginal = len(a - b);
                float comprimentoFinal = len(deformar(malha.v[ia]) - deformar(malha.v[ib]));
                maiorAlongamento = std::max(maiorAlongamento, comprimentoFinal - comprimentoOriginal);
                if (comprimentoOriginal > .003f) maiorRazao = std::max(maiorRazao, comprimentoFinal / comprimentoOriginal);
            }
        }
        INFO("alongamento=", maiorAlongamento, ", razao=", maiorRazao);
        CHECK(maiorAlongamento < .025f);
        CHECK(maiorRazao < 3.f);
    }
}

TEST_CASE("base humana: maos acompanham o antebraco") {
    Visual visual;
    visual.corpoBase = true;
    MalhaPele malha = corpoHumanoBase({}, visual);
    float soma = 0.f;
    int n = 0;
    for (const VertPele& v : malha.v) {
        if (v.pos.x > .57f && v.osso[0] == MAO_E) {
            soma += v.pos.z;
            ++n;
        }
    }
    REQUIRE(n > 100);
    CHECK(soma / n < .08f);
}
