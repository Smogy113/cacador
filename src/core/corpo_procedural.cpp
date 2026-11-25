#include "core/corpo_procedural.h"
#include <algorithm>
#include <cmath>
#include "core/corpo_perfis.h"

namespace {
constexpr float PI = 3.14159265f;
constexpr float PASSO_TRONCO = .02f, PASSO_MEMBROS = .025f;  // m entre anéis na malha final
constexpr int ANEIS_DE_TRANSICAO = 3;  // na ponta, o contorno medido vira o da borda mantida aos poucos
// Tronco e pescoço medidos na escultura (tools/medir_referencia.py): o tronco vai até o alto dos
// ombros e o pescoço continua dali até a emenda com a cabeça.
constexpr float Y_TROCA_PARA_PESCOCO = 1.505f;

Vec3f espelhar(Vec3f p, int lado) { return {lado ? -p.x : p.x, p.y, p.z}; }

// Anel medido no ponto t da parte (interpolado entre os dois vizinhos).
AnelMedido anelEm(const ParteMedida& p, float t) {
    int i = 0;
    while (i + 2 < p.n && p.aneis[i + 1].t < t) ++i;
    const AnelMedido& a = p.aneis[i];
    const AnelMedido& b = p.aneis[i + 1];
    const float u = std::clamp((t - a.t) / std::max(b.t - a.t, 1e-6f), 0.f, 1.f);
    AnelMedido r;
    auto mistura = [u](float x, float y) { return x + (y - x) * u; };
    r.t = t, r.df = mistura(a.df, b.df), r.dl = mistura(a.dl, b.dl), r.a0 = mistura(a.a0, b.a0);
    for (int k = 0; k < HARMONICOS; ++k) r.a[k] = mistura(a.a[k], b.a[k]), r.b[k] = mistura(a.b[k], b.b[k]);
    return r;
}

// Um anel pronto para virar vértices: centro, referencial e o raio em cada um dos lados.
struct Anel {
    Vec3f centro, eixo, frente, lado;
    std::vector<float> raio;
};

void referencial(Vec3f eixo, Vec3f& frente, Vec3f& lado) {
    frente = normalizar(Vec3f{0, 0, 1} - eixo * eixo.z);
    lado = cross(eixo, frente);
}

Anel anelMedido(const AnelMedido& a, Vec3f ponto, Vec3f eixo, int lados, bool espelhado) {
    Anel r;
    r.eixo = eixo;
    referencial(eixo, r.frente, r.lado);
    // No lado direito, o membro medido (esquerdo) é espelhado: o lado troca de sinal.
    const float sinal = espelhado ? -1.f : 1.f;
    r.centro = ponto + r.frente * a.df + r.lado * (a.dl * sinal);
    for (int k = 0; k < lados; ++k) r.raio.push_back(raioNoAnel(a, sinal * 2.f * PI * k / lados));
    return r;
}

// Raio da borda mantida em cada um dos lados do anel, visto do centro do anel (no plano dele).
std::vector<float> raiosDaBorda(const Borda& b, const std::vector<Vec3f>& pos, const Anel& anel, int lados) {
    struct Ponto { float ang, raio; };
    std::vector<Ponto> pts;
    for (uint32_t v : b.anel) {
        const Vec3f d = pos[v] - anel.centro;
        const float x = dot(d, anel.frente), y = dot(d, anel.lado);
        pts.push_back({std::atan2(y, x), std::sqrt(x * x + y * y)});
    }
    std::sort(pts.begin(), pts.end(), [](const Ponto& a, const Ponto& c) { return a.ang < c.ang; });
    std::vector<float> r(lados);
    for (int k = 0; k < lados; ++k) {
        float ang = 2.f * PI * k / lados;
        if (ang > PI) ang -= 2.f * PI;
        // vizinhos em ângulo (com a volta de -π para π)
        size_t j = 0;
        while (j < pts.size() && pts[j].ang < ang) ++j;
        const Ponto a = j ? pts[j - 1] : Ponto{pts.back().ang - 2.f * PI, pts.back().raio};
        const Ponto c = j < pts.size() ? pts[j] : Ponto{pts.front().ang + 2.f * PI, pts.front().raio};
        const float u = (ang - a.ang) / std::max(c.ang - a.ang, 1e-6f);
        r[k] = a.raio + (c.raio - a.raio) * u;
    }
    return r;
}

class Montador {
public:
    explicit Montador(MalhaPele& m) : m_(m) {}

