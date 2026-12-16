// cjk_font.cpp — renderização de texto UTF-8 (chinês) com fonte pixel TTF
//
// Implementa o mesmo contrato visual de bk.class (quebras em 14px, códigos de
// cor @ | $ { } ' e quebra de linha ';'), mas rasterizando os glifos de uma
// fonte TTF CJK (Fusion Pixel 12px, OFL 1.1) em um cache, para permitir
// traduções em chinês. Só é usado quando Platform::getCurrentLanguage() == "zh".
// A Fusion Pixel cobre todo o GB2312; a Ark Pixel 12px antiga não tinha 35
// ideogramas usados nas traduções (ex.: 药 em 药水), que apareciam como '?'.
#include "cjk_font.h"
#include "midp.h"
#include "../platform/platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace hl {
// Implementação de stb_truetype compilada em platform_sdl.cpp dentro de hl;
// aqui apenas declaramos os símbolos no mesmo namespace.
#include "stb_truetype.h"

namespace CjkFont {
namespace {

struct Glyph {
  int adv = 0;      // avanço horizontal em pixels
  int w = 0, h = 0; // dimensões do bitmap
  int x0 = 0, y0 = 0;  // offset do bitmap em relação ao cursor/baseline
  std::vector<uint8_t> alpha;
};

std::vector<uint8_t> s_data;
stbtt_fontinfo s_font;
bool s_tried = false;
bool s_ok = false;
float s_scale = 1.0f;
int s_baseline = 10;
std::mutex s_mutex;
std::unordered_map<uint32_t, Glyph> s_glyphs;

// Overlay de texto em resolução nativa.
//
// Dois grupos:
//  - HUD/mapa: regravado a cada quadro (barras de HP/SP/EXP, caixa do alvo,
//    avisos, diálogos) — sempre visível enquanto a tela for desenhada;
//  - MENU: persistente entre quadros (os menus só são redesenhados quando algo
//    muda) e substituído quando um menu filho abre.
enum class GlyphGroup { None, World, Hud, Menu };
GlyphGroup s_glyphGroup = GlyphGroup::None;
bool s_menuRecordedThisFrame = false;
std::vector<ScreenGlyph> s_screenGlyphs;  // menu (persistente)
std::vector<ScreenGlyph> s_hudGlyphs;     // HUD (persistente até redesenhar)
std::vector<ScreenGlyph> s_worldGlyphs;   // mapa/diálogos (por quadro)
// Assinatura da área de texto: amostra o framebuffer numa grade e mantém os
// pixels. No present, conta quantos mudaram; se a maioria mudou (mapa voltou
// por cima do menu), o overlay é descartado. Uma comparação ponto-a-ponto
// falhava quando o corpo do painel e o cenário tinham cores parecidas.
struct OverlaySig {
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0, step = 1;
  std::vector<uint32_t> pixels;
};
OverlaySig s_overlaySig;
bool s_overlaySigValid = false;

// Registra um glifo e retorna true quando ele NÃO deve ser desenhado no
// framebuffer (será redesenhado pelo SDL no tamanho da janela).
bool recordGlyph(GraphicsObj* g, uint32_t cp, int penX, int baseline, int size,
                 float advanceFb) {
  if (s_glyphGroup == GlyphGroup::None || !g || g->target) return false;
  if (cp == 0 || size <= 0) return false;
  ScreenGlyph r;
  r.cp = cp;
  r.penX = penX;
  r.baseline = baseline;
  r.size = size;
  r.advanceFb = advanceFb;
  r.color = g->color;
  r.clipX = g->clipX;
  r.clipY = g->clipY;
  r.clipW = g->clipW;
  r.clipH = g->clipH;
  if (s_glyphGroup != GlyphGroup::Menu) {
    r.checkBg = true;
    r.bgX = std::clamp(penX, 0, std::max(0, g_screenWidth - 1));
    r.bgY = std::clamp(baseline - size / 2, 0, std::max(0, g_screenHeight - 1));
    r.bgColor = g_screenBuffer[(size_t)r.bgY * g_screenWidth + r.bgX];
  }
  if (s_glyphGroup == GlyphGroup::Menu) s_screenGlyphs.push_back(r);
  else if (s_glyphGroup == GlyphGroup::Hud) s_hudGlyphs.push_back(r);
  else s_worldGlyphs.push_back(r);
  return true;
}

bool ensureLoaded() {
  std::lock_guard<std::mutex> lk(s_mutex);
  if (s_tried) return s_ok;
  s_tried = true;
  s_data = Platform::readAsset("fonts/fusion-pixel-12px-proportional-zh_hans.ttf");
  if (s_data.empty()) {
    boot_log("[CjkFont] fonte fonts/fusion-pixel-12px-proportional-zh_hans.ttf nao encontrada.\n");
    return false;
  }
  int off = stbtt_GetFontOffsetForIndex(s_data.data(), 0);
  if (off < 0 || !stbtt_InitFont(&s_font, s_data.data(), off)) {
    boot_log("[CjkFont] falha ao inicializar a fonte CJK.\n");
    s_data.clear();
    return false;
  }
  // A fonte pixel foi desenhada em uma grade de 12px (unitsPerEm=1200).
  // ScaleForPixelHeight usaria ascent-descent (1600 unidades) e comprimiria
  // os glifos para ~9px, borrando as pinceladas. O mapeamento do em para
  // exatamente 12px mantém o grid pixel-perfect.
  s_scale = stbtt_ScaleForMappingEmToPixels(&s_font, 12.0f);
  int asc = 0, desc = 0, gap = 0;
  stbtt_GetFontVMetrics(&s_font, &asc, &desc, &gap);
  // Alinha o topo dos ideogramas (ex.: 中) com o topo da linha de 14px.
  int giCjk = stbtt_FindGlyphIndex(&s_font, 0x4E2D);
  if (giCjk != 0) {
    int gx0 = 0, gy0 = 0, gx1 = 0, gy1 = 0;
    stbtt_GetGlyphBitmapBox(&s_font, giCjk, s_scale, s_scale, &gx0, &gy0, &gx1, &gy1);
    s_baseline = -gy0;
  } else {
    s_baseline = (int)std::lround(asc * s_scale);
  }
  s_ok = true;
  boot_log("[CjkFont] fonte CJK carregada (em=12px, baseline=%d px).\n", s_baseline);
  return true;
}

uint32_t decodeUtf8(const uint8_t* b, size_t len, size_t& i) {
  if (i >= len) return 0;
  uint8_t c = b[i++];
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && i < len) {
    return ((uint32_t)(c & 0x1F) << 6) | (uint32_t)(b[i++] & 0x3F);
  }
  if ((c & 0xF0) == 0xE0 && i + 1 < len) {
    uint32_t cp = (uint32_t)(c & 0x0F) << 12;
    cp |= (uint32_t)(b[i++] & 0x3F) << 6;
    cp |= (uint32_t)(b[i++] & 0x3F);
    return cp;
  }
  if ((c & 0xF8) == 0xF0 && i + 2 < len) {
    uint32_t cp = (uint32_t)(c & 0x07) << 18;
    cp |= (uint32_t)(b[i++] & 0x3F) << 12;
    cp |= (uint32_t)(b[i++] & 0x3F) << 6;
    cp |= (uint32_t)(b[i++] & 0x3F);
    return cp;
  }
  return '?';
}

// Códigos de cor/quebra do renderizador original (bk.boolean_a / bk.int_a).
bool isControlByte(uint8_t c) {
  return c == 59 || c == 64 || c == 124 || c == 36 || c == 123 || c == 125 || c == 39;
}

// Retorna o valor RGB do código de cor em [i], ou -1 se não for código.
// Replica bk.j, incluindo o apóstrofo literal e o caso especial "SUPPORT".
int colorValue(const uint8_t* b, size_t len, size_t i) {
  uint8_t c = b[i];
  if (c == 39) {  // '
    bool letter = (i + 1 < len) &&
        ((b[i + 1] >= 'a' && b[i + 1] <= 'z') || (b[i + 1] >= 'A' && b[i + 1] <= 'Z'));
    return letter ? -1 : 0x00FF00;
  }
  if (c == 64) {  // @
    if (i < 7) return 0xFFFFFF;
    if (std::memcmp(b + i - 7, "SUPPORT", 7) == 0) return -1;
    return 0xFFFFFF;
  }
  if (c == 124) return 0xFFFF00;  // |
  if (c == 36) return 1630207;    // $
  if (c == 123) return 0xFF9F3F;  // {
  if (c == 125) return 14597755;  // }
  return -1;
}

const Glyph* glyph(uint32_t cp) {
  {
    std::lock_guard<std::mutex> lk(s_mutex);
    auto it = s_glyphs.find(cp);
    if (it != s_glyphs.end()) return &it->second;
  }

  Glyph g;
  int gi = stbtt_FindGlyphIndex(&s_font, (int)cp);
  if (gi == 0 && cp != 32) gi = stbtt_FindGlyphIndex(&s_font, '?');
  int adv = 0, lsb = 0;
  stbtt_GetGlyphHMetrics(&s_font, gi, &adv, &lsb);
  g.adv = (int)std::lround((double)adv * s_scale);
  if (g.adv < 1) g.adv = 1;

  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  stbtt_GetGlyphBitmapBox(&s_font, gi, s_scale, s_scale, &x0, &y0, &x1, &y1);
  g.x0 = x0;
  g.y0 = y0;
  g.w = std::max(0, x1 - x0);
  g.h = std::max(0, y1 - y0);
  if (g.w > 0 && g.h > 0) {
    g.alpha.resize((size_t)g.w * (size_t)g.h);
    stbtt_MakeGlyphBitmap(&s_font, g.alpha.data(), g.w, g.h, g.w, s_scale, s_scale, gi);
  }

  std::lock_guard<std::mutex> lk(s_mutex);
  auto res = s_glyphs.emplace(cp, std::move(g));
  return &res.first->second;
}

void putGlyph(GraphicsObj* g, const Glyph* gl, int penX, int baseline) {
  if (!gl || gl->w <= 0 || gl->h <= 0 || gl->alpha.empty()) return;
  int tW = g->target ? g->target->width : g_screenWidth;
  int tH = g->target ? g->target->height : g_screenHeight;
  uint32_t* dst = g->target ? g->target->pixels.data() : g_screenBuffer;
  if (!dst) return;

  const uint32_t color = g->color;
  const int clipX0 = g->clipX, clipY0 = g->clipY;
  const int clipX1 = g->clipX + g->clipW, clipY1 = g->clipY + g->clipH;
  const int tx = g->transX, ty = g->transY;

  for (int row = 0; row < gl->h; ++row) {
    int py = baseline + gl->y0 + row + ty;
    if (py < clipY0 || py >= clipY1 || py < 0 || py >= tH) continue;
    const uint8_t* a = gl->alpha.data() + (size_t)row * (size_t)gl->w;
    uint32_t* line = dst + (size_t)py * (size_t)tW;
    for (int col = 0; col < gl->w; ++col) {
      if (a[col] < 128) continue;  // mantém o aspecto pixel-art 1-bit
      int px = penX + gl->x0 + col + tx;
      if (px < clipX0 || px >= clipX1 || px < 0 || px >= tW) continue;
      line[px] = color;
    }
  }
}

// Igual a putGlyph, mas cada pixel do glifo vira um bloco scale×scale.
void putGlyphScaled(GraphicsObj* g, const Glyph* gl, int penX, int baseline, int scale) {
  if (!gl || gl->w <= 0 || gl->h <= 0 || gl->alpha.empty()) return;
  int tW = g->target ? g->target->width : g_screenWidth;
  int tH = g->target ? g->target->height : g_screenHeight;
  uint32_t* dst = g->target ? g->target->pixels.data() : g_screenBuffer;
  if (!dst) return;

  const uint32_t color = g->color;
  const int clipX0 = g->clipX, clipY0 = g->clipY;
  const int clipX1 = g->clipX + g->clipW, clipY1 = g->clipY + g->clipH;
  const int tx = g->transX, ty = g->transY;

  for (int row = 0; row < gl->h; ++row) {
    const int py0 = baseline + (gl->y0 + row) * scale + ty;
    if (py0 + scale <= clipY0 || py0 >= clipY1 || py0 >= tH) continue;
    const uint8_t* a = gl->alpha.data() + (size_t)row * (size_t)gl->w;
    for (int col = 0; col < gl->w; ++col) {
      if (a[col] < 128) continue;
      const int px0 = penX + (gl->x0 + col) * scale + tx;
      for (int sy = 0; sy < scale; ++sy) {
        const int py = py0 + sy;
        if (py < clipY0 || py >= clipY1 || py < 0 || py >= tH) continue;
        uint32_t* line = dst + (size_t)py * (size_t)tW;
        for (int sx = 0; sx < scale; ++sx) {
          const int px = px0 + sx;
          if (px < clipX0 || px >= clipX1 || px < 0 || px >= tW) continue;
          line[px] = color;
        }
      }
    }
  }
}

}  // namespace

