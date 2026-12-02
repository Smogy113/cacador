#pragma once
#include <cstdint>
#include "core/carregamento.h"

// Tela de carregamento: a paisagem do menu já no fim do crepúsculo, o tambor de um revólver que ganha
// um cartucho a cada sexto do caminho, um pavio queimando até o fim e uma dica de jogo no rodapé.
// O andamento é o real: o Jogo avisa cada etapa (OpcoesJogo::aoCarregar) e a tela desenha um quadro.
class TelaCarregamento {
public:
    // Sorteia a dica (precisa das fontes de estilo). Sem fundo: o primeiro quadro ao abrir o jogo, antes
    // de a paisagem ser pintada.
    void abrir(bool comFundo = true);
    void etapa(carregamento::Etapa e);   // começo de uma etapa: desenha um quadro
    // Andamento dentro da etapa (carregamento::pulso). Redesenha até ~30 vezes por segundo, então o
    // tambor gira, o pavio queima e as fagulhas voam mesmo no meio de uma etapa longa.
    void pulso(float dentroDaEtapa);
    void quadro(float fracao, const char* legenda);  // um quadro completo agora (Begin/EndDrawing)
    // Só o desenho, para quem já abriu o quadro. `giro` em radianos; `cargas` cartuchos no tambor.
    void desenhar(float fracao, const char* legenda, float giro, int cargas) const;

private:
    void avancar(float alvo, bool forcar);
    uint32_t semente_ = 0;
    bool comFundo_ = true;
    int etapa_ = 0;
    float vista_ = 0;              // fração mostrada (corre atrás da real sem pular)
    float giro_ = 0, velGiro_ = 0;  // mola do tambor: gira 60° e dá um tranco a cada cartucho
    double ultimo_ = -1;
};