    // Liga os anéis num tubo; tampa o começo (por dentro do tronco) se pedido e termina na borda.
    void tubo(const std::vector<Anel>& aneis, bool tampaInicio, const Borda* borda) {
        const int lados = int(aneis[0].raio.size());
        const uint32_t base = uint32_t(m_.v.size());
        for (const Anel& a : aneis)
            for (int k = 0; k < lados; ++k) {
                const float ang = 2.f * PI * k / lados;
                VertPele v;
                v.pos = a.centro + (a.frente * std::cos(ang) + a.lado * std::sin(ang)) * a.raio[k];
                m_.v.push_back(v);
            }
        auto p = [&](size_t i, int k) { return base + uint32_t(i * lados + (k % lados)); };
        // Ângulo crescendo de frente para lado (anti-horário em volta do eixo): (a, b, c) e (a, c, d)
        // ficam com a normal para fora.
        for (size_t i = 0; i + 1 < aneis.size(); ++i)
            for (int k = 0; k < lados; ++k) triangulo(p(i, k), p(i, k + 1), p(i + 1, k + 1)), triangulo(p(i, k), p(i + 1, k + 1), p(i + 1, k));
        if (tampaInicio) {
            const uint32_t centro = uint32_t(m_.v.size());
            VertPele c;
            c.pos = aneis[0].centro - aneis[0].eixo * .01f;
            m_.v.push_back(c);
            for (int k = 0; k < lados; ++k) triangulo(centro, p(0, k + 1), p(0, k));
        }
        if (borda) ziper(aneis.back(), base + uint32_t((aneis.size() - 1) * lados), lados, *borda);
    }

private:
    MalhaPele& m_;

    void triangulo(uint32_t a, uint32_t b, uint32_t c) {
        m_.idx.push_back(uint16_t(a));
        m_.idx.push_back(uint16_t(b));
        m_.idx.push_back(uint16_t(c));
    }

    // Costura o último anel do tubo (lados vértices) aos vértices da borda mantida, avançando sempre
    // quem tem o próximo ângulo (em volta do eixo) menor. A borda segue a própria ordem (as arestas
    // dela já pertencem à parte mantida); só escolhemos o sentido e o começo, perto do ângulo 0.
    void ziper(const Anel& anel, uint32_t primeiro, int lados, const Borda& borda) {
        const size_t nb = borda.anel.size();
        std::vector<float> ang(nb);
        for (size_t k = 0; k < nb; ++k) {
            const Vec3f d = m_.v[borda.anel[k]].pos - anel.centro;
            ang[k] = std::atan2(dot(d, anel.lado), dot(d, anel.frente));
        }
        auto passo = [&](size_t k) {  // diferença de ângulo de k para k+1, entre -π e π
            float d = ang[(k + 1) % nb] - ang[k];
            while (d > PI) d -= 2.f * PI;
            while (d < -PI) d += 2.f * PI;
            return d;
        };
        float volta = 0.f;
        for (size_t k = 0; k < nb; ++k) volta += passo(k);
        const bool inverter = volta < 0.f;
        // Começo: o vértice de menor ângulo positivo; ângulos acumulados a partir dele.
        size_t inicio = 0;
        for (size_t k = 0; k < nb; ++k) {
            auto positivo = [&](size_t q) { return ang[q] < 0 ? ang[q] + 2.f * PI : ang[q]; };
            if (positivo(k) < positivo(inicio)) inicio = k;
        }
        std::vector<std::pair<float, uint32_t>> b;
        float acumulado = ang[inicio] < 0 ? ang[inicio] + 2.f * PI : ang[inicio];
        for (size_t q = 0; q < nb; ++q) {
            const size_t k = inverter ? (inicio + nb - q) % nb : (inicio + q) % nb;
            b.push_back({acumulado, borda.anel[k]});
            const size_t seguinte = inverter ? (k + nb - 1) % nb : (k + 1) % nb;
            float d = ang[seguinte] - ang[k];
            while (d > PI) d -= 2.f * PI;
            while (d < -PI) d += 2.f * PI;
            acumulado += d;
        }
        size_t i = 0, j = 0;
        const size_t na = size_t(lados);
        auto angA = [&](size_t k) { return 2.f * PI * float(k) / float(lados); };
        auto angB = [&](size_t k) { return k < nb ? b[k].first : b[k - nb].first + 2.f * PI; };
        while (i < na || j < nb) {
            const uint32_t a0 = primeiro + uint32_t(i % na), a1 = primeiro + uint32_t((i + 1) % na);
            const uint32_t b0 = b[j % nb].second, b1 = b[(j + 1) % nb].second;
            if (j >= nb || (i < na && angA(i + 1) <= angB(j + 1))) {
                triangulo(a0, a1, b0);
                ++i;
            } else {
                triangulo(a0, b1, b0);
                ++j;
            }
        }
    }
};

// Anéis de uma parte ao longo de um eixo do hm08, com passo fixo. `de`..`ate` em t da parte.
void acrescentar(std::vector<Anel>& aneis, const ParteMedida& parte, Vec3f inicio, Vec3f fim, float de, float ate,
                 float passo, int lados, bool espelhado) {
    const Vec3f eixo = normalizar(fim - inicio);
    const float comprimento = len(fim - inicio) * (ate - de);
    const int n = std::max(2, int(std::ceil(comprimento / passo)));
    const bool continua = !aneis.empty();
    for (int i = continua ? 1 : 0; i <= n; ++i) {
        const float t = de + (ate - de) * float(i) / n;
        aneis.push_back(anelMedido(anelEm(parte, t), inicio + (fim - inicio) * t, eixo, lados, espelhado));
    }
}

// Os últimos anéis passam do contorno medido para o da borda mantida; o último vira a própria borda
// (o zíper liga o penúltimo a ela).
void encaixarNaBorda(std::vector<Anel>& aneis, const Borda& borda, const std::vector<Vec3f>& pos) {
    const int lados = int(aneis[0].raio.size());
    aneis.pop_back();  // o lugar do último anel é a borda
    Anel alvo = aneis.back();
    alvo.centro = borda.centro;
    alvo.raio = raiosDaBorda(borda, pos, alvo, lados);
    const size_t n = aneis.size();
    for (int k = 0; k < ANEIS_DE_TRANSICAO; ++k) {
        Anel& a = aneis[n - ANEIS_DE_TRANSICAO + k];
        const float u = float(k + 1) / (ANEIS_DE_TRANSICAO + 1);  // não chega a 1: o anel não encosta na borda
        a.centro = a.centro + (borda.centro - a.centro) * (u * u);
        const std::vector<float> rb = raiosDaBorda(borda, pos, a, lados);
        for (int q = 0; q < lados; ++q) a.raio[q] = a.raio[q] + (rb[q] - a.raio[q]) * u;
    }
}
}  // namespace

