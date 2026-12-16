// main.cpp — ponto de entrada do recomp nativo de Heroes Lore: Wind of Soltia
#include "platform/platform.h"
#include "platform/cheats.h"
#include "midp/midp.h"
#include "midp/cjk_font.h"
#include "vm/vm.h"

#if defined(__has_include)
  #if __has_include(<SDL2/SDL.h>)
    #include <SDL2/SDL.h>
  #else
    #include <SDL.h>
  #endif
#else
  #include <SDL.h>
#endif
#include <cstdio>

namespace hl { void ensureInventorySizes(VM& vm);
#if defined(HL_DEV_SCREENSHOTS)
void debugGrantRecipe(VM& vm, int recipeIdx);
void debugOpenService(VM& vm, int kind);
#endif
}
#include <cstdlib>
#include <algorithm>
#include <utility>
#include <vector>
#include <cstdarg>
#include <string>
#include <csignal>
#ifndef _WIN32
#include <unistd.h>
#else
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

namespace hl {
static FILE* s_bootLog = nullptr;
void boot_log(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vprintf(fmt, args);
  va_end(args);
  if (s_bootLog) {
    va_start(args, fmt);
    vfprintf(s_bootLog, fmt, args);
    va_end(args);
    fflush(s_bootLog);
  }
}
extern Object* g_serialRunnable;
} // namespace hl

using hl::boot_log;

#ifdef _WIN32
static LONG WINAPI windowsCrashHandler(EXCEPTION_POINTERS* ep) {
  DWORD code = ep->ExceptionRecord->ExceptionCode;
  void* addr = ep->ExceptionRecord->ExceptionAddress;
  boot_log("\n==================================================\n");
  boot_log("[HARDWARE CRASH] Excecao nativa de hardware / Windows capturada!\n");
  boot_log("Codigo da Excecao: 0x%08lX\n", (unsigned long)code);
  boot_log("Endereco da Falha: %p\n", addr);
  if (hl::tctx) {
    boot_log("Thread J2ME Ativa: %u\n", hl::tctx->id);
    boot_log("[Java Call Stack no momento do Crash]:\n");
    for (int i = (int)hl::tctx->callStack.size() - 1; i >= 0; --i) {
      auto& f = hl::tctx->callStack[i];
      if (f.m && f.m->owner) {
        boot_log("  at %s.%s%s (pc=%d)\n", f.m->owner->name.c_str(), f.m->name.c_str(), f.m->desc.c_str(), f.pc);
      }
    }
  }
  boot_log("==================================================\n");
  if (hl::s_bootLog) fflush(hl::s_bootLog);

  char msg[1024];
  snprintf(msg, sizeof(msg),
    "O jogo encontrou uma falha fatal e precisou encerrar.\n\n"
    "Codigo: 0x%08lX em %p\n"
    "Os detalhes completos foram salvos no arquivo 'heroes_lore_2.log'.",
    (unsigned long)code, addr);
  MessageBoxA(nullptr, msg, "Heroes Lore 2 - Falha Fatal", MB_OK | MB_ICONERROR);
  return EXCEPTION_EXECUTE_HANDLER;
}
#endif

