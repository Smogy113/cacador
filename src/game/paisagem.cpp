#include "game/paisagem.h"
#include "render/shaders.h"
#include "rlgl.h"

namespace {
RenderTexture2D g_paisagem{};
bool g_semShader = false;

RenderTexture2D pintar(int largura, int altura) {
    Shader sh = carregarShaderPos(FS_PAISAGEM_MENU);
    if (sh.id == 0 || sh.id == rlGetShaderIdDefault()) {
        g_semShader = true;
        return {};
    }
    RenderTexture2D rt = LoadRenderTexture(largura, altura);
    if (rt.id) {
        const float resolucao[2] = {float(largura), float(altura)};
        BeginTextureMode(rt);
        BeginShaderMode(sh);
        SetShaderValue(sh, GetShaderLocation(sh, "resolucao"), resolucao, SHADER_UNIFORM_VEC2);
        DrawRectangle(0, 0, largura, altura, WHITE);
        EndShaderMode();
        EndTextureMode();
        SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    }
    UnloadShader(sh);
    return rt;
}
}  // namespace

Texture2D paisagem(int largura, int altura) {
    if (g_semShader || largura <= 0 || altura <= 0) return {};
    if (g_paisagem.id && (g_paisagem.texture.width != largura || g_paisagem.texture.height != altura)) liberarPaisagem();
    if (!g_paisagem.id) g_paisagem = pintar(largura, altura);
    return g_paisagem.texture;
}

void liberarPaisagem() {
    if (g_paisagem.id) UnloadRenderTexture(g_paisagem);
    g_paisagem = {};
}