// -------------------------------------------------------------
// Overlay de texto dos menus em resolução nativa.
// -------------------------------------------------------------
void resetScreenGlyphs() {
  // Início do quadro: o HUD/mapa será redesenhado agora, então sua lista é
  // refeita. Os glifos do menu continuam válidos entre quadros (os menus só
  // são redesenhados quando algo muda) até uma troca de tela/entrada.
  s_menuRecordedThisFrame = false;
  s_worldGlyphs.clear();
#if defined(__SWITCH__)
  // O modo TATE do Switch compõe em s_rotateTarget; o overlay não é
  // desenhado nesse caminho, então mantém o desenho normal no framebuffer.
  s_glyphGroup = GlyphGroup::None;
#else
  s_glyphGroup = GlyphGroup::World;
#endif
}

void beginHudOverlay() {
  // O jogo não redesenha o rodapé enquanto um menu está aberto; o HUD fica
  // persistente até a próxima chamada real de bd.d:()V.
  s_hudGlyphs.clear();
#if defined(__SWITCH__)
  s_glyphGroup = GlyphGroup::None;
#else
  s_glyphGroup = GlyphGroup::Hud;
#endif
}

void beginMenuOverlay() {
  // O menu filho cobre o pai; descarta o texto do menu anterior.
  s_screenGlyphs.clear();
  s_overlaySig.pixels.clear();
  s_overlaySigValid = false;
  s_menuRecordedThisFrame = true;
#if defined(__SWITCH__)
  s_glyphGroup = GlyphGroup::None;
#else
  s_glyphGroup = GlyphGroup::Menu;
#endif
}

