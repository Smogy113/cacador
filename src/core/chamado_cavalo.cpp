#include "core/chamado_cavalo.h"
#include <algorithm>
#include <cmath>
#include "core/rota.h"

namespace {
float dxz(Vec3f a, Vec3f b) { return std::hypot(a.x - b.x, a.z - b.z); }
// Quanto falta girar (radianos, -pi..pi) para o cavalo olhar para `alvo`.
float erroRumo(const Corpo& k, Vec3f alvo) {
    float desejado = std::atan2(alvo.x - k.pos.x, alvo.z - k.pos.z);
    return std::remainder(desejado - k.yaw, 6.2831853f);
}
// lado > 0 diminui o yaw (vira à direita): o sinal é o oposto do erro.
float ladoPara(float erro) { return std::clamp(-erro * 2.f, -1.f, 1.f); }
constexpr float PASSOU_PONTO = 5.f;  // perto assim de um ponto da rota, mira o seguinte
constexpr float DE_FRENTE = .2f;
}  // namespace

int chamado::escolherCavalo(const std::vector<Cavalo>& cavalos, int ultimoMontado, Vec3f jogador) {
    const int n = int(cavalos.size());
    if (ultimoMontado >= 0 && ultimoMontado < n && !cavalos[ultimoMontado].montado &&
        dxz(cavalos[ultimoMontado].corpo.pos, jogador) <= RAIO_ULTIMO)
        return ultimoMontado;
    int melhor = -1;
    float menor = RAIO_PROXIMO;
    for (int i = 0; i < n; ++i) {
        if (cavalos[i].montado) continue;
        float d = dxz(cavalos[i].corpo.pos, jogador);
        if (d <= menor) { menor = d; melhor = i; }
    }
    return melhor;
}

void ChamadoCavalo::planejar(Vec3f de, Vec3f jogador) {
    rota_.clear();
    proximo_ = 0;
    destino_ = jogador;
    if (nav_ && dxz(de, jogador) > chamado::DIST_DIRETO) rota_ = nav_->rota(de, jogador);
}

void ChamadoCavalo::iniciar(int cavalo, Cavalo& c, Vec3f jogador, const Navegador* nav) {
    estado_ = EstadoChamado::Vindo;
    cavalo_ = cavalo;
    nav_ = nav;
    ancora_ = c.corpo.pos;
    preso_ = 0;
    planejar(c.corpo.pos, jogador);
    c.guiado = true;
    c.velDesejada = 0;
}

void ChamadoCavalo::encerrar(Cavalo& c, EstadoChamado fim) {
    estado_ = fim;
    c.guiado = false;
    c.velDesejada = 0;
    rota_.clear();
}

void ChamadoCavalo::cancelar(Cavalo& c) {
    if (estado_ == EstadoChamado::Vindo) encerrar(c, EstadoChamado::Inativo);
    estado_ = EstadoChamado::Inativo;
}

Entrada ChamadoCavalo::pilotar(Cavalo& c, Vec3f jogador, float dt) {
    Entrada e;
    if (!ativo()) return e;
    const Corpo& k = c.corpo;
    const float d = dxz(k.pos, jogador);

    // Chegou: freia e gira no lugar até ficar de frente para o jogador.
    if (d <= chamado::PARAR) {
        c.velDesejada = 0;
        float erro = erroRumo(k, jogador);
        if (std::fabs(erro) < DE_FRENTE && k.vel < .05f) {
            encerrar(c, EstadoChamado::Chegou);
            return e;
        }
        if (k.vel < .05f) e.lado = ladoPara(erro);
        // girar parado não conta como preso: o quadro seguinte já está de frente
        preso_ = 0;
        ancora_ = k.pos;
        return e;
    }

    if (nav_ && dxz(jogador, destino_) > chamado::REPLANEJAR) planejar(k.pos, jogador);
    while (proximo_ < rota_.size() && dxz(k.pos, rota_[proximo_]) < PASSOU_PONTO) ++proximo_;
    const bool direto = d < chamado::DIST_DIRETO || proximo_ >= rota_.size();
    const Vec3f alvo = direto ? jogador : rota_[proximo_];

    const float erro = erroRumo(k, alvo);
    e.lado = ladoPara(erro);
    float vel = d > chamado::DIST_GALOPE ? VEL_GALOPE : (d > chamado::DIST_TROTE ? VEL_TROTE : VEL_PASSO);
    // de costas para o alvo: vira devagar antes de embalar
    if (std::fabs(erro) > 1.f) vel = std::min(vel, VEL_PASSO);
    c.velDesejada = vel;

    if (dxz(k.pos, ancora_) > chamado::PROGRESSO_MIN) {
        ancora_ = k.pos;
        preso_ = 0;
    } else if ((preso_ += dt) > chamado::TEMPO_PRESO) {
        encerrar(c, EstadoChamado::Desistiu);
        return Entrada{};
    }
    return e;
}
