#pragma once
// Anéis medidos na escultura de referência do caçador (gerados por tools/medir_referencia.py em
// corpo_perfis.inc; não editar à mão). Cada parte do corpo é um tubo: um eixo da junta de cima à
// de baixo e, ao longo dele, anéis com o contorno da pele.
//
// Referencial de cada anel (o mesmo na ferramenta e em corpo_procedural.cpp):
//   eixo  = da junta de cima para a de baixo (tronco e pescoço: de baixo para cima);
//   frente = a direção +z do personagem projetada no plano do anel;
//   lado  = eixo x frente.
// Um ponto do contorno: centro + (frente cos θ + lado sin θ) * raio(θ), com
// centro = ponto do eixo + frente * df + lado * dl e raio(θ) = a0 + Σ ak cos kθ + bk sin kθ.
// Braço e perna são os do lado esquerdo (+x), na média dos dois lados da escultura.

inline constexpr int HARMONICOS = 12;

struct AnelMedido {
    float t;          // 0..1 ao longo do eixo
    float df, dl;     // desvio do centro do contorno em relação ao eixo (m)
    float a0;         // raio médio (m)
    float a[HARMONICOS], b[HARMONICOS];
};

struct ParteMedida {
    const AnelMedido* aneis;
    int n;
    float comprimento;  // da junta de cima à de baixo, na escultura (m, altura 1,80)
};

enum class Parte { Tronco, Pescoco, Braco, Antebraco, Coxa, Canela };

const ParteMedida& parteMedida(Parte p);
float raioNoAnel(const AnelMedido& a, float theta);