void suspendGlyphRecording() {
  s_glyphGroup = GlyphGroup::None;
}

bool screenGlyphRecording() {
  return s_glyphGroup != GlyphGroup::None;
}

bool menuGlyphRecording() {
  return s_glyphGroup == GlyphGroup::Menu;
}

const std::vector<ScreenGlyph>& screenGlyphs() {
  return s_screenGlyphs;
}

const std::vector<ScreenGlyph>& hudGlyphs() {
  return s_hudGlyphs;
}

const std::vector<ScreenGlyph>& worldGlyphs() {
  return s_worldGlyphs;
}

void finalizeScreenGlyphs() {
  // Sem um menu desenhado neste quadro, mantém a assinatura anterior: os
  // menus só são redesenhados quando algo muda.
  if (!s_menuRecordedThisFrame || s_screenGlyphs.empty()) return;
  s_overlaySig.pixels.clear();
  s_overlaySigValid = false;
  int minX = 1 << 30, minY = 1 << 30, maxX = -1, maxY = -1;
  for (const auto& g : s_screenGlyphs) {
    minX = std::min(minX, g.penX);
    maxX = std::max(maxX, g.penX + g.size);
    minY = std::min(minY, g.baseline - g.size);
    maxY = std::max(maxY, g.baseline);
  }
  minX = std::max(0, minX - 6);
  minY = std::max(0, minY - 6);
  maxX = std::min(g_screenWidth - 1, maxX + 6);
  maxY = std::min(g_screenHeight - 1, maxY + 6);
  if (maxX <= minX || maxY <= minY) return;

  // ~6000 amostras independente do tamanho da área.
  const int area = (maxX - minX) * (maxY - minY);
  int step = (int)std::sqrt((double)area / 6000.0);
  if (step < 1) step = 1;
  s_overlaySig.x0 = minX;
  s_overlaySig.y0 = minY;
  s_overlaySig.x1 = maxX;
  s_overlaySig.y1 = maxY;
  s_overlaySig.step = step;
  for (int y = minY; y <= maxY; y += step) {
    const uint32_t* line = g_screenBuffer + (size_t)y * g_screenWidth;
    for (int x = minX; x <= maxX; x += step) {
      s_overlaySig.pixels.push_back(line[x]);
    }
  }
  s_overlaySigValid = !s_overlaySig.pixels.empty();
}

