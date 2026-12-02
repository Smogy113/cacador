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

TEST_CASE("chamado: o cavalo vem e para ao lado do jogador, virado como ele") {
    struct Caso { float x, z, yaw, yawJogador; };
    // de longe e de costas; da frente; dos dois lados; com o jogador virado
    const Caso casos[] = {{80, 30, .5f, 0}, {0, 40, 0, 0}, {-60, -5, 2.f, 0}, {50, -70, 0, 2.2f}, {0, -7, 0, 0}};
    for (const Caso& k : casos) {
        CAPTURE(k.x);
        CAPTURE(k.z);
        Corpo jogador{{-200, plano().altura(-200, 0), 0}, k.yawJogador, 0};
        Cavalo c = cavaloEm(-200 + k.x, k.z, k.yaw);
        ChamadoCavalo ch;
        ch.iniciar(0, c, jogador, nullptr);
        REQUIRE(ch.ativo());
        CHECK(c.guiado);
        bool galopou = false, passoNaChegada = true;
        float menor = 1e9f;
        for (int i = 0; i < 60 * 40 && ch.ativo(); ++i) {
            Entrada e = ch.pilotar(c, jogador, 1 / 60.f);
            moverCavalo(c, e, 1 / 60.f, plano(), MundoColisao{});
            float d = dxz(c.corpo.pos, jogador.pos);
            menor = std::min(menor, d);
            galopou = galopou || c.andadura == Andadura::Galope;
            if (d < 4.f && c.andadura > Andadura::Passo) passoNaChegada = false;
        }
        CHECK(ch.estado() == EstadoChamado::Chegou);
        if (std::hypot(k.x, k.z) > 40.f) CHECK(galopou);
        CHECK(passoNaChegada);
        CHECK(menor > 1.2f);  // não atropela o jogador
        CHECK(dxz(c.corpo.pos, jogador.pos) < DIST_MONTAR);
        CHECK(c.corpo.vel < .05f);
        // ao lado: quase nada à frente ou atrás, ~1,7 m de lado
        Vec3f rel = c.corpo.pos - jogador.pos, f = frenteDe(jogador.yaw);
        Vec3f direita{-f.z, 0, f.x};
        CHECK(std::fabs(rel.x * f.x + rel.z * f.z) < .8f);
        CHECK(std::fabs(rel.x * direita.x + rel.z * direita.z) > 1.2f);
        CHECK(std::fabs(std::remainder(c.corpo.yaw - jogador.yaw, 6.2831853f)) < .3f);
        CHECK_FALSE(c.guiado);
    }
}
TEST_CASE("chamado: fica do lado em que já estava") {
    Corpo jogador{{-200, plano().altura(-200, 0), 0}, 0, 0};
    Vec3f f = frenteDe(0);
    Vec3f direita{-f.z, 0, f.x};
    for (float lado : {-1.f, 1.f}) {
        Cavalo c = cavaloEm(-200 + direita.x * 30 * lado, direita.z * 30 * lado);
        ChamadoCavalo ch;
        ch.iniciar(0, c, jogador, nullptr);
        for (int i = 0; i < 60 * 30 && ch.ativo(); ++i) moverCavalo(c, ch.pilotar(c, jogador, 1 / 60.f), 1 / 60.f, plano(), MundoColisao{});
        Vec3f rel = c.corpo.pos - jogador.pos;
        CHECK((rel.x * direita.x + rel.z * direita.z) * lado > 1.2f);
    }
}
TEST_CASE("chamado: perto vem a passo, sem galopar") {
    const Corpo jogador{{-200, plano().altura(-200, 0), 0}, 0, 0};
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
    const Corpo jogador{{-200, 0, 0}, 0, 0};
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
    ch.iniciar(0, c, Corpo{{-200, 0, 0}, 0, 0}, nullptr);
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
    ch.iniciar(0, c, Corpo{{a->x, 0, a->z}, 0, 0}, &nav);
    REQUIRE(ch.rota().size() >= 2);
    CHECK(dxz(ch.rota().front(), c.corpo.pos) < 12.f);
    // a primeira entrada aponta para o próximo ponto da rota, não reto para o jogador
    Vec3f alvo = ch.rota().back();
    for (const Vec3f& p : ch.rota())
        if (dxz(p, c.corpo.pos) > 6.f) { alvo = p; break; }
    REQUIRE(dxz(alvo, {a->x, 0, a->z}) > chamado::DIST_DIRETO);
    c.corpo.yaw = std::atan2(alvo.x - c.corpo.pos.x, alvo.z - c.corpo.pos.z);
    Entrada e = ch.pilotar(c, Corpo{{a->x, 0, a->z}, 0, 0}, 1 / 60.f);
    CHECK(std::fabs(e.lado) < .2f);
}
