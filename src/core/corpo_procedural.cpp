#include "core/corpo_procedural.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include "core/corpo_perfis.h"
#include "core/superficie_implicita.h"

namespace {
constexpr float PI = 3.14159265f;
// m entre anéis na malha final. As pernas mudam devagar ao longo do comprimento e aguentam mais.
constexpr float PASSO_TRONCO = .02f, PASSO_BRACOS = .025f, PASSO_PERNAS = .03f;
constexpr int ANEIS_DE_TRANSICAO = 3;  // na ponta, o contorno medido vira o da borda mantida aos poucos
// Tronco e pescoço medidos na escultura (tools/medir_referencia.py): o tronco vai até o alto dos
// ombros e o pescoço começa um pouco abaixo dali. Perto do topo do tronco os anéis passam de um
// para o outro aos poucos; trocar de uma vez deixava um degrau no alto do trapézio (o último anel do
// tronco ainda pega o ombro, o primeiro do pescoço não). Não antes: embaixo, os anéis do pescoço
// foram medidos ainda entre os ombros, cortados no raio máximo, e afundavam as costas.
constexpr float Y_TRONCO_PARA_PESCOCO_DE = 1.495f, Y_TRONCO_PARA_PESCOCO_ATE = 1.515f;

Vec3f espelhar(Vec3f p, int lado) { return {lado ? -p.x : p.x, p.y, p.z}; }

// Anel entre dois anéis medidos (u = 0 é `a`, 1 é `b`).
AnelMedido misturar(const AnelMedido& a, const AnelMedido& b, float u) {
    AnelMedido r;
    auto mistura = [u](float x, float y) { return x + (y - x) * u; };
    r.t = mistura(a.t, b.t), r.df = mistura(a.df, b.df), r.dl = mistura(a.dl, b.dl), r.a0 = mistura(a.a0, b.a0);
    for (int k = 0; k < HARMONICOS; ++k) r.a[k] = mistura(a.a[k], b.a[k]), r.b[k] = mistura(a.b[k], b.b[k]);
    return r;
}

// Anel medido no ponto t da parte (interpolado entre os dois vizinhos).
AnelMedido anelEm(const ParteMedida& p, float t) {
    int i = 0;
    while (i + 2 < p.n && p.aneis[i + 1].t < t) ++i;
    const AnelMedido& a = p.aneis[i];
    const AnelMedido& b = p.aneis[i + 1];
    AnelMedido r = misturar(a, b, std::clamp((t - a.t) / std::max(b.t - a.t, 1e-6f), 0.f, 1.f));
    r.t = t;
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

    // Liga os anéis num tubo que termina na borda `fim`. O começo é costurado à borda `inicio` ou,
    // sem ela, tampado (os anéis já encolhem para dentro do tronco: arredondarInicio).
    void tubo(const std::vector<Anel>& aneis, const Borda* inicio, const Borda& fim) {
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
        if (inicio) {
            ziper(aneis.front(), base, lados, *inicio, true);
        } else {  // o primeiro anel já é o menor do fundo arredondado
            const uint32_t centro = uint32_t(m_.v.size());
            VertPele c;
            c.pos = aneis[0].centro - aneis[0].eixo * .004f;
            m_.v.push_back(c);
            for (int k = 0; k < lados; ++k) triangulo(centro, p(0, k + 1), p(0, k));
        }
        ziper(aneis.back(), base + uint32_t((aneis.size() - 1) * lados), lados, fim, false);
    }

private:
    MalhaPele& m_;

    void triangulo(uint32_t a, uint32_t b, uint32_t c) {
        m_.idx.push_back(uint16_t(a));
        m_.idx.push_back(uint16_t(b));
        m_.idx.push_back(uint16_t(c));
    }

    // Costura um anel da ponta do tubo (lados vértices) aos vértices de uma borda, avançando sempre
    // quem tem o próximo ângulo (em volta do eixo) menor. A borda segue a própria ordem (as arestas
    // dela já pertencem à outra malha); só escolhemos o sentido e o começo, perto do ângulo 0.
    // `noInicio`: a borda fica antes do anel (no começo do tubo), e os triângulos viram ao contrário.
    void ziper(const Anel& anel, uint32_t primeiro, int lados, const Borda& borda, bool noInicio) {
        auto tri = [&](uint32_t a, uint32_t b, uint32_t c) { noInicio ? triangulo(a, c, b) : triangulo(a, b, c); };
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
                tri(a0, a1, b0);
                ++i;
            } else {
                tri(a0, b1, b0);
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

// O começo do braço fecha arredondado, como meia elipse: os anéis encolhem para dentro do ombro.
// Uma tampa reta aparecia como um disco.
void arredondarInicio(std::vector<Anel>& aneis, float profundidade) {
    constexpr int ANEIS_DO_FUNDO = 4;
    const Anel primeiro = aneis.front();
    std::vector<Anel> fundo;
    for (int k = ANEIS_DO_FUNDO; k >= 1; --k) {
        const float f = float(k) / (ANEIS_DO_FUNDO + 1);  // 0 = anel medido, 1 = ponta
        Anel a = primeiro;
        a.centro = primeiro.centro - primeiro.eixo * (profundidade * f);
        const float encolhe = std::sqrt(1.f - f * f);
        for (float& r : a.raio) r *= encolhe;
        fundo.push_back(a);
    }
    aneis.insert(aneis.begin(), fundo.begin(), fundo.end());
}

// ---- Pelve ----------------------------------------------------------------------------------
// Onde o tronco se divide nas coxas, anéis não servem (o contorno deixa de ser um laço só). Ali o
// corpo é uma superfície implícita: embaixo, as duas coxas medidas; em cima, o tronco medido; no
// meio, os dois campos de distância se misturam aos poucos pela altura. A mistura passa de uma forma
// à outra sem a aba nem o vinco que uma união de tubos tampados deixava. A faixa é malhada entre
// dois planos horizontais e costurada em cima ao tronco e embaixo às coxas.
constexpr float Y_BASE_PELVE = .84f, Y_TOPO_PELVE = .93f;  // planos da faixa, no espaço cru
constexpr float PASSO_PELVE = .03f;                       // aresta da grade da faixa
constexpr float Y_SO_COXAS = .86f, Y_SO_TRONCO = .92f;     // a mistura acontece entre essas alturas
constexpr float FUSAO_ENTRE_COXAS = .015f;                 // união suave das coxas, na virilha

// Tubo medido como campo de distância (aproximada): negativo dentro. Antes de `tMinimo` e depois do
// fim ele continua com o anel da ponta.
struct TuboMedido {
    const ParteMedida* parte;
    Vec3f inicio, fim;
    bool espelhado;
    float tMinimo = 0.f;

    float distancia(Vec3f p) const {
        const Vec3f eixo = normalizar(fim - inicio);
        const float comprimento = len(fim - inicio);
        const float t = std::clamp(dot(p - inicio, eixo) / comprimento, tMinimo, 1.f);
        const AnelMedido a = anelEm(*parte, t);
        Vec3f frente, lado;
        referencial(eixo, frente, lado);
        const float sinal = espelhado ? -1.f : 1.f;
        const Vec3f d = p - (inicio + eixo * (t * comprimento) + frente * a.df + lado * (a.dl * sinal));
        const float x = dot(d, frente), y = dot(d, lado);
        return std::sqrt(x * x + y * y) - raioNoAnel(a, sinal * std::atan2(y, x));
    }
};

// União suave (mínimo polinomial): igual ao mínimo quando as duas distâncias diferem mais que k.
float uniaoSuave(float a, float b, float k) {
    const float h = std::clamp(.5f + .5f * (b - a) / k, 0.f, 1.f);
    return b + (a - b) * h - k * h * (1.f - h);
}

// Malha a faixa da pelve no fim de `m` e devolve as três bordas abertas dela: [0] em cima (para o
// tronco), [1] e [2] embaixo (coxa esquerda e direita).
std::array<Borda, 3> malharPelve(MalhaPele& m, const TuboMedido& tronco, const TuboMedido (&coxas)[2]) {
    const size_t primeiroIndice = m.idx.size();
    auto campo = [&](Vec3f p) {
        // As coxas entre si se unem com pouca suavização: mais que isso encheria o vão entre elas.
        const float pernas = uniaoSuave(coxas[0].distancia(p), coxas[1].distancia(p), FUSAO_ENTRE_COXAS);
        float u = std::clamp((p.y - Y_SO_COXAS) / (Y_SO_TRONCO - Y_SO_COXAS), 0.f, 1.f);
        u = u * u * (3.f - 2.f * u);
        return pernas + (tronco.distancia(p) - pernas) * u;
    };
    // A caixa sobra em x e z: a superfície só pode sair pelos planos de cima e de baixo.
    malharImplicita(campo, {{-.30f, Y_BASE_PELVE, -.25f}, {.30f, Y_TOPO_PELVE, .28f}, PASSO_PELVE}, m, 8);
    const std::vector<uint32_t> idx(m.idx.begin() + std::ptrdiff_t(primeiroIndice), m.idx.end());
    std::vector<Vec3f> pos;
    for (const VertPele& v : m.v) pos.push_back(v.pos);
    const auto lacos = lacosDeBorda(idx);
    std::array<Borda, 3> bordas;
    for (const auto& laco : lacos) {
        const Borda b = bordaDe(laco, pos, {0, 1, 0});
        if (b.centro.y > (Y_BASE_PELVE + Y_TOPO_PELVE) * .5f) bordas[0] = b;
        else bordas[b.centro.x > 0.f ? 1 : 2] = b;
    }
    // Uma mudança nas medidas ou nas constantes acima pode fundir as coxas no plano de baixo ou
    // abrir a faixa por um lado da caixa; sem as três bordas não há onde costurar os tubos.
    if (lacos.size() != 3 || std::any_of(bordas.begin(), bordas.end(), [](const Borda& b) { return b.anel.empty(); }))
        throw std::logic_error("pelve: a faixa implicita precisa abrir em 3 bordas (o tronco em cima e uma coxa de "
                               "cada lado embaixo); confira Y_SO_COXAS, FUSAO_ENTRE_COXAS e os planos da faixa");
    return bordas;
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

MalhaPele corpoProceduralCru(const PartesMantidas& base) {
    constexpr int lados = LADOS_DOS_MEMBROS;
    MalhaPele m;
    for (const Vec3f& p : base.pos) {
        VertPele v;
        v.pos = p;
        m.v.push_back(v);
    }
    for (uint32_t i : base.idx) m.idx.push_back(uint16_t(i));
    Montador montar(m);

    // Tronco com pescoço: um tubo vertical em x = 0, alinhado para o pescoço cair na borda da cabeça.
    // Mesmas alturas da escultura (as duas têm 1,80 m). A profundidade vem do quadril, onde o tronco
    // encontra as pernas; o pescoço se ajusta à cabeça nos últimos anéis (encaixarNaBorda).
    const ParteMedida& tronco = parteMedida(Parte::Tronco);
    const ParteMedida& pescoco = parteMedida(Parte::Pescoco);
    const ReferenciaDoTronco& ref = referenciaDoTronco();
    const float yBaseTronco = ref.yTopo - tronco.comprimento;
    const float z = QUADRIL_CRU.z + ref.zEixoMenosQuadril;
    const Vec3f inicioTronco{0, yBaseTronco, z}, fimTronco{0, yBaseTronco + tronco.comprimento, z};
    // As coxas começam na altura do quadril da escultura, logo abaixo do fim do tronco (é dali que
    // os anéis da coxa foram medidos), na mesma largura; a profundidade é a do quadril do hm08.
    auto quadril = [&](int lado) { return espelhar(Vec3f{ref.xQuadril, ref.yQuadril, QUADRIL_CRU.z}, lado); };

    // Pelve: a faixa implícita entre o tronco e as coxas, com as bordas onde os tubos se costuram.
    const TuboMedido troncoMedido{&tronco, inicioTronco, fimTronco, false};
    // Acima de Y_SO_COXAS a escultura já é um contorno só: os primeiros anéis da coxa foram medidos
    // dentro da pelve fundida e são mais largos que a coxa. O campo da coxa para no último anel abaixo.
    const float tCoxaSeparada = (ref.yQuadril - Y_SO_COXAS) / (ref.yQuadril - JOELHO_CRU.y);
    TuboMedido coxas[2];
    for (int lado = 0; lado < 2; ++lado)
        coxas[lado] = {&parteMedida(Parte::Coxa), quadril(lado), espelhar(JOELHO_CRU, lado), lado == 1, tCoxaSeparada};
    const std::array<Borda, 3> pelve = malharPelve(m, troncoMedido, coxas);

    {   // tronco e pescoço, da faixa da pelve até a cabeça: anéis horizontais em x = 0
        const float yInicioPescoco = Y_EMENDA_PESCOCO - pescoco.comprimento;
        std::vector<Anel> aneis;
        // Passo do tronco até perto do pescoço; dali, metade (o pescoço muda mais depressa).
        for (float y = Y_TOPO_PELVE + PASSO_TRONCO * .5f; y < Y_EMENDA_PESCOCO + 1e-4f;
             y += y < Y_TRONCO_PARA_PESCOCO_DE - PASSO_TRONCO * .5f ? PASSO_TRONCO : PASSO_TRONCO * .5f) {
            const AnelMedido doTronco = anelEm(tronco, (y - yBaseTronco) / tronco.comprimento);
            const AnelMedido doPescoco = anelEm(pescoco, (y - yInicioPescoco) / pescoco.comprimento);
            float u = std::clamp((y - Y_TRONCO_PARA_PESCOCO_DE) / (Y_TRONCO_PARA_PESCOCO_ATE - Y_TRONCO_PARA_PESCOCO_DE), 0.f, 1.f);
            u = u * u * (3.f - 2.f * u);
            aneis.push_back(anelMedido(misturar(doTronco, doPescoco, u), {0, y, z}, {0, 1, 0}, LADOS_DO_TRONCO, false));
        }
        encaixarNaBorda(aneis, base.pescoco, base.pos);
        montar.tubo(aneis, &pelve[0], base.pescoco);
    }
    for (int lado = 0; lado < 2; ++lado) {
        const bool esp = lado == 1;
        {   // braço e antebraço, do ombro ao pulso
            const Vec3f ombro = espelhar(OMBRO_CRU, lado), cotovelo = espelhar(COTOVELO_CRU, lado);
            std::vector<Anel> aneis;
            acrescentar(aneis, parteMedida(Parte::Braco), ombro, cotovelo, 0.f, 1.f, PASSO_BRACOS, lados, esp);
            acrescentar(aneis, parteMedida(Parte::Antebraco), cotovelo, base.pulso[lado].centro, 0.f, 1.f, PASSO_BRACOS, lados, esp);
            encaixarNaBorda(aneis, base.pulso[lado], base.pos);
            arredondarInicio(aneis, .04f);  // dentro do ombro
            montar.tubo(aneis, nullptr, base.pulso[lado]);
        }
        {   // coxa e canela, da faixa da pelve ao tornozelo
            const Vec3f joelho = espelhar(JOELHO_CRU, lado);
            // O primeiro anel fica inteiro abaixo da faixa (ele é inclinado com a coxa).
            const float tInicio = (quadril(lado).y - (Y_BASE_PELVE - .02f)) / (quadril(lado).y - joelho.y);
            std::vector<Anel> aneis;
            acrescentar(aneis, parteMedida(Parte::Coxa), quadril(lado), joelho, tInicio, 1.f, PASSO_PERNAS, lados, esp);
            acrescentar(aneis, parteMedida(Parte::Canela), joelho, base.tornozelo[lado].centro, 0.f, 1.f, PASSO_PERNAS, lados, esp);
            encaixarNaBorda(aneis, base.tornozelo[lado], base.pos);
            montar.tubo(aneis, &pelve[1 + lado], base.tornozelo[lado]);
        }
    }
    return m;
}
