#include "core/sintese.h"

#include <algorithm>
#include <cmath>
#include "core/math.h"

namespace sintese {
namespace {

constexpr float PI = 3.14159265f;
constexpr float PI2 = 6.2831853f;
constexpr float T = float(TAXA);

struct Gerador {
    uint32_t s;
    explicit Gerador(uint32_t semente) : s(semente * 2654435761u + 0x9E3779B9u) { for (int i = 0; i < 4; ++i) proximo(); }
    uint32_t proximo() { return s = s * 1664525u + 1013904223u; }
    float uni() { return float(proximo() >> 8) / 16777216.f; }  // 0..1
    float ruido() { return uni() * 2.f - 1.f; }                // -1..1
    float entre(float a, float b) { return a + (b - a) * uni(); }
};

// Filtro de segunda ordem (receitas RBJ).
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float operator()(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    static Biquad faz(float b0, float b1, float b2, float a0, float a1, float a2) {
        Biquad f;
        f.b0 = b0 / a0, f.b1 = b1 / a0, f.b2 = b2 / a0, f.a1 = a1 / a0, f.a2 = a2 / a0;
        return f;
    }
    static Biquad banda(float hz, float q) {
        const float w = PI2 * hz / T, al = std::sin(w) / (2 * q);
        return faz(al, 0, -al, 1 + al, -2 * std::cos(w), 1 - al);
    }
    static Biquad alta(float hz, float q = .7071f) {
        const float w = PI2 * hz / T, al = std::sin(w) / (2 * q), c = std::cos(w);
        return faz((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static Biquad baixa(float hz, float q = .7071f) {
        const float w = PI2 * hz / T, al = std::sin(w) / (2 * q), c = std::cos(w);
        return faz((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
};

using Vetor = std::vector<float>;

size_t amostras(float segundos) { return size_t(segundos * T); }
float tempo(size_t i) { return float(i) / T; }

// Passa-baixa e passa-alta de um polo, aplicados no lugar.
void baixa1(Vetor& a, float hz) {
    const float k = 1.f - std::exp(-PI2 * hz / T);
    float y = 0;
    for (float& v : a) v = y += k * (v - y);
}
void alta1(Vetor& a, float hz) {
    const float k = 1.f - std::exp(-PI2 * hz / T);
    float y = 0;
    for (float& v : a) {
        y += k * (v - y);
        v -= y;
    }
}
void filtrar(Vetor& a, Biquad f) {
    for (float& v : a) v = f(v);
}
// Soma `b` em `a` a partir de `inicio` (amostras), com ganho.
void somar(Vetor& a, const Vetor& b, size_t inicio, float ganho) {
    for (size_t i = 0; i < b.size() && inicio + i < a.size(); ++i) a[inicio + i] += b[i] * ganho;
}
// Modo ressonante: senoide amortecida com ataque de 0,4 ms (sem clique digital).
void modo(Vetor& a, size_t inicio, float hz, float decaimento, float ganho, float fase = 0) {
    const size_t n = std::min(a.size() - std::min(a.size(), inicio), amostras(6.f / decaimento));
    for (size_t i = 0; i < n; ++i) {
        const float t = tempo(i);
        a[inicio + i] += ganho * std::sin(PI2 * hz * t + fase) * std::exp(-t * decaimento) * std::min(1.f, t / 0.0004f);
    }
}
// Rajada de ruído filtrado em banda, com envelope de ataque/queda exponencial.
void rajada(Vetor& a, Gerador& g, size_t inicio, float dur, float hz, float q, float ataque, float queda, float ganho) {
    Biquad f = Biquad::banda(hz, q);
    const size_t n = std::min(a.size() - std::min(a.size(), inicio), amostras(dur));
    for (size_t i = 0; i < n; ++i) {
        const float t = tempo(i);
        a[inicio + i] += ganho * f(g.ruido()) * std::min(1.f, t / ataque) * std::exp(-t * queda);
    }
}
// Bolha: senoide que sobe de tom enquanto morre (o "plop" da água).
void bolha(Vetor& a, size_t inicio, float hz, float dur, float ganho) {
    float fase = 0;
    const size_t n = std::min(a.size() - std::min(a.size(), inicio), amostras(dur));
    for (size_t i = 0; i < n; ++i) {
        const float u = float(i) / float(n);
        fase += PI2 * hz * (1.f + 1.6f * u) / T;
        a[inicio + i] += ganho * std::sin(fase) * std::sin(PI * std::min(1.f, u * 6.f) * .5f) * std::exp(-u * 4.f);
    }
}
void normalizar(Vetor& a, float alvo = 0.9f) {
    float pico = 1e-9f;
    for (float v : a) pico = std::max(pico, std::fabs(v));
    for (float& v : a) v *= alvo / pico;
}
// Fade curto nas pontas: nenhum efeito começa nem termina com degrau.
void pontas(Vetor& a, float entrada = 0.0005f, float saida = 0.02f) {
    const size_t ne = std::min(a.size(), amostras(entrada)), ns = std::min(a.size(), amostras(saida));
    for (size_t i = 0; i < ne; ++i) a[i] *= float(i) / float(ne);
    for (size_t i = 0; i < ns; ++i) a[a.size() - 1 - i] *= float(i) / float(ns);
}
Amostras mono(Vetor a, float alvo = 0.9f) {
    normalizar(a, alvo);
    Amostras r;
    r.dados = std::move(a);
    return r;
}
// Laço: gera `n + emenda` quadros e mistura o excesso no começo com potência constante.
// A amostra seguinte à última é exatamente a primeira: o laço não estala.
Vetor emendar(const Vetor& x, size_t n, size_t emenda) {
    Vetor y(x.begin(), x.begin() + n);
    for (size_t i = 0; i < emenda; ++i) {
        const float u = float(i) / float(emenda) * PI * .5f;
        y[i] = x[n + i] * std::cos(u) + x[i] * std::sin(u);
    }
    return y;
}
Amostras estereo(const Vetor& e, const Vetor& d, float alvo) {
    Amostras r;
    r.canais = 2;
    r.dados.resize(e.size() * 2);
    float pico = 1e-9f;
    for (size_t i = 0; i < e.size(); ++i) pico = std::max({pico, std::fabs(e[i]), std::fabs(d[i])});
    for (size_t i = 0; i < e.size(); ++i) {
        r.dados[2 * i] = e[i] * alvo / pico;
        r.dados[2 * i + 1] = d[i] * alvo / pico;
    }
    return r;
}

// ---------------------------------------------------------------- tiro
// Som direto do disparo: estalo da onda de choque (onda em N de 1,5 ms), explosão de banda larga e o
// estrondo grave da boca do cano.
Vetor tiroDireto(Gerador& g, float estalo) {
    Vetor a(amostras(0.35f), 0.f);
    const float dn = 0.0015f;
    Biquad medio = Biquad::banda(g.entre(600, 900), 0.8f), agudo = Biquad::alta(2200), grave = Biquad::baixa(160);
    const float hzBoom = g.entre(48, 62);
    for (size_t i = 0; i < a.size(); ++i) {
        const float t = tempo(i), r = g.ruido();
        float v = t < dn ? estalo * (1.f - 2.f * t / dn) : 0.f;
        const float frente = std::min(1.f, t / 0.0008f);
        v += frente * (agudo(r) * 1.1f * std::exp(-t * 110.f) + medio(r) * 1.6f * std::exp(-t * 32.f) + grave(r) * 2.6f * std::exp(-t * 20.f));
        v += std::sin(PI2 * hzBoom * t) * 0.42f * std::min(1.f, t / 0.003f) * std::exp(-t * 16.f);
        a[i] = v;
    }
    return a;
}

// ---------------------------------------------------------------- passos e cascos
// Cascalho: dezenas de grãozinhos que estalam espalhados no tempo (a sola esmagando a terra).
void cascalho(Vetor& a, Gerador& g, size_t inicio, int graos, float espalhar, float hz, float ganho) {
    for (int k = 0; k < graos; ++k) {
        const float quando = espalhar * std::pow(g.uni(), 1.8f);  // mais grãos logo na pisada
        const size_t o = inicio + amostras(quando);
        modo(a, o, hz * g.entre(.6f, 1.6f), g.entre(500, 900), ganho * g.entre(.3f, 1.f) * std::exp(-quando * 18.f), g.entre(0, PI2));
    }
}
void baque(Vetor& a, size_t inicio, float hz, float decaimento, float ganho) {
    modo(a, inicio, hz, decaimento, ganho);
    modo(a, inicio, hz * 1.9f, decaimento * 1.6f, ganho * .35f);
}

}  // namespace

Amostras tiro(uint32_t semente, Acustica acustica) {
    Gerador g(semente);
    const bool distante = acustica == Acustica::Distante;
    Vetor direto = tiroDireto(g, distante ? 0.7f : 1.25f);
    if (distante) {  // o ar come os agudos no caminho
        baixa1(direto, 1600.f);
        baixa1(direto, 2400.f);
    }
    Vetor a(amostras(1.5f), 0.f);
    somar(a, direto, 0, 1.f);
    if (acustica == Acustica::Interior) {
        // Reflexões densas das paredes e uma cauda curta (sala de madeira, RT60 ~0,5 s).
        Vetor refl = direto;
        baixa1(refl, 2800.f);
        const float atrasos[] = {0.0041f, 0.0067f, 0.0098f, 0.013f, 0.019f, 0.026f, 0.034f, 0.047f, 0.061f};
        for (int k = 0; k < 9; ++k)
            somar(a, refl, amostras(atrasos[k] + 0.0007f * g.ruido()), (k % 2 ? -.42f : .46f) * std::exp(-k * .28f));
        Biquad corpo = Biquad::baixa(1900);
        for (size_t i = amostras(0.008f); i < a.size(); ++i) {
            const float t = tempo(i) - 0.008f;
            a[i] += corpo(g.ruido()) * 0.34f * std::min(1.f, t / 0.01f) * std::exp(-t * 12.f);
        }
    } else {
        // Ao ar livre: reflexo do chão, ecos dos morros e uma cauda difusa longa e baixa.
        Vetor chao = direto;
        baixa1(chao, 3500.f);
        somar(a, chao, amostras(0.006f), 0.42f);
        Vetor eco = direto;
        baixa1(eco, 950.f);
        baixa1(eco, 1300.f);
        const float atrasos[] = {0.130f, 0.190f, 0.274f, 0.366f, 0.453f, 0.567f, 0.684f, 0.846f};
        const float ganhoEco = distante ? 0.34f : 0.24f;
        for (int k = 0; k < 8; ++k) somar(a, eco, amostras(atrasos[k] + 0.004f * g.ruido()), ganhoEco * std::exp(-k * .33f));
        Biquad corpo = Biquad::baixa(distante ? 450.f : 700.f);
        for (size_t i = amostras(0.05f); i < a.size(); ++i) {
            const float t = tempo(i) - 0.05f;
            a[i] += corpo(g.ruido()) * (distante ? .16f : .1f) * std::min(1.f, t / 0.12f) * std::exp(-t * 3.2f);
        }
    }
    if (acustica == Acustica::Obstruida) {  // atrás de uma parede: só passa o grave
        baixa1(a, 480.f);
        baixa1(a, 620.f);
    }
    pontas(a, 0.f, 0.15f);
    return mono(std::move(a));
}

Amostras passo(uint32_t semente, Piso piso) {
    Gerador g(semente);
    Vetor a(amostras(0.24f), 0.f);
    const size_t sola = amostras(g.entre(0.035f, 0.06f));  // calcanhar, depois a planta do pé
    switch (piso) {
        case Piso::Terra:
            baque(a, 0, g.entre(70, 90), 55, 0.5f);
            cascalho(a, g, 0, 26, 0.07f, 2600, 0.22f);
            cascalho(a, g, sola, 18, 0.06f, 2200, 0.16f);
            rajada(a, g, 0, 0.12f, 1200, 0.6f, 0.002f, 38, 0.5f);
            baixa1(a, 4200.f);
            break;
        case Piso::Capim:  // folhas raspando: chiado agudo em duas rajadas
            baque(a, 0, g.entre(65, 80), 60, 0.3f);
            rajada(a, g, 0, 0.12f, g.entre(3800, 5200), 0.9f, 0.006f, 30, 0.9f);
            rajada(a, g, sola, 0.12f, g.entre(3200, 4600), 0.9f, 0.008f, 34, 0.7f);
            rajada(a, g, amostras(0.01f), 0.1f, 1800, 0.7f, 0.004f, 45, 0.25f);
            break;
        case Piso::Pedra:  // estalo seco, couro raspando e a pedra que soa curta
            modo(a, 0, g.entre(2100, 2500), 260, 0.35f);
            modo(a, 0, g.entre(3300, 3800), 340, 0.25f);
            rajada(a, g, 0, 0.02f, 4200, 0.8f, 0.0002f, 260, 1.0f);
            rajada(a, g, sola, 0.08f, 3000, 0.7f, 0.004f, 50, 0.35f);
            baque(a, 0, 95, 90, 0.18f);
            break;
        case Piso::Madeira:  // tábua oca: modos graves e pouca aresta
            baque(a, 0, g.entre(95, 125), 42, 0.5f);
            modo(a, 0, g.entre(180, 230), 45, 0.35f);
            modo(a, 0, g.entre(270, 320), 60, 0.2f);
            modo(a, sola, g.entre(150, 190), 55, 0.25f);
            rajada(a, g, 0, 0.03f, 900, 0.8f, 0.0005f, 140, 0.35f);
            baixa1(a, 1400.f);
            baixa1(a, 2200.f);
            break;
        case Piso::Agua: {  // respingo e bolhas
            rajada(a, g, 0, 0.18f, g.entre(1400, 2000), 0.6f, 0.004f, 20, 0.8f);
            rajada(a, g, amostras(0.005f), 0.12f, 5000, 0.8f, 0.003f, 30, 0.35f);
            const int bolhas = 3 + int(g.uni() * 4);
            for (int k = 0; k < bolhas; ++k)
                bolha(a, amostras(g.entre(0.01f, 0.15f)), g.entre(500, 1100), g.entre(0.02f, 0.045f), g.entre(.25f, .5f));
            break;
        }
    }
    pontas(a);
    return mono(std::move(a));
}

Amostras casco(uint32_t semente, Piso piso) {
    Gerador g(semente);
    Vetor a(amostras(0.26f), 0.f);
    const bool firme = piso == Piso::Pedra || piso == Piso::Madeira;
    for (int b = 0; b < 2; ++b) {  // pinça e talão
        const size_t o = amostras(b * g.entre(0.035f, 0.05f));
        const float forca = b ? g.entre(.55f, .75f) : 1.f;
        if (piso == Piso::Agua) {
            rajada(a, g, o, 0.2f, g.entre(1200, 1700), 0.5f, 0.003f, 16, forca);
            for (int k = 0; k < 4; ++k) bolha(a, o + amostras(g.entre(0.01f, 0.12f)), g.entre(380, 800), 0.04f, .35f * forca);
            baque(a, o, 90, 40, .3f * forca);
        } else if (firme) {
            modo(a, o, g.entre(560, 680), 110, .5f * forca);
            modo(a, o, g.entre(1050, 1250), 150, .35f * forca);
            modo(a, o, piso == Piso::Madeira ? 170.f : 2400.f, piso == Piso::Madeira ? 40.f : 200.f, .35f * forca);
            rajada(a, g, o, 0.02f, 3500, 0.7f, 0.0002f, 230, .8f * forca);
        } else {
            baque(a, o, g.entre(120, 155), 40, .7f * forca);
            rajada(a, g, o, 0.1f, 900, 0.6f, 0.002f, 45, .6f * forca);
            cascalho(a, g, o, 10, 0.05f, 1800, .15f * forca);
        }
    }
    if (!firme && piso != Piso::Agua) baixa1(a, 2600.f);
    pontas(a);
    return mono(std::move(a));
}

Amostras recarga(uint32_t semente) {
    Gerador g(semente);
    Vetor a(amostras(1.25f), 0.f);
    auto metal = [&](float quando, float ganho) {  // clique de aço: modos inarmônicos bem curtos
        const size_t o = amostras(quando);
        for (float hz : {2650.f, 4120.f, 5630.f, 7200.f}) modo(a, o, hz * g.entre(.97f, 1.03f), g.entre(110, 170), ganho * g.entre(.4f, 1.f));
        rajada(a, g, o, 0.006f, 6000, 0.8f, 0.0001f, 900, ganho);
    };
    metal(0.03f, 1.f);  // portinhola abre
    for (int k = 0; k < 3; ++k) metal(0.16f + k * 0.075f, 0.45f);  // catraca do tambor
    for (int k = 0; k < 3; ++k) {  // cartucho deslizando e encaixando
        const float q = 0.45f + k * 0.21f + g.entre(-.02f, .02f);
        rajada(a, g, amostras(q), 0.05f, 2400, 1.2f, 0.02f, 60, 0.25f);
        modo(a, amostras(q + 0.05f), g.entre(850, 1000), 120, 0.45f);
        metal(q + 0.05f, 0.3f);
    }
    metal(1.12f, 0.9f);  // fecha
    pontas(a);
    return mono(std::move(a));
}

Amostras portaRangido(uint32_t semente) {
    Gerador g(semente);
    const float dur = g.entre(0.5f, 0.8f);
    Vetor a(amostras(dur), 0.f);
    // Atrito da dobradiça: trancos (gruda-escorrega) num ritmo que acelera e freia, filtrados pelas
    // ressonâncias da folha de madeira.
    Biquad f1 = Biquad::banda(g.entre(520, 680), 6), f2 = Biquad::banda(g.entre(1150, 1400), 7), f3 = Biquad::banda(g.entre(2300, 2700), 8);
    const float r0 = g.entre(45, 70), r1 = g.entre(110, 150), vib = g.entre(5, 9);
    float fase = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const float u = float(i) / float(a.size());
        const float ritmo = r0 + (r1 - r0) * std::sin(PI * u) + 8.f * std::sin(PI2 * vib * tempo(i));
        fase += ritmo / T;
        float pulso = 0.f;
        if (fase >= 1.f) {
            fase -= 1.f;
            pulso = 1.f + .3f * g.ruido();
        }
        const float x = pulso + .02f * g.ruido();
        a[i] = (f1(x) * 1.f + f2(x) * .6f + f3(x) * .3f) * std::sin(PI * u);
    }
    pontas(a, 0.01f, 0.03f);
    return mono(std::move(a), 0.8f);
}

Amostras portaBatente(uint32_t semente) {
    Gerador g(semente);
    Vetor a(amostras(0.5f), 0.f);
    baque(a, 0, g.entre(85, 105), 14, 0.8f);
    modo(a, 0, g.entre(170, 200), 22, 0.35f);
    rajada(a, g, 0, 0.06f, 700, 0.7f, 0.0003f, 70, 0.7f);
    baixa1(a, 1800.f);
    const size_t trinco = amostras(0.018f);  // o trinco de ferro bate logo depois
    modo(a, trinco, g.entre(1500, 1700), 150, 0.2f);
    modo(a, trinco, g.entre(3100, 3400), 220, 0.12f);
    rajada(a, g, trinco, 0.01f, 5000, 0.8f, 0.0001f, 400, 0.4f);
    pontas(a);
    return mono(std::move(a));
}

Amostras ave(uint32_t semente) {
    Gerador g(semente);
    Vetor a(amostras(1.3f), 0.f);
    // Uma frase de 2 a 4 notas: cada nota é uma varredura com trinado rápido.
    const int notas = 2 + int(g.uni() * 3);
    const float base = g.entre(2600, 3600);
    const bool desce = g.uni() < .6f;
    float quando = 0.02f;
    for (int k = 0; k < notas; ++k) {
        const float dur = g.entre(0.09f, 0.2f), f0 = base * g.entre(.9f, 1.25f) * (desce ? 1.f - .06f * k : 1.f + .05f * k);
        const float varre = g.entre(-.35f, .25f), trino = g.entre(18, 45), prof = g.entre(.02f, .08f);
        const size_t o = amostras(quando), n = amostras(dur);
        float fase = 0;
        for (size_t i = 0; i < n && o + i < a.size(); ++i) {
            const float u = float(i) / float(n);
            const float hz = std::min(5200.f, f0 * (1.f + varre * u) * (1.f + prof * std::sin(PI2 * trino * u * dur)));
            fase += PI2 * hz / T;
            const float env = std::sin(PI * u) * std::sin(PI * u);
            a[o + i] += (std::sin(fase) + .12f * std::sin(2.f * fase)) * env;
        }
        quando += dur + g.entre(0.03f, 0.12f);
        if (quando > 1.1f) break;
    }
    pontas(a);
    return mono(std::move(a));
}

Amostras ventoLaco() {
    Gerador g(31);
    const size_t n = amostras(8.f), emenda = amostras(0.5f), total = n + emenda;
    // Rajadas: senoides lentas com período que divide 8 s, comuns aos dois ouvidos.
    auto rajadas = [](float t) {
        const float w = PI2 / 8.f;
        return .58f + .22f * std::sin(w * t + .4f) + .14f * std::sin(2 * w * t + 2.1f) + .08f * std::sin(5 * w * t + 4.f);
    };
    Vetor canal[2];
    for (int c = 0; c < 2; ++c) {
        Vetor x(total);
        for (float& v : x) v = g.ruido();
        baixa1(x, 240.f);
        baixa1(x, 380.f);
        // Assobio fraco nas frestas: banda estreita que sobe com a rajada.
        Vetor assobio(total);
        Biquad f = Biquad::banda(c ? 760.f : 690.f, 9);
        for (size_t i = 0; i < total; ++i) assobio[i] = f(g.ruido());
        for (size_t i = 0; i < total; ++i) {
            const float r = rajadas(tempo(i));
            x[i] = x[i] * 6.f * r + assobio[i] * .5f * r * r * r;
        }
        canal[c] = emendar(x, n, emenda);
    }
    return estereo(canal[0], canal[1], 0.9f);
}

Amostras insetosLaco() {
    Gerador g(57);
    const size_t n = amostras(6.f), emenda = amostras(0.5f), total = n + emenda;
    Vetor canal[2] = {Vetor(total, 0.f), Vetor(total, 0.f)};
    // Grilos: cada um repete um cricrilar (3 a 5 pulsos de 4,2–5 kHz, ~30 por segundo) no seu ritmo.
    for (int k = 0; k < 7; ++k) {
        const float hz = g.entre(4200, 5000), periodo = g.entre(0.38f, 0.9f), pulsos = float(3 + int(g.uni() * 3));
        const float distancia = g.entre(.25f, 1.f), lado = g.uni();
        float t0 = g.entre(0.f, periodo);
        while (t0 < tempo(total)) {
            const size_t o = amostras(t0), nPulso = amostras(0.014f);
            for (int p = 0; p < int(pulsos); ++p) {
                const size_t op = o + amostras(p / 30.f);
                for (size_t i = 0; i < nPulso && op + i < total; ++i) {
                    const float u = float(i) / float(nPulso);
                    const float v = std::sin(PI2 * hz * tempo(op + i)) * std::sin(PI * u) * distancia;
                    canal[0][op + i] += v * std::sqrt(1.f - lado);
                    canal[1][op + i] += v * std::sqrt(lado);
                }
            }
            t0 += periodo * g.entre(.95f, 1.05f);
        }
    }
    // Coro distante: ruído estreito em 4,6 kHz que pulsa devagar.
    for (int c = 0; c < 2; ++c) {
        Biquad f = Biquad::banda(4600, 6);
        for (size_t i = 0; i < total; ++i)
            canal[c][i] += f(g.ruido()) * .5f * (.7f + .3f * std::sin(PI2 * tempo(i) / 3.f + c));
    }
    return estereo(emendar(canal[0], n, emenda), emendar(canal[1], n, emenda), 0.9f);
}

Amostras assobio(uint32_t semente) {
    Gerador g(semente);
    // "Fiu-fiuuu": a primeira nota sobe, a segunda sobe mais alto e cai devagar.
    const float base = g.entre(1800, 2000), topo1 = g.entre(2500, 2700), topo2 = g.entre(2850, 3000);
    const float fim = g.entre(1850, 2100);
    const float d1 = g.entre(.2f, .26f), pausa = g.entre(.07f, .11f), d2 = g.entre(.48f, .6f);
    const float vibHz = g.entre(5.f, 6.5f), vibProf = g.entre(.008f, .014f);
    Vetor a(amostras(d1 + pausa + d2 + .05f), 0.f);
    auto nota = [&](float inicio, float dur, bool segunda) {
        const size_t o = amostras(inicio), n = amostras(dur);
        float fase = 0;
        for (size_t i = 0; i < n && o + i < a.size(); ++i) {
            const float u = float(i) / float(n), t = tempo(i);
            float hz;
            if (!segunda) hz = lerp(base, topo1, smoothstep(0.f, .7f, u));
            else hz = u < .3f ? lerp(base + 150, topo2, smoothstep(0.f, .3f, u)) : lerp(topo2, fim, smoothstep(.3f, 1.f, u));
            hz *= 1.f + vibProf * std::sin(PI2 * vibHz * t) * smoothstep(0.f, .3f, u);  // vibrato chega aos poucos
            fase += PI2 * hz / T;
            const float env = std::min(1.f, t / .03f) * std::min(1.f, (1.f - u) * dur / (segunda ? .18f : .05f));
            a[o + i] += (std::sin(fase) + .03f * std::sin(2.f * fase)) * env;
        }
    };
    nota(.01f, d1, false);
    nota(.01f + d1 + pausa, d2, true);
    // Sopro: ruído estreito em volta do tom, só enquanto há som.
    Vetor sopro(a.size());
    for (size_t i = 0; i < a.size(); ++i) sopro[i] = g.ruido();
    filtrar(sopro, Biquad::banda(2500, 1.6f));
    filtrar(sopro, Biquad::alta(1600, 1.f));
    float env = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        env += (std::fabs(a[i]) - env) * .01f;
        a[i] += sopro[i] * env * .5f;
    }
    pontas(a, .002f, .03f);
    return mono(std::move(a), .8f);
}

Amostras relincho(uint32_t semente) {
    Gerador g(semente);
    const float dur = g.entre(.75f, 1.f);
    const float f0 = g.entre(820, 950), f1 = g.entre(380, 460), trem = g.entre(18, 26);
    Vetor voz(amostras(dur), 0.f);
    float fase = 0;
    for (size_t i = 0; i < voz.size(); ++i) {
        const float u = float(i) / float(voz.size()), t = tempo(i);
        // relincho: começa agudo, cai e treme cada vez mais rápido e fundo
        const float hz = lerp(f0, f1, std::pow(u, .7f)) * (1.f + (.02f + .08f * u) * std::sin(PI2 * trem * (1.f + .4f * u) * t));
        fase += PI2 * hz / T;
        float s = 0;
        for (int k = 1; k <= 6; ++k) s += std::sin(k * fase) / float(k * k);
        const float env = std::min(1.f, t / .04f) * std::pow(1.f - u, .6f);
        voz[i] = s * env * (1.f + .08f * g.ruido());
    }
    // formantes do focinho
    Vetor f1v = voz, f2v = voz;
    filtrar(f1v, Biquad::banda(750, 1.2f));
    filtrar(f2v, Biquad::banda(1700, 2.f));
    Vetor a(voz.size() + amostras(.22f), 0.f);
    for (size_t i = 0; i < voz.size(); ++i) a[i] = .5f * voz[i] + f1v[i] + .35f * f2v[i];
    // bufo no fim: ar pelas narinas
    rajada(a, g, voz.size() - amostras(.05f), .2f, 600, .8f, .02f, 15.f, .25f);
    pontas(a, .002f, .03f);
    return mono(std::move(a), .8f);
}

float energiaAcima(const Amostras& a, float hz) {
    double total = 0, acima = 0;
    for (int c = 0; c < a.canais; ++c) {
        Biquad f1 = Biquad::alta(hz), f2 = Biquad::alta(hz);
        for (size_t i = c; i < a.dados.size(); i += a.canais) {
            const float x = a.dados[i], y = f2(f1(x));
            total += double(x) * x;
            acima += double(y) * y;
        }
    }
    return total > 0 ? float(acima / total) : 0.f;
}

std::vector<uint8_t> paraWav(const Amostras& a) {
    const uint32_t bytes = uint32_t(a.dados.size() * 2);
    std::vector<uint8_t> w;
    w.reserve(44 + bytes);
    auto texto = [&](const char* s) { w.insert(w.end(), s, s + 4); };
    auto u32 = [&](uint32_t v) { for (int k = 0; k < 4; ++k) w.push_back(uint8_t(v >> (8 * k))); };
    auto u16 = [&](uint16_t v) { w.push_back(uint8_t(v)); w.push_back(uint8_t(v >> 8)); };
    texto("RIFF");
    u32(36 + bytes);
    texto("WAVE");
    texto("fmt ");
    u32(16);
    u16(1);  // PCM
    u16(uint16_t(a.canais));
    u32(uint32_t(a.taxa));
    u32(uint32_t(a.taxa * a.canais * 2));
    u16(uint16_t(a.canais * 2));
    u16(16);
    texto("data");
    u32(bytes);
    for (float v : a.dados) u16(uint16_t(int16_t(std::clamp(v, -1.f, 1.f) * 32767.f)));
    return w;
}

}  // namespace sintese
