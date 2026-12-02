#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "core/sintese.h"

// Os sons do jogo são sintetizados ao abrir: estes testes conferem forma, duração e timbre.

using namespace sintese;

namespace {
float pico(const Amostras& a) {
    float p = 0;
    for (float v : a.dados) p = std::max(p, std::fabs(v));
    return p;
}
float segundos(const Amostras& a) { return float(a.dados.size()) / float(a.canais) / float(a.taxa); }
// Energia das amostras a partir de `desde` segundos.
float energiaDesde(const Amostras& a, float desde) {
    double e = 0;
    for (size_t i = size_t(desde * a.taxa) * a.canais; i < a.dados.size(); ++i) e += double(a.dados[i]) * a.dados[i];
    return float(e);
}
std::vector<std::pair<std::string, Amostras>> todos() {
    std::vector<std::pair<std::string, Amostras>> v;
    for (int k = 0; k < 4; ++k) v.push_back({"tiro " + std::to_string(k), tiro(7, Acustica(k))});
    for (int k = 0; k < 5; ++k) {
        v.push_back({"passo " + std::to_string(k), passo(7, Piso(k))});
        v.push_back({"casco " + std::to_string(k), casco(7, Piso(k))});
    }
    v.push_back({"recarga", recarga(7)});
    v.push_back({"rangido", portaRangido(7)});
    v.push_back({"batente", portaBatente(7)});
    v.push_back({"ave", ave(7)});
    v.push_back({"assobio", assobio(7)});
    v.push_back({"relincho", relincho(7)});
    v.push_back({"vento", ventoLaco()});
    v.push_back({"insetos", insetosLaco()});
    return v;
}
uint32_t le32(const std::vector<uint8_t>& b, size_t i) { return b[i] | b[i + 1] << 8 | b[i + 2] << 16 | uint32_t(b[i + 3]) << 24; }
uint16_t le16(const std::vector<uint8_t>& b, size_t i) { return uint16_t(b[i] | b[i + 1] << 8); }
}  // namespace

TEST_CASE("sintese: deterministica pela semente") {
    CHECK(tiro(3, Acustica::Externa).dados == tiro(3, Acustica::Externa).dados);
    CHECK(tiro(3, Acustica::Externa).dados != tiro(4, Acustica::Externa).dados);
    CHECK(passo(1, Piso::Capim).dados != passo(2, Piso::Capim).dados);
    CHECK(ave(1).dados != ave(2).dados);
}

TEST_CASE("sintese: sem NaN e pico <= 1") {
    for (const auto& [nome, a] : todos()) {
        CAPTURE(nome);
        REQUIRE(!a.dados.empty());
        bool finito = true;
        for (float v : a.dados) finito = finito && std::isfinite(v);
        CHECK(finito);
        CHECK(pico(a) <= 1.f);
        CHECK(pico(a) > 0.1f);  // não é silêncio
    }
}

TEST_CASE("sintese: duracoes") {
    for (int k = 0; k < 5; ++k) CHECK(segundos(passo(1, Piso(k))) < 0.3f);
    const float t = segundos(tiro(1, Acustica::Externa));
    CHECK(t >= 1.f);
    CHECK(t <= 2.f);
    const Amostras v = ventoLaco();
    CHECK(v.canais == 2);
    CHECK(std::fabs(segundos(v) - 8.f) <= 1.f / v.taxa);
    CHECK(insetosLaco().canais == 2);
}

TEST_CASE("sintese: ataque do tiro") {
    for (int k = 0; k < 4; ++k) {
        const Amostras a = tiro(1, Acustica(k));
        size_t onde = 0;
        for (size_t i = 0; i < a.dados.size(); ++i)
            if (std::fabs(a.dados[i]) > std::fabs(a.dados[onde])) onde = i;
        CAPTURE(k);
        // Longe ou atrás da parede o estalo chega filtrado e o pico é o estrondo grave, um pouco depois.
        const bool filtrado = Acustica(k) == Acustica::Distante || Acustica(k) == Acustica::Obstruida;
        CHECK(float(onde) / a.taxa < (filtrado ? 0.010f : 0.005f));
    }
}

