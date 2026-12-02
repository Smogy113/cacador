#include <doctest/doctest.h>
#include <cmath>
#include <memory>
#include "core/chamado_cavalo.h"
#include "core/places.h"
#include "core/rota.h"
#include "core/terrain.h"

namespace {
const Terreno& plano() {
    static std::unique_ptr<Terreno> t;
    if (!t) t = std::make_unique<Terreno>(lerMapa("lugar cidade A 0 0 0 300\n"), 1);
    return *t;
}
Cavalo cavaloEm(float x, float z, float yaw = 0) {
    Cavalo c;
    c.corpo.pos = {x, plano().altura(x, z), z};
    c.corpo.yaw = yaw;
    return c;
}
float dxz(Vec3f a, Vec3f b) { return std::hypot(a.x - b.x, a.z - b.z); }
float erroDeFrente(const Cavalo& c, Vec3f alvo) {
    float desejado = std::atan2(alvo.x - c.corpo.pos.x, alvo.z - c.corpo.pos.z);
    return std::fabs(std::remainder(desejado - c.corpo.yaw, 6.2831853f));
}
}  // namespace

TEST_CASE("chamado: atende o último cavalo montado, mesmo com outro mais perto") {
    std::vector<Cavalo> cs{cavaloEm(10, 0), cavaloEm(120, 0)};
    CHECK(chamado::escolherCavalo(cs, 1, {0, 0, 0}) == 1);
}
TEST_CASE("chamado: sem último montado, atende o mais perto dentro do raio") {
    std::vector<Cavalo> cs{cavaloEm(90, 0), cavaloEm(0, 40), cavaloEm(-60, 0)};
    CHECK(chamado::escolherCavalo(cs, -1, {0, 0, 0}) == 1);
    std::vector<Cavalo> longe{cavaloEm(chamado::RAIO_PROXIMO + 5, 0)};
    CHECK(chamado::escolherCavalo(longe, -1, {0, 0, 0}) == -1);
}
TEST_CASE("chamado: último montado longe demais cede ao mais perto; montado não atende") {
    std::vector<Cavalo> cs{cavaloEm(chamado::RAIO_ULTIMO + 10, 0), cavaloEm(30, 0)};
    CHECK(chamado::escolherCavalo(cs, 0, {0, 0, 0}) == 1);
    cs[1].montado = true;
    CHECK(chamado::escolherCavalo(cs, 0, {0, 0, 0}) == -1);
}

TEST_CASE("chamado: o cavalo vem, para ao alcance de montar e fica de frente") {
    const Vec3f jogador{-200, plano().altura(-200, 0), 0};
    Cavalo c = cavaloEm(-200 + 80, 30, 0.5f);  // longe e de costas
    ChamadoCavalo ch;
    ch.iniciar(0, c, jogador, nullptr);
    REQUIRE(ch.ativo());
    CHECK(c.guiado);
    bool galopou = false, passoNaChegada = true;
    float menor = 1e9f;
    for (int i = 0; i < 60 * 40 && ch.ativo(); ++i) {
        Entrada e = ch.pilotar(c, jogador, 1 / 60.f);
        moverCavalo(c, e, 1 / 60.f, plano(), MundoColisao{});
        float d = dxz(c.corpo.pos, jogador);
        menor = std::min(menor, d);
        galopou = galopou || c.andadura == Andadura::Galope;
        if (d < 4.f && c.andadura > Andadura::Passo) passoNaChegada = false;
    }
    CHECK(ch.estado() == EstadoChamado::Chegou);
    CHECK(galopou);
    CHECK(passoNaChegada);
    CHECK(menor > 1.4f);  // não passa do ponto nem atropela o jogador
    float d = dxz(c.corpo.pos, jogador);
    CHECK(d < DIST_MONTAR);
    CHECK(c.corpo.vel < .05f);
    CHECK(erroDeFrente(c, jogador) < .3f);
    CHECK_FALSE(c.guiado);
}
TEST_CASE("chamado: perto vem a passo, sem galopar") {
    const Vec3f jogador{-200, plano().altura(-200, 0), 0};
    Cavalo c = cavaloEm(-200, 7, 3.1416f);  // 7 m à frente, já de frente
    ChamadoCavalo ch;
    ch.iniciar(0, c, jogador, nullptr);
    bool rapido = false;
    for (int i = 0; i < 60 * 15 && ch.ativo(); ++i) {
        moverCavalo(c, ch.pilotar(c, jogador, 1 / 60.f), 1 / 60.f, plano(), MundoColisao{});
        rapido = rapido || c.andadura >= Andadura::Trote;
    }
    CHECK(ch.estado() == EstadoChamado::Chegou);
    CHECK_FALSE(rapido);
}
TEST_CASE("chamado: desiste se ficar preso") {
    const Vec3f jogador{-200, 0, 0};
    Cavalo c = cavaloEm(-100, 0);
    ChamadoCavalo ch;
    ch.iniciar(0, c, jogador, nullptr);
    // o cavalo não sai do lugar (preso entre pedras)
    for (int i = 0; i < 60 * 2; ++i) ch.pilotar(c, jogador, 1 / 60.f);
    CHECK(ch.ativo());
    for (int i = 0; i < 60 * 2; ++i) ch.pilotar(c, jogador, 1 / 60.f);
    CHECK(ch.estado() == EstadoChamado::Desistiu);
    CHECK_FALSE(c.guiado);
    CHECK(c.velDesejada == 0.f);
}
TEST_CASE("chamado: cancelar solta o cavalo") {
    Cavalo c = cavaloEm(-150, 0);
    ChamadoCavalo ch;
    ch.iniciar(0, c, {-200, 0, 0}, nullptr);
    ch.cancelar(c);
    CHECK_FALSE(ch.ativo());
    CHECK(ch.cavalo() == -1);
    CHECK_FALSE(c.guiado);
}
TEST_CASE("chamado: de longe, com navegador, segue a rota pela ponte") {
    static Mapa mapa = carregarMapa(DATA_DIR "/lugares.txt");
    static Terreno ter(mapa, 1337);
    static Navegador nav(ter, &mapa);
    const Lugar* a = mapa.achar("Pedrabranca");
    const Lugar* b = mapa.achar("Acampamento_Garra_Rubra");
    REQUIRE(a);
    REQUIRE(b);
    Cavalo c;
    c.corpo.pos = {b->x, ter.altura(b->x, b->z), b->z};
    ChamadoCavalo ch;
    ch.iniciar(0, c, {a->x, 0, a->z}, &nav);
    REQUIRE(ch.rota().size() >= 2);
    CHECK(dxz(ch.rota().front(), c.corpo.pos) < 12.f);
    // a primeira entrada aponta para o próximo ponto da rota, não reto para o jogador
    Vec3f alvo = ch.rota().back();
    for (const Vec3f& p : ch.rota())
        if (dxz(p, c.corpo.pos) > 6.f) { alvo = p; break; }
    REQUIRE(dxz(alvo, {a->x, 0, a->z}) > chamado::DIST_DIRETO);
    c.corpo.yaw = std::atan2(alvo.x - c.corpo.pos.x, alvo.z - c.corpo.pos.z);
    Entrada e = ch.pilotar(c, {a->x, 0, a->z}, 1 / 60.f);
    CHECK(std::fabs(e.lado) < .2f);
}
