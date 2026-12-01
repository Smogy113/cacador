#include "game/tela_carregamento.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "game/paisagem.h"
#include "raylib.h"
#include "render/estilo.h"

namespace {
using estilo::Fonte;
constexpr Color LATAO{204, 158, 78, 255}, LATAO_ESC{132, 92, 42, 255}, LATAO_CLARO{246, 214, 150, 255};
constexpr Color ACO{58, 56, 60, 255}, ACO_CLARO{120, 118, 124, 255}, ACO_ESC{24, 23, 26, 255};

Vector2 polar(Vector2 c, float r, float ang) { return {c.x + r * std::cos(ang), c.y + r * std::sin(ang)}; }

// Tambor de seis câmaras visto de frente. `cargas` câmaras com cartucho; `giro` em radianos.
void tambor(Vector2 c, float R, int cargas, float giro) {
    DrawCircleV({c.x + R * .06f, c.y + R * .08f}, R * 1.04f, Fade(BLACK, .45f));  // sombra no fundo
    DrawCircleV(c, R, ACO_ESC);
    DrawCircleV(c, R * .97f, ACO);
    DrawCircleGradient(int(c.x - R * .25f), int(c.y - R * .3f), R * .9f, Fade(ACO_CLARO, .55f), Fade(ACO, 0.f));
    for (int i = 0; i < 6; ++i) {  // caneluras entre as câmaras: sulcos rasos cavados na borda
        const float a = giro + (i + .5f) * PI / 3.f;
        DrawLineEx(polar(c, R * .74f, a), polar(c, R * .9f, a), R * .13f, ACO_ESC);
        DrawCircleV(polar(c, R * .74f, a), R * .065f, ACO_ESC);
        DrawLineEx(polar(c, R * .76f, a - .05f), polar(c, R * .89f, a - .04f), R * .025f, Fade(ACO_CLARO, .35f));
    }
    DrawRing(c, R * .93f, R * .97f, 0, 360, 72, Fade(ACO_CLARO, .5f));
    for (int i = 0; i < 6; ++i) {
        const Vector2 p = polar(c, R * .58f, giro + i * PI / 3.f - PI / 2.f);
        const float r = R * .235f;
        DrawCircleV(p, r * 1.12f, ACO_ESC);
        if (i < cargas) {  // culote do cartucho: latão com aro, espoleta e brilho
            DrawCircleV(p, r, LATAO_ESC);
            DrawCircleV(p, r * .9f, LATAO);
            DrawCircleGradient(int(p.x - r * .3f), int(p.y - r * .35f), r * .7f, Fade(LATAO_CLARO, .9f), Fade(LATAO, 0.f));
            DrawCircleV(p, r * .32f, Color{180, 120, 70, 255});
            DrawCircleV(p, r * .22f, Color{214, 170, 120, 255});
            DrawRing(p, r * .86f, r * .92f, 200, 290, 12, Fade(LATAO_CLARO, .8f));
        } else {  // câmara vazia: o fundo escuro do cano com um reflexo fino
            DrawCircleV(p, r, Color{10, 9, 10, 255});
            DrawRing(p, r * .78f, r * .86f, 190, 260, 12, Fade(ACO_CLARO, .35f));
        }
    }
    DrawCircleV(c, R * .15f, ACO_ESC);  // eixo
    DrawCircleV(c, R * .1f, ACO);
    DrawCircleV({c.x - R * .03f, c.y - R * .03f}, R * .04f, Fade(ACO_CLARO, .7f));
}

// Pavio com leve barriga: queimado (cinza) até `fracao`, corda trançada depois, faísca na ponta.
void pavio(float x0, float x1, float y, float s, float fracao, double t) {
    const int n = 64;
    auto ponto = [&](float u) { return Vector2{x0 + (x1 - x0) * u, y + std::sin(PI * u) * 10.f * s}; };
    for (int i = 0; i < n; ++i) {
        const float u0 = float(i) / n, u1 = float(i + 1) / n;
        const Vector2 a = ponto(u0), b = ponto(u1);
        if (u1 <= fracao) {
            DrawLineEx(a, b, 3.f * s, Fade(Color{86, 78, 72, 255}, .85f));  // cinza do que já queimou
        } else {
            DrawLineEx(a, b, 8.f * s, Color{52, 36, 22, 255});
            DrawLineEx({a.x, a.y - 1.5f * s}, {b.x, b.y - 1.5f * s}, 3.5f * s, Color{186, 142, 88, 255});
            if (i % 2 == 0) DrawLineEx({a.x, a.y + 3.f * s}, {a.x + 4.f * s, a.y - 3.f * s}, 1.6f * s, Color{96, 66, 40, 255});  // trança
        }
    }
    if (fracao >= 1.f) return;
    const Vector2 f = ponto(fracao);
    const float pulso = .85f + .15f * std::sin(float(t) * 31.f);
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleGradient(int(f.x), int(f.y), 46.f * s * pulso, Fade(Color{255, 140, 40, 255}, .35f), Fade(BLACK, 0.f));
    DrawCircleGradient(int(f.x), int(f.y), 14.f * s, Fade(Color{255, 230, 150, 255}, .95f), Fade(Color{255, 120, 30, 255}, 0.f));
    for (int k = 0; k < 9; ++k) {  // fagulhas
        const float a = float(k) * 2.4f + float(t) * 7.f, d = std::fmod(float(t) * 60.f + k * 13.f, 30.f) * s;
        DrawCircleV({f.x + std::cos(a) * d, f.y - std::fabs(std::sin(a)) * d}, 1.6f * s * (1.f - d / (30.f * s)),
                    Color{255, 200, 110, 230});
    }
    EndBlendMode();
}
}  // namespace