bool overlayGlyphsValid() {
  if (s_screenGlyphs.empty()) return false;
  if (!s_overlaySigValid || s_overlaySig.pixels.empty()) return true;
  const int step = s_overlaySig.step;
  int diff = 0;
  int total = 0;
  size_t idx = 0;
  for (int y = s_overlaySig.y0; y <= s_overlaySig.y1; y += step) {
    const uint32_t* line = g_screenBuffer + (size_t)y * g_screenWidth;
    for (int x = s_overlaySig.x0; x <= s_overlaySig.x1; x += step) {
      if (idx >= s_overlaySig.pixels.size()) break;
      if (line[x] != s_overlaySig.pixels[idx]) ++diff;
      ++total;
      ++idx;
    }
  }
  if (total <= 0) return true;
  // Pequenas mudanças (cursor piscando, animação pontual) não derrubam o
  // texto; quando o mapa repinta o menu inteiro a maioria dos pixels muda.
  const bool ok = (total < 16) ? (diff <= 1) : (diff * 100 <= total * 25);
  return ok;
}

void clearScreenGlyphs() {
  s_glyphGroup = GlyphGroup::None;
  s_menuRecordedThisFrame = false;
  s_screenGlyphs.clear();
  s_hudGlyphs.clear();
  s_worldGlyphs.clear();
  s_overlaySig.pixels.clear();
  s_overlaySigValid = false;
}

void clearMenuGlyphs() {
  s_menuRecordedThisFrame = false;
  s_screenGlyphs.clear();
  s_overlaySig.pixels.clear();
  s_overlaySigValid = false;
#if !defined(__SWITCH__)
  if (s_glyphGroup == GlyphGroup::Menu) s_glyphGroup = GlyphGroup::World;
#endif
}

// -------------------------------------------------------------
// Fonte vetorial Noto Sans SC (OFL) para textos grandes e suaves.
// -------------------------------------------------------------
namespace {

std::vector<uint8_t> s_smoothData;
stbtt_fontinfo s_smoothInfo;
bool s_smoothTried = false;
bool s_smoothOk = false;
std::mutex s_smoothMutex;

struct SmoothGlyph {
  int adv = 0;
  int w = 0, h = 0;
  int x0 = 0, y0 = 0;
  std::vector<uint8_t> alpha;
};

std::unordered_map<uint64_t, SmoothGlyph> s_smoothGlyphs;
std::unordered_map<int, int> s_smoothBaselines;

bool ensureSmoothLoaded() {
  std::lock_guard<std::mutex> lk(s_smoothMutex);
  if (s_smoothTried) return s_smoothOk;
  s_smoothTried = true;
  s_smoothData = Platform::readAsset("fonts/NotoSansSC-Regular-subset.ttf");
  if (s_smoothData.empty()) {
    boot_log("[CjkFont] NotoSansSC-Regular-subset.ttf nao encontrado.\n");
    return false;
  }
  int off = stbtt_GetFontOffsetForIndex(s_smoothData.data(), 0);
  if (off < 0 || !stbtt_InitFont(&s_smoothInfo, s_smoothData.data(), off)) {
    boot_log("[CjkFont] falha ao inicializar NotoSansSC.\n");
    s_smoothData.clear();
    return false;
  }
  s_smoothOk = true;
  boot_log("[CjkFont] NotoSansSC (vetorial, anti-aliased) carregado.\n");
  return true;
}

float smoothScale(int pixelSize) {
  return stbtt_ScaleForMappingEmToPixels(&s_smoothInfo, (float)pixelSize);
}

// Alinha o topo dos ideogramas (中) com o topo da linha, como no pixel font.
int smoothBaseline(int pixelSize) {
  auto it = s_smoothBaselines.find(pixelSize);
  if (it != s_smoothBaselines.end()) return it->second;
  float scale = smoothScale(pixelSize);
  int baseline = (int)std::lround(1000.0f * scale);
  int gi = stbtt_FindGlyphIndex(&s_smoothInfo, 0x4E2D);
  if (gi != 0) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(&s_smoothInfo, gi, scale, scale, &x0, &y0, &x1, &y1);
    baseline = -y0;
  }
  s_smoothBaselines[pixelSize] = baseline;
  return baseline;
}

