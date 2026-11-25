"""Mede a escultura de referência do caçador e grava os anéis do corpo procedural.

Uso (Blender sem janela, tudo local):
    blender.exe --background --factory-startup --python tools/medir_referencia.py -- \
        <escultura.glb> src/core/corpo_perfis.inc

A escultura não entra no repositório: só os números que saem daqui (ver src/core/corpo_perfis.h
para o referencial de cada anel). O relatório no fim mostra o erro do ajuste em mm por parte;
se passar de ~3 mm, aumente HARMONICOS (aqui e no .h) ou diminua PASSO.
"""

import math
import sys

import bpy
import numpy as np

HARMONICOS = 12          # igual a corpo_perfis.h
PASSO = 0.015            # m entre fatias
ALTURA = 1.80            # m, a altura da base humana do jogo
AMOSTRAS_ANGULO = 256
Y_EMENDA_PESCOCO = 1.55  # igual a base_partes.h (a cabeça é a do hm08)


# ---------------------------------------------------------------- malha

def carregar(caminho):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=caminho)
    ob = [o for o in bpy.context.scene.objects if o.type == 'MESH'][0]
    me = ob.data
    me.calc_loop_triangles()
    v = np.empty(len(me.vertices) * 3, dtype=np.float64)
    me.vertices.foreach_get("co", v)
    v = v.reshape(-1, 3)
    m = np.array(ob.matrix_world)
    v = v @ m[:3, :3].T + m[:3, 3]
    t = np.empty(len(me.loop_triangles) * 3, dtype=np.int64)
    me.loop_triangles.foreach_get("vertices", t)
    return v, t.reshape(-1, 3)


def alinhar(v):
    """Blender (z para cima) -> jogo: y para cima, frente +z, pés em y = 0, altura 1,80, x centrado."""
    cima = np.array([0.0, 0.0, 1.0])
    base = v[:, 2].min()
    altura = v[:, 2].max() - base
    # A frente é para onde os dedos dos pés apontam: o pé passa à frente do tornozelo.
    pe = v[v[:, 2] < base + altura * 0.03]
    tornozelo = v[(v[:, 2] > base + altura * 0.05) & (v[:, 2] < base + altura * 0.07)]
    sinal = 1.0 if pe[:, 1].mean() > tornozelo[:, 1].mean() else -1.0
    frente = np.array([0.0, sinal, 0.0])
    lado = np.cross(cima, frente)  # x do jogo
    out = np.stack([v @ lado, v @ cima, v @ frente], axis=1)
    out[:, 1] -= out[:, 1].min()
    out *= ALTURA / out[:, 1].max()
    out[:, 0] -= (out[:, 0].min() + out[:, 0].max()) * 0.5
    return out


# ---------------------------------------------------------------- fatias

def fatia(v, tri, ponto, eixo):
    """Contornos da malha no plano (ponto, eixo): lista de laços, cada um uma lista de pontos 3D."""
    d = (v - ponto) @ eixo
    dt = d[tri]
    cruza = (dt.min(axis=1) < 0) & (dt.max(axis=1) > 0)
    tris = tri[cruza]
    segmentos = []
    for t in tris:
        pts, chaves = [], []
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            da, db = d[a], d[b]
            if (da < 0) != (db < 0):
                if a > b:  # mesma aresta, mesmo cálculo: o ponto sai idêntico dos dois lados
                    a, b, da, db = b, a, db, da
                s = da / (da - db)
                p = v[a] + (v[b] - v[a]) * s
                pts.append(p)
                # O .glb duplica vértices nas costuras de UV: a chave é a posição, não o índice.
                chaves.append(tuple(np.round(p * 1e5).astype(np.int64)))
        if len(pts) == 2:
            segmentos.append((chaves[0], chaves[1], pts[0], pts[1]))
    # Liga os segmentos pelas arestas da malha que eles compartilham.
    vizinhos, ponto_de = {}, {}
    for c0, c1, p0, p1 in segmentos:
        vizinhos.setdefault(c0, []).append(c1)
        vizinhos.setdefault(c1, []).append(c0)
        ponto_de[c0], ponto_de[c1] = p0, p1
    lacos, vistos = [], set()
    for inicio in vizinhos:
        if inicio in vistos:
            continue
        laco, atual, anterior = [], inicio, None
        while atual not in vistos:
            vistos.add(atual)
            laco.append(ponto_de[atual])
            prox = [n for n in vizinhos[atual] if n != anterior and n not in vistos]
            if not prox:
                break
            anterior, atual = atual, prox[0]
        if len(laco) >= 12:
            lacos.append(np.array(laco))
    return lacos


