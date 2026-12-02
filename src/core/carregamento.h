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

// Pulso: as partes demoradas do carregamento (cenário, terreno) avisam quanto da etapa já foi (0..1),
// para a tela continuar animada no meio de uma etapa longa. Sem ouvinte, não custa nada.
void definirPulso(void (*ouvinte)(float dentroDaEtapa));
void pulso(float dentroDaEtapa);

// Véu escuro sobre o menu logo depois da tela de carregamento inicial: 1 ao abrir, some em
// ESMAECER_MENU segundos (curva suave).
constexpr float ESMAECER_MENU = 0.35f;
float veuDoMenu(float segundosDesdeAbrir);

}  // namespace carregamento