MalhaPele corpoProceduralCru(const PartesMantidas& base, int lados) {
    MalhaPele m;
    for (const Vec3f& p : base.pos) {
        VertPele v;
        v.pos = p;
        m.v.push_back(v);
    }
    for (uint32_t i : base.idx) m.idx.push_back(uint16_t(i));
    Montador montar(m);

    // Tronco com pescoço: um tubo vertical em x = 0, alinhado para o pescoço cair na borda da cabeça.
    {
        const ParteMedida& tronco = parteMedida(Parte::Tronco);
        const ParteMedida& pescoco = parteMedida(Parte::Pescoco);
        // Mesmas alturas da escultura (as duas têm 1,80 m); o eixo passa sob o centro da borda do pescoço.
        const float yBaseTronco = Y_TROCA_PARA_PESCOCO - tronco.comprimento + (1.512f - Y_TROCA_PARA_PESCOCO);
        const float z = base.pescoco.centro.z - pescoco.aneis[pescoco.n - 1].df;
        const Vec3f inicioTronco{0, yBaseTronco, z}, fimTronco{0, yBaseTronco + tronco.comprimento, z};
        const Vec3f fimPescoco{0, Y_EMENDA_PESCOCO, z}, inicioPescoco = fimPescoco - Vec3f{0, pescoco.comprimento, 0};
        std::vector<Anel> aneis;
        const float tTroca = (Y_TROCA_PARA_PESCOCO - inicioTronco.y) / tronco.comprimento;
        acrescentar(aneis, tronco, inicioTronco, fimTronco, 0.f, tTroca, PASSO_TRONCO, lados * 2, false);
        const float tPescoco = (Y_TROCA_PARA_PESCOCO + PASSO_TRONCO * .5f - inicioPescoco.y) / pescoco.comprimento;
        acrescentar(aneis, pescoco, inicioPescoco, fimPescoco, tPescoco, 1.f, PASSO_TRONCO * .5f, lados * 2, false);
        encaixarNaBorda(aneis, base.pescoco, base.pos);
        montar.tubo(aneis, true, &base.pescoco);
    }
    for (int lado = 0; lado < 2; ++lado) {
        const bool esp = lado == 1;
        {   // braço e antebraço, do ombro ao pulso
            const Vec3f ombro = espelhar(OMBRO_CRU, lado), cotovelo = espelhar(COTOVELO_CRU, lado);
            std::vector<Anel> aneis;
            acrescentar(aneis, parteMedida(Parte::Braco), ombro, cotovelo, 0.f, 1.f, PASSO_MEMBROS, lados, esp);
            acrescentar(aneis, parteMedida(Parte::Antebraco), cotovelo, base.pulso[lado].centro, 0.f, 1.f, PASSO_MEMBROS, lados, esp);
            encaixarNaBorda(aneis, base.pulso[lado], base.pos);
            montar.tubo(aneis, true, &base.pulso[lado]);
        }
        {   // coxa e canela, do quadril ao tornozelo
            const Vec3f quadril = espelhar(QUADRIL_CRU, lado), joelho = espelhar(JOELHO_CRU, lado);
            std::vector<Anel> aneis;
            acrescentar(aneis, parteMedida(Parte::Coxa), quadril, joelho, 0.f, 1.f, PASSO_MEMBROS, lados, esp);
            acrescentar(aneis, parteMedida(Parte::Canela), joelho, base.tornozelo[lado].centro, 0.f, 1.f, PASSO_MEMBROS, lados, esp);
            encaixarNaBorda(aneis, base.tornozelo[lado], base.pos);
            montar.tubo(aneis, true, &base.tornozelo[lado]);
        }
    }
    return m;
}