TEST_CASE("sintese: interior tem cauda mais curta") {
    const Amostras ext = tiro(1, Acustica::Externa), in = tiro(1, Acustica::Interior);
    CHECK(energiaDesde(in, 0.4f) / energiaDesde(in, 0) < energiaDesde(ext, 0.4f) / energiaDesde(ext, 0));
}

TEST_CASE("sintese: abafado perde agudos") {
    CHECK(energiaAcima(tiro(1, Acustica::Obstruida), 2000) < 0.5f * energiaAcima(tiro(1, Acustica::Externa), 2000));
}

TEST_CASE("sintese: laco sem estalo") {
    for (const Amostras& a : {ventoLaco(), insetosLaco()}) {
        const size_t quadros = a.dados.size() / a.canais;
        for (int c = 0; c < a.canais; ++c) {
            // O salto da última amostra para a primeira não passa do maior salto dentro do próprio laço.
            float maior = 0;
            for (size_t i = 1; i < quadros; ++i)
                maior = std::max(maior, std::fabs(a.dados[i * a.canais + c] - a.dados[(i - 1) * a.canais + c]));
            const float primeira = a.dados[c], ultima = a.dados[(quadros - 1) * a.canais + c];
            CHECK(std::fabs(ultima - primeira) <= maior);
            CHECK(std::fabs(ultima - primeira) < 0.1f);
        }
    }
}

TEST_CASE("sintese: wav em memoria") {
    Amostras a;
    a.taxa = 22050;
    a.canais = 1;
    a.dados.assign(100, 0.25f);
    const std::vector<uint8_t> wav = paraWav(a);
    REQUIRE(wav.size() == 44 + 200);
    CHECK(std::memcmp(wav.data(), "RIFF", 4) == 0);
    CHECK(le32(wav, 4) == wav.size() - 8);
    CHECK(std::memcmp(wav.data() + 8, "WAVE", 4) == 0);
    CHECK(std::memcmp(wav.data() + 12, "fmt ", 4) == 0);
    CHECK(le16(wav, 20) == 1);  // PCM
    CHECK(le16(wav, 22) == 1);
    CHECK(le32(wav, 24) == 22050);
    CHECK(le16(wav, 34) == 16);
    CHECK(std::memcmp(wav.data() + 36, "data", 4) == 0);
    CHECK(le32(wav, 40) == 200);
    CHECK(int16_t(le16(wav, 44)) == int16_t(0.25f * 32767));
}

TEST_CASE("sintese: madeira mais grave que pedra") {
    CHECK(energiaAcima(passo(1, Piso::Madeira), 1500) < energiaAcima(passo(1, Piso::Pedra), 1500));
}

TEST_CASE("sintese: assobio humano de dois tons") {
    CHECK(assobio(1).dados == assobio(1).dados);
    CHECK(assobio(1).dados != assobio(2).dados);
    for (uint32_t s = 1; s <= 4; ++s) {
        const Amostras a = assobio(s);
        CAPTURE(s);
        CHECK(segundos(a) >= .6f);
        CHECK(segundos(a) <= 1.6f);
        // tom puro entre ~1,8 e 3 kHz: quase nada abaixo de 1,2 kHz nem acima de 4,5 kHz
        CHECK(energiaAcima(a, 1200) > .85f);
        CHECK(energiaAcima(a, 4500) < .1f);
    }
}

TEST_CASE("sintese: relincho curto e mais grave que o assobio") {
    CHECK(relincho(1).dados != relincho(2).dados);
    const Amostras r = relincho(1);
    CHECK(segundos(r) >= .5f);
    CHECK(segundos(r) <= 1.5f);
    CHECK(energiaAcima(r, 1400) < energiaAcima(assobio(1), 1400) * .7f);
}
