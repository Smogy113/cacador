#pragma once
#include <cstdint>
#include <vector>

// Sons do jogo sintetizados em código (sem arquivos), gerados uma vez ao abrir.
// Cada função devolve amostras float em -1..1, com pico normalizado em 0,9.
// A ordem dos enums é a mesma de AcusticaTiro e PisoSonoro em game/sons.h.
namespace sintese {

constexpr int TAXA = 22050;

struct Amostras {
    int taxa = TAXA;
    int canais = 1;
    std::vector<float> dados;  // intercalado quando estéreo
};

enum class Acustica { Externa, Interior, Distante, Obstruida };
enum class Piso { Terra, Capim, Pedra, Madeira, Agua };

Amostras tiro(uint32_t semente, Acustica acustica);
Amostras passo(uint32_t semente, Piso piso);
Amostras casco(uint32_t semente, Piso piso);  // Terra/Capim: macio; Pedra/Madeira: firme; Agua
Amostras recarga(uint32_t semente);
Amostras portaRangido(uint32_t semente);
Amostras portaBatente(uint32_t semente);
Amostras ave(uint32_t semente);
Amostras assobio(uint32_t semente);   // assobio humano de dois tons (chamar o cavalo)
Amostras relincho(uint32_t semente);  // cavalo atendendo
Amostras ventoLaco();    // estéreo, 8 s, repete sem emenda
Amostras insetosLaco();  // estéreo, 6 s, repete sem emenda

// Fração da energia acima de `hz` (passa-alta de 4ª ordem). Serve para conferir o timbre.
float energiaAcima(const Amostras& a, float hz);
// Arquivo WAV (RIFF, PCM de 16 bits) em memória, para abrir os laços como música em fluxo.
std::vector<uint8_t> paraWav(const Amostras& a);

}  // namespace sintese