const SmoothGlyph* smoothGlyph(uint32_t cp, int pixelSize) {
  const uint64_t key = ((uint64_t)(uint32_t)pixelSize << 32) | (uint64_t)cp;
  {
    std::lock_guard<std::mutex> lk(s_smoothMutex);
    auto it = s_smoothGlyphs.find(key);
    if (it != s_smoothGlyphs.end()) return &it->second;
  }

  SmoothGlyph g;
  const float scale = smoothScale(pixelSize);
  int gi = stbtt_FindGlyphIndex(&s_smoothInfo, (int)cp);
  if (gi == 0 && cp != 32) gi = stbtt_FindGlyphIndex(&s_smoothInfo, '?');
  int adv = 0, lsb = 0;
  stbtt_GetGlyphHMetrics(&s_smoothInfo, gi, &adv, &lsb);
  g.adv = (int)std::lround((double)adv * scale);
  if (g.adv < 1) g.adv = 1;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  stbtt_GetGlyphBitmapBox(&s_smoothInfo, gi, scale, scale, &x0, &y0, &x1, &y1);
  g.x0 = x0; g.y0 = y0;
  g.w = std::max(0, x1 - x0);
  g.h = std::max(0, y1 - y0);
  if (g.w > 0 && g.h > 0) {
    g.alpha.resize((size_t)g.w * (size_t)g.h);
    stbtt_MakeGlyphBitmap(&s_smoothInfo, g.alpha.data(), g.w, g.h, g.w,
                          scale, scale, gi);
  }

  std::lock_guard<std::mutex> lk(s_smoothMutex);
  auto res = s_smoothGlyphs.emplace(key, std::move(g));
  return &res.first->second;
}

// Mistura o glifo (alpha 0..255) com o framebuffer.
void putGlyphAA(GraphicsObj* g, const SmoothGlyph* gl, int penX, int baseline) {
  if (!gl || gl->w <= 0 || gl->h <= 0 || gl->alpha.empty()) return;
  int tW = g->target ? g->target->width : g_screenWidth;
  int tH = g->target ? g->target->height : g_screenHeight;
  uint32_t* dst = g->target ? g->target->pixels.data() : g_screenBuffer;
  if (!dst) return;

  const uint32_t color = g->color;
  const int cr = (int)((color >> 16) & 0xFF);
  const int cg = (int)((color >> 8) & 0xFF);
  const int cb = (int)(color & 0xFF);
  const int clipX0 = g->clipX, clipY0 = g->clipY;
  const int clipX1 = g->clipX + g->clipW, clipY1 = g->clipY + g->clipH;
  const int tx = g->transX, ty = g->transY;

  for (int row = 0; row < gl->h; ++row) {
    const int py = baseline + gl->y0 + row + ty;
    if (py < clipY0 || py >= clipY1 || py < 0 || py >= tH) continue;
    const uint8_t* arow = gl->alpha.data() + (size_t)row * (size_t)gl->w;
    uint32_t* line = dst + (size_t)py * (size_t)tW;
    for (int col = 0; col < gl->w; ++col) {
      const int a = arow[col];
      if (a <= 0) continue;
      const int px = penX + gl->x0 + col + tx;
      if (px < clipX0 || px >= clipX1 || px < 0 || px >= tW) continue;
      const uint32_t d = line[px];
      const int dr = (int)((d >> 16) & 0xFF);
      const int dg = (int)((d >> 8) & 0xFF);
      const int db = (int)(d & 0xFF);
      const int r = (cr * a + dr * (255 - a)) / 255;
      const int gg = (cg * a + dg * (255 - a)) / 255;
      const int b = (cb * a + db * (255 - a)) / 255;
      line[px] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)gg << 8) | (uint32_t)b;
    }
  }
}

}  // namespace

bool available() { return ensureLoaded(); }

bool smoothAvailable() { return ensureSmoothLoaded(); }


int measureWidth(const uint8_t* bytes, size_t len) {
  if (!ensureLoaded() || !bytes) return 0;
  int w = 0;
  size_t i = 0;
  while (i < len) {
    uint8_t c = bytes[i];
    if (c == 59) { ++i; continue; }  // ';' = quebra de linha, largura zero
    if (c < 0x80) {
      if (colorValue(bytes, len, i) != -1) { ++i; continue; }
      w += glyph(c)->adv;
      ++i;
      continue;
    }
    size_t j = i;
    uint32_t cp = decodeUtf8(bytes, len, j);
    w += glyph(cp)->adv;
    i = j;
  }
  return w;
}

namespace {
int pageLengthImpl(const uint8_t* bytes, size_t len, int start, int maxWidth,
                   int maxLines, bool allowRewind) {
  if (!ensureLoaded() || !bytes) return 0;
  int base = std::max(0, start);
  size_t p = std::min((size_t)base, len);
  int lines = 0;
  int lineW = 0;
  size_t lastBreak = SIZE_MAX;

  while (lines < maxLines && p < len) {
    uint8_t c = bytes[p];
    if (c == 32 && lineW == 0) { ++p; continue; }
    if (c == 59) {
      ++lines;
      lineW = 0;
      lastBreak = SIZE_MAX;
      ++p;
      continue;
    }
    if (c < 0x80) {
      if (colorValue(bytes, len, p) != -1) { ++p; continue; }
      const Glyph* gl = glyph(c);
      if (maxWidth > 0 && lineW + gl->adv > maxWidth && lineW > 0) {
        if (allowRewind && lastBreak != SIZE_MAX) p = lastBreak;
        ++lines;
        lineW = 0;
        lastBreak = SIZE_MAX;
        continue;
      }
      if (c == 32) lastBreak = p + 1;
      lineW += gl->adv;
      ++p;
      continue;
    }
    size_t j = p;
    uint32_t cp = decodeUtf8(bytes, len, j);
    const Glyph* gl = glyph(cp);
    if (maxWidth > 0 && lineW + gl->adv > maxWidth && lineW > 0) {
      if (allowRewind && lastBreak != SIZE_MAX) p = lastBreak;
      ++lines;
      lineW = 0;
      lastBreak = SIZE_MAX;
      continue;
    }
    lineW += gl->adv;
    p = j;
  }
  return (int)p - base;
}
}  // namespace

