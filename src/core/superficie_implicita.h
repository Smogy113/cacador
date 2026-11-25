#pragma once
#include <functional>
#include "core/body.h"

// Malha da superfície f(p) = 0 dentro de uma caixa (f negativa dentro, positiva fora), por
// tetraedros: cada cubo da grade vira 6 tetraedros em volta da mesma diagonal, então as faces
// vizinhas se dividem igual e a malha sai sem frestas. Vértices nas arestas da grade são
// compartilhados; os triângulos ficam virados para fora (pelo gradiente de f).
//
// Onde a superfície atravessa as faces da caixa, a malha fica aberta, com a borda exatamente no
// plano da face: é por ali que ela é costurada ao resto (o corpo do caçador usa isto na pelve).

struct GradeImplicita {
    Vec3f minimo, maximo;
    float passo;  // m, aresta dos cubos
};

// Acrescenta vértices (só posição) e triângulos ao fim da malha.
// `relaxar`: passadas que deslizam cada vértice de dentro para a média dos vizinhos e o devolvem
// à superfície; a grade deixa triângulos finos onde a superfície passa rente aos pontos dela. A
// borda desliza só dentro do plano da caixa em que está.
void malharImplicita(const std::function<float(Vec3f)>& f, const GradeImplicita& grade, MalhaPele& m, int relaxar = 0);