def referencial(eixo):
    frente = np.array([0.0, 0.0, 1.0]) - eixo * eixo[2]
    frente /= np.linalg.norm(frente)
    return frente, np.cross(eixo, frente)


def contorno_em_volta(lacos, ponto, frente, lado):
    """O laço que envolve o ponto do eixo (no plano), em coordenadas (frente, lado)."""
    melhor = None
    for laco in lacos:
        q = np.stack([(laco - ponto) @ frente, (laco - ponto) @ lado], axis=1)
        ang = np.arctan2(q[:, 1], q[:, 0])
        voltas = np.sum(np.angle(np.exp(1j * np.diff(np.append(ang, ang[0]))))) / (2 * math.pi)
        if abs(round(voltas)) == 1:
            area = abs(np.sum(q[:, 0] * np.roll(q[:, 1], -1) - np.roll(q[:, 0], -1) * q[:, 1])) * 0.5
            if melhor is None or area > melhor[0]:
                melhor = (area, q)
    return None if melhor is None else melhor[1]


def raios(q, centro):
    """Raio do contorno em AMOSTRAS_ANGULO direções a partir do centro (o ponto mais de fora)."""
    p = q - centro
    angs = np.linspace(0, 2 * math.pi, AMOSTRAS_ANGULO, endpoint=False)
    r = np.zeros(AMOSTRAS_ANGULO)
    a, b = p, np.roll(p, -1, axis=0)
    for i, th in enumerate(angs):
        dirv = np.array([math.cos(th), math.sin(th)])
        e = b - a
        den = dirv[0] * e[:, 1] - dirv[1] * e[:, 0]
        ok = np.abs(den) > 1e-12
        t = (a[ok, 0] * e[ok, 1] - a[ok, 1] * e[ok, 0]) / den[ok]
        s = (a[ok, 0] * dirv[1] - a[ok, 1] * dirv[0]) / den[ok]
        validos = t[(s >= 0) & (s <= 1) & (t > 0)]
        r[i] = validos.max() if len(validos) else 0.0
    return angs, r


def fourier(angs, r):
    a0 = r.mean()
    a = [2 * np.mean(r * np.cos(k * angs)) for k in range(1, HARMONICOS + 1)]
    b = [2 * np.mean(r * np.sin(k * angs)) for k in range(1, HARMONICOS + 1)]
    rec = a0 + sum(a[k - 1] * np.cos(k * angs) + b[k - 1] * np.sin(k * angs) for k in range(1, HARMONICOS + 1))
    return a0, a, b, rec - r


def limitar(angs, r, raio_max, meia_largura):
    """Corta o que é de outra parte: raio máximo (membros perto da junta pegam o tronco) e largura
    lateral máxima (o tronco na altura das axilas pega os braços, que têm tubo próprio)."""
    # Onde o membro encosta no tronco (braço no flanco, coxa na pelve), o corte vira um anel só e o
    # lado de dentro do membro some: esses ângulos passam do raio máximo. Eles são preenchidos com
    # a interpolação dos ângulos vizinhos, que são do próprio membro.
    perdidos = (r <= 0) | (r > raio_max)
    if perdidos.any() and (~perdidos).sum() >= 8:
        bons = np.where(~perdidos)[0]
        periodo = 2 * math.pi
        r = r.copy()
        r[perdidos] = np.interp(angs[perdidos], angs[bons], r[bons], period=periodo)
    r = np.minimum(r, raio_max)
    if meia_largura is not None:
        s = np.abs(np.sin(angs))
        r = np.where(s > 1e-3, np.minimum(r, meia_largura / np.maximum(s, 1e-3)), r)
    return r


