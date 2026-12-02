#pragma once
#include <vector>
#include "core/horse.h"

class Navegador;

// Assobio: o cavalo vem até o jogador sozinho, para ao alcance de montar e fica de frente para ele.
namespace chamado {
constexpr float RAIO_ULTIMO = 400.f;   // o último cavalo montado reconhece o assobio de longe
constexpr float RAIO_PROXIMO = 150.f;  // sem ele, atende o cavalo mais perto até aqui
constexpr float PARAR = 2.f;           // para dentro de DIST_MONTAR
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
    void iniciar(int cavalo, Cavalo& c, Vec3f jogador, const Navegador* nav);
    // Ajusta c.guiado e c.velDesejada e devolve a entrada (lado) para moverCavalo.
    Entrada pilotar(Cavalo& c, Vec3f jogador, float dt);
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

    void planejar(Vec3f de, Vec3f jogador);
    void encerrar(Cavalo& c, EstadoChamado fim);
};