int pageLength(const uint8_t* bytes, size_t len, int start, int maxWidth, int maxLines) {
  return pageLengthImpl(bytes, len, start, maxWidth, maxLines, true);
}

int pageLengthNoRewind(const uint8_t* bytes, size_t len, int start, int maxWidth, int maxLines) {
  return pageLengthImpl(bytes, len, start, maxWidth, maxLines, false);
}

int countLines(const uint8_t* bytes, size_t len, int maxWidth) {
  if (!ensureLoaded() || !bytes) return 0;
  int lines = 0;
  int consumed = pageLength(bytes, len, 0, maxWidth, 0);
  while (consumed < (int)len) {
    consumed = pageLength(bytes, len, 0, maxWidth, ++lines);
    if (lines > 10000) break;  // salvaguarda
  }
  return lines;
}

int nextProgress(const uint8_t* bytes, size_t len, int start, int progress) {
  if (!ensureLoaded() || !bytes) return 0;
  int base = std::max(0, start);
  size_t p = std::min((size_t)base + (size_t)std::max(0, progress), len);
  bool seen = false;
  while (p < len) {
    uint8_t c = bytes[p];
    if (c == 32 || isControlByte(c)) { ++p; continue; }
    if (c < 0x80) {
      if (seen) return (int)(p + 1) - base;
      seen = true;
      ++p;
      continue;
    }
    size_t j = p;
    decodeUtf8(bytes, len, j);
    if (seen) return (int)j - base;
    seen = true;
    p = j;
  }
  return (int)len - base;
}

namespace {

// Mistura um glifo suave em coordenadas ABSOLUTAS de tela (sem translação):
// usado quando a UI está ampliada por GraphicsObj::uiScale.
void blitSmoothAbs(GraphicsObj* g, const SmoothGlyph* gl, int penX, int baseline) {
  if (!gl || gl->w <= 0 || gl->h <= 0 || gl->alpha.empty()) return;
  int tW = g->target ? g->target->width : g_screenWidth;
  int tH = g->target ? g->target->height : g_screenHeight;
  uint32_t* dst = g->target ? g->target->pixels.data() : g_screenBuffer;
  if (!dst) return;

  const uint32_t color = g->color;
  const int cr = (int)((color >> 16) & 0xFF);
  const int cg = (int)((color >> 8) & 0xFF);
  const int cb = (int)(color & 0xFF);
  const int clipX0 = g->clipX, clipY0 = g->clipY;
  const int clipX1 = g->clipX + g->clipW, clipY1 = g->clipY + g->clipH;

  for (int row = 0; row < gl->h; ++row) {
    const int py = baseline + gl->y0 + row;
    if (py < clipY0 || py >= clipY1 || py < 0 || py >= tH) continue;
    const uint8_t* arow = gl->alpha.data() + (size_t)row * (size_t)gl->w;
    uint32_t* line = dst + (size_t)py * (size_t)tW;
    for (int col = 0; col < gl->w; ++col) {
      const int a = arow[col];
      if (a <= 0) continue;
      const int px = penX + gl->x0 + col;
      if (px < clipX0 || px >= clipX1 || px < 0 || px >= tW) continue;
      const uint32_t d = line[px];
      const int dr = (int)((d >> 16) & 0xFF);
      const int dg = (int)((d >> 8) & 0xFF);
      const int db = (int)(d & 0xFF);
      const int r = (cr * a + dr * (255 - a)) / 255;
      const int gg = (cg * a + dg * (255 - a)) / 255;
      const int b = (cb * a + db * (255 - a)) / 255;
      line[px] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)gg << 8) | (uint32_t)b;
    }
  }
}

// Desenha um glifo respeitando GraphicsObj::uiScale. O layout do texto
// continua sendo calculado em unidades nativas (12px); aqui só mapeamos a
// posição para a tela e rasterizamos o glifo com fonte suave no tamanho
// ampliado (12*escala). Sem a fonte suave, cai no pixel font em blocos.
void putGlyphUi(GraphicsObj* g, uint32_t cp, const Glyph* pixelGl, int penX, int baseline) {
  const double s = (double)g->uiScale;
  const int sx = g->uiOffsetX + (int)std::lround((double)(penX + g->transX - g->uiOriginX) * s);
  const int topNative = baseline - s_baseline;
  const int syTop = g->uiOffsetY + (int)std::lround((double)(topNative + g->transY - g->uiOriginY) * s);
  int pixelSize = (int)std::lround(12.0 * s);
  if (pixelSize < 8) pixelSize = 8;
  // Overlay de resolução nativa (retrato): registra o glifo com o Noto
  // suave no tamanho do layout e não desenha no framebuffer.
  if (smoothAvailable() &&
      recordGlyph(g, cp, sx, syTop + smoothBaseline(pixelSize), pixelSize,
                  (float)(pixelGl ? pixelGl->adv : 12) * (float)s)) {
    return;
  }
  // Abaixo de ~18px o Noto anti-aliased fica borrado quando o framebuffer
  // 240x320 é ampliado no Android; o pixel font de 12px permanece nítido.
  if (pixelSize >= 18 && smoothAvailable()) {
    const SmoothGlyph* sg = smoothGlyph(cp, pixelSize);
    if (sg && sg->w > 0 && sg->h > 0) {
      blitSmoothAbs(g, sg, sx, syTop + smoothBaseline(pixelSize));
      return;
    }
  }
  if (!pixelGl) return;

  int tW = g->target ? g->target->width : g_screenWidth;
  int tH = g->target ? g->target->height : g_screenHeight;
  uint32_t* dst = g->target ? g->target->pixels.data() : g_screenBuffer;
  if (!dst) return;
  const uint32_t color = g->color;
  const int clipX0 = g->clipX, clipY0 = g->clipY;
  const int clipX1 = g->clipX + g->clipW, clipY1 = g->clipY + g->clipH;
  int bs = (int)std::lround(s);
  if (bs < 1) bs = 1;
  for (int row = 0; row < pixelGl->h; ++row) {
    const uint8_t* arow = pixelGl->alpha.data() + (size_t)row * (size_t)pixelGl->w;
    for (int col = 0; col < pixelGl->w; ++col) {
      if (arow[col] < 128) continue;
      int px0 = g->uiOffsetX + (int)std::lround((double)(penX + pixelGl->x0 + col + g->transX - g->uiOriginX) * s);
      int py0 = g->uiOffsetY + (int)std::lround((double)(baseline + pixelGl->y0 + row + g->transY - g->uiOriginY) * s);
      for (int yy = 0; yy < bs; ++yy) {
        int py = py0 + yy;
        if (py < clipY0 || py >= clipY1 || py < 0 || py >= tH) continue;
        uint32_t* line = dst + (size_t)py * (size_t)tW;
        for (int xx = 0; xx < bs; ++xx) {
          int px = px0 + xx;
          if (px < clipX0 || px >= clipX1 || px < 0 || px >= tW) continue;
          line[px] = color;
        }
      }
    }
  }
}

}  // namespace

