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
    void etapa(carregamento::Etapa e);   // desenha um quadro completo no começo da etapa
    void quadro(float fracao, const char* legenda);  // um quadro completo (Begin/EndDrawing)
    void desenhar(float fracao, const char* legenda) const;  // só o desenho, para quem já abriu o quadro

private:
    uint32_t semente_ = 0;
    bool comFundo_ = true;
};