def medir_parte(v, tri, inicio, fim, espelhar=False, raio_max=0.30, meia_largura=None):
    """Anéis de inicio a fim (juntas). espelhar: mede o lado direito como se fosse o esquerdo."""
    if espelhar:
        v = v * np.array([-1.0, 1.0, 1.0])
    eixo = fim - inicio
    comprimento = float(np.linalg.norm(eixo))
    eixo /= comprimento
    frente, lado = referencial(eixo)
    n = max(8, int(round(comprimento / PASSO)) + 1)
    aneis, erros = [], []
    for i in range(n):
        t = i / (n - 1)
        # As pontas exatas caem na junta, onde o corte pega o vizinho: mede um pouco para dentro.
        tm = min(max(t, 0.02), 0.98)
        ponto = inicio + eixo * comprimento * tm
        q = contorno_em_volta(fatia(v, tri, ponto, eixo), ponto, frente, lado)
        if q is None:
            aneis.append(None)  # junta: o corte não fecha um anel só; usa o vizinho medido (abaixo)
            continue
        # O centro do anel vem dos pontos perto do eixo: se o corte juntou o membro com o tronco,
        # a média do laço inteiro cairia dentro do tronco.
        perto = q[np.linalg.norm(q, axis=1) < raio_max * 1.3]
        centro = perto.mean(axis=0) if len(perto) >= 8 else q.mean(axis=0)
        angs, r = raios(q, centro)
        r = limitar(angs, r, raio_max, None if meia_largura is None else meia_largura - centro[1])
        a0, a, b, erro = fourier(angs, r)
        aneis.append((t, float(centro[0]), float(centro[1]), a0, a, b))
        erros.append(erro)
    medidos = [i for i, a in enumerate(aneis) if a is not None]
    if len(medidos) < n * 0.7:
        raise RuntimeError(f"só {len(medidos)} de {n} anéis fecharam: confira as juntas")
    for i, a in enumerate(aneis):
        if a is None:
            vizinho = aneis[min(medidos, key=lambda k: abs(k - i))]
            aneis[i] = (i / (n - 1),) + vizinho[1:]
    print(f"  {n - len(medidos)} anéis copiados do vizinho")
    erros = np.concatenate(erros)
    return aneis, comprimento, float(np.sqrt(np.mean(erros ** 2))), float(np.abs(erros).max())


def media(e, d):
    """Média de dois lados medidos com o mesmo número de anéis."""
    aneis = []
    for x, y in zip(e[0], d[0]):
        aneis.append((x[0], (x[1] + y[1]) / 2, (x[2] + y[2]) / 2, (x[3] + y[3]) / 2,
                      [(p + q) / 2 for p, q in zip(x[4], y[4])], [(p + q) / 2 for p, q in zip(x[5], y[5])]))
    return aneis, (e[1] + d[1]) / 2, max(e[2], d[2]), max(e[3], d[3])


# ---------------------------------------------------------------- juntas da escultura

def linha_central(pts, eixo, bins=40):
    s = pts @ eixo
    lo, hi = s.min(), s.max()
    linha = []
    for k in range(bins):
        m = (s >= lo + (hi - lo) * k / bins) & (s < lo + (hi - lo) * (k + 1) / bins)
        if m.sum() > 20:
            p = pts[m]
            linha.append((p.mean(axis=0), np.ptp(p, axis=0).max()))
    return linha


def juntas(v):
    # Virilha: a altura em que aparece pele no meio do corpo, entre as pernas.
    meio = v[np.abs(v[:, 0]) < 0.01]
    virilha = float(meio[:, 1].min())
    # Perna esquerda: pontos com 0 < x < 0,2 abaixo da virilha (as mãos em A-pose ficam mais para fora);
    # tornozelo = seção mais estreita perto do pé.
    perna = v[(v[:, 0] > 0.0) & (v[:, 0] < 0.2) & (v[:, 1] < virilha)]
    def centro_em_y(y, faixa=0.006):
        p = perna[np.abs(perna[:, 1] - y) < faixa]
        return p.mean(axis=0), np.ptp(p[:, 0]) + np.ptp(p[:, 2])
    ys = np.arange(0.06, 0.20, 0.005)
    y_tornozelo = float(min(ys, key=lambda y: centro_em_y(y)[1]))
    tornozelo = centro_em_y(y_tornozelo)[0]
    quadril = centro_em_y(virilha - 0.01)[0] + np.array([0.0, 0.08, 0.0])
    joelho = centro_em_y(y_tornozelo + (quadril[1] - y_tornozelo) * 0.47)[0]
    # Braço esquerdo: pontos além da cintura; pulso = seção mais estreita antes da mão.
    cintura = v[(np.abs(v[:, 1] - (virilha + 0.22)) < 0.005) & (np.abs(v[:, 0]) < 0.22)]
    meia_cintura = float(np.abs(cintura[:, 0]).max())
    braco = v[(v[:, 0] > meia_cintura + 0.06) & (v[:, 1] > virilha - 0.2)]
    # Ombro: abaixo do acrômio (o alto do ombro), no meio da espessura do corpo ali.
    faixa = v[(v[:, 0] > 0.15) & (v[:, 0] < 0.21) & (v[:, 1] > virilha + 0.4)]
    acromio = float(faixa[:, 1].max())
    perto = faixa[faixa[:, 1] > acromio - 0.04]
    # A profundidade vem do próprio braço (a média da faixa do ombro puxa para o trapézio, atrás).
    alto_do_braco = braco[braco[:, 1] > np.percentile(braco[:, 1], 80)]
    ombro = np.array([0.18, acromio - 0.05, float(alto_do_braco[:, 2].mean())])
    mao = braco[braco[:, 0] > np.percentile(braco[:, 0], 92)].mean(axis=0)
    direcao = (mao - ombro) / np.linalg.norm(mao - ombro)
    linha = linha_central(braco, direcao)
    candidatos = [c for c in linha if (c[0] - ombro) @ direcao > 0.55 * ((mao - ombro) @ direcao)]
    pulso = min(candidatos[:-3] or candidatos, key=lambda c: c[1])[0]
    cotovelo = ombro + (pulso - ombro) * 0.52
    return dict(virilha=virilha, ombro=ombro, cotovelo=cotovelo, pulso=pulso,
                quadril=quadril, joelho=joelho, tornozelo=tornozelo)


