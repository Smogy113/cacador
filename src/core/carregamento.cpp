#include "core/carregamento.h"

namespace carregamento {
namespace {
// Segundos de cada etapa no Médio, medidos no llvmpipe (1280x720) com GetTime() em volta das fases do
// construtor de Jogo: terreno 1,0; cenário 2,5; luz e texturas assadas 0,7; grama, navegação e mapa
// 0,1; personagens e cavalos 0,3; sons, combate e circuitos 0,15 (a síntese dos sons fica aqui).
constexpr float PESO[int(Etapa::Total)] = {1.0f, 2.5f, 0.7f, 0.1f, 0.3f, 0.15f};
constexpr const char* NOMES[int(Etapa::Total)] = {
    "Erguendo as serras", "Assentando a cidade", "Pintando o chão", "Abrindo as estradas", "Selando os cavalos", "Afinando o vento",
};
constexpr const char* DICAS[] = {
    "Segure E para amarrar um procurado rendido: vivo, ele vale mais.",
    "O cartaz dá a pista do temperamento: uns se rendem, outros fogem.",
    "Shift a cavalo vira galope. A bússola aponta o esconderijo.",
    "Botão direito mira; R recarrega as seis balas do tambor.",
    "Na fogueira, E grava munição: entalhe, pasta e objeto doador.",
    "Pavio molhado falha. Clique duas vezes para forçar, e torça.",
    "Recolha a cápsula marcada com E: um bandido pode achá-la.",
    "À noite as tochas acendem e a lanterna ilumina o caminho.",
    "M abre o mapa, com uma régua de 100 metros.",
};
void (*g_ouvinte)(float) = nullptr;
float total() {
    float t = 0;
    for (float p : PESO) t += p;
    return t;
}
}  // namespace

const char* nome(Etapa e) { return NOMES[int(e)]; }

float fracaoAntes(Etapa e) {
    float soma = 0;
    for (int k = 0; k < int(e); ++k) soma += PESO[k];
    return soma / total();
}

float fracaoDepois(Etapa e) { return int(e) + 1 >= int(Etapa::Total) ? 1.f : fracaoAntes(Etapa(int(e) + 1)); }

const char* dica(uint32_t semente) {
    constexpr uint32_t n = sizeof(DICAS) / sizeof(DICAS[0]);
    return DICAS[(semente * 2654435761u >> 7) % n];
}

void definirPulso(void (*ouvinte)(float)) { g_ouvinte = ouvinte; }

void pulso(float dentro) {
    if (g_ouvinte) g_ouvinte(dentro < 0.f ? 0.f : (dentro > 1.f ? 1.f : dentro));
}

float veuDoMenu(float t) {
    const float u = t <= 0.f ? 0.f : (t >= ESMAECER_MENU ? 1.f : t / ESMAECER_MENU);
    return 1.f - u * u * (3.f - 2.f * u);
}

}  // namespace carregamento
