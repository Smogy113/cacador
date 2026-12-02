#include "game/sons.h"
#include "core/math.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float VOLUME_MINIMO = 0.003f;
}

float Sons::aleatorio() {
    semente_ = semente_ * 1664525u + 1013904223u;
    return float(semente_ >> 8) / 16777216.f;
}

void Sons::carregarBanco(Banco& banco, const std::vector<sintese::Amostras>& variantes) {
    banco.amostras.reserve(variantes.size());
    for (const sintese::Amostras& a : variantes) {
        std::vector<short> pcm(a.dados.size());
        for (size_t i = 0; i < pcm.size(); ++i) pcm[i] = short(std::clamp(a.dados[i], -1.f, 1.f) * 32767.f);
        Wave onda{};
        onda.frameCount = unsigned(pcm.size() / a.canais);
        onda.sampleRate = unsigned(a.taxa);
        onda.sampleSize = 16;
        onda.channels = unsigned(a.canais);
        onda.data = pcm.data();
        Sound amostra = LoadSoundFromWave(onda);  // copia os dados
        if (IsSoundValid(amostra)) banco.amostras.push_back(amostra);
    }
    if (!banco.amostras.empty()) banco.ultima = banco.amostras.size() - 1;
}

void Sons::descarregarBanco(Banco& banco) {
    for (Sound amostra : banco.amostras) UnloadSound(amostra);
    banco = {};
}

void Sons::carregarFaixa(Faixa& faixa, const sintese::Amostras& laco) {
    faixa.wav = sintese::paraWav(laco);
    faixa.musica = LoadMusicStreamFromMemory(".wav", faixa.wav.data(), int(faixa.wav.size()));
    faixa.musica.looping = true;
}

void Sons::atualizarFaixa(Faixa& faixa, float alvo, float transicao) {
    if (!IsMusicValid(faixa.musica)) return;
    faixa.volume = lerp(faixa.volume, alvo, transicao);
    if (faixa.volume < VOLUME_MINIMO && alvo < VOLUME_MINIMO) {
        if (faixa.tocando) StopMusicStream(faixa.musica);
        faixa.tocando = false;
        faixa.volume = 0;
        return;
    }
    SetMusicVolume(faixa.musica, faixa.volume);
    if (!faixa.tocando) {
        PlayMusicStream(faixa.musica);
        faixa.tocando = true;
    }
    UpdateMusicStream(faixa.musica);
}

void Sons::descarregarFaixa(Faixa& faixa) {
    if (IsMusicValid(faixa.musica)) UnloadMusicStream(faixa.musica);
    faixa = {};
}

namespace {
// Variantes de cada som: a semente muda o timbre, o ritmo e os grãos; o jogo sorteia entre elas.
template <class F>
std::vector<sintese::Amostras> variantes(int quantas, uint32_t base, F gerar) {
    std::vector<sintese::Amostras> v;
    for (int i = 0; i < quantas; ++i) v.push_back(gerar(base + uint32_t(i) * 977u));
    return v;
}
}  // namespace

void Sons::carregar() {
    if (ok_ || !IsAudioDeviceReady()) return;
    ok_ = true;
    const int tirosPorAcustica[] = {4, 4, 3, 3};
    for (int k = 0; k < int(AcusticaTiro::Total); ++k)
        carregarBanco(tiros_[size_t(k)], variantes(tirosPorAcustica[k], 11u + uint32_t(k), [k](uint32_t s) {
                          return sintese::tiro(s, sintese::Acustica(k));
                      }));
    for (int k = 0; k < int(PisoSonoro::Total); ++k)
        carregarBanco(passos_[size_t(k)], variantes(4, 53u + uint32_t(k) * 31u, [k](uint32_t s) {
                          return sintese::passo(s, sintese::Piso(k));
                      }));
    carregarBanco(cascoMacio_, variantes(5, 91u, [](uint32_t s) { return sintese::casco(s, sintese::Piso::Terra); }));
    carregarBanco(cascoDuro_, variantes(4, 191u, [](uint32_t s) { return sintese::casco(s, sintese::Piso::Pedra); }));
    carregarBanco(cascoAgua_, variantes(4, 291u, [](uint32_t s) { return sintese::casco(s, sintese::Piso::Agua); }));
    carregarBanco(recargas_, variantes(2, 5u, sintese::recarga));
    carregarBanco(rangidos_, variantes(3, 4242u, sintese::portaRangido));
    carregarBanco(batentes_, variantes(3, 777u, sintese::portaBatente));
    carregarBanco(passaros_, variantes(5, 3u, sintese::ave));
    carregarBanco(assobios_, variantes(3, 1717u, sintese::assobio));
    carregarBanco(relinchos_, variantes(3, 616u, sintese::relincho));
    carregarFaixa(vento_, sintese::ventoLaco());
    carregarFaixa(insetos_, sintese::insetosLaco());
    atePassaro_ = 2.5f;
}

