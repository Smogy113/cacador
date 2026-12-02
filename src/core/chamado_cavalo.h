#pragma once
#include <vector>
#include "core/horse.h"

class Navegador;

// Assobio: o cavalo vem até o jogador sozinho e para ao lado dele, virado para o mesmo lado (pronto
// para montar e sem tapar a câmera, que fica atrás do jogador).
namespace chamado {
constexpr float RAIO_ULTIMO = 400.f;   // o último cavalo montado reconhece o assobio de longe
constexpr float RAIO_PROXIMO = 150.f;  // sem ele, atende o cavalo mais perto até aqui
constexpr float AO_LADO = 1.7f;         // distância de lado até o jogador (dentro de DIST_MONTAR)
constexpr float CHEGADA = .6f;         // perto assim do ponto ao lado, para
constexpr float SAIU = 3.f;            // parado, volta a andar se o ponto se afastar isso
constexpr float DIST_GALOPE = 25.f, DIST_TROTE = 8.f;
constexpr float DIST_DIRETO = 30.f;    // mais perto que isso vai reto, sem rota
constexpr float REPLANEJAR = 15.f;     // o jogador andou isso desde a rota: refaz
constexpr float TEMPO_PRESO = 3.f, PROGRESSO_MIN = .5f;

// Índice do cavalo que atende (-1: nenhum ouve). Cavalos montados não contam.
int escolherCavalo(const std::vector<Cavalo>& cavalos, int ultimoMontado, Vec3f jogador);
}  // namespace chamado

enum class EstadoChamado { Inativo, Vindo, Chegou, Desistiu };

class ChamadoCavalo {
public:
    // Com navegador e longe, segue a rota (estradas e pontes); senão vai reto.
    // Fica do lado do jogador em que o cavalo já está.
    void iniciar(int cavalo, Cavalo& c, const Corpo& jogador, const Navegador* nav);
    // Ajusta c.guiado e c.velDesejada e devolve a entrada (lado) para moverCavalo.
    Entrada pilotar(Cavalo& c, const Corpo& jogador, float dt);
    void cancelar(Cavalo& c);

    bool ativo() const { return estado_ == EstadoChamado::Vindo; }
    int cavalo() const { return ativo() ? cavalo_ : -1; }
    EstadoChamado estado() const { return estado_; }
    const std::vector<Vec3f>& rota() const { return rota_; }

private:
    EstadoChamado estado_ = EstadoChamado::Inativo;
    int cavalo_ = -1;
    const Navegador* nav_ = nullptr;
    std::vector<Vec3f> rota_;
    size_t proximo_ = 0;
    Vec3f destino_{}, ancora_{};
    float preso_ = 0;
    float lado_ = 1;  // +1 à direita do jogador, -1 à esquerda
    bool parando_ = false;

    Vec3f pontoAoLado(const Corpo& jogador) const;

    void planejar(Vec3f de, Vec3f jogador);
    void encerrar(Cavalo& c, EstadoChamado fim);
};