void TelaCarregamento::abrir(bool comFundo) {
    semente_ = uint32_t(GetTime() * 1000.0) ^ 0x5eedu;
    comFundo_ = comFundo;
    etapa_ = 0;
    vista_ = giro_ = velGiro_ = 0;
    ultimo_ = -1;
}

void TelaCarregamento::etapa(carregamento::Etapa e) {
    etapa_ = int(e);
    avancar(carregamento::fracaoAntes(e), true);
}

void TelaCarregamento::pulso(float dentro) {
    const auto e = carregamento::Etapa(etapa_);
    const float a = carregamento::fracaoAntes(e), b = carregamento::fracaoDepois(e);
    avancar(a + (b - a) * dentro, false);
}

void TelaCarregamento::avancar(float alvo, bool forcar) {
    const double agora = GetTime();
    if (!forcar && ultimo_ >= 0 && agora - ultimo_ < 1.0 / 30.0) return;
    const float dt = ultimo_ < 0 ? 0.f : float(std::min(agora - ultimo_, 0.1));
    ultimo_ = agora;
    // A fração mostrada alcança a real em ~0,15 s; o tambor é uma mola subamortecida (o tranco).
    vista_ += (std::max(vista_, alvo) - vista_) * (1.f - std::exp(-dt * 14.f));
    if (dt == 0.f) vista_ = alvo;
    const int cargas = std::min(6, int(vista_ * 6.f + .02f));
    const float alvoGiro = cargas * PI / 3.f;
    for (int k = 0; k < 4; ++k) {  // subpassos: a mola fica estável mesmo com quadros lentos
        const float h = dt / 4.f;
        velGiro_ += ((alvoGiro - giro_) * 260.f - velGiro_ * 17.f) * h;
        giro_ += velGiro_ * h;
    }
    BeginDrawing();
    desenhar(vista_, carregamento::nome(carregamento::Etapa(etapa_)), giro_, cargas);
    EndDrawing();
}

void TelaCarregamento::quadro(float fracao, const char* legenda) {
    const int cargas = std::min(6, int(std::clamp(fracao, 0.f, 1.f) * 6.f + .02f));
    BeginDrawing();
    desenhar(fracao, legenda, cargas * PI / 3.f, cargas);
    EndDrawing();
}

void TelaCarregamento::desenhar(float fracao, const char* legenda, float giro, int cargas) const {
    const int w = GetScreenWidth(), h = GetScreenHeight();
    const float s = std::min(w / 1280.f, h / 720.f);
    fracao = std::clamp(fracao, 0.f, 1.f);
    ClearBackground({16, 12, 14, 255});
    const Texture2D fundo = comFundo_ ? paisagem(w, h) : Texture2D{};
    if (fundo.id)  // a mesma paisagem do menu, já no fim do crepúsculo
        DrawTexturePro(fundo, {0, 0, float(fundo.width), -float(fundo.height)}, {0, 0, float(w), float(h)}, {0, 0}, 0,
                       {112, 92, 96, 255});
    DrawRectangle(0, 0, w, h, {22, 16, 30, 70});
    const Color escuro{10, 7, 9, 225}, nada{10, 7, 9, 0};
    DrawRectangleGradientV(0, 0, w, int(h * .3f), escuro, nada);
    DrawRectangleGradientV(0, int(h * .6f), w, int(h * .4f) + 1, nada, escuro);
    DrawRectangleGradientH(0, 0, int(w * .2f), h, Fade(BLACK, .5f), Fade(BLACK, 0.f));
    DrawRectangleGradientH(int(w * .8f), 0, int(w * .2f) + 1, h, Fade(BLACK, 0.f), Fade(BLACK, .5f));

    const float cx = w * .5f;
    estilo::texto(Fonte::Titulo, "Caçador", cx, h * .09f, 86.f * s, estilo::OURO, estilo::CENTRO);
    estilo::linha(cx, h * .09f + 104.f * s, 380.f * s, estilo::OURO);

    // Uma câmara por sexto do caminho; o tambor gira 60° a cada cartucho, como ao carregar de verdade.
    tambor({cx, h * .49f}, 96.f * s, cargas, giro);

    const float y = h * .72f;
    pavio(cx - 260.f * s, cx + 260.f * s, y, s, fracao, GetTime());
    estilo::texto(Fonte::Forte, legenda, cx, y + 30.f * s, 30.f * s, estilo::MARFIM, estilo::CENTRO);
    char pct[16];
    std::snprintf(pct, sizeof pct, "%d%%", int(std::round(fracao * 100.f)));
    estilo::texto(Fonte::Texto, pct, cx, y + 66.f * s, 20.f * s, estilo::MARFIM_ESC, estilo::CENTRO);

    estilo::faixa(cx, h - 62.f * s, 900.f * s, 40.f * s, .55f);
    estilo::texto(Fonte::Texto, std::string("Dica: ") + carregamento::dica(semente_), cx, h - 56.f * s, 22.f * s, estilo::MARFIM_ESC,
                  estilo::CENTRO);
    for (int i = 0; i < 500; ++i) {  // grão de filme
        const int x = GetRandomValue(0, w), yy = GetRandomValue(0, h);
        DrawRectangle(x, yy, 2, 2, i % 2 ? Color{255, 240, 210, 10} : Color{0, 0, 0, 16});
    }
}