void draw(GraphicsObj* g, int x, int y, int maxWidth,
          const uint8_t* bytes, size_t len, int start, int prefixLen, int endLen) {
  if (!ensureLoaded() || !g || !bytes || len == 0) return;
  int startOffset = std::max(0, start);
  if (startOffset >= (int)len) return;

  size_t pStart = (size_t)startOffset;
  while (pStart < len && (bytes[pStart] & 0xC0) == 0x80) ++pStart;  // limite UTF-8

  size_t prefixEnd = pStart + (size_t)std::max(0, prefixLen);
  if (prefixEnd > len) prefixEnd = len;
  size_t end = pStart + (size_t)std::max(0, endLen);
  if (end > len) end = len;
  if (prefixEnd > end) prefixEnd = end;

  // Pré-varredura de cores do texto anterior ao offset (como no original).
  for (size_t i = 0; i < pStart; ++i) {
    int col = colorValue(bytes, len, i);
    if (col != -1) g->setColor(col);
  }

  const int startX = x;
  int penY = y;
  int lineW = 0;
  size_t p = pStart;

  // Fase 1: trecho invisível (prefixo da máquina de escrever).
  //
  // A caixa de diálogo é desenhada de forma incremental numa Image: cada
  // quadro só acrescenta o trecho novo [prefixo, fim). Por isso o desenho
  // NÃO pode "voltar" para o último espaço ao quebrar linha — o original
  // (bk.a) também nunca recua: apenas muda de linha e redesenha o glifo que
  // não coube. Recuar aqui re-desenharia texto que já estava na imagem,
  // deixando a mesma frase duas vezes na tela.
  while (p < prefixEnd) {
    uint8_t c = bytes[p];
    if (c == 32 && lineW == 0) { ++p; continue; }
    if (c == 59) {
      penY += LineHeight;
      lineW = 0;
      ++p;
      continue;
    }
    if (c < 0x80) {
      int col = colorValue(bytes, len, p);
      if (col != -1) { g->setColor(col); ++p; continue; }
      const Glyph* gl = glyph(c);
      if (maxWidth > 0 && lineW + gl->adv > maxWidth && lineW > 0) {
        penY += LineHeight;
        lineW = 0;
        continue;
      }
      lineW += gl->adv;
      ++p;
      continue;
    }
    size_t j = p;
    uint32_t cp = decodeUtf8(bytes, len, j);
    const Glyph* gl = glyph(cp);
    if (maxWidth > 0 && lineW + gl->adv > maxWidth && lineW > 0) {
      penY += LineHeight;
      lineW = 0;
      continue;
    }
    lineW += gl->adv;
    p = j;
  }

  // Fase 2: desenho a partir do fim do prefixo.
  int penX = startX + lineW;
  int baseline = penY + s_baseline;
  while (p < end) {
    uint8_t c = bytes[p];
    if (c == 32 && lineW == 0) { ++p; continue; }
    if (c == 59) {
      penX = startX;
      penY += LineHeight;
      baseline = penY + s_baseline;
      lineW = 0;
      ++p;
      continue;
    }
    if (c < 0x80) {
      int col = colorValue(bytes, len, p);
      if (col != -1) { g->setColor(col); ++p; continue; }
      const Glyph* gl = glyph(c);
      if (maxWidth > 0 && lineW + gl->adv > maxWidth && lineW > 0) {
        penX = startX;
        penY += LineHeight;
        baseline = penY + s_baseline;
        lineW = 0;
        continue;
      }
      if (g->uiScale != 1.0f)
        putGlyphUi(g, (uint32_t)c, gl, penX, baseline);
      else
        putGlyph(g, gl, penX, baseline);
      penX += gl->adv;
      lineW += gl->adv;
      ++p;
      continue;
    }
    size_t j = p;
    uint32_t cp = decodeUtf8(bytes, len, j);
    const Glyph* gl = glyph(cp);
    if (maxWidth > 0 && lineW + gl->adv > maxWidth && lineW > 0) {
      penX = startX;
      penY += LineHeight;
      baseline = penY + s_baseline;
      lineW = 0;
      continue;
    }
    if (g->uiScale != 1.0f)
      putGlyphUi(g, cp, gl, penX, baseline);
    else
      putGlyph(g, gl, penX, baseline);
    penX += gl->adv;
    lineW += gl->adv;
    p = j;
  }
}