void Sons::descarregar() {
    if (!ok_) return;
    for (auto& banco : tiros_) descarregarBanco(banco);
    for (auto& banco : passos_) descarregarBanco(banco);
    for (auto* banco : {&cascoMacio_, &cascoDuro_, &cascoAgua_, &recargas_, &rangidos_, &batentes_, &passaros_, &assobios_, &relinchos_})
        descarregarBanco(*banco);
    descarregarFaixa(vento_);
    descarregarFaixa(insetos_);
    ok_ = false;
}

void Sons::tocar(Banco& banco, float volume, float pan, float variarTom) {
    const size_t n = banco.amostras.size();
    if (n == 0 || volume < VOLUME_MINIMO) return;

    // Começa por uma variante diferente. Prefere um buffer livre para preservar as caudas.
    size_t indice = (banco.ultima + 1 + size_t(aleatorio() * (n - 1))) % n;
    for (size_t vistos = 0; vistos + 1 < n && IsSoundPlaying(banco.amostras[indice]); ++vistos) {
        size_t proxima = (indice + 1) % n;
        if (proxima == banco.ultima) break;
        indice = proxima;
    }
    banco.ultima = indice;
    Sound som = banco.amostras[indice];
    SetSoundVolume(som, clamp01(volume) * lerp(.93f, 1.f, aleatorio()));
    SetSoundPan(som, pan);
    SetSoundPitch(som, 1.f + variarTom * (2.f * aleatorio() - 1.f));
    PlaySound(som);
}

void Sons::tiro(AcusticaTiro acustica, float volume, float pan) {
    tocar(tiros_[size_t(acustica)], volume * .74f, pan, .028f);
}

void Sons::passo(PisoSonoro piso, float volume, float pan) {
    tocar(passos_[size_t(piso)], volume, pan, .065f);
}

void Sons::casco(PisoSonoro piso, float volume, float pan) {
    const bool firme = piso == PisoSonoro::Pedra || piso == PisoSonoro::Madeira;
    Banco& banco = piso == PisoSonoro::Agua ? cascoAgua_ : (firme ? cascoDuro_ : cascoMacio_);
    tocar(banco, volume, pan, .055f);
}

void Sons::recarga() { tocar(recargas_, .55f, .46f, 0.f); }

void Sons::moverPorta(float volume, float pan) { tocar(rangidos_, .47f * volume, pan, .075f); }

void Sons::fecharPorta(float volume, float pan) { tocar(batentes_, .57f * volume, pan, .045f); }

void Sons::assobio() { tocar(assobios_, .6f, .5f, .03f); }

void Sons::relincho(float volume, float pan) { tocar(relinchos_, .62f * volume, pan, .06f); }

void Sons::ambiente(float dt, float noite, bool interior, bool pausado) {
    if (!ok_) return;
    float abertura = interior ? .22f : 1.f;
    if (pausado) abertura *= .38f;
    float transicao = 1.f - std::exp(-dt * 3.6f);
    atualizarFaixa(vento_, abertura * .46f, transicao);
    atualizarFaixa(insetos_, abertura * .37f * smoothstep(.30f, .9f, noite), transicao);

    if (interior || pausado || noite > .48f) return;
    atePassaro_ -= dt;
    if (atePassaro_ <= 0.f) {
        atePassaro_ = lerp(4.5f, 11.5f, aleatorio());
        float volume = lerp(.17f, .28f, aleatorio()) * smoothstep(.48f, .12f, noite);
        tocar(passaros_, volume, lerp(.17f, .83f, aleatorio()), .035f);
    }
}