static void posixSignalHandler(int sig) {
  boot_log("\n==================================================\n");
  boot_log("[SIGNAL CRASH] Sinal do sistema capturado: %d (%s)\n", sig,
    sig == SIGSEGV ? "SIGSEGV - Acesso de Memoria Invalido" :
    sig == SIGABRT ? "SIGABRT - Abort / Assercao" :
    sig == SIGFPE  ? "SIGFPE - Divisao por Zero / Aritmetica" :
    sig == SIGILL  ? "SIGILL - Instrucao Ilegal" : "Outro Sinal");
  if (hl::tctx) {
    boot_log("Thread J2ME Ativa: %u\n", hl::tctx->id);
    boot_log("[Java Call Stack no momento do Crash]:\n");
    for (int i = (int)hl::tctx->callStack.size() - 1; i >= 0; --i) {
      auto& f = hl::tctx->callStack[i];
      if (f.m && f.m->owner) {
        boot_log("  at %s.%s%s (pc=%d)\n", f.m->owner->name.c_str(), f.m->name.c_str(), f.m->desc.c_str(), f.pc);
      }
    }
  }
  boot_log("==================================================\n");
  if (hl::s_bootLog) fflush(hl::s_bootLog);
#ifdef _WIN32
  _exit(128 + sig);
#else
  _exit(128 + sig);
#endif
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  setvbuf(stderr, nullptr, _IONBF, 0);
  using namespace hl;
  if (argc > 0 && argv && argv[0]) {
    Platform::setExecutablePath(argv[0]);
  }

#ifdef _WIN32
  SetUnhandledExceptionFilter(windowsCrashHandler);
#endif
  signal(SIGSEGV, posixSignalHandler);
  signal(SIGABRT, posixSignalHandler);
  signal(SIGFPE,  posixSignalHandler);
  signal(SIGILL,  posixSignalHandler);

#ifdef __SWITCH__
  s_bootLog = fopen("sdmc:/heroes_lore_2_boot.log", "a");
  if (!s_bootLog) s_bootLog = fopen("sdmc:/switch/heroes_lore_2/boot.log", "a");
  if (!s_bootLog) s_bootLog = fopen("heroes_lore_2_boot.log", "a");
  if (s_bootLog) {
    dup2(fileno(s_bootLog), STDOUT_FILENO);
    dup2(fileno(s_bootLog), STDERR_FILENO);
  }
#else
  s_bootLog = fopen("heroes_lore_2.log", "w");
  if (!s_bootLog) s_bootLog = fopen("heroes_lore_2.log", "a");
#endif

  boot_log("==================================================\n");
  boot_log(" Heroes Lore 2: The Knight of Frozen Sea — Native Recomp\n");
  boot_log(" C++17 + SDL2 Pixel-Perfect Native Port\n");
  boot_log(" Port Nativo por David Kalil Braga (2026) (Windows, Linux, Android, Switch)\n");
  boot_log("==================================================\n");

  std::string dataDir = "reference/extracted";
  if (argc > 1) {
    dataDir = argv[1];
  } else {
#ifdef __ANDROID__
    dataDir = ""; // No Android APK, os assets ficam na raiz do AssetManager
#elif defined(__SWITCH__)
    dataDir = "reference/extracted"; // No Switch, readAsset resolve via romfs:/ ou relativo
#else
    const char* candidates[] = {
      "reference/extracted",
      "../reference/extracted",
      "../../reference/extracted",
      "assets",
      "../assets",
      "usr/share/heroes_lore_2/assets",
      "/usr/share/heroes_lore_2/assets"
    };
    for (const char* c : candidates) {
      auto testBuf = Platform::readAsset(std::string(c) + "/META-INF/MANIFEST.MF");
      if (!testBuf.empty()) { dataDir = c; break; }
    }
#endif
  }
  boot_log("[Init] Usando pasta de dados: %s\n", dataDir.c_str());

  // Inicializa janela e áudio SDL2 (escala 2x: 480x640)
  boot_log("[Init] Inicializando plataforma SDL2...\n");
  if (!Platform::init(2)) {
    boot_log("[Init] ERRO FATAL: Falha ao inicializar plataforma SDL2.\n");
    if (s_bootLog) fclose(s_bootLog);
    return 1;
  }
  boot_log("[Init] Plataforma SDL2 inicializada!\n");

  VM vm;
  boot_log("[Init] Inicializando VM J2ME...\n");
  vm.init(dataDir);
  boot_log("[Init] VM J2ME inicializada!\n");

  // Inicializa contexto de thread para a thread principal
  ThreadCtx mainCtx;
  mainCtx.id = vm.nextTid++;
  tctx = &mainCtx;
  vm.threads.push_back(&mainCtx);
  vm.mainCtx = &mainCtx;
  vm.mainTid = (unsigned long)SDL_ThreadID();

  // Cria Graphics para a tela principal (240x320)
  ClassInfo* cg = vm.mustClass("javax/microedition/lcdui/Graphics");
  g_screenGraphics = vm.alloc<GraphicsObj>(cg, K_GRAPHICS);
  g_screenGraphics->target = nullptr;
  g_screenGraphics->resetClip();
  vm.roots.push_back(g_screenGraphics);

  boot_log("[Init] Carregando MIDlet principal rpg/RPGHero2...\n");
  ClassInfo* midletClass = vm.mustClass("rpg/RPGHero2");
  Object* midlet = vm.newObject(midletClass);
  vm.roots.push_back(midlet);

  vm.gilLock();
  tctx = &mainCtx;
  try {
    Value args[1];
    args[0].o = midlet;
    Value ret[2];
    boot_log("[Init] Chamando construtor <init>()...\n");
    vm.invoke(vm.mustMethod(midletClass, "<init>:()V"), args, ret);
    boot_log("[Init] <init>() concluído com sucesso.\n");
    boot_log("[Init] Chamando startApp()...\n");
    vm.invoke(vm.mustMethod(midletClass, "startApp:()V"), args, ret);
    boot_log("[Init] startApp() finalizou com sucesso!\n");

    boot_log("[Init] Configurando viewport e variáveis gráficas de proporção na VM...\n");
    Platform::updateViewport(vm);
  } catch (JavaThrow& jt) {
    boot_log("[Init] Exceção Java durante inicialização: %s\n", describeThrowable(vm, jt.ex).c_str());
    tctx = nullptr;
    vm.gilUnlock();
    Platform::shutdown();
    if (s_bootLog) fclose(s_bootLog);
    return 1;
  } catch (const std::exception& e) {
    boot_log("[Init] std::exception durante inicialização: %s\n", e.what());
    tctx = nullptr;
    vm.gilUnlock();
    Platform::shutdown();
    if (s_bootLog) fclose(s_bootLog);
    return 1;
  } catch (...) {
    boot_log("[Init] Exceção desconhecida durante inicialização!\n");
    tctx = nullptr;
    vm.gilUnlock();
    Platform::shutdown();
    if (s_bootLog) fclose(s_bootLog);
    return 1;
  }
  tctx = nullptr;
  vm.gilUnlock();

  boot_log("[Game] Loop principal iniciado. Bom jogo!\n");

#ifndef __SWITCH__
  [[maybe_unused]] auto saveBMP = [](const char* filename, const uint32_t* pixels, int w, int h) {
    uint8_t header[54] = {
      'B', 'M',
      0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0,
      40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      1, 0, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    int sz = 54 + w * h * 4;
    header[2] = (uint8_t)(sz & 0xFF); header[3] = (uint8_t)((sz >> 8) & 0xFF);
    header[4] = (uint8_t)((sz >> 16) & 0xFF); header[5] = (uint8_t)((sz >> 24) & 0xFF);
    header[18] = (uint8_t)(w & 0xFF); header[19] = (uint8_t)((w >> 8) & 0xFF);
    int nh = -h;
    header[22] = (uint8_t)(nh & 0xFF); header[23] = (uint8_t)((nh >> 8) & 0xFF);
    header[24] = (uint8_t)((nh >> 16) & 0xFF); header[25] = (uint8_t)((nh >> 24) & 0xFF);
    FILE* fp = fopen(filename, "wb");
    if (fp) {
      fwrite(header, 1, 54, fp);
      fwrite(pixels, 4, w * h, fp);
      fclose(fp);
    }
  };
#endif

  [[maybe_unused]] int frameCount = 0;
#if defined(HL_DEV_SCREENSHOTS) && !defined(__SWITCH__)
  // Dev: HL_KEYSCRIPT="frame:tecla,frame:tecla,..." envia teclas em frames fixos
  // (ex.: 300:56 = DOWN; 320:53 = FIRE) para testar fluxos sem interação manual.
  std::vector<std::pair<int, int>> keyScript;
  if (const char* ks = std::getenv("HL_KEYSCRIPT")) {
    int fr = 0, kc = 0, used = 0;
    const char* cur = ks;
    while (std::sscanf(cur, "%d:%d%n", &fr, &kc, &used) == 2) {
      keyScript.push_back({fr, kc});
      cur += used;
      if (*cur == ',') ++cur; else break;
    }
  }
  // Dev: HL_SHOT_FRAMES="frame,frame,..." define os quadros capturados e
  // HL_NO_AUTOFIRE desliga o script FIRE embutido (para roteiros próprios).
  std::vector<int> shotFrames;
  if (const char* sf = std::getenv("HL_SHOT_FRAMES")) {
    int fr = 0, used = 0;
    const char* cur = sf;
    while (std::sscanf(cur, "%d%n", &fr, &used) == 1) {
      shotFrames.push_back(fr);
      cur += used;
      if (*cur == ',') ++cur; else break;
    }
  }
  if (shotFrames.empty()) {
    shotFrames = {1, 10, 30, 60, 120, 160, 200, 260, 320, 400, 480, 560, 640, 800};
  }
  const bool autoFire = std::getenv("HL_NO_AUTOFIRE") == nullptr;
#endif

  // Loop principal de renderização e eventos
  while (Platform::pollEvents(vm)) {
    vm.gilLock();
    tctx = &mainCtx;

    // Executa serial runnable se agendado por callSerially
    if (g_serialRunnable) {
      Object* r = g_serialRunnable;
      g_serialRunnable = nullptr;
      try {
        Value ret[2];
        vm.invokeVirtual(r, "run:()V", nullptr, 0, ret);
      } catch (JavaThrow& jt) {
        boot_log("[serialRunnable] Exceção: %s\n", describeThrowable(vm, jt.ex).c_str());
        vm.dumpStackTrace();
      }
    }

#if defined(HL_DEV_SCREENSHOTS) && !defined(__SWITCH__)
    // Dev: HL_KEYSCRIPT (ver acima)
    for (const auto& ev : keyScript) {
      if (ev.first != frameCount || !g_display || !g_display->current) continue;
      try {
        Value ka[1]; ka[0].i = ev.second; Value kr[2];
        vm.invokeVirtual(g_display->current, "keyPressed:(I)V", ka, 1, kr);
        vm.invokeVirtual(g_display->current, "keyReleased:(I)V", ka, 1, kr);
        boot_log("[devkey] frame %d tecla %d\n", frameCount, ev.second);
      } catch (JavaThrow& jt) {
        boot_log("[devkey] Exceção: %s\n", describeThrowable(vm, jt.ex).c_str());
        vm.dumpStackTrace();
      }
    }
    // Dev: HL_DEV_WARP="frame:mapa:x:y:dir" executa u.b(BBBB)V (transição
    // normal do jogo) para teleportar até um mapa/posição e testar eventos.
    static bool s_warpDone = false;
    if (!s_warpDone) {
      if (const char* w = std::getenv("HL_DEV_WARP")) {
        int fr = 0, mapId = 0, wx = 0, wy = 0, wdir = 1;
        if (std::sscanf(w, "%d:%d:%d:%d:%d", &fr, &mapId, &wx, &wy, &wdir) == 5 &&
            frameCount == fr) {
          ClassInfo* uCls = vm.findClass("u");
          Method* m = uCls ? vm.findMethod(uCls, "b:(BBBB)V") : nullptr;
          if (m) {
            Value a[4];
            a[0].i = mapId; a[1].i = wx; a[2].i = wy; a[3].i = wdir;
            Value r[2];
            vm.invoke(m, a, r);
            // Limpa a imagem estática da caixa de diálogo (ae.a:Image): o
            // warp pula a narração de abertura e deixaria o texto antigo nela.
            ClassInfo* aeCls = vm.findClass("ae");
            FieldInfo* fDlgImg = aeCls ? vm.findField(aeCls, "a:Ljavax/microedition/lcdui/Image;") : nullptr;
            if (fDlgImg && fDlgImg->isStatic && fDlgImg->index >= 0) {
              aeCls->statics[fDlgImg->index].o = nullptr;
            }
            boot_log("[devwarp] frame %d -> mapa %d (%d,%d) dir %d\n",
                     frameCount, mapId, wx, wy, wdir);
            s_warpDone = true;
          }
        }
      }
    }
    // Dev: HL_DEV_LANG="frame:en|zh" troca o idioma em tempo real (mesmo
    // caminho do menu 设置: Platform::nextLanguage) para validar a recarga
    // das tabelas/diálogos do mapa ativo sem navegar pelo menu.
    static bool s_devLangDone = false;
    if (!s_devLangDone) {
      if (const char* lg = std::getenv("HL_DEV_LANG")) {
        int fr = 0;
        char lang[8] = {0};
        if (std::sscanf(lg, "%d:%7s", &fr, lang) == 2 && frameCount == fr) {
          const std::string cur = Platform::getCurrentLanguage();
          const std::string want = (lang[0] == 'e') ? "en" : "zh";
          if (cur != want) Platform::nextLanguage(&vm);
          boot_log("[devlang] frame %d idioma %s\n", frameCount,
                   Platform::getCurrentLanguage().c_str());
          s_devLangDone = true;
        }
      }
    }
    // Dev: script de teclas (FIRE=53) para validar fluxo de menu sem interação manual
    if (autoFire && g_display && g_display->current &&
        (frameCount == 330 || frameCount == 420 || frameCount == 510 || frameCount == 600 || frameCount == 690)) {
      try {
        Value ka[1]; ka[0].i = 53; Value kr[2];
        vm.invokeVirtual(g_display->current, "keyPressed:(I)V", ka, 1, kr);
        vm.invokeVirtual(g_display->current, "keyReleased:(I)V", ka, 1, kr);
      } catch (JavaThrow& jt) {
        boot_log("[devkey] Exceção: %s\n", describeThrowable(vm, jt.ex).c_str());
        vm.dumpStackTrace();
      }
    }
#endif
#if defined(HL_DEV_SCREENSHOTS) && !defined(__SWITCH__)
    if (std::getenv("HL_DEBUG_RECIPE") && frameCount == 1000) {
      debugGrantRecipe(vm, 11);
    }
    if (const char* svc = std::getenv("HL_DEV_SERVICE")) {
      int fr = 0, kind = 0;
      if (std::sscanf(svc, "%d:%d", &fr, &kind) == 2 && frameCount == fr) {
        debugOpenService(vm, kind);
      }
    }
    // Dev: HL_DEBUG_CHEATS=<frame> abre o modal de cheats nesse quadro para
    // validar o layout/localização sem navegar pelo menu de opções.
    if (const char* ch = std::getenv("HL_DEBUG_CHEATS")) {
      int fr = std::atoi(ch);
      if (frameCount == fr) Platform::openCheats(&vm);
    }
    // Dev: HL_DEBUG_CLOUD=<frame> abre o modal do Cloud Save nesse quadro para
    // validar clique de mouse e estados do Device Flow sem navegar pelos menus.
    if (const char* cl = std::getenv("HL_DEBUG_CLOUD")) {
      int fr = std::atoi(cl);
      if (frameCount == fr) Platform::openCloudSave(&vm);
    }
    // Dev: HL_DEBUG_ASPECT=<frame> alterna 3:4 <-> 16:9 nesse quadro para
    // validar a troca de orientação com menus/overlay abertos.
    if (const char* asp = std::getenv("HL_DEBUG_ASPECT")) {
      int fr = std::atoi(asp);
      if (frameCount == fr) Platform::toggleAspect(&vm);
    }
#endif
    // Sincroniza cheats (God Mode e SP Infinito) antes da renderização do frame
    Cheats::update(&vm);

    // Inventário/bolsa: capacidade 9x7 = 63 assim que a classe u existir.
    ensureInventorySizes(vm);

    // Renderiza quadro do Canvas ativo
    if (g_display && g_display->current) {
      g_screenGraphics->resetClip();
      g_screenGraphics->transX = 0;
      g_screenGraphics->transY = 0;
      // Troca de Canvas (título -> jogo, save, etc.) ou de viewport: descarta
      // o texto do menu anterior de forma determinística.
      static Object* s_lastCanvas = nullptr;
      static int s_lastW = 0, s_lastH = 0;
      if (g_display->current != s_lastCanvas || g_screenWidth != s_lastW ||
          g_screenHeight != s_lastH) {
        s_lastCanvas = g_display->current;
        s_lastW = g_screenWidth;
        s_lastH = g_screenHeight;
        hl::CjkFont::clearScreenGlyphs();
      }
      // Texto dos menus que será redesenhado pelo SDL em resolução nativa
      // (ver CjkFont::ScreenGlyph). Desliga a gravação; os glifos do menu
      // continuam válidos até uma troca de tela/saída.
      hl::CjkFont::resetScreenGlyphs();
      Value args[1];
      args[0].o = g_screenGraphics;
      Value ret[2];
      try {
        vm.invokeVirtual(g_display->current, "paint:(Ljavax/microedition/lcdui/Graphics;)V", args, 1, ret);
      } catch (JavaThrow& jt) {
        boot_log("[paint] Exceção: %s\n", describeThrowable(vm, jt.ex).c_str());
        vm.dumpStackTrace();
      }
      // Registra a assinatura do framebuffer nos cantos do texto do menu.
      hl::CjkFont::finalizeScreenGlyphs();
    }

    Cheats::update(&vm);

    tctx = nullptr;
    vm.gilUnlock();

    // Apresenta tela na janela SDL
    Platform::present();

    frameCount++;
#if defined(HL_DEV_SCREENSHOTS) && !defined(__SWITCH__)
    if (std::find(shotFrames.begin(), shotFrames.end(), frameCount) != shotFrames.end()) {
      char fname[64];
      snprintf(fname, sizeof(fname), "screenshot_frame_%d.bmp", frameCount);
      saveBMP(fname, g_screenBuffer, g_screenWidth, g_screenHeight);
      printf("[Frame %d] Salvo screenshot %s (current Canvas: %s)\n",
             frameCount, fname, (g_display && g_display->current) ? g_display->current->cls->name.c_str() : "none");
    }
#endif

    // Controle de taxa de quadros de alta precisão (30 FPS Nostalgia vs 60 FPS Fluido)
    Platform::framePacerWait();
  }

#if defined(HL_DEV_SCREENSHOTS) && !defined(__SWITCH__)
  boot_log("[Dev] Quadros executados: %d\n", frameCount);
#endif
  boot_log("[Game] Encerrando graciosamente...\n");
  Platform::shutdown();
  if (s_bootLog) {
    fclose(s_bootLog);
    s_bootLog = nullptr;
  }
  return 0;
}
