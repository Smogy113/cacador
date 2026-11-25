#include "core/corpo_perfis.h"
#include <cmath>

namespace {
#include "core/corpo_perfis.inc"

template <size_t N>
constexpr ParteMedida parte(const AnelMedido (&aneis)[N], float comprimento) {
    return {aneis, int(N), comprimento};
}
}  // namespace

const ParteMedida& parteMedida(Parte p) {
    static const ParteMedida partes[] = {
        parte(ANEIS_TRONCO, COMPRIMENTO_TRONCO), parte(ANEIS_PESCOCO, COMPRIMENTO_PESCOCO),
        parte(ANEIS_BRACO, COMPRIMENTO_BRACO),   parte(ANEIS_ANTEBRACO, COMPRIMENTO_ANTEBRACO),
        parte(ANEIS_COXA, COMPRIMENTO_COXA),     parte(ANEIS_CANELA, COMPRIMENTO_CANELA),
    };
    return partes[int(p)];
}

const ReferenciaDoTronco& referenciaDoTronco() { return REFERENCIA_DO_TRONCO; }

float raioNoAnel(const AnelMedido& a, float theta) {
    float r = a.a0;
    for (int k = 1; k <= HARMONICOS; ++k) r += a.a[k - 1] * std::cos(k * theta) + a.b[k - 1] * std::sin(k * theta);
    return r;
}
