#include "core/superficie_implicita.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <vector>

namespace {
// Cantos do cubo: 0=(0,0,0) 1=(1,0,0) 2=(1,1,0) 3=(0,1,0) 4=(0,0,1) 5=(1,0,1) 6=(1,1,1) 7=(0,1,1).
constexpr int CANTO[8][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
// Seis tetraedros em volta da diagonal 0-6: cubos vizinhos dividem a face comum na mesma diagonal.
constexpr int TETRAEDRO[6][4] = {{0, 5, 1, 6}, {0, 1, 2, 6}, {0, 2, 3, 6}, {0, 3, 7, 6}, {0, 7, 4, 6}, {0, 4, 5, 6}};

class Malhador {
public:
    Malhador(const std::function<float(Vec3f)>& f, const GradeImplicita& g, MalhaPele& m) : f_(f), g_(g), m_(m) {
        for (int k = 0; k < 3; ++k) {
            const float lado = k == 0 ? g.maximo.x - g.minimo.x : (k == 1 ? g.maximo.y - g.minimo.y : g.maximo.z - g.minimo.z);
            n_[k] = std::max(1, int(std::lround(lado / g.passo)));
        }
        valores_.resize(size_t(n_[0] + 1) * (n_[1] + 1) * (n_[2] + 1));
        for (int z = 0; z <= n_[2]; ++z)
            for (int y = 0; y <= n_[1]; ++y)
                for (int x = 0; x <= n_[0]; ++x) valores_[indice(x, y, z)] = f_(ponto(x, y, z));
    }

    void malhar() {
        for (int z = 0; z < n_[2]; ++z)
            for (int y = 0; y < n_[1]; ++y)
                for (int x = 0; x < n_[0]; ++x) {
                    uint32_t canto[8];
                    for (int c = 0; c < 8; ++c) canto[c] = indice(x + CANTO[c][0], y + CANTO[c][1], z + CANTO[c][2]);
                    for (const auto& t : TETRAEDRO) tetraedro(canto[t[0]], canto[t[1]], canto[t[2]], canto[t[3]]);
                }
    }

private:
    const std::function<float(Vec3f)>& f_;
    const GradeImplicita& g_;
    MalhaPele& m_;
    int n_[3];
    std::vector<float> valores_;
    std::unordered_map<uint64_t, uint32_t> naAresta_;  // aresta da grade -> vértice

    uint32_t indice(int x, int y, int z) const { return uint32_t((z * (n_[1] + 1) + y) * (n_[0] + 1) + x); }
    Vec3f ponto(int x, int y, int z) const {
        // Os planos da caixa caem exatamente nos pontos da grade (a costura depende disso).
        auto eixo = [&](float lo, float hi, int i, int n) { return i == n ? hi : lo + (hi - lo) * float(i) / float(n); };
        return {eixo(g_.minimo.x, g_.maximo.x, x, n_[0]), eixo(g_.minimo.y, g_.maximo.y, y, n_[1]), eixo(g_.minimo.z, g_.maximo.z, z, n_[2])};
    }
    Vec3f ponto(uint32_t i) const {
        const int x = int(i % (n_[0] + 1)), y = int((i / (n_[0] + 1)) % (n_[1] + 1)), z = int(i / ((n_[0] + 1) * (n_[1] + 1)));
        return ponto(x, y, z);
    }
    bool dentro(uint32_t i) const { return valores_[i] < 0.f; }

    uint32_t vertice(uint32_t a, uint32_t b) {
        if (a > b) std::swap(a, b);
        const uint64_t chave = (uint64_t(a) << 32) | b;
        auto it = naAresta_.find(chave);
        if (it != naAresta_.end()) return it->second;
        const float fa = valores_[a], fb = valores_[b];
        const float t = fa / (fa - fb);
        VertPele v;
        v.pos = ponto(a) + (ponto(b) - ponto(a)) * t;
        m_.v.push_back(v);
        return naAresta_[chave] = uint32_t(m_.v.size() - 1);
    }

    Vec3f gradiente(Vec3f p) const {
        const float h = g_.passo * .25f;
        return {f_(p + Vec3f{h, 0, 0}) - f_(p - Vec3f{h, 0, 0}), f_(p + Vec3f{0, h, 0}) - f_(p - Vec3f{0, h, 0}),
                f_(p + Vec3f{0, 0, h}) - f_(p - Vec3f{0, 0, h})};
    }

    void triangulo(uint32_t a, uint32_t b, uint32_t c) {
        const Vec3f pa = m_.v[a].pos, pb = m_.v[b].pos, pc = m_.v[c].pos;
        // Triângulos de área quase zero (a superfície passando rente a um ponto da grade) ficam: eles
        // não aparecem, mas tirá-los abriria buracos na malha.
        const Vec3f n = cross(pb - pa, pc - pa);
        if (dot(n, gradiente((pa + pb + pc) * (1.f / 3.f))) < 0.f) std::swap(b, c);
        m_.idx.insert(m_.idx.end(), {uint16_t(a), uint16_t(b), uint16_t(c)});
    }

    void tetraedro(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
        const uint32_t q[4] = {a, b, c, d};
        uint32_t in[4], out[4];
        int ni = 0, no = 0;
        for (uint32_t v : q) (dentro(v) ? in[ni++] : out[no++]) = v;
        if (ni == 0 || ni == 4) return;
        if (ni == 1) triangulo(vertice(in[0], out[0]), vertice(in[0], out[1]), vertice(in[0], out[2]));
        else if (ni == 3) triangulo(vertice(out[0], in[0]), vertice(out[0], in[1]), vertice(out[0], in[2]));
        else {  // dois dentro, dois fora: um quadrilátero
            const uint32_t p0 = vertice(in[0], out[0]), p1 = vertice(in[0], out[1]);
            const uint32_t p2 = vertice(in[1], out[1]), p3 = vertice(in[1], out[0]);
            triangulo(p0, p1, p2);
            triangulo(p0, p2, p3);
        }
    }
};

float& componente(Vec3f& p, int eixo) { return eixo == 0 ? p.x : (eixo == 1 ? p.y : p.z); }

// Passadas de relaxamento nos vértices que a malha ganhou a partir de `primeiroVertice`: cada um vai
// metade do caminho até a média dos vizinhos e volta para f = 0 por Newton. Os da borda (arestas que
// só um triângulo usa) seguem só os vizinhos da borda e deslizam dentro do plano da caixa em que
// estão: a borda continua exatamente no plano, mas sai da corda da grade e fica bem espaçada.
void relaxar(const std::function<float(Vec3f)>& f, const GradeImplicita& grade, MalhaPele& m, size_t primeiroVertice,
             size_t primeiroIndice, int vezes) {
    const size_t n = m.v.size() - primeiroVertice;
    std::map<std::pair<uint32_t, uint32_t>, int> uso;
    for (size_t i = primeiroIndice; i + 2 < m.idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.idx[i + k], b = m.idx[i + (k + 1) % 3];
            if (a != b) ++uso[{std::min(a, b), std::max(a, b)}];
        }
    std::vector<std::vector<uint32_t>> vizinhos(n), vizinhosNaBorda(n);
    for (const auto& [aresta, vezesUsada] : uso) {
        const auto [a, b] = aresta;
        auto& lista = vezesUsada == 1 ? vizinhosNaBorda : vizinhos;
        lista[a - primeiroVertice].push_back(b);
        lista[b - primeiroVertice].push_back(a);
    }
    // Eixo do plano da caixa em que cada vértice da borda está (-1: não está na borda).
    std::vector<int> plano(n, -1);
    for (size_t i = 0; i < n; ++i) {
        if (vizinhosNaBorda[i].empty()) continue;
        Vec3f p = m.v[primeiroVertice + i].pos, lo = grade.minimo, hi = grade.maximo;
        for (int e = 0; e < 3; ++e)
            if (std::abs(componente(p, e) - componente(lo, e)) < 1e-6f || std::abs(componente(p, e) - componente(hi, e)) < 1e-6f) plano[i] = e;
    }
    const float h = grade.passo * .1f;
    auto gradiente = [&](Vec3f p) {
        return Vec3f{f(p + Vec3f{h, 0, 0}) - f(p - Vec3f{h, 0, 0}), f(p + Vec3f{0, h, 0}) - f(p - Vec3f{0, h, 0}),
                     f(p + Vec3f{0, 0, h}) - f(p - Vec3f{0, 0, h})} * (.5f / h);
    };
    std::vector<Vec3f> novo(n);
    for (int passada = 0; passada < vezes; ++passada) {
        for (size_t i = 0; i < n; ++i) {
            Vec3f p = m.v[primeiroVertice + i].pos;
            novo[i] = p;
            const bool naBorda = !vizinhosNaBorda[i].empty();
            if (naBorda && plano[i] < 0) continue;  // borda fora dos planos da caixa: não mexe
            const auto& viz = naBorda ? vizinhosNaBorda[i] : vizinhos[i];
            if (viz.empty()) continue;
            const float fixo = naBorda ? componente(p, plano[i]) : 0.f;
            Vec3f media{};
            for (uint32_t v : viz) media = media + m.v[v].pos;
            p = p + (media * (1.f / float(viz.size())) - p) * .5f;
            for (int k = 0; k < 3; ++k) {
                Vec3f g = gradiente(p);
                if (naBorda) componente(g, plano[i]) = 0.f;
                const float g2 = dot(g, g);
                if (g2 < 1e-12f) break;
                p = p - g * (f(p) / g2);
            }
            if (naBorda) componente(p, plano[i]) = fixo;
            novo[i] = p;
        }
        for (size_t i = 0; i < n; ++i) m.v[primeiroVertice + i].pos = novo[i];
    }
}
}  // namespace

void malharImplicita(const std::function<float(Vec3f)>& f, const GradeImplicita& grade, MalhaPele& m, int vezesRelaxar) {
    const size_t primeiroVertice = m.v.size(), primeiroIndice = m.idx.size();
    Malhador(f, grade, m).malhar();
    if (vezesRelaxar > 0) relaxar(f, grade, m, primeiroVertice, primeiroIndice, vezesRelaxar);
}
