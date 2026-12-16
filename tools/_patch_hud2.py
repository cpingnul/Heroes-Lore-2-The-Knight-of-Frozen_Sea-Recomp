import io, os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
p = os.path.join(BASE, 'src', 'vm', 'natives.cpp')
s = io.open(p, encoding='utf-8').read()

start_marker = '// -------------------------------------------------------------\n// HUD do mapa:'
end_marker = '// -------------------------------------------------------------\n// aj:'
start = s.index(start_marker)
end = s.index(end_marker)
assert start < end

new = '''// -------------------------------------------------------------
// HUD do mapa: barras de HP/SP ampliadas, slots de skill com as teclas
// originais (1/3/7/9), slot de poção (0) e remoção dos dois "touros"
// escuros nas laterais.
//
// bd.b(II)V (fundo antigo) é neutralizado; bd.d()V executa o bytecode
// original (avisos, alvo, EXP) e depois redesenha o rodapé ampliado.
// O rodapé novo é mais alto que o original (26px), por isso os avisos que
// o jogo desenhava logo acima da HUD são redesenhados acima da faixa.
// -------------------------------------------------------------
namespace {

struct HudCache {
  bool ready = false;
  ClassInfo* uCls = nullptr;
  ClassInfo* ciCls = nullptr;
  ClassInfo* bdCls = nullptr;
  ClassInfo* bCls = nullptr;
  ClassInfo* asCls = nullptr;
  FieldInfo* uPlayer = nullptr;        // u.a:Lb;
  FieldInfo* uInv = nullptr;           // u.a:Lci;
  FieldInfo* fHpCur = nullptr;
  FieldInfo* fHpMax = nullptr;
  FieldInfo* fSpCur = nullptr;
  FieldInfo* fSpMax = nullptr;
  FieldInfo* fExpCur = nullptr;
  FieldInfo* fExpMax = nullptr;
  FieldInfo* ciSel = nullptr;          // ci.a:B
  FieldInfo* cpType = nullptr;         // cp.g:B
  FieldInfo* cpCount = nullptr;        // cp.c:I
  FieldInfo* bdTipImg = nullptr;       // bd.b:Ljavax/microedition/lcdui/Image;
  FieldInfo* bdTipFrames = nullptr;    // bd.n:I
  FieldInfo* bdTipSuppress = nullptr;  // bd.h:Z
  FieldInfo* bdFlashCounter = nullptr; // bd.b:B
  FieldInfo* bFlashHp = nullptr;       // b.a:S
  FieldInfo* bFlashSp = nullptr;       // b.b:S
  FieldInfo* asFlashImgs = nullptr;    // as.g:[Ljavax/microedition/lcdui/Image;
  Method* ciSelect = nullptr;          // ci.b()V
  Method* ciCurrent = nullptr;         // ci.a()Lcp;
  Method* bdSkillSlot = nullptr;       // bd.d(BII)V
  Method* bdIcon = nullptr;            // bd.a(IIB)V
  Method* fNum = nullptr;              // f.a(Graphics;IIIII)V
};

HudCache s_hud;

void hudEnsure(VM& vm) {
  if (s_hud.ready) return;
  ClassInfo* uCls = vm.findClass("u");
  ClassInfo* bCls = vm.findClass("b");
  ClassInfo* ciCls = vm.findClass("ci");
  ClassInfo* cpCls = vm.findClass("cp");
  ClassInfo* bdCls = vm.findClass("bd");
  ClassInfo* fCls = vm.findClass("f");
  ClassInfo* asCls = vm.findClass("as");
  if (!uCls || !bCls || !ciCls || !cpCls || !bdCls || !fCls || !asCls) return;
  s_hud.ready = true;
  s_hud.uCls = uCls;
  s_hud.ciCls = ciCls;
  s_hud.bdCls = bdCls;
  s_hud.bCls = bCls;
  s_hud.asCls = asCls;
  s_hud.uPlayer = vm.findField(uCls, "a:Lb;");
  s_hud.uInv = vm.findField(uCls, "a:Lci;");
  s_hud.fHpCur = vm.findField(bCls, "a:I");
  s_hud.fHpMax = vm.findField(bCls, "d:I");
  s_hud.fSpCur = vm.findField(bCls, "b:I");
  s_hud.fSpMax = vm.findField(bCls, "e:I");
  s_hud.fExpCur = vm.findField(bCls, "c:I");
  s_hud.fExpMax = vm.findField(bCls, "f:I");
  s_hud.ciSel = vm.findField(ciCls, "a:B");
  s_hud.cpType = vm.findField(cpCls, "g:B");
  s_hud.cpCount = vm.findField(cpCls, "c:I");
  s_hud.bdTipImg = vm.findField(bdCls, "b:Ljavax/microedition/lcdui/Image;");
  s_hud.bdTipFrames = vm.findField(bdCls, "n:I");
  s_hud.bdTipSuppress = vm.findField(bdCls, "h:Z");
  s_hud.bdFlashCounter = vm.findField(bdCls, "b:B");
  s_hud.bFlashHp = vm.findField(bCls, "a:S");
  s_hud.bFlashSp = vm.findField(bCls, "b:S");
  s_hud.asFlashImgs = vm.findField(asCls, "g:[Ljavax/microedition/lcdui/Image;");
  s_hud.ciSelect = vm.findMethod(ciCls, "b:()V");
  s_hud.ciCurrent = vm.findMethod(ciCls, "a:()Lcp;");
  s_hud.bdSkillSlot = vm.findMethod(bdCls, "d:(BII)V");
  s_hud.bdIcon = vm.findMethod(bdCls, "a:(IIB)V");
  s_hud.fNum = vm.findMethod(fCls, "a:(Ljavax/microedition/lcdui/Graphics;IIIII)V");
}

Value* hudField(Instance* inst, FieldInfo* f) {
  if (!inst || !f || f->index < 0 || f->index >= (int)inst->f.size()) return nullptr;
  return &inst->f[f->index];
}

int hudInt(Instance* inst, FieldInfo* f) {
  Value* v = hudField(inst, f);
  return v ? v->i : 0;
}

Object* hudStaticObj(ClassInfo* cls, FieldInfo* f) {
  if (!cls || !f || f->index < 0 || f->index >= (int)cls->statics.size()) return nullptr;
  return cls->statics[f->index].o;
}

// Barra com moldura de 1px, trilho escuro e realce no topo do preenchimento.
void hudBarFrame(GraphicsObj* g, int x, int y, int w, int h, int cur, int max,
                 uint32_t frame, uint32_t track, uint32_t fill, uint32_t hi) {
  if (w < 4 || h < 4) return;
  g->setColor(frame);
  g->fillRect(x, y, w, h);
  g->setColor(track);
  g->fillRect(x + 1, y + 1, w - 2, h - 2);
  if (max > 0 && cur > 0) {
    int fw = (int)((long long)cur * (w - 2) / max);
    if (fw < 1) fw = 1;
    if (fw > w - 2) fw = w - 2;
    g->setColor(fill);
    g->fillRect(x + 1, y + 1, fw, h - 2);
    g->setColor(hi);
    g->fillRect(x + 1, y + 1, fw, 1);
  }
}

void hudSlotBox(GraphicsObj* g, int x, int y, int w, int h) {
  g->setColor(0x0C111A);
  g->fillRect(x, y, w, h);
  g->setColor(0x3A4E64);
  g->drawRect(x, y, w - 1, h - 1);
}

}  // namespace

// Fundo antigo (touros + faixas): neutralizado.
static void bd_hud_bg_native(VM&, Value*, Value*) {
}

static void bd_hud_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "d:()V";

  hudEnsure(vm);
  Object* selfObj = args[0].o;
  Instance* self = (selfObj && selfObj->kind == K_INST) ? static_cast<Instance*>(selfObj) : nullptr;

  // O bytecode suprime o aviso por um quadro quando `h` está setado (troca de
  // mensagem). Captura antes de executar, pois ele zera a flag.
  bool tipSuppressed = false;
  if (self && s_hud.ready) {
    Value* hv = hudField(self, s_hud.bdTipSuppress);
    if (hv) tipSuppressed = hv->i != 0;
  }

  invokeClassOriginal(vm, "bd", kKey, args, ret);
  GraphicsObj* g = g_screenGraphics;
  if (!g || !s_hud.ready) return;

  Object* playerObj = hudStaticObj(s_hud.uCls, s_hud.uPlayer);
  Object* invObj = hudStaticObj(s_hud.uCls, s_hud.uInv);
  if (!playerObj || playerObj->kind != K_INST) return;
  Instance* player = static_cast<Instance*>(playerObj);

  const int sw = netStaticInt(vm, "bw", "g:I");
  const int sh = netStaticInt(vm, "bw", "h:I");
  const int hudH = 40;
  const int top = sh - hudH;
  const int slot = 20;
  const int slotGap = 5;
  const int skillAreaW = slot * 4 + slotGap * 3;    // 95
  const int potionGap = 8;
  const int blockW = skillAreaW + potionGap + slot; // 123
  const int rightX = sw - 8 - blockW;
  const int barX = 8;
  const int barW = rightX - barX - 14;
  const int slotY = top + 4;
  const int labelY = slotY + slot + 2;

  g->setClip(0, 0, sw, sh);
  g->setColor(0x000000);
  g->fillRect(0, top, sw, hudH);
  g->setColor(0x2A3A4A);
  g->drawLine(0, top, sw, top);
  g->setColor(0x101820);
  g->drawLine(0, top + 1, sw, top + 1);

  // Barras: HP (verde) e SP (azul) empilhadas, EXP fina na base.
  hudBarFrame(g, barX, top + 4, barW, 11,
              hudInt(player, s_hud.fHpCur), hudInt(player, s_hud.fHpMax),
              0x35505F, 0x2A1216, 0x35C04E, 0xB8FFC0);
  hudBarFrame(g, barX, top + 18, barW, 11,
              hudInt(player, s_hud.fSpCur), hudInt(player, s_hud.fSpMax),
              0x35505F, 0x121A2E, 0x3E86FF, 0xC0D8FF);
  {
    const int expCur = hudInt(player, s_hud.fExpCur);
    const int expMax = hudInt(player, s_hud.fExpMax);
    g->setColor(0x141414);
    g->fillRect(barX, top + 32, barW, 3);
    if (expMax > 0 && expCur > 0) {
      int fw = (int)((long long)expCur * barW / expMax);
      if (fw < 1) fw = 1;
      if (fw > barW) fw = barW;
      g->setColor(0xD8D8D8);
      g->fillRect(barX, top + 32, fw, 3);
    }
  }

  // Quatro slots de skill (teclas originais 1/3/7/9).
  static const int kSkillKeys[4] = {1, 3, 7, 9};
  for (int i = 0; i < 4; ++i)
    hudSlotBox(g, rightX + i * (slot + slotGap), slotY, slot, slot);

  // Poção rápida (tecla 0).
  const int px = rightX + skillAreaW + potionGap;
  hudSlotBox(g, px, slotY, slot, slot);

  for (int i = 0; i < 4; ++i) {
    const int bx = rightX + i * (slot + slotGap);
    if (s_hud.bdSkillSlot) {
      Value a[4];
      a[0].o = args[0].o;
      a[1].i = i;
      a[2].i = bx + 4;
      a[3].i = slotY + 4;
      Value r[2];
      vm.invokeRaw(s_hud.bdSkillSlot, a, r);
    }
    g->setClip(0, 0, sw, sh);
    // bd.d(BII)V desenha a tecla em fonte 4px na borda; apaga para usar a
    // etiqueta maior abaixo do slot.
    g->setColor(0x000000);
    g->fillRect(bx - 1, slotY + 5, 5, 11);
    g->setColor(0x0C111A);
    g->fillRect(bx + 1, slotY + 5, 3, 11);
    g->setColor(0x3A4E64);
    g->drawRect(bx, slotY, slot - 1, slot - 1);
    if (s_hud.fNum) {
      Value na[6];
      na[0].o = g;
      na[1].i = kSkillKeys[i];
      na[2].i = bx + slot / 2;
      na[3].i = labelY;
      na[4].i = 1;  // HCENTER
      na[5].i = 0;
      Value nr[2];
      vm.invokeRaw(s_hud.fNum, na, nr);
    }
  }

  // Ícone e contagem da poção.
  if (invObj && invObj->kind == K_INST) {
    Instance* ci = static_cast<Instance*>(invObj);
    const int sel = hudInt(ci, s_hud.ciSel);
    if (sel < 0 && s_hud.ciSelect) {
      Value a[1]; a[0].o = invObj; Value r[2];
      vm.invokeRaw(s_hud.ciSelect, a, r);
    }
    Object* cp = nullptr;
    if (s_hud.ciCurrent) {
      Value a[1]; a[0].o = invObj; Value r[2];
      vm.invokeRaw(s_hud.ciCurrent, a, r);
      if (r[0].o && r[0].o->kind == K_INST) cp = r[0].o;
    }
    if (cp && s_hud.bdIcon) {
      Value a[3];
      a[0].i = px + 4;
      a[1].i = slotY + 4;
      a[2].i = hudInt(static_cast<Instance*>(cp), s_hud.cpType);
      Value r[2];
      vm.invokeRaw(s_hud.bdIcon, a, r);
      g->setClip(0, 0, sw, sh);
      g->setColor(0x3A4E64);
      g->drawRect(px, slotY, slot - 1, slot - 1);
      const int cnt = hudInt(static_cast<Instance*>(cp), s_hud.cpCount);
      if (cnt > 1 && s_hud.fNum) {
        Value na[6];
        na[0].o = g;
        na[1].i = cnt;
        na[2].i = px + slot - 3;
        na[3].i = slotY + 10;
        na[4].i = 8;  // RIGHT
        na[5].i = 0;
        Value nr[2];
        vm.invokeRaw(s_hud.fNum, na, nr);
      }
    }
  }
  if (s_hud.fNum) {
    Value na[6];
    na[0].o = g;
    na[1].i = 0;
    na[2].i = px + slot / 2;
    na[3].i = labelY;
    na[4].i = 1;
    na[5].i = 0;
    Value nr[2];
    vm.invokeRaw(s_hud.fNum, na, nr);
  }

  // Avisos (texto de item obtido etc.) que o original desenhava entre
  // h-42 e h-26 agora ficam acima da faixa.
  g->setClip(0, 0, sw, sh);
  if (!tipSuppressed && self && s_hud.bdTipFrames && s_hud.bdTipImg) {
    Value* frames = hudField(self, s_hud.bdTipFrames);
    Object* img = nullptr;
    Value* iv = hudField(self, s_hud.bdTipImg);
    if (iv) img = iv->o;
    if (frames && frames->i > 0 && img && img->kind == K_IMAGE) {
      ImageObj* io = static_cast<ImageObj*>(img);
      const int tipX = netStaticInt(vm, "bw", "i:I");
      g->drawImage(io, tipX, top - 2 - io->height, 17);  // TOP | HCENTER
    }
  }

  // Ícones piscantes de HP/SP restaurados (o original os desenha acima da
  // HUD antiga de 26px; reposicionados acima da faixa nova).
  if (self && s_hud.bdFlashCounter) {
    Value* hpv = hudField(player, s_hud.bFlashHp);
    Value* spv = hudField(player, s_hud.bFlashSp);
    Value* cv = hudField(self, s_hud.bdFlashCounter);
    Object* arrObj = hudStaticObj(s_hud.asCls, s_hud.asFlashImgs);
    if (hpv && spv && cv && arrObj && arrObj->kind == K_ARRAY) {
      const int blink = cv->i;
      if (blink >= 1 && blink < 5 && (hpv->i > 0 || spv->i > 0)) {
        Array* arr = static_cast<Array*>(arrObj);
        const int fx = ((sw - 120) >> 1) + 2;
        int k = 0;
        if (hpv->i > 0 && arr->len > 0) {
          Object* i0 = arr->refs()[0];
          if (i0 && i0->kind == K_IMAGE)
            g->drawImage(static_cast<ImageObj*>(i0), fx, top - 2, 36);  // BOTTOM | LEFT
          k = 1;
        }
        if (spv->i > 0 && arr->len > 1) {
          Object* i1 = arr->refs()[1];
          if (i1 && i1->kind == K_IMAGE)
            g->drawImage(static_cast<ImageObj*>(i1), fx + 12 * k, top - 2, 36);
        }
      }
    }
  }

  g->setClip(0, 0, sw, sh);
}

'''

s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok')