int measureWidthScaled(const uint8_t* bytes, size_t len, int scale) {
  if (scale < 1) scale = 1;
  return measureWidth(bytes, len) * scale;
}

void drawScaled(GraphicsObj* g, int x, int y, const uint8_t* bytes, size_t len, int scale) {
  if (scale < 1) scale = 1;
  if (!ensureLoaded() || !g || !bytes || len == 0) return;

  const int baselineOff = s_baseline * scale;
  int penX = x;
  int penY = y;
  size_t p = 0;
  while (p < len) {
    uint8_t c = bytes[p];
    if (c == 32 && penX == x) { ++p; continue; }  // espaços no início da linha
    if (c == 59) {  // ';' = quebra de linha
      penX = x;
      penY += LineHeight * scale;
      ++p;
      continue;
    }
    if (c < 0x80) {
      int col = colorValue(bytes, len, p);
      if (col != -1) { g->setColor(col); ++p; continue; }
      const Glyph* gl = glyph(c);
      putGlyphScaled(g, gl, penX, penY + baselineOff, scale);
      penX += gl->adv * scale;
      ++p;
      continue;
    }
    size_t j = p;
    uint32_t cp = decodeUtf8(bytes, len, j);
    const Glyph* gl = glyph(cp);
    putGlyphScaled(g, gl, penX, penY + baselineOff, scale);
    penX += gl->adv * scale;
    p = j;
  }
}

void recordPixelGlyphs(GraphicsObj* g, int x, int y, const uint8_t* bytes, size_t len) {
  if (s_glyphGroup == GlyphGroup::None || !g || !bytes || len == 0) return;
  if (!ensureLoaded()) return;
  const int startX = x + g->transX;
  int penX = startX;
  int penY = y + g->transY;
  size_t p = 0;
  while (p < len) {
    uint8_t c = bytes[p];
    if (c == 32 && penX == startX) { ++p; continue; }
    if (c == 59) {
      penX = startX;
      penY += LineHeight;
      ++p;
      continue;
    }
    if (c < 0x80) {
      int col = colorValue(bytes, len, p);
      if (col != -1) { g->setColor(col); ++p; continue; }
      const Glyph* gl = glyph(c);
      recordGlyph(g, (uint32_t)c, penX, penY + s_baseline, 12, (float)gl->adv);
      penX += gl->adv;
      ++p;
      continue;
    }
    size_t j = p;
    uint32_t cp = decodeUtf8(bytes, len, j);
    const Glyph* gl = glyph(cp);
    recordGlyph(g, cp, penX, penY + s_baseline, 12, (float)gl->adv);
    penX += gl->adv;
    p = j;
  }
}

int measureSmoothWidth(const uint8_t* bytes, size_t len, int pixelSize) {
  if (pixelSize < 1 || !ensureSmoothLoaded() || !bytes) return 0;
  int w = 0;
  size_t i = 0;
  while (i < len) {
    uint8_t c = bytes[i];
    if (c == 59) { ++i; continue; }  // ';' = quebra de linha (sem largura)
    if (c < 0x80) {
      if (colorValue(bytes, len, i) != -1) { ++i; continue; }
      w += smoothGlyph(c, pixelSize)->adv;
      ++i;
      continue;
    }
    size_t j = i;
    uint32_t cp = decodeUtf8(bytes, len, j);
    w += smoothGlyph(cp, pixelSize)->adv;
    i = j;
  }
  return w;
}

void drawSmooth(GraphicsObj* g, int x, int y, const uint8_t* bytes, size_t len, int pixelSize) {
  if (pixelSize < 1 || !ensureSmoothLoaded() || !g || !bytes || len == 0) return;
  const int baselineOff = smoothBaseline(pixelSize);
  int penX = x;
  int penY = y;
  size_t p = 0;
  while (p < len) {
    uint8_t c = bytes[p];
    if (c == 32 && penX == x) { ++p; continue; }
    if (c == 59) {  // ';' = quebra de linha
      penX = x;
      penY += pixelSize + 4;
      ++p;
      continue;
    }
    if (c < 0x80) {
      int col = colorValue(bytes, len, p);
      if (col != -1) { g->setColor(col); ++p; continue; }
      const SmoothGlyph* gl = smoothGlyph(c, pixelSize);
      if (!recordGlyph(g, (uint32_t)c, penX, penY + baselineOff, pixelSize,
                       (float)gl->adv))
        putGlyphAA(g, gl, penX, penY + baselineOff);
      penX += gl->adv;
      ++p;
      continue;
    }
    size_t j = p;
    uint32_t cp = decodeUtf8(bytes, len, j);
    const SmoothGlyph* gl = smoothGlyph(cp, pixelSize);
    if (recordGlyph(g, cp, penX, penY + baselineOff, pixelSize, (float)gl->adv)) {
      penX += gl->adv;
      p = j;
      continue;
    }
    putGlyphAA(g, gl, penX, penY + baselineOff);
    penX += gl->adv;
    p = j;
  }
}

}  // namespace CjkFont
}  // namespace hl
