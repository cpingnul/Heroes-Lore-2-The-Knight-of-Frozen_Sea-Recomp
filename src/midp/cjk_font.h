// cjk_font.h — renderizador de texto UTF-8 (chinês) para o modo de idioma zh
//
// O renderizador original do jogo (bk.class) usa a fonte bitmap ASCII eng12,
// que não possui glifos chineses. Quando o idioma ativo é "zh", os hooks
// nativos de bk redirecionam desenho e medição para este módulo, que rasteriza
// uma fonte pixel TTF CJK (Ark Pixel 12px, licença OFL) em um cache de glifos
// e desenha diretamente no framebuffer do GraphicsObj.
#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>

namespace hl {

struct GraphicsObj;

namespace CjkFont {

// Altura de linha usada pelo renderizador original do jogo.
constexpr int LineHeight = 14;

// Carrega a fonte (lazy). Retorna false se o asset não estiver disponível.
bool available();

// Equivalente a bk.a([B)I — largura visual total do texto em pixels.
int measureWidth(const uint8_t* bytes, size_t len);

// Equivalente a bk.a([BI)I — número de linhas com quebra em maxWidth.
int countLines(const uint8_t* bytes, size_t len, int maxWidth);

// Equivalente a bk.a([BII)I — avança um glifo (pulando espaços/cores/quebras)
// e retorna o novo progresso relativo a `start`.
int nextProgress(const uint8_t* bytes, size_t len, int start, int progress);

// Equivalente a bk.a([BIII)I — bytes consumidos a partir de `start` após
// desenhar até maxLines linhas com quebra em maxWidth.
int pageLength(const uint8_t* bytes, size_t len, int start, int maxWidth, int maxLines);

// Igual a pageLength, mas sem recuar até o último espaço ao quebrar linha.
// Usado na caixa de diálogo ampliada: a quebra acompanha exatamente o desenho
// (que também não recua), evitando páginas com a segunda linha quase vazia.
int pageLengthNoRewind(const uint8_t* bytes, size_t len, int start, int maxWidth, int maxLines);

// Equivalente ao método central bk.a(Graphics;IIII[BIII)V.
// start = offset inicial, prefixLen = trecho invisível (efeito máquina de
// escrever), endLen = limite final relativo ao start.
void draw(GraphicsObj* g, int x, int y, int maxWidth,
          const uint8_t* bytes, size_t len, int start, int prefixLen, int endLen);

// Desenho/medição ampliados por fator inteiro (1 = normal, 2 = 2x). Reutiliza
// o cache de glifos de 12px e desenha cada pixel como um bloco scale×scale,
// mantendo o aspecto pixel-art nítido (usado em menus maiores).
int measureWidthScaled(const uint8_t* bytes, size_t len, int scale);
void drawScaled(GraphicsObj* g, int x, int y,
                const uint8_t* bytes, size_t len, int scale);

// Fonte vetorial Noto Sans SC (OFL) com anti-aliasing para textos grandes:
// ao contrário do pixel font, as bordas são suaves. O desenho mistura o
// glifo com o framebuffer (alpha blending). Se o asset não existir,
// smoothAvailable() retorna false e o chamador deve usar drawScaled.
bool smoothAvailable();
int measureSmoothWidth(const uint8_t* bytes, size_t len, int pixelSize);
void drawSmooth(GraphicsObj* g, int x, int y,
                const uint8_t* bytes, size_t len, int pixelSize);

// -------------------------------------------------------------
// Overlay de texto em resolução nativa (usado no retrato do Android).
//
// O framebuffer do jogo é 240x320; texto suave de 12~14px rasterizado nele é
// ampliado ~4,5x e fica borrado. Quando o overlay está ativo, os glifos dos
// menus NÃO são desenhados no framebuffer: cada glifo é registrado aqui com
// posição/linha de base/cor e o Platform::present() o redesenha no renderer
// SDL com o Noto Sans no tamanho já multiplicado pela escala da janela.
// Assim o layout continua sendo o do bytecode (240x320), mas o texto final é
// suave na resolução real da tela.
// -------------------------------------------------------------
struct ScreenGlyph {
  uint32_t cp = 0;
  int penX = 0;      // coordenadas do framebuffer
  int baseline = 0;
  int size = 12;     // altura visual no framebuffer (px)
  float advanceFb = 0.0f;  // avanço do layout no framebuffer (largura reservada)
  uint32_t color = 0xFFFFFFFF;
  int clipX = 0, clipY = 0, clipW = 0, clipH = 0;
  // Para HUD/mapa: cor do fundo no momento da gravação. Se outro painel
  // cobriu esse pixel depois, o glifo não deve ser redesenhado por cima.
  bool checkBg = false;
  int bgX = 0, bgY = 0;
  uint32_t bgColor = 0;
};

// Limpa os registros do quadro e desliga a gravação (chamado antes do paint).
void resetScreenGlyphs();
// Inicia um novo grupo de menu: descarta o texto do menu anterior (o filho
// cobre o pai) e liga a gravação até o fim do quadro.
void beginMenuOverlay();
// HUD (barras, caixa do alvo, avisos): persistente até o próximo redesenho
// do HUD (o jogo não redesenha o rodapé enquanto um menu está aberto).
void beginHudOverlay();
// Verdadeiro quando o grupo corrente é o de menu (beginMenuOverlay). Usado
// para estender o overlay suave aos textos desenhados pelo overload de 5
// args de bk, que antes só saíam no pixel font do framebuffer.
bool menuGlyphRecording();
// Desliga a gravação temporariamente (ex.: janela antiga do ck que será
// coberta pelo painel novo, para não duplicar o texto no overlay).
void suspendGlyphRecording();
bool screenGlyphRecording();
const std::vector<ScreenGlyph>& screenGlyphs();
const std::vector<ScreenGlyph>& hudGlyphs();
// Texto do mapa (nome do mapa, diálogos): regravado a cada quadro.
const std::vector<ScreenGlyph>& worldGlyphs();
// Assinatura do framebuffer nos cantos da área de texto, para manter o
// overlay enquanto o menu continua na tela e descartá-lo quando o mapa é
// repintado por cima.
void finalizeScreenGlyphs();
bool overlayGlyphsValid();
void clearScreenGlyphs();
// Descarta apenas o texto do menu (mantém HUD/mapa, que continuam visíveis
// ao voltar para o menu pai).
void clearMenuGlyphs();

// Registra texto desenhado com o pixel font de 12px preservando os avanços
// nativos (usado pelo painel 状态, cujo layout usa bpTextWidth).
void recordPixelGlyphs(GraphicsObj* g, int x, int y,
                       const uint8_t* bytes, size_t len);

}  // namespace CjkFont
}  // namespace hl