# ---------------------------------------------------------------- saída

def escrever(caminho, partes, j):
    with open(caminho, "w", encoding="utf-8") as f:
        f.write("// Gerado por tools/medir_referencia.py a partir da escultura de referência. Não editar.\n")
        f.write("// Juntas da escultura (m): " + ", ".join(f"{k}=({v[0]:.3f},{v[1]:.3f},{v[2]:.3f})"
                                                   for k, v in j.items() if k != "virilha") + "\n")
        for nome, (aneis, comprimento, _, _) in partes.items():
            f.write(f"constexpr float COMPRIMENTO_{nome} = {comprimento:.4f}f;\n")
            f.write(f"constexpr AnelMedido ANEIS_{nome}[] = {{\n")
            for t, df, dl, a0, a, b in aneis:
                fa = ", ".join(f"{x:.5f}f" for x in a)
                fb = ", ".join(f"{x:.5f}f" for x in b)
                f.write(f"    {{{t:.4f}f, {df:.5f}f, {dl:.5f}f, {a0:.5f}f, {{{fa}}}, {{{fb}}}}},\n")
            f.write("};\n")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    v, tri = carregar(argv[0])
    v = alinhar(v)
    j = juntas(v)
    print("juntas:", {k: np.round(x, 3) for k, x in j.items()})
    eixo_y = np.array([0.0, 1.0, 0.0])
    z_tronco = float(np.median(v[np.abs(v[:, 1] - (j["virilha"] + 0.3)) < 0.005][:, 2]))
    # O tronco começa onde a fatia vira um anel só (abaixo disso são as duas coxas).
    y_base = j["virilha"]
    while y_base < j["virilha"] + 0.25:
        p = np.array([0.0, y_base, z_tronco])
        fr, la = referencial(eixo_y)
        if contorno_em_volta(fatia(v, tri, p, eixo_y), p, fr, la) is not None:
            break
        y_base += 0.01
    base_tronco = np.array([0.0, y_base + 0.015, z_tronco])
    topo_tronco = np.array([0.0, j["ombro"][1] + 0.04, z_tronco])
    print(f"tronco de y={base_tronco[1]:.3f} a y={topo_tronco[1]:.3f}")
    meia_largura = float(j["ombro"][0])
    partes = {
        "TRONCO": medir_parte(v, tri, base_tronco, topo_tronco, meia_largura=meia_largura),
        "PESCOCO": medir_parte(v, tri, topo_tronco - eixo_y * 0.04, np.array([0.0, Y_EMENDA_PESCOCO, z_tronco]),
                               raio_max=0.12, meia_largura=meia_largura),
    }
    for nome, a, b, rmax in (("BRACO", "ombro", "cotovelo", 0.075), ("ANTEBRACO", "cotovelo", "pulso", 0.065),
                             ("COXA", "quadril", "joelho", 0.12), ("CANELA", "joelho", "tornozelo", 0.08)):
        partes[nome] = media(medir_parte(v, tri, j[a], j[b], raio_max=rmax),
                             medir_parte(v, tri, j[a], j[b], espelhar=True, raio_max=rmax))
    escrever(argv[1], partes, j)
    print("erro do ajuste (mm): parte  rms  max")
    for nome, (aneis, comprimento, rms, mx) in partes.items():
        print(f"  {nome:10s} {rms * 1000:5.2f} {mx * 1000:6.2f}   ({len(aneis)} anéis, {comprimento:.3f} m)")


main()
