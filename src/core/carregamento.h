#pragma once
#include <cstdint>

// Etapas do carregamento de uma partida (construtor de Jogo), na ordem em que acontecem, com o peso
// de cada uma medido no tempo real. A tela de carregamento usa isto para andar de verdade.
namespace carregamento {

enum class Etapa { Terreno, Cenario, Luz, Mundo, Personagens, Sons, Total };

const char* nome(Etapa e);       // frase curta mostrada na tela ("Erguendo as serras"...)
float fracaoAntes(Etapa e);      // fração já concluída quando a etapa começa (0..1)
float fracaoDepois(Etapa e);     // fração concluída quando a etapa termina
const char* dica(uint32_t semente);  // uma dica de jogo para o rodapé

}  // namespace carregamento
