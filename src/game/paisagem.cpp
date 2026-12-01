#include "game/paisagem.h"
#include "render/shaders.h"
#include "rlgl.h"

RenderTexture2D pintarPaisagem(int largura, int altura) {
    Shader sh = carregarShaderPos(FS_PAISAGEM_MENU);
    if (sh.id == 0 || sh.id == rlGetShaderIdDefault()) return {};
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
