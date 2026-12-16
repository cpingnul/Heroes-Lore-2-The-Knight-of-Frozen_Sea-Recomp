// natives.cpp — implementação de métodos nativos da biblioteca padrão Java (java.lang, java.util, java.io)
#include "vm.h"
#include "../platform/platform.h"
#include "../platform/updater.h"
#include "../platform/cloud_save.h"
#include "../platform/cheats.h"
#include "../midp/midp.h"
#include "../midp/cjk_font.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <chrono>

namespace hl {

// Helper para ler string Java
static std::u16string getStr(Object* o) {
  if (!o || o->kind != K_STRING) return u"";
  return static_cast<Str*>(o)->s;
}

static std::string getStrUtf8(Object* o) {
  return toUtf8(getStr(o));
}

// -------------------------------------------------------------
// java/lang/Object
// -------------------------------------------------------------
static void Object_init(VM&, Value*, Value*) {}

static void Object_equals(VM&, Value* args, Value* ret) {
  ret[0].i = (args[0].o == args[1].o) ? 1 : 0;
}

static void Object_getClass(VM& vm, Value* args, Value* ret) {
  if (!args[0].o) vm.npe();
  ret[0].o = vm.classObjOf(args[0].o->cls);
}

static void Object_toString(VM& vm, Value* args, Value* ret) {
  if (!args[0].o) vm.npe();
  char buf[64];
  snprintf(buf, sizeof(buf), "%s@%p", args[0].o->cls->name.c_str(), (void*)args[0].o);
  ret[0].o = vm.newStrUtf8(buf);
}

// -------------------------------------------------------------
// java/lang/Class
// -------------------------------------------------------------
static void Class_getResourceAsStream(VM& vm, Value* args, Value* ret) {
  if (!args[0].o) vm.npe();
  Object* strObj = args[1].o;
  if (!strObj) { ret[0].o = nullptr; return; }
  std::string path = getStrUtf8(strObj);
  if (path.empty()) { ret[0].o = nullptr; return; }

  // Normaliza caminho (remove barra inicial)
  std::string relPath = path;
  if (relPath[0] == '/' || relPath[0] == '\\') relPath = relPath.substr(1);

  // Procura no diretório de dados
  std::string fullPath = vm.dataDir.empty() ? relPath : (vm.dataDir + "/" + relPath);
  std::vector<uint8_t> buf = Platform::readAsset(fullPath);
  if (buf.empty()) {
    buf = Platform::readAsset(relPath);
  }
  if (buf.empty()) {
    ret[0].o = nullptr;
    return;
  }

  ClassInfo* cbais = vm.mustClass("java/io/ByteArrayInputStream");
  Bais* bais = vm.alloc<Bais>(cbais, K_BAIS);
  bais->data = std::move(buf);
  bais->pos = 0;
  ret[0].o = bais;
}

static void Class_getName(VM& vm, Value* args, Value* ret) {
  if (!args[0].o) vm.npe();
  ClassObj* co = static_cast<ClassObj*>(args[0].o);
  std::string n = co->of ? co->of->name : "";
  for (char& c : n) if (c == '/') c = '.';
  ret[0].o = vm.newStrUtf8(n);
}

// -------------------------------------------------------------
// java/lang/String
// -------------------------------------------------------------
static void String_init(VM&, Value*, Value*) {}

static void String_init_bytes(VM& vm, Value* args, Value*) {
  Str* s = static_cast<Str*>(args[0].o);
  Array* a = static_cast<Array*>(args[1].o);
  if (!a) vm.npe();
  int off = args[2].i;
  int len = args[3].i;
  if (off < 0 || len < 0 || off + len > a->len) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  const char* p = reinterpret_cast<const char*>(a->data.data() + off);
  s->s = fromUtf8(std::string(p, len));
}

static void String_init_chars(VM& vm, Value* args, Value*) {
  Str* s = static_cast<Str*>(args[0].o);
  Array* a = static_cast<Array*>(args[1].o);
  if (!a) vm.npe();
  const char16_t* p = reinterpret_cast<const char16_t*>(a->data.data());
  s->s.assign(p, p + a->len);
}

static void String_init_chars_offset(VM& vm, Value* args, Value*) {
  Str* s = static_cast<Str*>(args[0].o);
  Array* a = static_cast<Array*>(args[1].o);
  if (!a) vm.npe();
  int off = args[2].i;
  int len = args[3].i;
  if (off < 0 || len < 0 || off + len > a->len) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  const char16_t* p = reinterpret_cast<const char16_t*>(a->data.data() + off * 2);
  s->s.assign(p, p + len);
}

static void String_init_str(VM& vm, Value* args, Value*) {
  Str* s = static_cast<Str*>(args[0].o);
  Object* o2 = args[1].o;
  if (!o2) vm.npe();
  s->s = getStr(o2);
}

static void String_charAt(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  int idx = args[1].i;
  if (idx < 0 || (size_t)idx >= s->s.size()) vm.throwNew("java/lang/StringIndexOutOfBoundsException", std::to_string(idx));
  ret[0].i = s->s[idx];
}

static void String_compareTo(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  Str* o = static_cast<Str*>(args[1].o);
  if (!s || !o) vm.npe();
  ret[0].i = s->s.compare(o->s);
}

static void String_endsWith(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  Str* suf = static_cast<Str*>(args[1].o);
  if (!s || !suf) vm.npe();
  if (suf->s.size() > s->s.size()) { ret[0].i = 0; return; }
  ret[0].i = (s->s.compare(s->s.size() - suf->s.size(), suf->s.size(), suf->s) == 0) ? 1 : 0;
}

static void String_equals(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  Object* o = args[1].o;
  if (!s) vm.npe();
  if (s == o) { ret[0].i = 1; return; }
  if (!o || o->kind != K_STRING) { ret[0].i = 0; return; }
  ret[0].i = (s->s == static_cast<Str*>(o)->s) ? 1 : 0;
}

static void String_indexOf_ch(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  char16_t c = (char16_t)args[1].i;
  auto pos = s->s.find(c);
  ret[0].i = (pos == std::u16string::npos) ? -1 : (int)pos;
}

static void String_indexOf_str(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  Str* sub = static_cast<Str*>(args[1].o);
  if (!s || !sub) vm.npe();
  auto pos = s->s.find(sub->s);
  ret[0].i = (pos == std::u16string::npos) ? -1 : (int)pos;
}

static void String_length(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  ret[0].i = (int)s->s.size();
}

static void String_replace(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  char16_t oldC = (char16_t)args[1].i;
  char16_t newC = (char16_t)args[2].i;
  std::u16string res = s->s;
  for (auto& c : res) if (c == oldC) c = newC;
  ret[0].o = vm.newStr(res);
}

static void String_startsWith(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  Str* pre = static_cast<Str*>(args[1].o);
  if (!s || !pre) vm.npe();
  if (pre->s.size() > s->s.size()) { ret[0].i = 0; return; }
  ret[0].i = (s->s.compare(0, pre->s.size(), pre->s) == 0) ? 1 : 0;
}

static void String_substring_1(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  int begin = args[1].i;
  if (begin < 0 || (size_t)begin > s->s.size()) vm.throwNew("java/lang/StringIndexOutOfBoundsException", std::to_string(begin));
  ret[0].o = vm.newStr(s->s.substr(begin));
}

static void String_substring_2(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  int begin = args[1].i;
  int end = args[2].i;
  if (begin < 0 || end < begin || (size_t)end > s->s.size()) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  ret[0].o = vm.newStr(s->s.substr(begin, end - begin));
}

static void String_toCharArray(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  Array* arr = vm.newArray('C', (int)s->s.size());
  if (!s->s.empty()) {
    std::memcpy(arr->data.data(), s->s.data(), s->s.size() * 2);
  }
  ret[0].o = arr;
}

static void String_toLowerCase(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  std::u16string res = s->s;
  for (auto& c : res) if (c >= u'A' && c <= u'Z') c = c + (u'a' - u'A');
  ret[0].o = vm.newStr(res);
}

static void String_toUpperCase(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  std::u16string res = s->s;
  for (auto& c : res) if (c >= u'a' && c <= u'z') c = c - (u'a' - u'A');
  ret[0].o = vm.newStr(res);
}

static void String_trim(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  size_t start = 0;
  while (start < s->s.size() && s->s[start] <= 0x20) start++;
  size_t end = s->s.size();
  while (end > start && s->s[end - 1] <= 0x20) end--;
  ret[0].o = vm.newStr(s->s.substr(start, end - start));
}

static void String_valueOf_chars(VM& vm, Value* args, Value* ret) {
  Array* a = static_cast<Array*>(args[0].o);
  if (!a) vm.npe();
  const char16_t* p = reinterpret_cast<const char16_t*>(a->data.data());
  ret[0].o = vm.newStr(std::u16string(p, p + a->len));
}

static void String_valueOf_int(VM& vm, Value* args, Value* ret) {
  ret[0].o = vm.newStrUtf8(std::to_string(args[0].i));
}

// -------------------------------------------------------------
// java/lang/StringBuffer
// -------------------------------------------------------------
static void StringBuffer_init(VM&, Value*, Value*) {}

static void StringBuffer_init_str(VM& vm, Value* args, Value*) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  sb->s = getStr(args[1].o);
}

static void StringBuffer_append_chars(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  Array* a = static_cast<Array*>(args[1].o);
  if (!sb) vm.npe();
  if (a) {
    const char16_t* p = reinterpret_cast<const char16_t*>(a->data.data());
    sb->s.append(p, p + a->len);
  }
  ret[0].o = sb;
}

static void StringBuffer_append_char(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  sb->s.push_back((char16_t)args[1].i);
  ret[0].o = sb;
}

static void StringBuffer_append_int(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  std::u16string num = fromUtf8(std::to_string(args[1].i));
  sb->s.append(num);
  ret[0].o = sb;
}

static void StringBuffer_append_obj(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  Object* o = args[1].o;
  if (!sb) vm.npe();
  if (!o) {
    sb->s.append(u"null");
  } else if (o->kind == K_STRING) {
    sb->s.append(static_cast<Str*>(o)->s);
  } else {
    Value vr[2];
    vm.invokeVirtual(o, "toString:()Ljava/lang/String;", nullptr, 0, vr);
    sb->s.append(getStr(vr[0].o));
  }
  ret[0].o = sb;
}

static void StringBuffer_append_str(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  Object* strObj = args[1].o;
  if (!sb) vm.npe();
  if (!strObj) sb->s.append(u"null");
  else sb->s.append(getStr(strObj));
  ret[0].o = sb;
}

static void StringBuffer_charAt(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  int idx = args[1].i;
  if (idx < 0 || (size_t)idx >= sb->s.size()) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  ret[0].i = sb->s[idx];
}

static void StringBuffer_delete(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  int start = args[1].i;
  int end = args[2].i;
  if (start < 0 || (size_t)start > sb->s.size() || start > end) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  if ((size_t)end > sb->s.size()) end = (int)sb->s.size();
  sb->s.erase(start, end - start);
  ret[0].o = sb;
}

static void StringBuffer_getChars(VM& vm, Value* args, Value*) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  int srcBegin = args[1].i;
  int srcEnd = args[2].i;
  Array* dst = static_cast<Array*>(args[3].o);
  int dstBegin = args[4].i;
  if (!dst) vm.npe();
  if (srcBegin < 0 || srcBegin > srcEnd || (size_t)srcEnd > sb->s.size()) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  int len = srcEnd - srcBegin;
  if (dstBegin < 0 || dstBegin + len > dst->len) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  std::memcpy(dst->data.data() + dstBegin * 2, sb->s.data() + srcBegin, len * 2);
}

static void StringBuffer_length(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  ret[0].i = (int)sb->s.size();
}

static void StringBuffer_setCharAt(VM& vm, Value* args, Value*) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  int idx = args[1].i;
  if (idx < 0 || (size_t)idx >= sb->s.size()) vm.throwNew("java/lang/StringIndexOutOfBoundsException");
  sb->s[idx] = (char16_t)args[2].i;
}

static void StringBuffer_toString(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  ret[0].o = vm.newStr(sb->s);
}

// -------------------------------------------------------------
// java/lang/System
// -------------------------------------------------------------
static void System_arraycopy(VM& vm, Value* args, Value*) {
  Object* srcObj = args[0].o;
  int srcPos = args[1].i;
  Object* dstObj = args[2].o;
  int dstPos = args[3].i;
  int length = args[4].i;

  if (!srcObj || !dstObj) vm.npe();
  if (srcObj->kind != K_ARRAY || dstObj->kind != K_ARRAY) vm.throwNew("java/lang/ArrayStoreException");

  Array* src = static_cast<Array*>(srcObj);
  Array* dst = static_cast<Array*>(dstObj);

  if (src->type != dst->type) vm.throwNew("java/lang/ArrayStoreException");
  if (srcPos < 0 || dstPos < 0 || length < 0 || srcPos + length > src->len || dstPos + length > dst->len) {
    vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  }

  int elemSz = arrayElemSize(src->type);
  std::memmove(dst->data.data() + dstPos * elemSz, src->data.data() + srcPos * elemSz, length * elemSz);
}

static void System_currentTimeMillis(VM&, Value*, Value* ret) {
  ret[0].l = nowMs();
}

static void System_gc(VM& vm, Value*, Value*) {
  vm.gc();
}

static void System_getProperty(VM& vm, Value* args, Value* ret) {
  std::string key = getStrUtf8(args[0].o);
  if (key == "microedition.locale") {
    ret[0].o = vm.newStrUtf8("pt-BR");
  } else if (key == "microedition.platform") {
    ret[0].o = vm.newStrUtf8("j2me");
  } else if (key == "microedition.configuration") {
    ret[0].o = vm.newStrUtf8("CLDC-1.1");
  } else if (key == "microedition.profiles") {
    ret[0].o = vm.newStrUtf8("MIDP-2.0");
  } else if (key == "m.CARRIER") {
    // Propriedades do aparelho usadas por af.byte_arr_a() (identidade para a rede).
    // Sem elas o jogo lança NPE em cl.<init> ao abrir o armazém de rede.
    ret[0].o = vm.newStrUtf8("SKT");
  } else if (key == "m.VENDER") {
    ret[0].o = vm.newStrUtf8("SAMSUNG");
  } else if (key == "m.MODEL") {
    ret[0].o = vm.newStrUtf8("0");
  } else if (key == "m.MIN") {
    ret[0].o = vm.newStrUtf8("0000000000");
  } else if (key == "m.SK_VM") {
    // "10" = sem a pilha de rede PPP do aparelho original (af.a pula o ramo XBrowser).
    ret[0].o = vm.newStrUtf8("10");
  } else {
    ret[0].o = nullptr;
  }
}

// -------------------------------------------------------------
// java/lang/Math
// -------------------------------------------------------------
static void Math_abs(VM&, Value* args, Value* ret) {
  int v = args[0].i;
  ret[0].i = (v < 0) ? -v : v;
}

static void Math_min(VM&, Value* args, Value* ret) {
  int a = args[0].i;
  int b = args[1].i;
  ret[0].i = (a < b) ? a : b;
}

static void Math_max(VM&, Value* args, Value* ret) {
  int a = args[0].i;
  int b = args[1].i;
  ret[0].i = (a > b) ? a : b;
}

// -------------------------------------------------------------
// java/lang/Integer
// -------------------------------------------------------------
static void Integer_parseInt_1(VM& vm, Value* args, Value* ret) {
  std::string s = getStrUtf8(args[0].o);
  try {
    ret[0].i = std::stoi(s);
  } catch (...) {
    vm.throwNew("java/lang/NumberFormatException", s);
  }
}

static void Integer_parseInt_2(VM& vm, Value* args, Value* ret) {
  std::string s = getStrUtf8(args[0].o);
  int radix = args[1].i;
  try {
    ret[0].i = std::stoi(s, nullptr, radix);
  } catch (...) {
    vm.throwNew("java/lang/NumberFormatException", s);
  }
}

// -------------------------------------------------------------
// java/lang/Runtime
// -------------------------------------------------------------
static void Runtime_getRuntime(VM& vm, Value*, Value* ret) {
  static Object* rt = nullptr;
  if (!rt) rt = vm.newObject(vm.mustClass("java/lang/Runtime"));
  ret[0].o = rt;
}

static void Runtime_gc(VM& vm, Value*, Value*) {
  vm.gc();
}

// -------------------------------------------------------------
// java/lang/Thread
// -------------------------------------------------------------
static void Thread_init(VM& vm, Value* args, Value*) {
  ThreadObj* t = static_cast<ThreadObj*>(args[0].o);
  boot_log("[Native] java/lang/Thread.<init> (ThreadObj=%p, runnable=%p)\n", t, args[1].o);
  if (!t) vm.npe();
  t->runnable = args[1].o;
}

static void Thread_sleep(VM& vm, Value* args, Value*) {
  int64_t ms = args[0].l;
  // Desvia o limitador de frame interno do J2ME (bs.java dorme ~50-75ms para forçar ~14 FPS).
  // Isso transfere o controle integral da taxa de quadros (15, 30 ou 60 FPS) para o
  // Platform::framePacerWait() nativo de alta precisão em C++.
  if (ms > 0 && ms <= 80 && g_display && g_display->current) {
    vm.sleepMs(0);
    return;
  }
  vm.sleepMs(ms);
}

static void Thread_start(VM& vm, Value* args, Value*) {
  ThreadObj* t = static_cast<ThreadObj*>(args[0].o);
  boot_log("[Native] java/lang/Thread.start (ThreadObj=%p)\n", t);
  if (!t) vm.npe();
  vm.startThread(t);
}

static void Thread_yield(VM& vm, Value*, Value*) {
  vm.sleepMs(0);
}

// -------------------------------------------------------------
// java/lang/Throwable
// -------------------------------------------------------------
static void Throwable_printStackTrace(VM&, Value* args, Value*) {
  Object* ex = args[0].o;
  if (ex) {
    fprintf(stderr, "[Exception] %s\n", ex->cls->name.c_str());
  }
}

static void Throwable_toString(VM& vm, Value* args, Value* ret) {
  Object* ex = args[0].o;
  if (!ex) vm.npe();
  ret[0].o = vm.newStrUtf8(ex->cls->name);
}

// Throwable.<init>() / <init>(String): campo 0 = mensagem (ver VM::throwNew)
static void Throwable_init(VM& vm, Value* args, Value*) {
  Instance* e = static_cast<Instance*>(args[0].o);
  if (!e) vm.npe();
}
static void Throwable_init_msg(VM& vm, Value* args, Value*) {
  Instance* e = static_cast<Instance*>(args[0].o);
  if (!e) vm.npe();
  if (!e->f.empty()) e->f[0].o = args[1].o;
}
static void Throwable_getMessage(VM& vm, Value* args, Value* ret) {
  Instance* e = static_cast<Instance*>(args[0].o);
  if (!e) vm.npe();
  ret[0].o = e->f.empty() ? nullptr : e->f[0].o;
}

// -------------------------------------------------------------
// Object.wait / notify (monitores cooperativos sob GIL)
// -------------------------------------------------------------
static std::unordered_map<Object*, uint32_t> g_notifySeq;

static void Object_wait(VM& vm, Value* args, Value*) {
  Object* o = args[0].o;
  if (!o) vm.npe();
  int64_t ms = args[1].l;
  uint32_t seq = g_notifySeq[o];
  uint32_t savedOwner = o->monOwner, savedCount = o->monCount;
  o->monOwner = 0; o->monCount = 0;
  int64_t start = nowMs();
  while (g_notifySeq[o] == seq) {
    if (ms > 0 && nowMs() - start >= ms) break;
    vm.sleepMs(1);
  }
  // re-adquire o monitor com a profundidade original
  vm.monitorEnter(o);
  o->monCount = savedCount ? savedCount : 1;
  (void)savedOwner;
}
static void Object_notify(VM& vm, Value* args, Value*) {
  Object* o = args[0].o;
  if (!o) vm.npe();
  g_notifySeq[o]++;
}

// -------------------------------------------------------------
// String extras
// -------------------------------------------------------------
static void String_init_bytes_all(VM& vm, Value* args, Value*) {
  Str* s = static_cast<Str*>(args[0].o);
  Array* a = static_cast<Array*>(args[1].o);
  if (!s || !a) vm.npe();
  s->s = fromUtf8(std::string(reinterpret_cast<const char*>(a->data.data()), a->len));
}
static void String_concat(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  Str* t = static_cast<Str*>(args[1].o);
  if (!s || !t) vm.npe();
  ret[0].o = vm.newStr(s->s + t->s);
}
static void String_getBytes(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  std::string u = toUtf8(s->s);
  Array* a = vm.newArray('B', (int)u.size());
  if (!u.empty()) std::memcpy(a->data.data(), u.data(), u.size());
  ret[0].o = a;
}
static void String_hashCode(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  int32_t h = 0;
  for (char16_t c : s->s) h = (int32_t)((uint32_t)h * 31u + (uint32_t)c);
  ret[0].i = h;
}
static void String_lastIndexOf_ch(VM& vm, Value* args, Value* ret) {
  Str* s = static_cast<Str*>(args[0].o);
  if (!s) vm.npe();
  auto pos = s->s.rfind((char16_t)args[1].i);
  ret[0].i = (pos == std::u16string::npos) ? -1 : (int)pos;
}
static void StringBuffer_append_long(VM& vm, Value* args, Value* ret) {
  SB* sb = static_cast<SB*>(args[0].o);
  if (!sb) vm.npe();
  sb->s.append(fromUtf8(std::to_string((long long)args[1].l)));
  ret[0].o = sb;
}

// -------------------------------------------------------------
// java/util/Hashtable
// -------------------------------------------------------------
static bool hashKeyEq(Object* a, Object* b) {
  if (a == b) return true;
  if (a && b && a->kind == K_STRING && b->kind == K_STRING)
    return static_cast<Str*>(a)->s == static_cast<Str*>(b)->s;
  return false;
}
static void Hashtable_init(VM&, Value*, Value*) {}
static void Hashtable_get(VM& vm, Value* args, Value* ret) {
  Hash* h = static_cast<Hash*>(args[0].o);
  if (!h || !args[1].o) vm.npe();
  ret[0].o = nullptr;
  for (auto& kv : h->e) if (hashKeyEq(kv.first, args[1].o)) { ret[0].o = kv.second; return; }
}
static void Hashtable_put(VM& vm, Value* args, Value* ret) {
  Hash* h = static_cast<Hash*>(args[0].o);
  if (!h || !args[1].o || !args[2].o) vm.npe();
  for (auto& kv : h->e) if (hashKeyEq(kv.first, args[1].o)) { ret[0].o = kv.second; kv.second = args[2].o; return; }
  h->e.emplace_back(args[1].o, args[2].o);
  ret[0].o = nullptr;
}
static void Hashtable_remove(VM& vm, Value* args, Value* ret) {
  Hash* h = static_cast<Hash*>(args[0].o);
  if (!h || !args[1].o) vm.npe();
  ret[0].o = nullptr;
  for (size_t i = 0; i < h->e.size(); i++) if (hashKeyEq(h->e[i].first, args[1].o)) {
    ret[0].o = h->e[i].second; h->e.erase(h->e.begin() + i); return;
  }
}
static void Hashtable_containsKey(VM& vm, Value* args, Value* ret) {
  Hash* h = static_cast<Hash*>(args[0].o);
  if (!h || !args[1].o) vm.npe();
  ret[0].i = 0;
  for (auto& kv : h->e) if (hashKeyEq(kv.first, args[1].o)) { ret[0].i = 1; return; }
}
static void Hashtable_size(VM& vm, Value* args, Value* ret) {
  Hash* h = static_cast<Hash*>(args[0].o);
  if (!h) vm.npe();
  ret[0].i = (int)h->e.size();
}
static void Hashtable_clear(VM&, Value* args, Value*) {
  Hash* h = static_cast<Hash*>(args[0].o);
  if (h) h->e.clear();
}

// Vector extras
static void Vector_firstElement(VM& vm, Value* args, Value* ret) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  if (v->v.empty()) vm.throwNew("java/lang/RuntimeException", "NoSuchElementException");
  ret[0].o = v->v.front();
}
static void Vector_removeElement(VM& vm, Value* args, Value* ret) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  ret[0].i = 0;
  for (size_t i = 0; i < v->v.size(); i++) if (v->v[i] == args[1].o) { v->v.erase(v->v.begin() + i); ret[0].i = 1; return; }
}

// Thread.<init>() e Thread.run() (subclasses de Thread sobrescrevem run)
static void Thread_init_noargs(VM& vm, Value* args, Value*) {
  if (!args[0].o) vm.npe();
}
static void Thread_run(VM& vm, Value* args, Value*) {
  ThreadObj* t = static_cast<ThreadObj*>(args[0].o);
  if (!t) vm.npe();
  if (t->runnable) { Value r[2]; vm.invokeVirtual(t->runnable, "run:()V", nullptr, 0, r); }
}

// -------------------------------------------------------------
// java/util/Random
// -------------------------------------------------------------
static void Random_init(VM& vm, Value* args, Value*) {
  Rand* r = static_cast<Rand*>(args[0].o);
  if (!r) vm.npe();
  r->seed = (nowMs() ^ 0x5DEECE66DLL) & ((1LL << 48) - 1);
}

static int randNext(Rand* r, int bits) {
  r->seed = (r->seed * 0x5DEECE66DLL + 0xBLL) & ((1LL << 48) - 1);
  return (int)(r->seed >> (48 - bits));
}

static void Random_nextInt_0(VM& vm, Value* args, Value* ret) {
  Rand* r = static_cast<Rand*>(args[0].o);
  if (!r) vm.npe();
  ret[0].i = randNext(r, 32);
}

static void Random_nextInt_1(VM& vm, Value* args, Value* ret) {
  Rand* r = static_cast<Rand*>(args[0].o);
  if (!r) vm.npe();
  int n = args[1].i;
  if (n <= 0) vm.throwNew("java/lang/IllegalArgumentException", "n must be positive");
  if ((n & -n) == n) {
    ret[0].i = (int)((n * (int64_t)randNext(r, 31)) >> 31);
    return;
  }
  int bits, val;
  do {
    bits = randNext(r, 31);
    val = bits % n;
  } while (bits - val + (n - 1) < 0);
  ret[0].i = val;
}

// -------------------------------------------------------------
// java/util/Vector
// -------------------------------------------------------------
static void Vector_init(VM&, Value*, Value*) {}

static void Vector_init_cap(VM& vm, Value* args, Value*) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  int cap = args[1].i;
  if (cap < 0) vm.throwNew("java/lang/IllegalArgumentException");
  v->v.reserve(cap);
}

static void Vector_addElement(VM& vm, Value* args, Value*) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  v->v.push_back(args[1].o);
}

static void Vector_elementAt(VM& vm, Value* args, Value* ret) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  int idx = args[1].i;
  if (idx < 0 || (size_t)idx >= v->v.size()) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException", std::to_string(idx));
  ret[0].o = v->v[idx];
}

static void Vector_elements(VM& vm, Value* args, Value* ret) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  ClassInfo* cenum = vm.mustClass("java/util/VectorEnumeration");
  Enum* e = vm.alloc<Enum>(cenum, K_ENUM);
  e->vec = v;
  e->idx = 0;
  ret[0].o = e;
}

static void Vector_removeAllElements(VM& vm, Value* args, Value*) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  v->v.clear();
}

static void Vector_removeElementAt(VM& vm, Value* args, Value*) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  int idx = args[1].i;
  if (idx < 0 || (size_t)idx >= v->v.size()) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException", std::to_string(idx));
  v->v.erase(v->v.begin() + idx);
}

static void Vector_setSize(VM& vm, Value* args, Value*) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  int ns = args[1].i;
  if (ns < 0) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  v->v.resize(ns, nullptr);
}

static void Vector_size(VM& vm, Value* args, Value* ret) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  ret[0].i = (int)v->v.size();
}

static void Vector_trimToSize(VM& vm, Value* args, Value*) {
  Vec* v = static_cast<Vec*>(args[0].o);
  if (!v) vm.npe();
  v->v.shrink_to_fit();
}

// -------------------------------------------------------------
// java/util/VectorEnumeration
// -------------------------------------------------------------
static void VectorEnumeration_hasMoreElements(VM& vm, Value* args, Value* ret) {
  Enum* e = static_cast<Enum*>(args[0].o);
  if (!e || !e->vec) vm.npe();
  ret[0].i = (e->idx < (int)e->vec->v.size()) ? 1 : 0;
}

static void VectorEnumeration_nextElement(VM& vm, Value* args, Value* ret) {
  Enum* e = static_cast<Enum*>(args[0].o);
  if (!e || !e->vec) vm.npe();
  if (e->idx >= (int)e->vec->v.size()) vm.throwNew("java/util/NoSuchElementException");
  ret[0].o = e->vec->v[e->idx++];
}

// -------------------------------------------------------------
// java/io/ByteArrayInputStream
// -------------------------------------------------------------
static void ByteArrayInputStream_init(VM& vm, Value* args, Value*) {
  Bais* bais = static_cast<Bais*>(args[0].o);
  Array* arr = static_cast<Array*>(args[1].o);
  if (!bais || !arr) vm.npe();
  bais->data.assign(arr->data.begin(), arr->data.end());
  bais->pos = 0;
}

static void ByteArrayInputStream_read_buf(VM& vm, Value* args, Value* ret) {
  Bais* bais = static_cast<Bais*>(args[0].o);
  Array* buf = static_cast<Array*>(args[1].o);
  int off = args[2].i;
  int len = args[3].i;
  if (!bais || !buf) vm.npe();
  if (off < 0 || len < 0 || off + len > buf->len) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  if (bais->pos >= bais->data.size()) { ret[0].i = -1; return; }
  int avail = (int)(bais->data.size() - bais->pos);
  int toRead = std::min(len, avail);
  std::memcpy(buf->data.data() + off, bais->data.data() + bais->pos, toRead);
  bais->pos += toRead;
  ret[0].i = toRead;
}

static void ByteArrayInputStream_read_byte(VM& vm, Value* args, Value* ret) {
  Bais* bais = static_cast<Bais*>(args[0].o);
  if (!bais) vm.npe();
  if (bais->pos >= bais->data.size()) { ret[0].i = -1; return; }
  ret[0].i = bais->data[bais->pos++];
}

static void ByteArrayInputStream_close(VM&, Value*, Value*) {}

static void ByteArrayInputStream_available(VM& vm, Value* args, Value* ret) {
  Bais* bais = static_cast<Bais*>(args[0].o);
  if (!bais) vm.npe();
  ret[0].i = bais->pos >= bais->data.size() ? 0 : (int)(bais->data.size() - bais->pos);
}

// -------------------------------------------------------------
// Stream Writing Helpers
// -------------------------------------------------------------
static Baos* getUnderlyingBaos(VM& vm, Object* out) {
  if (!out) vm.npe();
  if (out->kind == K_BAOS) return static_cast<Baos*>(out);
  if (out->kind == K_DOS) return getUnderlyingBaos(vm, static_cast<Dos*>(out)->out);
  vm.fatal("getUnderlyingBaos: stream não suportado: " + out->cls->name);
  return nullptr;
}

static void streamWrite(VM& vm, Object* out, const uint8_t* bytes, size_t len) {
  Baos* b = getUnderlyingBaos(vm, out);
  if (len > 0 && bytes) {
    b->data.insert(b->data.end(), bytes, bytes + len);
  }
}

static void streamWriteByte(VM& vm, Object* out, uint8_t byte) {
  Baos* b = getUnderlyingBaos(vm, out);
  b->data.push_back(byte);
}

// -------------------------------------------------------------
// java/io/ByteArrayOutputStream
// -------------------------------------------------------------
static void ByteArrayOutputStream_init(VM&, Value*, Value*) {}

static void ByteArrayOutputStream_write_buf(VM& vm, Value* args, Value*) {
  Object* out = args[0].o;
  Array* buf = static_cast<Array*>(args[1].o);
  int off = args[2].i;
  int len = args[3].i;
  if (!out || !buf) vm.npe();
  if (off < 0 || len < 0 || off + len > buf->len) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  streamWrite(vm, out, buf->data.data() + off, (size_t)len);
}

static void ByteArrayOutputStream_write_buf1(VM& vm, Value* args, Value*) {
  Object* out = args[0].o;
  Array* buf = static_cast<Array*>(args[1].o);
  if (!out || !buf) vm.npe();
  streamWrite(vm, out, buf->data.data(), (size_t)buf->len);
}

static void ByteArrayOutputStream_write_b(VM& vm, Value* args, Value*) {
  Object* out = args[0].o;
  if (!out) vm.npe();
  streamWriteByte(vm, out, (uint8_t)args[1].i);
}

static void ByteArrayOutputStream_toByteArray(VM& vm, Value* args, Value* ret) {
  Baos* baos = getUnderlyingBaos(vm, args[0].o);
  Array* arr = vm.newArray('B', (int)baos->data.size());
  if (!baos->data.empty()) std::memcpy(arr->data.data(), baos->data.data(), baos->data.size());
  ret[0].o = arr;
}

static void ByteArrayOutputStream_reset(VM& vm, Value* args, Value*) {
  Baos* baos = getUnderlyingBaos(vm, args[0].o);
  baos->data.clear();
}

static void ByteArrayOutputStream_size(VM& vm, Value* args, Value* ret) {
  Baos* baos = getUnderlyingBaos(vm, args[0].o);
  ret[0].i = (int)baos->data.size();
}

static void ByteArrayOutputStream_close(VM&, Value*, Value*) {}
static void ByteArrayOutputStream_flush(VM&, Value*, Value*) {}

// -------------------------------------------------------------
// java/io/DataInputStream
// -------------------------------------------------------------
static void DataInputStream_init(VM& vm, Value* args, Value*) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  if (!dis) vm.npe();
  dis->in = args[1].o;
}

static Bais* getUnderlyingBais(VM& vm, Object* in) {
  if (!in) vm.npe();
  if (in->kind == K_BAIS) return static_cast<Bais*>(in);
  if (in->kind == K_DIS) return getUnderlyingBais(vm, static_cast<Dis*>(in)->in);
  vm.fatal("DataInputStream wrap de stream não suportado: " + in->cls->name);
  return nullptr;
}

static void DataInputStream_readByte(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (b->pos >= b->data.size()) vm.throwNew("java/io/EOFException");
  ret[0].i = (int8_t)b->data[b->pos++];
}

static void DataInputStream_readShort(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (b->pos + 2 > b->data.size()) vm.throwNew("java/io/EOFException");
  int b1 = b->data[b->pos++];
  int b2 = b->data[b->pos++];
  ret[0].i = (int16_t)((b1 << 8) | b2);
}

static void DataInputStream_readInt(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (b->pos + 4 > b->data.size()) vm.throwNew("java/io/EOFException");
  uint32_t v = ((uint32_t)b->data[b->pos] << 24) |
               ((uint32_t)b->data[b->pos + 1] << 16) |
               ((uint32_t)b->data[b->pos + 2] << 8) |
               ((uint32_t)b->data[b->pos + 3]);
  b->pos += 4;
  ret[0].i = (int32_t)v;
}

static void DataInputStream_readFully(VM& vm, Value* args, Value*) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Array* buf = static_cast<Array*>(args[1].o);
  if (!buf) vm.npe();
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (b->pos + buf->len > b->data.size()) vm.throwNew("java/io/EOFException");
  std::memcpy(buf->data.data(), b->data.data() + b->pos, buf->len);
  b->pos += buf->len;
}

static void DataInputStream_read_buf1(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Array* buf = static_cast<Array*>(args[1].o);
  if (!buf) vm.npe();
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (b->pos >= b->data.size()) { ret[0].i = -1; return; }
  int avail = (int)(b->data.size() - b->pos);
  int toRead = std::min(buf->len, avail);
  std::memcpy(buf->data.data(), b->data.data() + b->pos, toRead);
  b->pos += toRead;
  ret[0].i = toRead;
}

static void DataInputStream_read_buf3(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Array* buf = static_cast<Array*>(args[1].o);
  int off = args[2].i;
  int len = args[3].i;
  if (!buf) vm.npe();
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (off < 0 || len < 0 || off + len > buf->len) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  if (b->pos >= b->data.size()) { ret[0].i = -1; return; }
  int avail = (int)(b->data.size() - b->pos);
  int toRead = std::min(len, avail);
  std::memcpy(buf->data.data() + off, b->data.data() + b->pos, toRead);
  b->pos += toRead;
  ret[0].i = toRead;
}

static void DataInputStream_readUTF(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (b->pos + 2 > b->data.size()) vm.throwNew("java/io/EOFException");
  uint16_t utflen = (b->data[b->pos] << 8) | b->data[b->pos + 1];
  b->pos += 2;
  if (b->pos + utflen > b->data.size()) vm.throwNew("java/io/EOFException");
  std::string s((const char*)b->data.data() + b->pos, utflen);
  b->pos += utflen;
  ret[0].o = vm.newStrUtf8(s);
}

static void DataInputStream_reset(VM& vm, Value* args, Value*) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  Bais* b = getUnderlyingBais(vm, dis->in);
  b->pos = 0;
}

static void DataInputStream_skip(VM& vm, Value* args, Value* ret) {
  Dis* dis = static_cast<Dis*>(args[0].o);
  int64_t n = args[1].l;
  Bais* b = getUnderlyingBais(vm, dis->in);
  if (n <= 0) { ret[0].l = 0; return; }
  size_t avail = (b->pos < b->data.size()) ? (b->data.size() - b->pos) : 0;
  size_t toSkip = (size_t)std::min<int64_t>(n, avail);
  b->pos += toSkip;
  ret[0].l = (int64_t)toSkip;
}

static void DataInputStream_close(VM&, Value*, Value*) {}

// -------------------------------------------------------------
// java/io/DataOutputStream
// -------------------------------------------------------------
static void DataOutputStream_init(VM& vm, Value* args, Value*) {
  Dos* dos = static_cast<Dos*>(args[0].o);
  if (!dos) vm.npe();
  dos->out = args[1].o;
}

static void DataOutputStream_writeByte(VM& vm, Value* args, Value*) {
  streamWriteByte(vm, args[0].o, (uint8_t)args[1].i);
}

static void DataOutputStream_writeShort(VM& vm, Value* args, Value*) {
  int v = args[1].i;
  uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v };
  streamWrite(vm, args[0].o, b, 2);
}

static void DataOutputStream_writeInt(VM& vm, Value* args, Value*) {
  uint32_t v = (uint32_t)args[1].i;
  uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
  streamWrite(vm, args[0].o, b, 4);
}

static void DataOutputStream_writeBoolean(VM& vm, Value* args, Value*) {
  streamWriteByte(vm, args[0].o, args[1].i ? 1 : 0);
}

static void DataOutputStream_writeChar(VM& vm, Value* args, Value*) {
  int v = args[1].i;
  uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v };
  streamWrite(vm, args[0].o, b, 2);
}

static void DataOutputStream_writeUTF(VM& vm, Value* args, Value*) {
  Object* strObj = args[1].o;
  if (!strObj) vm.npe();
  std::string s = toUtf8(static_cast<Str*>(strObj)->s);
  if (s.size() > 65535) vm.throwNew("java/io/UTFDataFormatException");
  uint16_t sz = (uint16_t)s.size();
  uint8_t hdr[2] = { (uint8_t)(sz >> 8), (uint8_t)sz };
  streamWrite(vm, args[0].o, hdr, 2);
  streamWrite(vm, args[0].o, (const uint8_t*)s.data(), sz);
}

static void DataOutputStream_close(VM&, Value*, Value*) {}
static void DataOutputStream_flush(VM&, Value*, Value*) {}

// -------------------------------------------------------------
// java/io/InputStream / OutputStream / PrintStream
// -------------------------------------------------------------
static void InputStream_read_b(VM& vm, Value* args, Value* ret) {
  ByteArrayInputStream_read_byte(vm, args, ret);
}

static void InputStream_read_buf1(VM& vm, Value* args, Value* ret) {
  Bais* bais = static_cast<Bais*>(args[0].o);
  Array* buf = static_cast<Array*>(args[1].o);
  Value subArgs[4];
  subArgs[0].o = bais;
  subArgs[1].o = buf;
  subArgs[2].i = 0;
  subArgs[3].i = buf ? buf->len : 0;
  ByteArrayInputStream_read_buf(vm, subArgs, ret);
}

static void InputStream_skip(VM& vm, Value* args, Value* ret) {
  Bais* b = static_cast<Bais*>(args[0].o);
  int64_t n = args[1].l;
  if (!b) vm.npe();
  if (n <= 0) { ret[0].l = 0; return; }
  size_t avail = (b->pos < b->data.size()) ? (b->data.size() - b->pos) : 0;
  size_t toSkip = (size_t)std::min<int64_t>(n, avail);
  b->pos += toSkip;
  ret[0].l = (int64_t)toSkip;
}

static void InputStream_close(VM&, Value*, Value*) {}

static void OutputStream_write_buf(VM& vm, Value* args, Value*) {
  Object* out = args[0].o;
  Array* arr = static_cast<Array*>(args[1].o);
  if (!out || !arr) vm.npe();
  streamWrite(vm, out, arr->data.data(), (size_t)arr->len);
}

static void OutputStream_write_buf3(VM& vm, Value* args, Value*) {
  Object* out = args[0].o;
  Array* buf = static_cast<Array*>(args[1].o);
  int off = args[2].i;
  int len = args[3].i;
  if (!out || !buf) vm.npe();
  if (off < 0 || len < 0 || off + len > buf->len) vm.throwNew("java/lang/ArrayIndexOutOfBoundsException");
  streamWrite(vm, out, buf->data.data() + off, (size_t)len);
}

static void OutputStream_write_b(VM& vm, Value* args, Value*) {
  Object* out = args[0].o;
  if (!out) vm.npe();
  streamWriteByte(vm, out, (uint8_t)args[1].i);
}

static void OutputStream_close(VM&, Value*, Value*) {}
static void OutputStream_flush(VM&, Value*, Value*) {}

static void PrintStream_println_obj(VM& vm, Value* args, Value*) {
  Object* o = args[1].o;
  if (!o) printf("null\n");
  else if (o->kind == K_STRING) printf("%s\n", getStrUtf8(o).c_str());
  else {
    Value vr[2];
    vm.invokeVirtual(o, "toString:()Ljava/lang/String;", nullptr, 0, vr);
    printf("%s\n", getStrUtf8(vr[0].o).c_str());
  }
}

static void PrintStream_println_str(VM&, Value* args, Value*) {
  printf("%s\n", getStrUtf8(args[1].o).c_str());
}

[[maybe_unused]] static void aj_draw_native(VM& vm, Value* args, Value*);
[[maybe_unused]] static void bl_a_native(VM& vm, Value* args, Value* ret);
[[maybe_unused]] static void bl_draw_native(VM& vm, Value* args, Value*);
[[maybe_unused]] static void bx_draw_native(VM& vm, Value* args, Value*);
static void l_init_native(VM& vm, Value* args, Value* ret);
static void l_a_native(VM& vm, Value* args, Value* ret);
static void l_draw_native(VM& vm, Value* args, Value* ret);
static void l_cursor_native(VM& vm, Value* args, Value* ret);
static void bw_a_native(VM& vm, Value* args, Value* ret);
static void player_takeDamage_native(VM& vm, Value* args, Value* ret);
static void player_changeSp_native(VM& vm, Value* args, Value* ret);
static void bk_draw_native(VM& vm, Value* args, Value* ret);
static void bk_draw6_native(VM& vm, Value* args, Value* ret);
static void bk_draw5_native(VM& vm, Value* args, Value* ret);
static void ae_dialog_draw_native(VM& vm, Value* args, Value* ret);
static void ae_choice_draw_native(VM& vm, Value* args, Value* ret);
static void bk_width_native(VM& vm, Value* args, Value* ret);
static void bk_lines_native(VM& vm, Value* args, Value* ret);
static void bk_advance_native(VM& vm, Value* args, Value* ret);
static void bk_page_native(VM& vm, Value* args, Value* ret);
static void bp_draw_native(VM& vm, Value* args, Value* ret);
static void bp_avatar_native(VM& vm, Value* args, Value* ret);
static void g_gold_native(VM& vm, Value* args, Value* ret);
static void bg_input_native(VM& vm, Value* args, Value* ret);
static void bg_draw_native(VM& vm, Value* args, Value* ret);
static void cd_paint_native(VM& vm, Value* args, Value* ret);
static void ca_draw_native(VM& vm, Value* args, Value* ret);
static void ca_input_native(VM& vm, Value* args, Value* ret);
static void ck_input_native(VM& vm, Value* args, Value* ret);
static void ck_draw_native(VM& vm, Value* args, Value* ret);
static void u_newgame_starter_native(VM& vm, Value* args, Value* ret);
static void m_draw_native(VM& vm, Value* args, Value* ret);
static void m_cursor_native(VM& vm, Value* args, Value* ret);
static void bm_draw_native(VM& vm, Value* args, Value* ret);
static void bm_cursor_native(VM& vm, Value* args, Value* ret);
static void y_draw_native(VM& vm, Value* args, Value* ret);
static void y_cursor_native(VM& vm, Value* args, Value* ret);
static void ad_draw_native(VM& vm, Value* args, Value* ret);
static void av_draw_native(VM& vm, Value* args, Value* ret);
static void co_draw_native(VM& vm, Value* args, Value* ret);
static void co_cursor_native(VM& vm, Value* args, Value* ret);
static void ba_draw_native(VM& vm, Value* args, Value* ret);
static void ba_cursor_native(VM& vm, Value* args, Value* ret);
static void bx_dialog_draw_native(VM& vm, Value* args, Value* ret);
static void ai_draw_native(VM& vm, Value* args, Value* ret);
static void ai_page_native(VM& vm, Value* args, Value* ret);
// Serviços de NPC (loja, alquimista, mestre de espíritos, ferreiro).
static void k_draw_native(VM& vm, Value* args, Value* ret);
static void k_cursor_native(VM& vm, Value* args, Value* ret);
static void aw_draw_native(VM& vm, Value* args, Value* ret);
static void aw_cursor_native(VM& vm, Value* args, Value* ret);
static void bi_draw_native(VM& vm, Value* args, Value* ret);
static void bi_cursor_native(VM& vm, Value* args, Value* ret);
static void x_draw_native(VM& vm, Value* args, Value* ret);
static void x_cursor_native(VM& vm, Value* args, Value* ret);
static void cm_draw_native(VM& vm, Value* args, Value* ret);
static void cm_cursor_native(VM& vm, Value* args, Value* ret);
static void z_draw_native(VM& vm, Value* args, Value* ret);
static void z_cursor_native(VM& vm, Value* args, Value* ret);
static void cq_draw_native(VM& vm, Value* args, Value* ret);
static void cq_cursor_native(VM& vm, Value* args, Value* ret);
static void h_draw_native(VM& vm, Value* args, Value* ret);
static void h_cursor_native(VM& vm, Value* args, Value* ret);
static void d_draw_native(VM& vm, Value* args, Value* ret);
static void d_cursor_native(VM& vm, Value* args, Value* ret);
static void o_draw_native(VM& vm, Value* args, Value* ret);
static void o_cursor_native(VM& vm, Value* args, Value* ret);
static void br_draw_native(VM& vm, Value* args, Value* ret);
static void br_cursor_native(VM& vm, Value* args, Value* ret);
static void bs_draw_native(VM& vm, Value* args, Value* ret);
static void cl_init_native(VM& vm, Value* args, Value* ret);
static void cl_draw_native(VM& vm, Value* args, Value* ret);
static void a_draw_native(VM& vm, Value* args, Value* ret);
static void aa_draw_native(VM& vm, Value* args, Value* ret);
static void ah_drop_native(VM& vm, Value* args, Value* ret);
static void ah_draw_native(VM& vm, Value* args, Value* ret);
static void ah_minimap_native(VM& vm, Value* args, Value* ret);
static void bf_init_native(VM& vm, Value* args, Value* ret);
static void bf_draw_native(VM& vm, Value* args, Value* ret);
static void bf_cursor_native(VM& vm, Value* args, Value* ret);
static void bf_action_native(VM& vm, Value* args, Value* ret);
static void aq_draw_native(VM& vm, Value* args, Value* ret);
static void bd_hud_bg_native(VM& vm, Value* args, Value* ret);
static void bd_hud_native(VM& vm, Value* args, Value* ret);
static void bd_message_native(VM& vm, Value* args, Value* ret);
static void bb_add_effect_native(VM& vm, Value* args, Value* ret);
static void bh_draw_native(VM& vm, Value* args, Value* ret);

// -------------------------------------------------------------
// Registro de todos os métodos nativos
// -------------------------------------------------------------
void VM::registerNatives() {
  auto reg = [this](const std::string& key, NativeFn fn) {
    natives[key] = fn;
  };

  // java/lang/Object
  reg("java/lang/Object.<init>:()V", Object_init);
  reg("java/lang/Object.equals:(Ljava/lang/Object;)Z", Object_equals);
  reg("java/lang/Object.getClass:()Ljava/lang/Class;", Object_getClass);
  reg("java/lang/Object.toString:()Ljava/lang/String;", Object_toString);

  // java/lang/Class
  reg("java/lang/Class.getResourceAsStream:(Ljava/lang/String;)Ljava/io/InputStream;", Class_getResourceAsStream);
  reg("java/lang/Class.getName:()Ljava/lang/String;", Class_getName);

  // java/lang/String
  reg("java/lang/String.<init>:()V", String_init);
  reg("java/lang/String.<init>:([BII)V", String_init_bytes);
  reg("java/lang/String.<init>:([C)V", String_init_chars);
  reg("java/lang/String.<init>:([CII)V", String_init_chars_offset);
  reg("java/lang/String.<init>:(Ljava/lang/String;)V", String_init_str);
  reg("java/lang/String.charAt:(I)C", String_charAt);
  reg("java/lang/String.compareTo:(Ljava/lang/String;)I", String_compareTo);
  reg("java/lang/String.endsWith:(Ljava/lang/String;)Z", String_endsWith);
  reg("java/lang/String.equals:(Ljava/lang/Object;)Z", String_equals);
  reg("java/lang/String.indexOf:(I)I", String_indexOf_ch);
  reg("java/lang/String.indexOf:(Ljava/lang/String;)I", String_indexOf_str);
  reg("java/lang/String.length:()I", String_length);
  reg("java/lang/String.replace:(CC)Ljava/lang/String;", String_replace);
  reg("java/lang/String.startsWith:(Ljava/lang/String;)Z", String_startsWith);
  reg("java/lang/String.substring:(I)Ljava/lang/String;", String_substring_1);
  reg("java/lang/String.substring:(II)Ljava/lang/String;", String_substring_2);
  reg("java/lang/String.toCharArray:()[C", String_toCharArray);
  reg("java/lang/String.toLowerCase:()Ljava/lang/String;", String_toLowerCase);
  reg("java/lang/String.toUpperCase:()Ljava/lang/String;", String_toUpperCase);
  reg("java/lang/String.trim:()Ljava/lang/String;", String_trim);
  reg("java/lang/String.valueOf:([C)Ljava/lang/String;", String_valueOf_chars);
  reg("java/lang/String.valueOf:(I)Ljava/lang/String;", String_valueOf_int);

  // java/lang/StringBuffer
  reg("java/lang/StringBuffer.<init>:()V", StringBuffer_init);
  reg("java/lang/StringBuffer.<init>:(Ljava/lang/String;)V", StringBuffer_init_str);
  reg("java/lang/StringBuffer.append:([C)Ljava/lang/StringBuffer;", StringBuffer_append_chars);
  reg("java/lang/StringBuffer.append:(C)Ljava/lang/StringBuffer;", StringBuffer_append_char);
  reg("java/lang/StringBuffer.append:(I)Ljava/lang/StringBuffer;", StringBuffer_append_int);
  reg("java/lang/StringBuffer.append:(Ljava/lang/Object;)Ljava/lang/StringBuffer;", StringBuffer_append_obj);
  reg("java/lang/StringBuffer.append:(Ljava/lang/String;)Ljava/lang/StringBuffer;", StringBuffer_append_str);
  reg("java/lang/StringBuffer.charAt:(I)C", StringBuffer_charAt);
  reg("java/lang/StringBuffer.delete:(II)Ljava/lang/StringBuffer;", StringBuffer_delete);
  reg("java/lang/StringBuffer.getChars:(II[CI)V", StringBuffer_getChars);
  reg("java/lang/StringBuffer.length:()I", StringBuffer_length);
  reg("java/lang/StringBuffer.setCharAt:(IC)V", StringBuffer_setCharAt);
  reg("java/lang/StringBuffer.toString:()Ljava/lang/String;", StringBuffer_toString);

  // java/lang/System
  reg("java/lang/System.arraycopy:(Ljava/lang/Object;ILjava/lang/Object;II)V", System_arraycopy);
  reg("java/lang/System.currentTimeMillis:()J", System_currentTimeMillis);
  reg("java/lang/System.gc:()V", System_gc);
  reg("java/lang/System.getProperty:(Ljava/lang/String;)Ljava/lang/String;", System_getProperty);

  // java/lang/Math
  reg("java/lang/Math.abs:(I)I", Math_abs);
  reg("java/lang/Math.min:(II)I", Math_min);
  reg("java/lang/Math.max:(II)I", Math_max);

  // java/lang/Integer
  reg("java/lang/Integer.parseInt:(Ljava/lang/String;)I", Integer_parseInt_1);
  reg("java/lang/Integer.parseInt:(Ljava/lang/String;I)I", Integer_parseInt_2);

  // java/lang/Runtime
  reg("java/lang/Runtime.getRuntime:()Ljava/lang/Runtime;", Runtime_getRuntime);
  reg("java/lang/Runtime.gc:()V", Runtime_gc);

  // java/lang/Thread
  reg("java/lang/Thread.<init>:(Ljava/lang/Runnable;)V", Thread_init);
  reg("java/lang/Thread.sleep:(J)V", Thread_sleep);
  reg("java/lang/Thread.start:()V", Thread_start);
  reg("java/lang/Thread.yield:()V", Thread_yield);

  // java/lang/Throwable
  reg("java/lang/Throwable.printStackTrace:()V", Throwable_printStackTrace);
  reg("java/lang/Throwable.toString:()Ljava/lang/String;", Throwable_toString);
  reg("java/lang/Throwable.<init>:()V", Throwable_init);
  reg("java/lang/Throwable.<init>:(Ljava/lang/String;)V", Throwable_init_msg);
  reg("java/lang/Throwable.getMessage:()Ljava/lang/String;", Throwable_getMessage);
  reg("java/lang/Object.wait:(J)V", Object_wait);
  reg("java/lang/Object.notify:()V", Object_notify);
  reg("java/lang/Object.notifyAll:()V", Object_notify);
  reg("java/lang/String.<init>:([B)V", String_init_bytes_all);
  reg("java/lang/String.concat:(Ljava/lang/String;)Ljava/lang/String;", String_concat);
  reg("java/lang/String.getBytes:()[B", String_getBytes);
  reg("java/lang/String.hashCode:()I", String_hashCode);
  reg("java/lang/String.lastIndexOf:(I)I", String_lastIndexOf_ch);
  reg("java/lang/StringBuffer.append:(J)Ljava/lang/StringBuffer;", StringBuffer_append_long);
  reg("java/util/Hashtable.<init>:()V", Hashtable_init);
  reg("java/util/Hashtable.get:(Ljava/lang/Object;)Ljava/lang/Object;", Hashtable_get);
  reg("java/util/Hashtable.put:(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;", Hashtable_put);
  reg("java/util/Hashtable.remove:(Ljava/lang/Object;)Ljava/lang/Object;", Hashtable_remove);
  reg("java/util/Hashtable.containsKey:(Ljava/lang/Object;)Z", Hashtable_containsKey);
  reg("java/util/Hashtable.size:()I", Hashtable_size);
  reg("java/util/Hashtable.clear:()V", Hashtable_clear);
  reg("java/util/Vector.firstElement:()Ljava/lang/Object;", Vector_firstElement);
  reg("java/util/Vector.removeElement:(Ljava/lang/Object;)Z", Vector_removeElement);
  reg("java/lang/Thread.<init>:()V", Thread_init_noargs);
  reg("java/lang/Thread.run:()V", Thread_run);

  // java/util/Random
  reg("java/util/Random.<init>:()V", Random_init);
  reg("java/util/Random.nextInt:()I", Random_nextInt_0);
  reg("java/util/Random.nextInt:(I)I", Random_nextInt_1);

  // java/util/Vector
  reg("java/util/Vector.<init>:()V", Vector_init);
  reg("java/util/Vector.<init>:(I)V", Vector_init_cap);
  reg("java/util/Vector.addElement:(Ljava/lang/Object;)V", Vector_addElement);
  reg("java/util/Vector.elementAt:(I)Ljava/lang/Object;", Vector_elementAt);
  reg("java/util/Vector.elements:()Ljava/util/Enumeration;", Vector_elements);
  reg("java/util/Vector.removeAllElements:()V", Vector_removeAllElements);
  reg("java/util/Vector.removeElementAt:(I)V", Vector_removeElementAt);
  reg("java/util/Vector.setSize:(I)V", Vector_setSize);
  reg("java/util/Vector.size:()I", Vector_size);
  reg("java/util/Vector.trimToSize:()V", Vector_trimToSize);

  // java/util/VectorEnumeration
  reg("java/util/VectorEnumeration.hasMoreElements:()Z", VectorEnumeration_hasMoreElements);
  reg("java/util/VectorEnumeration.nextElement:()Ljava/lang/Object;", VectorEnumeration_nextElement);

  // java/io/ByteArrayInputStream
  reg("java/io/ByteArrayInputStream.<init>:([B)V", ByteArrayInputStream_init);
  reg("java/io/ByteArrayInputStream.read:([BII)I", ByteArrayInputStream_read_buf);
  reg("java/io/ByteArrayInputStream.read:()I", ByteArrayInputStream_read_byte);
  reg("java/io/ByteArrayInputStream.close:()V", ByteArrayInputStream_close);
  reg("java/io/ByteArrayInputStream.available:()I", ByteArrayInputStream_available);

  // java/io/ByteArrayOutputStream
  reg("java/io/ByteArrayOutputStream.<init>:()V", ByteArrayOutputStream_init);
  reg("java/io/ByteArrayOutputStream.write:([BII)V", ByteArrayOutputStream_write_buf);
  reg("java/io/ByteArrayOutputStream.write:([B)V", ByteArrayOutputStream_write_buf1);
  reg("java/io/ByteArrayOutputStream.write:(I)V", ByteArrayOutputStream_write_b);
  reg("java/io/ByteArrayOutputStream.toByteArray:()[B", ByteArrayOutputStream_toByteArray);
  reg("java/io/ByteArrayOutputStream.reset:()V", ByteArrayOutputStream_reset);
  reg("java/io/ByteArrayOutputStream.size:()I", ByteArrayOutputStream_size);
  reg("java/io/ByteArrayOutputStream.close:()V", ByteArrayOutputStream_close);
  reg("java/io/ByteArrayOutputStream.flush:()V", ByteArrayOutputStream_flush);

  // java/io/DataInputStream
  reg("java/io/DataInputStream.<init>:(Ljava/io/InputStream;)V", DataInputStream_init);
  reg("java/io/DataInputStream.readByte:()B", DataInputStream_readByte);
  reg("java/io/DataInputStream.readShort:()S", DataInputStream_readShort);
  reg("java/io/DataInputStream.readInt:()I", DataInputStream_readInt);
  reg("java/io/DataInputStream.readFully:([B)V", DataInputStream_readFully);
  reg("java/io/DataInputStream.read:([B)I", DataInputStream_read_buf1);
  reg("java/io/DataInputStream.read:([BII)I", DataInputStream_read_buf3);
  reg("java/io/DataInputStream.readUTF:()Ljava/lang/String;", DataInputStream_readUTF);
  reg("java/io/DataInputStream.reset:()V", DataInputStream_reset);
  reg("java/io/DataInputStream.skip:(J)J", DataInputStream_skip);
  reg("java/io/DataInputStream.close:()V", DataInputStream_close);

  // java/io/DataOutputStream
  reg("java/io/DataOutputStream.<init>:(Ljava/io/OutputStream;)V", DataOutputStream_init);
  reg("java/io/DataOutputStream.writeByte:(I)V", DataOutputStream_writeByte);
  reg("java/io/DataOutputStream.writeShort:(I)V", DataOutputStream_writeShort);
  reg("java/io/DataOutputStream.writeInt:(I)V", DataOutputStream_writeInt);
  reg("java/io/DataOutputStream.writeBoolean:(Z)V", DataOutputStream_writeBoolean);
  reg("java/io/DataOutputStream.writeChar:(I)V", DataOutputStream_writeChar);
  reg("java/io/DataOutputStream.writeUTF:(Ljava/lang/String;)V", DataOutputStream_writeUTF);
  reg("java/io/DataOutputStream.write:([B)V", OutputStream_write_buf);
  reg("java/io/DataOutputStream.write:([BII)V", OutputStream_write_buf3);
  reg("java/io/DataOutputStream.write:(I)V", OutputStream_write_b);
  reg("java/io/DataOutputStream.close:()V", DataOutputStream_close);
  reg("java/io/DataOutputStream.flush:()V", DataOutputStream_flush);

  // java/io/InputStream
  reg("java/io/InputStream.read:()I", InputStream_read_b);
  reg("java/io/InputStream.read:([B)I", InputStream_read_buf1);
  reg("java/io/InputStream.skip:(J)J", InputStream_skip);
  reg("java/io/InputStream.close:()V", InputStream_close);

  // java/io/OutputStream
  reg("java/io/OutputStream.write:([B)V", OutputStream_write_buf);
  reg("java/io/OutputStream.write:([BII)V", OutputStream_write_buf3);
  reg("java/io/OutputStream.write:(I)V", OutputStream_write_b);
  reg("java/io/OutputStream.close:()V", OutputStream_close);
  reg("java/io/OutputStream.flush:()V", OutputStream_flush);

  // java/io/PrintStream
  reg("java/io/PrintStream.println:(Ljava/lang/Object;)V", PrintStream_println_obj);
  reg("java/io/PrintStream.println:(Ljava/lang/String;)V", PrintStream_println_str);

  // HL2: Menu de Configurações personalizadas (l.class) com FPS, Proporção de Tela, Cloud Save e Atualizações
  reg("l.<init>:(Lg;Z)V", l_init_native);
  reg("l.a:(II)Z", l_a_native);
  reg("l.a:(II)V", l_draw_native);
  reg("l.b:(II)V", l_cursor_native);

  // HL2: Tela de Abertura / Menu de Título com versão nativa Recomp (bw.class)
  reg("bw.a:(Ljavax/microedition/lcdui/Graphics;)V", bw_a_native);

  // HL2: Suporte a Cheats nativos (God Mode e SP Infinito)
  reg("b.b:(I)V", player_takeDamage_native);
  reg("b.a:(I)V", player_changeSp_native);

  // HL2: Renderizador de texto bk — caminho UTF-8/CJK quando o idioma é "zh".
  // Os métodos de medição também são interceptados para que quebra de linha,
  // centralização e paginação usem as mesmas métricas do desenho.
  reg("bk.a:(Ljavax/microedition/lcdui/Graphics;IIII[BIII)V", bk_draw_native);
  reg("bk.a:(Ljavax/microedition/lcdui/Graphics;II[BII)V", bk_draw6_native);
  reg("bk.a:(Ljavax/microedition/lcdui/Graphics;II[BI)V", bk_draw5_native);
  reg("bk.a:([B)I", bk_width_native);
  reg("bk.a:([BI)I", bk_lines_native);
  reg("bk.a:([BII)I", bk_advance_native);
  reg("bk.a:([BIII)I", bk_page_native);
  // Caixa de diálogo/chat ampliada (substitui a imagem 568x37 de ae) e a
  // caixa de escolha 是/否 (fase 3) escalada no mesmo estilo.
  reg("ae.a:(Ljavax/microedition/lcdui/Graphics;B)V", ae_dialog_draw_native);
  reg("ae.b:(Ljavax/microedition/lcdui/Graphics;)V", ae_choice_draw_native);

  // HL2: painéis de status e de detalhes da besta com fonte CJK em "zh".
  reg("bp.a:(II)V", bp_draw_native);
  reg("bp.b:(II)V", bp_avatar_native);
  reg("g.c:(Ljavax/microedition/lcdui/Graphics;III)V", g_gold_native);

  // Remoção das opções de rede e do sistema de cartas (single-player).
  reg("bg.a:(II)Z", bg_input_native);
  reg("bg.a:(II)V", bg_draw_native);
  reg("cd.paint:(Ljavax/microedition/lcdui/Graphics;)V", cd_paint_native);
  reg("ca.a:(II)V", ca_draw_native);
  reg("ca.a:(II)Z", ca_input_native);
  reg("ck.a:(II)Z", ck_input_native);
  reg("ck.a:(II)V", ck_draw_native);
  // HL2: personagem novo recebe 5x99 Poções Avançadas (tipo 25) e 10.000 de ouro.
  // u.q:()V só é chamado pelo fluxo de novo jogo (u.x), nunca ao carregar save.
  reg("u.q:()V", u_newgame_starter_native);
  // Submenus (技能/精灵/任务/系统) ampliados com o mesmo estilo do menu principal.
  reg("m.a:(II)V", m_draw_native);
  reg("m.b:(II)V", m_cursor_native);
  reg("bm.a:(II)V", bm_draw_native);
  reg("bm.b:(II)V", bm_cursor_native);
  reg("y.a:(II)V", y_draw_native);
  reg("y.b:(II)V", y_cursor_native);
  reg("ad.a:(II)V", ad_draw_native);
  // Detalhes da skill (mesma janela 190x117 do menu de skills).
  reg("av.a:(II)V", av_draw_native);
  // Equipamento: janela ampliada + painel de bônus de conjunto à direita.
  reg("co.a:(II)V", co_draw_native);
  reg("co.b:(II)V", co_cursor_native);
  // Diálogos aninhados do menu de sistema (salvar/ajuda/opções) e confirmações.
  reg("ba.a:(II)V", ba_draw_native);
  reg("ba.b:(II)V", ba_cursor_native);
  reg("bx.a:(II)V", bx_dialog_draw_native);
  reg("ai.a:(II)V", ai_draw_native);
  reg("ai.a:(B)V", ai_page_native);
  // NPCs de serviço: menu inicial / listas / subdiálogos no estilo ampliado.
  reg("o.a:(II)V", o_draw_native);
  reg("o.b:(II)V", o_cursor_native);
  reg("k.a:(II)V", k_draw_native);
  reg("k.b:(II)V", k_cursor_native);
  reg("aw.a:(II)V", aw_draw_native);
  reg("aw.b:(II)V", aw_cursor_native);
  reg("bs.a:(II)V", bs_draw_native);
  reg("bi.a:(II)V", bi_draw_native);
  reg("bi.b:(II)V", bi_cursor_native);
  reg("x.a:(II)V", x_draw_native);
  reg("x.b:(II)V", x_cursor_native);
  reg("cm.a:(II)V", cm_draw_native);
  reg("cm.b:(II)V", cm_cursor_native);
  reg("br.a:(II)V", br_draw_native);
  reg("br.b:(II)V", br_cursor_native);
  reg("z.a:(II)V", z_draw_native);
  reg("z.b:(II)V", z_cursor_native);
  reg("cq.a:(II)V", cq_draw_native);
  reg("cq.b:(II)V", cq_cursor_native);
  reg("h.a:(II)V", h_draw_native);
  reg("h.b:(II)V", h_cursor_native);
  reg("d.a:(II)V", d_draw_native);
  reg("d.b:(II)V", d_cursor_native);
  reg("cl.<init>:(Lg;)V", cl_init_native);
  // Menus do armazém local: iniciam um grupo de overlay a cada redesenho.
  reg("cl.a:(II)V", cl_draw_native);
  reg("a.a:(II)V", a_draw_native);
  reg("aa.a:(II)V", aa_draw_native);
  reg("ah.a:(BBBB)V", ah_drop_native);
  // Nome do mapa: faixa maior com fonte suave, 2 segundos por troca de mapa.
  reg("ah.e:()V", ah_draw_native);
  // Minimapa (segurar *): ampliado para preencher a tela, com o nome do mapa
  // numa faixa no topo. Substitui o original de 2px por tile.
  reg("ah.h:()V", ah_minimap_native);

  // Inventário/bolsa de materiais com 9x7 = 63 slots.
  reg("bf.<init>:(Lg;Lci;Z)V", bf_init_native);
  reg("bf.a:(II)V", bf_draw_native);
  reg("bf.b:(II)V", bf_cursor_native);
  // "查看详情" agora é redundante (o painel direito mostra os dados); o
  // diálogo de opções de bf é filtrado. Livros de receita mantêm a opção
  // porque o detalhe traz a origem dos materiais (drops/loja). O hook de
  // g.a vive em LocalNet::G_openDialog (bf_filterItemDialog), que é
  // registrado depois e sobrescreveria este mapa.
  reg("bf.a:(BB)V", bf_action_native);

  // Detalhes do livro de receita: origem dos materiais (drops/loja).
  reg("aq.a:(II)V", aq_draw_native);

  // HUD do mapa ampliado (sem os touros laterais).
  reg("bd.b:(II)V", bd_hud_bg_native);
  reg("bd.a:([BII)V", bd_message_native);
  reg("bb.b:(Lbt;)V", bb_add_effect_native);
  reg("bh.a:(II)V", bh_draw_native);
  reg("bd.d:()V", bd_hud_native);
}

// -------------------------------------------------------------
// bk: texto do jogo no modo chinês (UTF-8 + fonte CJK pixel)
// -------------------------------------------------------------
static bool isZhLanguage() {
  return Platform::getCurrentLanguage() == "zh";
}

// Durante o desenho original do menu 装备 (co), o rodapé "ATKxx"/"DEFxx" do
// bytecode não deve ser gravado/desenhado: o painel nativo redesenha a linha
// (ATK/DEF + valor) por cima. Sem isso o texto antigo ficava duplicado no
// overlay (visível como um "A" fantasma à esquerda).
static bool s_suppressAtkDefText = false;

// Executa o bytecode original de um método de bk (quando não estamos em zh).
static void invokeBkOriginal(VM& vm, const char* key, Value* args, Value* ret) {
  ClassInfo* c = vm.findClass("bk");
  Method* m = c ? vm.findMethod(c, key) : nullptr;
  if (!m) vm.fatal(std::string("bk: método original não encontrado: ") + key);
  vm.invokeRaw(m, args, ret);
}

static const uint8_t* byteArrayData(Object* o, int& len) {
  len = 0;
  if (!o || o->kind != K_ARRAY) return nullptr;
  Array* a = static_cast<Array*>(o);
  if (a->type != 'B') return nullptr;
  len = a->len;
  return a->data.data();
}

// Layout da caixa de diálogo (ae) ampliada. O texto continua sendo paginado
// em unidades nativas de 12px (para as quebras coincidirem com o jogo), mas
// é rasterizado com a fonte suave em 12*scale px e mapeado para a caixa.
struct AeDialogLayout {
  int fontPx = 12;
  float scale = 1.0f;
  int boxX = 0, boxY = 0, boxW = 0, boxH = 0;
  int textX = 0, textY = 0, nativeW = 0;
  int faceSide = 0;      // -1 = retrato à esquerda; +1 = à direita; 0 = sem
  int faceX = 0, faceY = 0;
};

static AeDialogLayout aeDialogLayout(int faceSide) {
  AeDialogLayout L;
  const int sw = g_screenWidth;
  const int sh = g_screenHeight;
  if (sw <= 0 || sh <= 0) return L;
  L.faceSide = faceSide;
  L.fontPx = sw >= 480 ? 21 : (sw >= 320 ? 18 : 15);
  L.scale = (float)L.fontPx / 12.0f;
  const int lineH = (int)std::lround(14.0f * L.scale);
  L.boxW = sw;
  L.boxX = 0;
  // +28 em vez de +18: reserva a faixa inferior para o indicador # SKIP
  // ampliado (2x) no canto inferior direito, sem encostar na 2ª linha.
  L.boxH = 2 * lineH + 28;
  // Caixa encostada no rodapé: cobre a HUD (barras/slots) durante o diálogo.
  L.boxY = sh - L.boxH;
  if (L.boxY < 0) L.boxY = 0;
  // O retrato original (/img/face) tem 50x60 e fica encostado na borda
  // inferior do lado indicado pelo primeiro byte do texto.
  constexpr int kFaceW = 50;
  constexpr int kFaceH = 60;
  constexpr int kFaceGap = 8;
  int padL = 14;
  int padR = 14;
  if (faceSide > 0) {
    padR += kFaceW + kFaceGap;
    L.faceX = L.boxX + L.boxW - kFaceW;
  } else if (faceSide < 0) {
    padL += kFaceW + kFaceGap;
    L.faceX = L.boxX;
  }
  L.faceY = L.boxY + L.boxH - kFaceH;
  L.textX = L.boxX + padL;
  L.textY = L.boxY + 9;
  const int textW = L.boxW - padL - padR;
  L.nativeW = textW > 0 ? (int)std::floor((float)textW / L.scale) : 0;
  return L;
}

// A paginação do diálogo é feita por ae (bk.a([BIII)I com maxLines=2). Para
// a fonte ampliada, usa a mesma largura nativa do desenho; assim o texto da
// página cabe nas duas linhas da caixa.
static bool callerInAe() {
  if (!tctx) return false;
  for (const CallFrame& f : tctx->callStack)
    if (f.m && f.m->owner && f.m->owner->name == "ae") return true;
  return false;
}

// Verdadeiro quando o método indicado aparece na pilha de chamadas atual.
static bool callerInClass(const char* clsName) {
  if (!tctx) return false;
  for (const CallFrame& f : tctx->callStack)
    if (f.m && f.m->owner && f.m->owner->name == clsName) return true;
  return false;
}

static void bk_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(Ljavax/microedition/lcdui/Graphics;IIII[BIII)V";
  // Todos os idiomas passam pela fonte suave (Noto): em inglês o texto do
  // jogo também deve sair anti-aliased, não na fonte bitmap eng12.
  Object* gObj = args[0].o;
  if (!gObj) { vm.npe(); return; }
  if (gObj->kind != K_GRAPHICS) return;
  int len = 0;
  const uint8_t* data = byteArrayData(args[5].o, len);
  if (!data || len <= 0) return;
  CjkFont::draw(static_cast<GraphicsObj*>(gObj), args[1].i, args[2].i, args[3].i,
                data, (size_t)len, args[6].i, args[7].i, args[8].i);
}

// bk.a(Graphics, x, y, byte[] texto, int alinhamento, int maxLinhas):
// usado por g.a(...) (detalhes de item) para rótulos fixos do bytecode:
// "ATK12", "DEF8", "Attack", "Defense", "HP", "SP". Em zh, traduz esses
// literais antes de executar o método original; a medição e o alinhamento
// continuam no próprio 6-arg, que chama bk.a([B)I e o desenho de 9 args —
// ambos já roteados para o CjkFont.
static void bk_draw6_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(Ljavax/microedition/lcdui/Graphics;II[BII)V";
  int len = 0;
  const uint8_t* data = byteArrayData(args[3].o, len);
  if (!data || len <= 0) { invokeBkOriginal(vm, kKey, args, ret); return; }
  const std::string text(reinterpret_cast<const char*>(data), (size_t)len);
  if (s_suppressAtkDefText && (text.rfind("ATK", 0) == 0 || text.rfind("DEF", 0) == 0))
    return;
  std::string translated;
  // A tradução dos rótulos fixos ATK/DEF/Attack/Defense/HP/SP é só para zh.
  if (isZhLanguage()) {
    auto startsWith = [&](const char* p) { return text.rfind(p, 0) == 0; };
    if (startsWith("ATK")) translated = "攻击" + text.substr(3);
    else if (startsWith("DEF")) translated = "防御" + text.substr(3);
    else if (text == "Attack") translated = "攻击";
    else if (text == "Defense") translated = "防御";
    else if (text == "HP") translated = "生命";
    else if (text == "SP") translated = "技能";
  }
  // Em telas sem uiScale (menu inicial, seleção de save) o texto entra no
  // overlay de resolução nativa, como os menus. Em janelas escaladas o fluxo
  // original abaixo passa pelo putGlyphUi, que já grava o glifo transformado.
  if (CjkFont::screenGlyphRecording() && args[0].o && args[0].o->kind == K_GRAPHICS) {
    GraphicsObj* g = static_cast<GraphicsObj*>(args[0].o);
    if (!g->target && g->uiScale == 1.0f) {
      const std::string& finalText = translated.empty() ? text : translated;
      const uint8_t* fb = reinterpret_cast<const uint8_t*>(finalText.data());
      const int width = CjkFont::measureWidth(fb, finalText.size());
      const int align = args[5].i;
      const int off = (align == 1) ? width / 2 : ((align == 4) ? 0 : width);
      CjkFont::recordPixelGlyphs(g, args[1].i - off, args[2].i, fb, finalText.size());
      return;
    }
  }
  if (translated.empty()) { invokeBkOriginal(vm, kKey, args, ret); return; }

  Array* arr = vm.newArray('B', (int)translated.size());
  if (!arr) { invokeBkOriginal(vm, kKey, args, ret); return; }
  std::memcpy(arr->data.data(), translated.data(), translated.size());
  Object* old = args[3].o;
  args[3].o = arr;
  vm.roots.push_back(arr);
  invokeBkOriginal(vm, kKey, args, ret);
  vm.roots.pop_back();
  args[3].o = old;
}

// bk.a(Graphics, x, y, byte[] texto, int alinhamento):
// overload de 5 args usado pela maioria dos menus (rótulos alinhados à
// esquerda em x). Antes ele caía no desenho do pixel font direto no
// framebuffer, enquanto os valores da mesma tela (overload de 6 args) já
// entravam no overlay em resolução nativa: o menu 设置 do título ficava com
// rótulos pixelados e valores suaves ("fontes desbalanceadas"). Em menus,
// registra os glifos no mesmo overlay suave, mantendo o layout do pixel font.
static void bk_draw5_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(Ljavax/microedition/lcdui/Graphics;II[BI)V";
  int len = 0;
  const uint8_t* data = byteArrayData(args[3].o, len);
  if (!data || len <= 0) { invokeBkOriginal(vm, kKey, args, ret); return; }
  if (CjkFont::menuGlyphRecording() && args[0].o && args[0].o->kind == K_GRAPHICS) {
    GraphicsObj* g = static_cast<GraphicsObj*>(args[0].o);
    if (!g->target && g->uiScale == 1.0f) {
      CjkFont::recordPixelGlyphs(g, args[1].i, args[2].i, data, (size_t)len);
      return;
    }
  }
  invokeBkOriginal(vm, kKey, args, ret);
}

static void bk_width_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:([B)I";
  int len = 0;
  const uint8_t* data = byteArrayData(args[0].o, len);
  ret[0].i = data ? CjkFont::measureWidth(data, (size_t)len) : 0;
}

static void bk_lines_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:([BI)I";
  int len = 0;
  const uint8_t* data = byteArrayData(args[0].o, len);
  ret[0].i = data ? CjkFont::countLines(data, (size_t)len, args[1].i) : 0;
}

static void bk_advance_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:([BII)I";
  int len = 0;
  const uint8_t* data = byteArrayData(args[0].o, len);
  ret[0].i = data ? CjkFont::nextProgress(data, (size_t)len, args[1].i, args[2].i) : 0;
}

static void bk_page_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:([BIII)I";
  int len = 0;
  const uint8_t* data = byteArrayData(args[0].o, len);
  int width = args[2].i;
  bool dialog = false;
  if (args[3].i == 2 && callerInAe()) {
    int faceSide = 0;
    if (data && len > 0) {
      if (data[0] == 39) faceSide = -1;       // ' → retrato à esquerda
      else if (data[0] == 124) faceSide = 1;  // | → retrato à direita
    }
    const AeDialogLayout L = aeDialogLayout(faceSide);
    if (L.nativeW > 0) width = L.nativeW;
    dialog = true;
  }
  if (!data) { ret[0].i = 0; return; }
  ret[0].i = dialog
                 ? CjkFont::pageLengthNoRewind(data, (size_t)len, args[1].i, width, args[3].i)
                 : CjkFont::pageLength(data, (size_t)len, args[1].i, width, args[3].i);
}

// -------------------------------------------------------------
// bp: painel de status no modo chinês.
//
// Os rótulos de HP/SP/EXP/ATK/DEF/CRITICAL/DODGE e STR/AGI/VIT/WIL/INT não
// existem em nenhum .tdf: são bitmaps de 7px dentro de /img/glb_0.mpd, então
// não há como traduzi-los por dados. Em zh, redesenhamos o painel inteiro com
// a fonte CJK de 12px numa janela maior (220x160 em vez de 190x117), já que
// os ideogramas não cabem na grade de 7px do original. Nos demais idiomas o
// bytecode original de bp.a(II)V/bp.b(II)V continua sendo executado.
// -------------------------------------------------------------
namespace {

struct BpCache {
  bool ready = false;
  ClassInfo* bpCls = nullptr;
  ClassInfo* bCls = nullptr;
  // bp
  FieldInfo* name = nullptr;      // i:[B (nome)
  FieldInfo* job = nullptr;       // k:[B (classe)
  FieldInfo* title = nullptr;     // j:[B (título/classe atual)
  FieldInfo* player = nullptr;    // a:Lb;
  FieldInfo* canAlloc = nullptr;  // a:Z
  FieldInfo* sel = nullptr;       // h:B (herdado de g)
  FieldInfo* anim = nullptr;      // l:B (herdado de g)
  // b (jogador)
  FieldInfo* level = nullptr;     // a:B
  FieldInfo* hpCur = nullptr;     // c:I
  FieldInfo* hpMax = nullptr;     // f:I
  FieldInfo* spCur = nullptr;     // a:I
  FieldInfo* spMax = nullptr;     // d:I
  FieldInfo* expCur = nullptr;    // b:I
  FieldInfo* expMax = nullptr;    // e:I
  FieldInfo* atk = nullptr;       // g:I
  FieldInfo* def = nullptr;       // i:I
  FieldInfo* crit = nullptr;      // l:I
  FieldInfo* dodge = nullptr;     // m:I (base; valor exibido desconta o nível)
  FieldInfo* points = nullptr;    // a:S
  FieldInfo* addStr = nullptr;    // e:S
  FieldInfo* addVit = nullptr;    // f:S
  FieldInfo* addAgi = nullptr;    // g:S
  FieldInfo* addWil = nullptr;    // h:S
  FieldInfo* addInt = nullptr;    // i:S
  FieldInfo* baseAttrs = nullptr; // b:[S
};

BpCache s_bp;

FieldInfo* bpFind(VM& vm, ClassInfo* cls, const char* key) {
  return cls ? vm.findField(cls, key) : nullptr;
}

void bpEnsureCache(VM& vm) {
  if (s_bp.ready) return;
  s_bp.bpCls = vm.findClass("bp");
  s_bp.bCls = vm.findClass("b");
  if (!s_bp.bpCls || !s_bp.bCls) return;
  s_bp.name = bpFind(vm, s_bp.bpCls, "i:[B");
  s_bp.job = bpFind(vm, s_bp.bpCls, "k:[B");
  s_bp.title = bpFind(vm, s_bp.bpCls, "j:[B");
  s_bp.player = bpFind(vm, s_bp.bpCls, "a:Lb;");
  s_bp.canAlloc = bpFind(vm, s_bp.bpCls, "a:Z");
  s_bp.sel = bpFind(vm, s_bp.bpCls, "h:B");
  s_bp.anim = bpFind(vm, s_bp.bpCls, "l:B");
  s_bp.level = bpFind(vm, s_bp.bCls, "a:B");
  // Ordem real usada pelo bp: linha de EXP usa c/f, HP usa a/d e SP usa b/e.
  s_bp.hpCur = bpFind(vm, s_bp.bCls, "a:I");
  s_bp.hpMax = bpFind(vm, s_bp.bCls, "d:I");
  s_bp.spCur = bpFind(vm, s_bp.bCls, "b:I");
  s_bp.spMax = bpFind(vm, s_bp.bCls, "e:I");
  s_bp.expCur = bpFind(vm, s_bp.bCls, "c:I");
  s_bp.expMax = bpFind(vm, s_bp.bCls, "f:I");
  s_bp.atk = bpFind(vm, s_bp.bCls, "g:I");
  s_bp.def = bpFind(vm, s_bp.bCls, "i:I");
  s_bp.crit = bpFind(vm, s_bp.bCls, "l:I");
  s_bp.dodge = bpFind(vm, s_bp.bCls, "m:I");
  s_bp.points = bpFind(vm, s_bp.bCls, "a:S");
  s_bp.addStr = bpFind(vm, s_bp.bCls, "e:S");
  s_bp.addVit = bpFind(vm, s_bp.bCls, "f:S");
  s_bp.addAgi = bpFind(vm, s_bp.bCls, "g:S");
  s_bp.addWil = bpFind(vm, s_bp.bCls, "h:S");
  s_bp.addInt = bpFind(vm, s_bp.bCls, "i:S");
  s_bp.baseAttrs = bpFind(vm, s_bp.bCls, "b:[S");
  s_bp.ready = true;
}

int bpFieldInt(Instance* inst, FieldInfo* f) {
  if (!f || f->index < 0 || f->index >= (int)inst->f.size()) return 0;
  return inst->f[f->index].i;
}

Object* bpFieldObj(Instance* inst, FieldInfo* f) {
  if (!f || f->index < 0 || f->index >= (int)inst->f.size()) return nullptr;
  return inst->f[f->index].o;
}

std::string bpBytes(Object* o) {
  if (!o || o->kind != K_ARRAY) return std::string();
  Array* a = static_cast<Array*>(o);
  if (a->type != 'B' || a->data.empty()) return std::string();
  return std::string(reinterpret_cast<const char*>(a->data.data()), a->data.size());
}

int bpBaseAttr(Instance* player, int idx) {
  Object* o = bpFieldObj(player, s_bp.baseAttrs);
  if (!o || o->kind != K_ARRAY) return 0;
  Array* a = static_cast<Array*>(o);
  size_t off = (size_t)idx * 2;
  if (off + 2 > a->data.size()) return 0;
  int16_t v = 0;
  std::memcpy(&v, a->data.data() + off, 2);
  return v;
}

int bpTextWidth(const std::string& s) {
  return s.empty() ? 0 : CjkFont::measureWidth(reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

void bpText(GraphicsObj* g, int x, int y, const std::string& s, uint32_t color) {
  if (!g || s.empty()) return;
  g->setColor(color);
  const uint8_t* data = reinterpret_cast<const uint8_t*>(s.data());
  // No overlay do retrato, registra os glifos com os avanços do pixel font
  // (o layout do painel usa bpTextWidth) e deixa o SDL redesenhá-los suave.
  if (CjkFont::screenGlyphRecording() && !g->target) {
    CjkFont::recordPixelGlyphs(g, x, y, data, s.size());
    return;
  }
  CjkFont::draw(g, x, y, 0, data, s.size(), 0, 0, (int)s.size());
}

void bpTextRight(GraphicsObj* g, int right, int y, const std::string& s, uint32_t color) {
  bpText(g, right - bpTextWidth(s), y, s, color);
}

void bpTextCentered(GraphicsObj* g, int centerX, int y, const std::string& s, uint32_t color) {
  bpText(g, centerX - bpTextWidth(s) / 2, y, s, color);
}

void invokeClassOriginal(VM& vm, const char* cls, const char* key, Value* args, Value* ret) {
  ClassInfo* c = vm.findClass(cls);
  Method* m = c ? vm.findMethod(c, key) : nullptr;
  if (!m) vm.fatal(std::string(cls) + ": método original não encontrado: " + key);
  vm.invokeRaw(m, args, ret);
}

}  // namespace

// Nome do mapa (ah.e:()V): a faixa original tem fonte de 12px e dura ~10
// quadros. Aqui a faixa é desenhada com Noto Sans grande e fica 2 segundos
// reais a cada troca de mapa. A faixa original é suprimida zerando o timer
// `ah.g` antes de executar o bytecode.
static void ah_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "e:()V";
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) {
    invokeClassOriginal(vm, "ah", kKey, args, ret);
    return;
  }
  static bool looked = false;
  static ClassInfo* ahCls = nullptr;
  static FieldInfo* fTimer = nullptr;
  static FieldInfo* fName = nullptr;
  if (!looked) {
    looked = true;
    ahCls = vm.findClass("ah");
    if (ahCls) {
      fTimer = vm.findField(ahCls, "g:B");
      fName = vm.findField(ahCls, "i:[B");
    }
  }
  if (!ahCls || !fTimer || !fName || fTimer->index < 0 || fName->index < 0) {
    invokeClassOriginal(vm, "ah", kKey, args, ret);
    return;
  }
  static std::chrono::steady_clock::time_point s_until;
  static std::string s_name;
  static bool s_active = false;
  static Object* s_lastName = nullptr;

  Instance* self = static_cast<Instance*>(selfObj);
  const int timer =
      (fTimer->index < (int)self->f.size()) ? (signed char)self->f[fTimer->index].i : 0;
  Object* nameObj = bpFieldObj(self, fName);
  const auto now = std::chrono::steady_clock::now();
  const bool newMap = (timer == 10) || (timer > 0 && nameObj && nameObj != s_lastName);
  s_lastName = nameObj;
  if (newMap) {
    if (nameObj && nameObj->kind == K_ARRAY) {
      Array* a = static_cast<Array*>(nameObj);
      if (a->type == 'B' && !a->data.empty())
        s_name.assign(reinterpret_cast<const char*>(a->data.data()), a->data.size());
      else
        s_name.clear();
    } else {
      s_name.clear();
    }
    s_until = now + std::chrono::seconds(2);
    s_active = !s_name.empty();
  }
  if (s_active && now >= s_until) s_active = false;
  if (s_active && fTimer->index < (int)self->f.size()) self->f[fTimer->index].i = 0;

  invokeClassOriginal(vm, "ah", kKey, args, ret);
  if (!s_active) return;

  GraphicsObj* g = g_screenGraphics;
  if (!g) return;
  const int sw = g_screenWidth;
  const int sh = g_screenHeight;
  const uint8_t* tb = reinterpret_cast<const uint8_t*>(s_name.data());
  const size_t tl = s_name.size();
  const bool smooth = CjkFont::smoothAvailable();
  int fontPx = sw >= 480 ? 26 : (sw >= 320 ? 22 : 18);
  const int maxW = sw - 40;
  if (smooth) {
    while (fontPx > 12 && CjkFont::measureSmoothWidth(tb, tl, fontPx) > maxW) --fontPx;
  }
  const int textW = smooth ? CjkFont::measureSmoothWidth(tb, tl, fontPx)
                           : CjkFont::measureWidthScaled(tb, tl, 2);
  const int bandH = std::max(smooth ? fontPx + 16 : 40, 34);
  int y = sh > 150 ? sh / 4 : 17;
  if (y + bandH > sh) y = std::max(0, sh - bandH);
  g->setClip(0, 0, sw, sh);
  g->setColor(0);
  g->fillRect(0, y, sw, bandH);
  g->setColor(14663551);
  g->drawLine(0, y, sw, y);
  g->drawLine(0, y + bandH - 1, sw, y + bandH - 1);
  g->setColor(0x2A3A4A);
  g->drawLine(0, y + 1, sw, y + 1);
  const int tx = (sw - textW) / 2;
  const int ty = y + (bandH - fontPx) / 2 - 1;
  if (smooth) {
    g->setColor(0x777777);
    CjkFont::drawSmooth(g, tx + 2, ty + 2, tb, tl, fontPx);
    g->setColor(0xFFFFFF);
    CjkFont::drawSmooth(g, tx, ty, tb, tl, fontPx);
  } else {
    g->setColor(0xFFFFFF);
    CjkFont::drawScaled(g, tx, y + (bandH - 24) / 2, tb, tl, 2);
  }
  g->setClip(0, 0, sw, sh);
}

// Caixa de diálogo/chat (ae.a(Graphics,B)): substitui a imagem persistente
// de 568x37 por uma caixa mais alta com fonte Noto Sans ampliada. A imagem
// original existia para o efeito de máquina de escrever (só os bytes novos
// eram desenhados); aqui a caixa é limpa e o trecho [start, progress) é
// redesenhado a cada quadro, preservando o mesmo efeito.
static void ae_dialog_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(Ljavax/microedition/lcdui/Graphics;B)V";
  Object* gObj = args[0].o;
  if (!gObj || gObj->kind != K_GRAPHICS) {
    invokeClassOriginal(vm, "ae", kKey, args, ret);
    return;
  }
  static bool looked = false;
  static ClassInfo* aeCls = nullptr;
  static FieldInfo* fText = nullptr;
  static FieldInfo* fStart = nullptr;
  static FieldInfo* fProgress = nullptr;
  if (!looked) {
    looked = true;
    aeCls = vm.findClass("ae");
    if (aeCls) {
      fText = vm.findField(aeCls, "i:[B");
      fStart = vm.findField(aeCls, "e:I");
      fProgress = vm.findField(aeCls, "g:I");
    }
  }
  if (!aeCls || !fText || !fStart || !fProgress || fText->index < 0 ||
      fStart->index < 0 || fProgress->index < 0 ||
      fText->index >= (int)aeCls->statics.size() ||
      fStart->index >= (int)aeCls->statics.size() ||
      fProgress->index >= (int)aeCls->statics.size()) {
    invokeClassOriginal(vm, "ae", kKey, args, ret);
    return;
  }
  Object* textObj = aeCls->statics[fText->index].o;
  int len = 0;
  const uint8_t* data = byteArrayData(textObj, len);
  if (!data || len <= 0) return;

  int start = aeCls->statics[fStart->index].i;
  int progress = aeCls->statics[fProgress->index].i;
  if (start < 0) start = 0;
  if (start > len) start = len;
  if (progress < 0) progress = 0;
  if (start + progress > len) progress = len - start;

  // by2 seleciona o retrato (args[1]): >0 à direita, <0 à esquerda.
  const int by2 = args[1].i;
  const int faceSide = by2 > 0 ? 1 : (by2 < 0 ? -1 : 0);
  const AeDialogLayout L = aeDialogLayout(faceSide);
  if (L.nativeW <= 0) return;
  GraphicsObj* g = static_cast<GraphicsObj*>(gObj);
  const int sw = g_screenWidth;
  const int sh = g_screenHeight;

  g->setClip(0, 0, sw, sh);
  g->setColor(0);
  g->fillRect(L.boxX, L.boxY, L.boxW, L.boxH);
  g->setColor(0x3F3F3F);
  g->drawRect(L.boxX, L.boxY, L.boxW - 1, L.boxH - 1);
  g->drawRect(L.boxX + 2, L.boxY + 2, L.boxW - 5, L.boxH - 5);
  g->setColor(10452799);
  g->drawRect(L.boxX + 1, L.boxY + 1, L.boxW - 3, L.boxH - 3);

  // Retrato /img/face (50x60) encostado no lado indicado, como no original.
  if (L.faceSide != 0) {
    static bool asLooked = false;
    static ClassInfo* asCls = nullptr;
    static FieldInfo* fFaces = nullptr;
    if (!asLooked) {
      asLooked = true;
      asCls = vm.findClass("as");
      if (asCls) fFaces = vm.findField(asCls, "c:[Ljavax/microedition/lcdui/Image;");
    }
    if (asCls && fFaces && fFaces->index >= 0 &&
        fFaces->index < (int)asCls->statics.size()) {
      Object* arrObj = asCls->statics[fFaces->index].o;
      Array* faces = (arrObj && arrObj->kind == K_ARRAY) ? static_cast<Array*>(arrObj) : nullptr;
      if (faces) {
        const int idx = L.faceSide > 0 ? (by2 - 1) : (-by2 - 1);
        if (idx >= 0 && idx < faces->len) {
          Object* imgObj = faces->refs()[idx];
          if (imgObj && imgObj->kind == K_IMAGE)
            g->drawImage(static_cast<ImageObj*>(imgObj), L.faceX, L.faceY, 20);
        }
      }
    }
  }

  g->setClip(L.boxX + 2, L.boxY + 2, L.boxW - 4, L.boxH - 4);
  if (progress > 0) {
    g->uiScale = L.scale;
    g->uiOriginX = 0;
    g->uiOriginY = 0;
    g->uiOffsetX = L.textX;
    g->uiOffsetY = L.textY;
    g->setColor(0xFFFFFF);
    CjkFont::draw(g, 0, 0, L.nativeW, data, (size_t)len, start, 0, progress);
    g->uiScale = 1.0f;
    g->uiOriginX = 0;
    g->uiOriginY = 0;
    g->uiOffsetX = 0;
    g->uiOffsetY = 0;
  }

  g->setClip(0, 0, sw, sh);
}

// Fase 3 (pergunta com 是/否): a caixa 200x(54/60) é desenhada no centro da
// tela. Aplicamos a mesma transformação de escala ancorada no centro, para o
// texto e os botões acompanharem o tamanho do diálogo.
static void ae_choice_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "b:(Ljavax/microedition/lcdui/Graphics;)V";
  Object* gObj = args[0].o;
  if (!gObj || gObj->kind != K_GRAPHICS) {
    invokeClassOriginal(vm, "ae", kKey, args, ret);
    return;
  }
  static bool looked = false;
  static ClassInfo* aeCls = nullptr;
  static FieldInfo* fPhase = nullptr;
  static FieldInfo* fLines = nullptr;
  if (!looked) {
    looked = true;
    aeCls = vm.findClass("ae");
    if (aeCls) {
      fPhase = vm.findField(aeCls, "b:B");
      fLines = vm.findField(aeCls, "f:I");
    }
  }
  int phase = 0, lines = 0;
  if (aeCls && fPhase && fPhase->index >= 0 && fPhase->index < (int)aeCls->statics.size())
    phase = (signed char)aeCls->statics[fPhase->index].i;
  if (fLines && fLines->index >= 0 && fLines->index < (int)aeCls->statics.size())
    lines = aeCls->statics[fLines->index].i;
  if (phase != 3) { invokeClassOriginal(vm, "ae", kKey, args, ret); return; }

  const int sw = g_screenWidth;
  const int sh = g_screenHeight;
  const int boxH = 54 + std::max(0, lines) * 6;
  float s = 2.0f;
  s = std::min(s, (float)(sw - 16) / 200.0f);
  s = std::min(s, (float)(sh - 24) / (float)std::max(1, boxH));
  if (s < 1.0f) s = 1.0f;
  GraphicsObj* g = static_cast<GraphicsObj*>(gObj);
  g->uiScale = s;
  g->uiOriginX = sw / 2;
  g->uiOriginY = sh / 2;
  g->uiOffsetX = sw / 2;
  g->uiOffsetY = sh / 2;
  invokeClassOriginal(vm, "ae", kKey, args, ret);
  g->uiScale = 1.0f;
  g->uiOriginX = 0;
  g->uiOriginY = 0;
  g->uiOffsetX = 0;
  g->uiOffsetY = 0;
}

static void bp_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  CjkFont::beginMenuOverlay();

  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* self = static_cast<Instance*>(selfObj);
  bpEnsureCache(vm);
  if (!s_bp.ready) return;
  Object* pObj = bpFieldObj(self, s_bp.player);
  if (!pObj || pObj->kind != K_INST) return;
  Instance* p = static_cast<Instance*>(pObj);
  GraphicsObj* g = g_screenGraphics;
  if (!g) return;

  const int n2 = args[1].i;
  const int n3 = args[2].i;
  const int sw = g_screenWidth;
  // No retrato a janela pode ser um pouco mais larga (232px): os dois pares
  // de status cabem sem sobreposição mesmo com valores de 4 dígitos.
  const int W = (sw < 420) ? 232 : 220;
  const int x0 = n2 - (W - 120) / 2;  // mantém o centro da janela original
  const int y0 = n3 - 21;
  const int H = 160;

  // Fundo e moldura
  g->setClip(x0, y0, W, H);
  g->setColor(6970180);
  g->fillRect(x0, y0, W, H);
  g->setColor(0);
  g->fillRect(x0, y0, W, 15);
  g->fillRect(x0, y0 + H - 10, W, 10);
  g->setColor(4009755);
  g->drawLine(x0, y0 + 15, x0 + W - 1, y0 + 15);
  g->setColor(10193521);
  g->drawRect(x0, y0, W, H);

  // Título "状态"/"Status" em dourado, como os rótulos dos submenus.
  const bool zh = (Platform::getCurrentLanguage() == "zh");
  bpTextCentered(g, x0 + W / 2, y0 + 1, zh ? "状态" : "Status", 0xFFD76A);

  // Nome + classe + título (mesmas cores do original)
  const std::string name = bpBytes(bpFieldObj(self, s_bp.name));
  const std::string job = bpBytes(bpFieldObj(self, s_bp.job));
  const std::string title = bpBytes(bpFieldObj(self, s_bp.title));
  int total = bpTextWidth(name) + bpTextWidth(job) + bpTextWidth(title) + 12;
  int tx = x0 + W / 2 - total / 2;
  int ty = y0 + 18;
  bpText(g, tx, ty, name, 0xFFFFFF);
  tx += bpTextWidth(name) + 6;
  bpText(g, tx, ty, job, 0xFFFFFF);
  tx += bpTextWidth(job) + 6;
  bpText(g, tx, ty, title, 0xDCC9E4);

  int level = bpFieldInt(p, s_bp.level);
  int hpCur = bpFieldInt(p, s_bp.hpCur);
  int hpMax = bpFieldInt(p, s_bp.hpMax);
  int spCur = bpFieldInt(p, s_bp.spCur);
  int spMax = bpFieldInt(p, s_bp.spMax);
  int expCur = bpFieldInt(p, s_bp.expCur);
  int expMax = bpFieldInt(p, s_bp.expMax);
  int atk = bpFieldInt(p, s_bp.atk);
  int def = bpFieldInt(p, s_bp.def);
  int crit = bpFieldInt(p, s_bp.crit);
  int dodge = bpFieldInt(p, s_bp.dodge) - level - level / 10;
#if defined(HL_DEV_SCREENSHOTS)
  // Teste dev: valores altos para validar o layout sem sobreposição.
  if (std::getenv("HL_DEBUG_STATUS")) {
    level = 99;
    hpCur = hpMax = 4567;
    spCur = spMax = 1234;
    expCur = 1234567;
    expMax = 2345678;
    atk = 999;
    def = 888;
    crit = 55;
    dodge = 66;
  }
#endif

  // Paleta: rótulos dourados e valores com cores por tipo. Antes tudo era
  // branco; a hierarquia label/valor fica mais legível e menos monótona.
  const uint32_t kLabel = 0xFFD76A;
  const uint32_t kExp = 0x9FE0A0;
  const uint32_t kHp = 0xFF9C9C;
  const uint32_t kSp = 0xC0D8FF;
  const uint32_t kAtk = 0xFFC080;
  const uint32_t kDef = 0x9FE0C0;
  const uint32_t kCrit = 0xFFD76A;
  const uint32_t kDodge = 0xC8A0FF;

  auto pairLeft = [&](int x, int y, const char* label, const std::string& value,
                      uint32_t color) {
    bpText(g, x, y, label, kLabel);
    bpText(g, x + bpTextWidth(label) + 2, y, value, color);
  };
  auto pairRight = [&](int right, int y, const char* label, const std::string& value,
                       uint32_t color) {
    const int vw = bpTextWidth(value);
    bpTextRight(g, right, y, value, color);
    bpText(g, right - vw - 2 - bpTextWidth(label), y, label, kLabel);
  };

  // A coluna esquerda começa logo após o retrato (sprite ~x0+5..x0+45),
  // em vez de x0+92 — libera espaço e evita sobreposição com a direita.
  const int leftX = x0 + 62;
  const int rightX = x0 + W - 8;

  // Linha de nível e experiência: se a soma dos dois lados não couber, a
  // experiência vira porcentagem (ex.: 经验 45%) em vez de cobrir o nível.
  const int lvY = y0 + 34;
  const std::string lvVal = std::to_string(level);
  std::string expVal = std::to_string(expCur) + "/" + std::to_string(expMax);
  const char* kLevelLbl = zh ? "等级" : "Level";
  const char* kExpLbl = zh ? "经验" : "EXP";
  const int need = bpTextWidth(kLevelLbl) + 2 + bpTextWidth(lvVal) + 12 +
                   bpTextWidth(kExpLbl) + 2 + bpTextWidth(expVal);
  if (need > rightX - leftX && expMax > 0) {
    int pct = (int)((long long)expCur * 100 / expMax);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    expVal = std::to_string(pct) + "%";
  }
  pairLeft(leftX, lvY, kLevelLbl, lvVal, 0xFFFFFF);
  pairRight(rightX, lvY, kExpLbl, expVal, kExp);

  // HP / SP: uma linha cada, valor alinhado à direita — sobra espaço e não
  // colide com o rótulo mesmo com valores longos.
  auto rowFull = [&](int y, const char* label, const std::string& value, uint32_t color) {
    bpText(g, leftX, y, label, kLabel);
    bpTextRight(g, rightX, y, value, color);
  };
  const int hpY = y0 + 52;
  rowFull(hpY, zh ? "生命" : "HP", std::to_string(hpCur) + "/" + std::to_string(hpMax), kHp);
  const int spY = y0 + 66;
  rowFull(spY, zh ? "技能" : "SP", std::to_string(spCur) + "/" + std::to_string(spMax), kSp);

  // ATK / DEF
  const int adY = y0 + 82;
  pairLeft(leftX, adY, zh ? "攻击" : "ATK", std::to_string(atk), kAtk);
  pairRight(rightX, adY, zh ? "防御" : "DEF", std::to_string(def), kDef);

  // Crítico / esquiva
  const int cdY = y0 + 96;
  pairLeft(leftX, cdY, zh ? "暴击" : "Crit", std::to_string(crit) + "%", kCrit);
  pairRight(rightX, cdY, zh ? "闪避" : "Dodge", std::to_string(dodge) + "%", kDodge);

  // Atributos (a mesma ordem do bp.c original: 0=STR,1=AGI,2=VIT,3=WIL,4=INT)
  static const char* const kAttrZh[5] = {"力量", "敏捷", "体力", "意志", "智力"};
  static const char* const kAttrEn[5] = {"STR", "AGI", "VIT", "WIL", "INT"};
  const int strV = bpFieldInt(p, s_bp.addStr) + bpBaseAttr(p, 0);
  const int agiV = bpFieldInt(p, s_bp.addAgi) + bpBaseAttr(p, 2);
  const int vitV = bpFieldInt(p, s_bp.addVit) + bpBaseAttr(p, 1);
  const int wilV = bpFieldInt(p, s_bp.addWil) + bpBaseAttr(p, 3);
  const int intV = bpFieldInt(p, s_bp.addInt) + bpBaseAttr(p, 4);
  const int attrVals[5] = {strV, agiV, vitV, wilV, intV};
  for (int i = 0; i < 5; ++i) {
    const int col = i % 3;
    const int row = i / 3;
    const int ax = x0 + 8 + col * 72;
    const int ay = y0 + 112 + row * 16;
    const char* aname = zh ? kAttrZh[i] : kAttrEn[i];
    bpText(g, ax, ay, aname, kLabel);
    bpText(g, ax + bpTextWidth(aname) + 2, ay, std::to_string(attrVals[i]), 0xFFFFFF);
    if (bpFieldInt(self, s_bp.canAlloc) != 0 && bpFieldInt(self, s_bp.sel) == i) {
      g->setColor(kLabel);
      g->drawRect(ax - 3, ay - 2, 62, 15);
    }
  }

  // Pontos livres
  if (bpFieldInt(self, s_bp.canAlloc) != 0) {
    const std::string pv = std::to_string(bpFieldInt(p, s_bp.points));
    const int vw = bpTextWidth(pv);
    bpTextRight(g, x0 + W - 8, y0 + 144, pv, 0xFFFF00);
    const char* kPoints = zh ? "点数" : "Points";
    bpText(g, x0 + W - 8 - vw - 2 - bpTextWidth(kPoints), y0 + 144, kPoints, kLabel);
  }

  g->setClip(0, 0, g_screenWidth, g_screenHeight);
}

static void bp_avatar_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "b:(II)V";
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* self = static_cast<Instance*>(selfObj);
  bpEnsureCache(vm);
  if (!s_bp.ready) return;
  Object* pObj = bpFieldObj(self, s_bp.player);
  if (!pObj || pObj->kind != K_INST) return;
  const int n2 = args[1].i;
  const int n3 = args[2].i;
  const int x0 = n2 - 50;
  const int y0 = n3 - 21;
  GraphicsObj* g = g_screenGraphics;
  if (!g) return;

  // Deslocamento horizontal do retrato: replica o void_b original
  // (n4 = 23; se ah.var_boolean_a, heroClass == 0 ? +10 : +3).
  static ClassInfo* s_ahCls = nullptr;
  static ClassInfo* s_uCls = nullptr;
  static FieldInfo* s_ahFlag = nullptr;
  static FieldInfo* s_heroClass = nullptr;
  static bool s_lookedUp = false;
  if (!s_lookedUp) {
    s_lookedUp = true;
    s_ahCls = vm.findClass("ah");
    s_uCls = vm.findClass("u");
    s_ahFlag = s_ahCls ? vm.findField(s_ahCls, "a:Z") : nullptr;
    s_heroClass = s_uCls ? vm.findField(s_uCls, "a:B") : nullptr;
  }
  auto staticInt = [](ClassInfo* c, FieldInfo* f) {
    if (!c || !f || f->index < 0 || f->index >= (int)c->statics.size()) return 0;
    return c->statics[f->index].i;
  };
  int n4 = 24;
  if (staticInt(s_ahCls, s_ahFlag) != 0) {
    n4 += (staticInt(s_uCls, s_heroClass) == 0) ? 10 : 3;
  }
  const int ax = x0 + n4;
  const int ay = y0 + 54;

  // O void_b original limpa a área do retrato antes de desenhá-lo; sem isso
  // os quadros da animação se acumulam e deixam rastro (imagem fantasma).
  g->setColor(0);
  g->fillRect(ax - 19, ay - 28, 40, 30);

  Value av[3];
  av[0].i = ax;
  av[1].i = ay;
  av[2].i = bpFieldInt(self, s_bp.anim);
  Value r[2];
  vm.invokeVirtual(pObj, "a:(III)V", av, 3, r);
}

// -------------------------------------------------------------
// g.c(Graphics,int,int,int): ícone da moeda + ouro atual. O original usa o
// renderizador bitmap f.a (dígitos de ~7px), que no retrato do Android fica
// minúsculo. Aqui o valor é escrito com CjkFont (grava no overlay, Noto
// suave) no mesmo tamanho dos textos do diálogo; o ícone acompanha à esquerda.
// -------------------------------------------------------------
static void g_gold_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "c:(Ljavax/microedition/lcdui/Graphics;III)V";
  // Método de instância: args[0] = this (g/k), args[1] = Graphics, ...
  Object* gObj = args[1].o;
  if (!gObj || gObj->kind != K_GRAPHICS) {
    invokeClassOriginal(vm, "g", kKey, args, ret);
    return;
  }
  GraphicsObj* g = static_cast<GraphicsObj*>(gObj);
  const int x = args[2].i;
  const int y = args[3].i;
  const int amount = args[4].i;
  char buf[24];
  std::snprintf(buf, sizeof(buf), "%d", amount);
  const uint8_t* d = reinterpret_cast<const uint8_t*>(buf);
  const size_t len = std::strlen(buf);
  // Na tela do ouro do armazém local (aa) os valores ficavam pequenos (12px).
  // Usa 16px em Noto (overlay) e afasta o ícone da moeda do primeiro dígito.
  const bool big = callerInClass("aa");
  const int px = big ? 16 : 12;
  const int w = big ? CjkFont::measureSmoothWidth(d, len, px)
                    : CjkFont::measureWidth(d, len);
  // Ícone da moeda (as.b:Image), com a borda direita encostada no número.
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* fImg = asCls ? vm.findField(asCls, "b:Ljavax/microedition/lcdui/Image;") : nullptr;
  if (asCls && fImg && fImg->isStatic && fImg->index >= 0 &&
      fImg->index < (int)asCls->statics.size()) {
    Object* o = asCls->statics[fImg->index].o;
    if (o && o->kind == K_IMAGE)
      g->drawImage(static_cast<ImageObj*>(o), big ? x - w - 14 : x - w,
                   big ? y - 3 : y, 24);
  }
  g->setColor(0xFFFFFF);
  if (big)
    CjkFont::drawSmooth(g, x - w, y - 5, d, len, px);
  else
    CjkFont::draw(g, x - w, y, 0, d, len, 0, 0, (int)len);
}

// -------------------------------------------------------------
// Remoção das opções de rede e do sistema de cartas.
//
// O servidor original (211.239.150.70:30000) não existe mais e o sistema de
// cartas só funcionava online. Como não há uso no modo single-player, os
// atalhos são removidos sem alterar o bytecode original:
//  - bg: menu título pula as opções 5..7 (Network Battle, Send a Gift,
//        Go to Game Zone);
//  - ck: o item "CARD" do menu in-game deixa de ser exibido e selecionável;
//  - cl: o menu da Rede fica com 2 itens (ouro e itens), sem a categoria
//        de cartas;
//  - ah: descarta drops de carta (tipo de item 34) no fim do combate.
// -------------------------------------------------------------
namespace {

int netGetByte(Instance* inst, FieldInfo* f) {
  if (!f || f->index < 0 || f->index >= (int)inst->f.size()) return 0;
  return inst->f[f->index].i;
}

void netSetByte(Instance* inst, FieldInfo* f, int v) {
  if (!f || f->index < 0 || f->index >= (int)inst->f.size()) return;
  inst->f[f->index].i = v;
}

int netStaticInt(VM& vm, const char* cls, const char* key) {
  ClassInfo* c = vm.findClass(cls);
  FieldInfo* f = c ? vm.findField(c, key) : nullptr;
  if (!c || !f || f->index < 0 || f->index >= (int)c->statics.size()) return 0;
  return c->statics[f->index].i;
}

Object* ckTextTable(VM& vm) {
  ClassInfo* ckCls = vm.findClass("ck");
  FieldInfo* f = ckCls ? vm.findField(ckCls, "a:Le;") : nullptr;
  if (!ckCls || !f || f->index < 0 || f->index >= (int)ckCls->statics.size()) return nullptr;
  return ckCls->statics[f->index].o;
}

Array* tdfEntry(VM& vm, Object* eObj, int index) {
  if (!eObj || eObj->kind != K_INST) return nullptr;
  Method* m = vm.findMethod(eObj->cls, "a:(I)[B");
  if (!m) return nullptr;
  Value a[2];
  a[0].o = eObj;
  a[1].i = index;
  Value r[2];
  vm.invokeRaw(m, a, r);
  Object* o = r[0].o;
  return (o && o->kind == K_ARRAY) ? static_cast<Array*>(o) : nullptr;
}

}  // namespace

// Menu título: pula as opções de rede (5..7).
static void bg_input_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)Z";
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) { invokeClassOriginal(vm, "bg", kKey, args, ret); return; }
  Instance* self = static_cast<Instance*>(selfObj);
  static FieldInfo* fh = nullptr;
  static bool looked = false;
  if (!looked) { looked = true; fh = vm.findField(self->cls, "h:B"); }
  const int k1 = args[1].i;
  const int k2 = args[2].i;
  const bool fire = (k1 == 8 || k2 == 53);
  int h = netGetByte(self, fh);
  if (fire && h >= 5 && h <= 7) { ret[0].i = 0; return; }  // opção removida
  invokeClassOriginal(vm, "bg", kKey, args, ret);
  h = netGetByte(self, fh);
  if (h >= 5 && h <= 7) {
    const bool forward = (k1 == 5 || k2 == 54);  // RIGHT
    netSetByte(self, fh, forward ? 8 : 4);
  }
  // Confirmar pode abrir uma subjanela ou iniciar o jogo (Canvas muda); em
  // ambos os casos o texto do menu anterior não deve persistir.
  if (fire) CjkFont::clearScreenGlyphs();
}

// Tela do menu inicial (新游戏/继续游戏/...): o texto vai para o overlay
// SDL em resolução nativa, como os menus in-game.
static void bg_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  CjkFont::beginMenuOverlay();
  invokeClassOriginal(vm, "bg", kKey, args, ret);
}

// -------------------------------------------------------------
// Seleção de save (ca): painel nativo no estilo dos demais menus.
//
// O desenho original (ca.b) usa a imagem do estandarte 存档位 e posiciona o
// número em n5+32 com a medida do pixel font: em zh "存档位" ocupa 36px e o
// dígito encosta no ideograma. Além disso, slot/Lv/percentual usam f.a
// (bitmap), que não passa pela fonte suave. Aqui o fundo decorativo original
// é mantido (desenhado sem gravar glifos) e um painel novo redesenha tudo em
// Noto no overlay, com espaçamento e hierarquia melhores.
// -------------------------------------------------------------
namespace {

int caTextW(const std::string& s, int px) {
  if (s.empty()) return 0;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(s.data());
  if (CjkFont::smoothAvailable()) return CjkFont::measureSmoothWidth(d, s.size(), px);
  return CjkFont::measureWidthScaled(d, s.size(), 2);
}

void caText(GraphicsObj* g, const std::string& s, int x, int y, uint32_t color,
            int px, int maxW = 0) {
  if (!g || s.empty()) return;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(s.data());
  int pt = px;
  if (maxW > 0) {
    while (pt > 9 && caTextW(s, pt) > maxW) --pt;
  }
  g->setColor(color);
  if (CjkFont::smoothAvailable()) CjkFont::drawSmooth(g, x, y, d, s.size(), pt);
  else CjkFont::drawScaled(g, x, y, d, s.size(), 2);
}

std::string caArrayText(Object* o) {
  if (!o || o->kind != K_ARRAY) return std::string();
  Array* a = static_cast<Array*>(o);
  if (a->type != 'B' || a->data.empty()) return std::string();
  return std::string(reinterpret_cast<const char*>(a->data.data()), a->data.size());
}

Object* caTable(VM& vm, const char* key) {
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* f = asCls ? vm.findField(asCls, key) : nullptr;
  if (!asCls || !f || f->index < 0 || f->index >= (int)asCls->statics.size()) return nullptr;
  return asCls->statics[f->index].o;
}

std::string caComText(VM& vm, int idx, const char* fallback) {
  Object* table = caTable(vm, "a:Le;");  // /t/com
  Array* t = table ? tdfEntry(vm, table, idx) : nullptr;
  const std::string s = caArrayText(t);
  return s.empty() ? std::string(fallback) : s;
}

int caSlotByte(const Array* a, int i) {
  if (!a || a->len <= i) return 0;
  return (int)reinterpret_cast<const int8_t*>(a->data.data())[i];
}

void caDrawSlotPanel(VM& vm, Instance* self, GraphicsObj* g, int mode) {
  if (!g) return;
  const int sw = g_screenWidth;
  const int sh = g_screenHeight;
  const bool zh = (Platform::getCurrentLanguage() == "zh");

  const int W = std::min(zh ? 300 : 340, sw - 16);
  const int H = 196;
  const int x = (sw - W) / 2;
  const int y = (sh - H) / 2;

  // Moldura no mesmo estilo dos menus nativos.
  g->setClip(0, 0, sw, sh);
  g->setColor(0);
  g->fillRect(x - 3, y - 3, W + 6, H + 6);
  g->setColor(6970180);
  g->fillRect(x, y, W, H);
  g->setColor(0);
  g->fillRect(x, y, W, 26);
  g->fillRect(x, y + H - 8, W, 8);
  g->setColor(10193521);
  g->drawLine(x + 2, y, x + 2, y + H - 1);
  g->drawLine(x + W - 3, y, x + W - 3, y + H - 1);
  g->setColor(4009755);
  g->drawLine(x + 2, y + 26, x + W - 3, y + 26);
  g->drawLine(x + 2, y + H - 8, x + W - 3, y + H - 8);

  // Título. Modo 10 (novo jogo) usa /t/com[17] "选择存档位;开始新游戏。":
  // a primeira parte vira título e a segunda, subtítulo.
  std::string title;
  std::string subtitle;
  if (mode == 10) {
    const std::string full =
        caComText(vm, 17, zh ? "选择存档位;开始新游戏。" : "Select a slot;for the new game.");
    const size_t semi = full.find(';');
    title = (semi == std::string::npos) ? full : full.substr(0, semi);
    subtitle = (semi == std::string::npos) ? std::string() : full.substr(semi + 1);
  } else if (mode == 1) {
    title = caComText(vm, 1, zh ? "继续游戏" : "Continue");
  } else if (mode == 0) {
    title = caComText(vm, 0, zh ? "新游戏" : "New Game");
  } else {
    title = caComText(vm, mode, zh ? "存档位" : "SLOT");
  }
  caText(g, title, x + (W - caTextW(title, 18)) / 2, y + 4, 0xFFFFFF, 18, W - 20);

  if (!subtitle.empty())
    caText(g, subtitle, x + (W - caTextW(subtitle, 12)) / 2, y + 32, 0x9FD0FF, 12, W - 20);

  // Slot selecionado (h:B do g) e dados da u (Object[3] de byte[5]).
  const int h = netGetByte(self, vm.findField(self->cls, "h:B"));
  ClassInfo* uCls = vm.findClass("u");
  FieldInfo* fSlots = uCls ? vm.findField(uCls, "a:[Ljava/lang/Object;") : nullptr;
  Array* slots = nullptr;
  if (uCls && fSlots && fSlots->isStatic && fSlots->index >= 0 &&
      fSlots->index < (int)uCls->statics.size()) {
    Object* o = uCls->statics[fSlots->index].o;
    if (o && o->kind == K_ARRAY) slots = static_cast<Array*>(o);
  }
  Array* slotData = nullptr;
  if (slots && h >= 0 && h < slots->len) {
    Object* o = slots->refs()[h];
    if (o && o->kind == K_ARRAY) {
      Array* a = static_cast<Array*>(o);
      if (a->type == 'B' && a->len >= 5) slotData = a;
    }
  }

  // Estandarte 存档位 N: rótulo e número com folga fixa (o original colava
  // o dígito no ideograma porque o offset era calculado no pixel font).
  const std::string label = caComText(vm, 18, zh ? "存档位" : "SLOT");
  const std::string num = std::to_string(h + 1);
  const int lw = caTextW(label, 18);
  const int nw = caTextW(num, 18);
  const int gap = std::max(6, 18 / 3);
  const int total = lw + gap + nw;
  const int badgeY = subtitle.empty() ? (y + 44) : (y + 48);
  const int bx = x + (W - total) / 2 - 14;
  const int bw = total + 28;
  const int bh = 26;
  g->setColor(0);
  g->fillRect(bx, badgeY, bw, bh);
  g->setColor(0xB89B4A);
  g->drawRect(bx, badgeY, bw, bh);
  g->setColor(0x4A6480);
  g->drawRect(bx + 1, badgeY + 1, bw - 2, bh - 2);
  caText(g, label, x + (W - total) / 2, badgeY + 4, 0xFFFFFF, 18);
  caText(g, num, x + (W - total) / 2 + lw + gap, badgeY + 4, 0xFFD76A, 18);

  // Cartão do slot.
  const int cardX = x + 10;
  const int cardW = W - 20;
  const int cardY = badgeY + bh + 12;
  const int cardH = 78;
  g->setColor(0);
  g->fillRect(cardX, cardY, cardW, cardH);
  g->setColor(0x4A6480);
  g->drawRect(cardX, cardY, cardW, cardH);
  const int cx = x + W / 2;
  if (!slotData) {
    const std::string empty = caComText(vm, 19, zh ? "空槽位" : "Empty Slot");
    caText(g, empty, cx - caTextW(empty, 18) / 2, cardY + 28, 0x8A8A8A, 18, cardW - 16);
  } else {
    int diff = caSlotByte(slotData, 4);
    if (diff < 0) diff = 0;
    if (diff > 2) diff = 2;
    // Cores de ax.var_int_arr_b.
    static const uint32_t kDiffColor[3] = {0xFFFF00, 0xFF3A00, 0xFF0000};
    const std::string dname = caComText(vm, 10 + diff, zh ? "普通" : "NORMAL");
    caText(g, dname, cx - caTextW(dname, 13) / 2, cardY + 7, kDiffColor[diff], 13, cardW - 16);

    const int heroIdx = caSlotByte(slotData, 1);
    Object* heroTable = caTable(vm, "f:Le;");  // /t/hero
    Array* ht = (heroTable && heroIdx >= 0) ? tdfEntry(vm, heroTable, heroIdx + 1) : nullptr;
    std::string hero = caArrayText(ht);
    if (hero.empty()) hero = zh ? "冒险者" : "Adventurer";
    caText(g, hero, cx - caTextW(hero, 20) / 2, cardY + 24, 0xFFFFFF, 20, cardW - 16);

    int level = caSlotByte(slotData, 2);
    if (level < 0) level = 0;
    int comp = caSlotByte(slotData, 3);
    if (comp < 0) comp = 0;
    if (comp > 100) comp = 100;
    const std::string lv = "Lv " + std::to_string(level);
    const std::string done = caComText(vm, 31, zh ? "完成度" : "Completion") + " " +
                             std::to_string(comp) + "%";
    int size2 = 14;
    int lw2 = caTextW(lv, size2);
    int nw2 = caTextW(done, size2);
    const int gap2 = 18;
    while (size2 > 10 && lw2 + gap2 + nw2 > cardW - 16) {
      --size2;
      lw2 = caTextW(lv, size2);
      nw2 = caTextW(done, size2);
    }
    const int startX = cx - (lw2 + gap2 + nw2) / 2;
    caText(g, lv, startX, cardY + 54, 0xE0E0E0, size2);
    caText(g, done, startX + lw2 + gap2, cardY + 54, 0xB0C8E0, size2);
  }

  const std::string hint = zh ? "左/右 选择存档位    确定    返回"
                              : "Left/Right: slot    Confirm    Back";
  caText(g, hint, x + (W - caTextW(hint, 12)) / 2, y + H - 20, 0x9FA8B8, 12, W - 24);
  g->setClip(0, 0, sw, sh);
}

}  // namespace

// Diálogo de seleção de save (存档位): ao abrir sobre o menu inicial, inicia
// um novo grupo e descarta o logo/texto de versão do bg (fundo preto nos dois
// casos, então a assinatura de pixels não detectaria a troca).
static void ca_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  Object* selfObj = args[0].o;
  GraphicsObj* g = g_screenGraphics;
  if (!selfObj || selfObj->kind != K_INST || !g) {
    CjkFont::beginMenuOverlay();
    invokeClassOriginal(vm, "ca", kKey, args, ret);
    return;
  }
  Instance* self = static_cast<Instance*>(selfObj);
  static FieldInfo* fMode = nullptr;
  static bool looked = false;
  if (!looked) {
    looked = true;
    fMode = vm.findField(self->cls, "a:B");
  }
  const int mode = netGetByte(self, fMode);
  if (mode == 11) {
    // Tela de estilo de combate: mantém o desenho original (o texto entra no
    // overlay pelos hooks de bk/f.a).
    CjkFont::beginMenuOverlay();
    invokeClassOriginal(vm, "ca", kKey, args, ret);
    return;
  }
  // Fundo decorativo original (bordas góticas) sem gravar o texto antigo no
  // overlay: o painel novo cobre a área dos textos do layout pequeno.
  CjkFont::suspendGlyphRecording();
  invokeClassOriginal(vm, "ca", kKey, args, ret);
  CjkFont::beginMenuOverlay();
  caDrawSlotPanel(vm, self, g, mode);
  // O ca também é redesenhado como fundo quando um filho cobre a tela (o
  // g.void_c pinta o pai antes do filho). Se o filho é a sessão do armazém
  // (cl), os textos do painel não devem ficar no overlay: senão 本地仓库/
  // 存档位/角色 continuam desenhados por cima da tela do armazém. Um novo
  // grupo descarta os glifos do painel; o cl grava os seus em seguida.
  FieldInfo* fChild = vm.findField(self->cls, "b:Lg;");
  Object* child = (fChild && fChild->index >= 0 && fChild->index < (int)self->f.size())
                      ? self->f[fChild->index].o
                      : nullptr;
  if (child && child->kind == K_INST && child->cls->name == "cl") {
    CjkFont::beginMenuOverlay();
  }
}

// Qualquer entrada no diálogo de save pode fechá-lo e trocar de tela; o texto
// anterior é descartado de forma determinística (o ca se redesenha se ficar).
static void ca_input_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)Z";
  invokeClassOriginal(vm, "ca", kKey, args, ret);
  CjkFont::clearScreenGlyphs();
}

// Tela de abertura (PRESS ANY KEY, versão): também usa o overlay.
static void cd_paint_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "paint:(Ljavax/microedition/lcdui/Graphics;)V";
  CjkFont::beginMenuOverlay();
  invokeClassOriginal(vm, "cd", kKey, args, ret);
}

// Menu in-game: oculta "CARD" (índice 6) e redireciona a navegação.
static bool s_setGuideOpen = false;
static int s_setGuideSel = 0;
static void drawSetGuide(VM& vm, GraphicsObj* g);

static void ck_forceRedraw(VM& vm, Instance* self) {
  FieldInfo* fe = vm.findField(self->cls, "e:Z");
  if (fe && fe->index >= 0 && fe->index < (int)self->f.size()) self->f[fe->index].i = 1;
}

// Marca o canvas (bd) para redesenhar o mapa. Sem isso, ao fechar o guia de
// conjuntos só o painel do menu é repintado: o guia ocupava uma área maior e
// os restos continuavam visíveis no framebuffer.
static void ck_forceMapRedraw(VM& vm) {
  ClassInfo* bdCls = vm.findClass("bd");
  if (!bdCls) return;
  FieldInfo* fSelf = vm.findField(bdCls, "a:Lbd;");
  if (fSelf && fSelf->index >= 0 && fSelf->index < (int)bdCls->statics.size()) {
    Object* obj = bdCls->statics[fSelf->index].o;
    if (obj && obj->kind == K_INST) {
      Instance* bd = static_cast<Instance*>(obj);
      FieldInfo* fg = vm.findField(bdCls, "g:Z");  // private boolean g
      if (fg && !fg->isStatic && fg->index >= 0 && fg->index < (int)bd->f.size())
        bd->f[fg->index].i = 1;
    }
  }
  FieldInfo* fva = vm.findField(bdCls, "a:Z");  // bd.var_boolean_a
  if (fva && fva->isStatic && fva->index >= 0 && fva->index < (int)bdCls->statics.size())
    bdCls->statics[fva->index].i = 1;
}

static void ck_input_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)Z";
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) { invokeClassOriginal(vm, "ck", kKey, args, ret); return; }
  Instance* self = static_cast<Instance*>(selfObj);
  static FieldInfo* fh = nullptr;
  static bool looked = false;
  if (!looked) { looked = true; fh = vm.findField(self->cls, "h:B"); }
  const int k1 = args[1].i;
  const int k2 = args[2].i;

  // Guia de conjuntos aberto: navega entre os 5 conjuntos e fecha com a tecla
  // de voltar (bd converte -7 para 8; aceita -7 também por segurança).
  // Bloqueia a navegação do menu por trás.
  if (s_setGuideOpen) {
    // No retrato as abas ficam em uma linha horizontal no topo (ver
    // drawSetGuide): a seleção segue 左/右, como os botões na tela. No
    // paisagem a lista é vertical à esquerda e continua 上/下.
    const int sw = netStaticInt(vm, "bw", "g:I");
    const bool portrait = (sw > 0 && sw < 420);
    const bool prev = portrait ? (k1 == 2 || k2 == 52)   // LEFT
                               : (k1 == 1 || k2 == 50);  // UP
    const bool next = portrait ? (k1 == 5 || k2 == 54)   // RIGHT
                               : (k1 == 6 || k2 == 56);  // DOWN
    // Aceita também 上/下 no retrato como atalho (teclado/controle físico).
    const bool prevAlt = portrait && (k1 == 1 || k2 == 50);
    const bool nextAlt = portrait && (k1 == 6 || k2 == 56);
    if (k2 == 8 || k2 == -7 || k1 == -7) {
      s_setGuideOpen = false;
      ck_forceMapRedraw(vm);
    } else if (prev || prevAlt) {
      s_setGuideSel = (s_setGuideSel + 4) % 5;
    } else if (next || nextAlt) {
      s_setGuideSel = (s_setGuideSel + 1) % 5;
    }
    ck_forceRedraw(vm, self);
    ret[0].i = 1;
    return;
  }

  const bool fire = (k1 == 8 || k2 == 53);
  // O slot 6 (antigo CARD) agora abre o guia de conjuntos.
  if (fire && netGetByte(self, fh) == 6) {
    s_setGuideOpen = true;
    s_setGuideSel = 0;
    ck_forceRedraw(vm, self);
    ret[0].i = 1;
    return;
  }
  invokeClassOriginal(vm, "ck", kKey, args, ret);
}

// Escala de UI dos submenus do menu in-game: a janela original 190x117 é
// ampliada até 2x (texto 12px -> 24px), limitada pela tela. Em retrato
// (240x320) essa escala fica em ~1.136 (janela 216x133, texto ~14px).
static float computeUiScale(int sw, int sh) {
  float s = 2.0f;
  s = std::min(s, (float)(sw - 24) / 190.0f);
  s = std::min(s, (float)(sh - 24) / 117.0f);
  if (s < 1.0f) s = 1.0f;
  return s;
}

// Menu in-game: janela ampliada (texto 2x) com os 7 itens (sem CARD).
// A janela original de 120x117 ainda é executada e fica totalmente coberta
// pelo painel novo, centralizado na tela.
static void ck_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  // A janela original do ck (120x117) é totalmente coberta pelo painel novo.
  // Desenha sem gravar no overlay para não duplicar os rótulos; depois inicia
  // o grupo do menu e desenha o texto novo.
  CjkFont::suspendGlyphRecording();
  invokeClassOriginal(vm, "ck", kKey, args, ret);
  CjkFont::beginMenuOverlay();
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* self = static_cast<Instance*>(selfObj);
  static FieldInfo* fh = nullptr;
  static bool looked = false;
  if (!looked) {
    looked = true;
    fh = vm.findField(self->cls, "h:B");
  }
  Object* textTable = ckTextTable(vm);
  GraphicsObj* g = g_screenGraphics;
  if (!textTable || !g) return;

  const int h = netGetByte(self, fh);
  const int sw = netStaticInt(vm, "bw", "g:I");
  const int sh = netStaticInt(vm, "bw", "h:I");

  if (s_setGuideOpen) {
    drawSetGuide(vm, g);
    return;
  }

  static const int kItems[8] = {0, 1, 2, 3, 4, 5, 6, 7};  // 6 = 套装 (era CARD)

  // Texto vetorial suave (Noto Sans SC) em 24px; se o asset não existir,
  // cai no pixel font ampliado. Em retrato, usa a MESMA escala dos submenus
  // (computeUiScale) para o menu e o diálogo do sistema ficarem coerentes:
  // ambos com a mesma altura de 133px e o submenu (190*s de largura) cobre o
  // menu (120*s) por completo ao abrir. Com ~14px, o Noto anti-aliased fica
  // borrado ao ampliar o framebuffer no Android; nesse caso usa o pixel font
  // de 12px, que permanece nítido depois do upscale.
  const bool smoothReady = CjkFont::smoothAvailable();
  const bool narrowUi = sw < 420;
  const float uiS = computeUiScale(sw, sh);
  const int kFontSize = narrowUi ? std::max(12, (int)std::lround(12.0f * uiS)) : 24;
  // No overlay (retrato) usamos Noto no tamanho do layout: o glifo é apenas
  // registrado e o SDL o redesenha em resolução nativa.
  const bool useSmoothText =
      smoothReady && (CjkFont::screenGlyphRecording() || !narrowUi || kFontSize >= 18);
  const int textFontSize = useSmoothText ? kFontSize : 12;
  const int textScale = useSmoothText ? 1 : (narrowUi ? 1 : 2);
  const int textH = useSmoothText ? kFontSize : 12 * textScale;
  auto textWidth = [&](const Array* text) -> int {
    if (!text) return 0;
    if (useSmoothText)
      return CjkFont::measureSmoothWidth(text->data.data(), text->data.size(), textFontSize);
    if (textScale == 1)
      return CjkFont::measureWidth(text->data.data(), text->data.size());
    return CjkFont::measureWidthScaled(text->data.data(), text->data.size(), textScale);
  };

  // Largura do painel a partir do maior rótulo.
  int maxW = 0;
  for (int i = 0; i < 8; ++i) {
    Array* text = tdfEntry(vm, textTable, 5 + kItems[i]);
    if (!text) continue;
    const int w = textWidth(text);
    if (w > maxW) maxW = w;
  }
  int rowH, panelW, panelH, topBand, bottomBand;
  if (narrowUi) {
    panelH = (int)std::lround(117.0f * uiS);
    topBand = bottomBand = 2;
    rowH = std::max(12, (panelH - topBand - bottomBand) / 8);
    const int minW = (int)std::lround(120.0f * uiS);
    panelW = std::max(minW, maxW + (int)std::lround(16.0f * uiS));
    panelW = std::min(panelW, sw - 8);
  } else {
    rowH = 26;
    panelW = std::max(170, std::min(300, maxW + 48));
    topBand = 8;
    bottomBand = 8;
    panelH = 8 * rowH + topBand + bottomBand + 4;  // 228
  }
  const int x0 = (sw - panelW) >> 1;
  const int y0 = (sh - panelH) >> 1;

  g->setClip(0, 0, sw, sh);

  // Moldura preta + corpo no mesmo tom da janela original.
  g->setColor(0x000000);
  g->fillRect(x0 - 3, y0 - 3, panelW + 6, panelH + 6);
  g->setColor(6970180);
  g->fillRect(x0, y0, panelW, panelH);
  g->setColor(0x000000);
  g->fillRect(x0, y0, panelW, topBand);
  g->fillRect(x0, y0 + panelH - bottomBand, panelW, bottomBand);
  g->setColor(10193521);
  g->drawLine(x0 + 2, y0, x0 + 2, y0 + panelH - 1);
  g->drawLine(x0 + panelW - 3, y0, x0 + panelW - 3, y0 + panelH - 1);
  g->setColor(4009755);
  g->drawLine(x0 + 2, y0 + topBand, x0 + panelW - 3, y0 + topBand);
  g->drawLine(x0 + 2, y0 + panelH - bottomBand, x0 + panelW - 3, y0 + panelH - bottomBand);

  int y = y0 + topBand + 2;
  for (int i = 0; i < 8; ++i) {
    const int orig = kItems[i];
    const bool sel = (orig == h);
    g->setColor(0x000000);
    g->fillRect(x0 + 8, y, panelW - 16, rowH - 2);
    Array* text = tdfEntry(vm, textTable, (sel ? 13 : 5) + orig);
    if (text && !text->data.empty()) {
      const int tw = textWidth(text);
      g->setColor(sel ? 0xFFFFFF : 0xB0B0B0);
      const int tx = x0 + (panelW - tw) / 2;
      const int ty = y + (rowH - textH) / 2;
      if (useSmoothText)
        CjkFont::drawSmooth(g, tx, ty, text->data.data(), text->data.size(), textFontSize);
      else
        CjkFont::drawScaled(g, tx, ty, text->data.data(), text->data.size(), textScale);
    }
    y += rowH;
  }

  g->setClip(0, 0, sw, sh);
}

// -------------------------------------------------------------
// Submenus do menu in-game (技能/精灵/任务/系统) no mesmo estilo do menu
// principal: a janela original de 190x117 é desenhada através de uma
// transformação de escala (GraphicsObj::uiScale), ficando ampliada e
// centralizada; o texto em zh é rasterizado com a fonte suave no tamanho
// ampliado (24px com escala 2.0), como no menu principal.
// -------------------------------------------------------------
static bool computeSubmenuUi(VM& vm, int n2, int n3, float& s,
                             int& ox, int& oy, int& offx, int& offy) {
  const int sw = netStaticInt(vm, "bw", "g:I");
  const int sh = netStaticInt(vm, "bw", "h:I");
  if (sw <= 0 || sh <= 0) return false;
  // Escala 2x (= fonte suave de 24px, igual ao menu principal), reduzida
  // apenas em telas estreitas para a janela continuar cabendo.
  s = computeUiScale(sw, sh);
  ox = n2 - 35;
  oy = n3;
  offx = (sw - (int)(190.0f * s + 0.5f)) / 2;
  offy = (sh - (int)(117.0f * s + 0.5f)) / 2;
  return true;
}

static void applyUiTransform(GraphicsObj* g, float s, int ox, int oy, int offx, int offy) {
  g->uiScale = s;
  g->uiOriginX = ox;
  g->uiOriginY = oy;
  g->uiOffsetX = offx;
  g->uiOffsetY = offy;
}

static void clearUiTransform(GraphicsObj* g) {
  g->uiScale = 1.0f;
  g->uiOriginX = 0;
  g->uiOriginY = 0;
  g->uiOffsetX = 0;
  g->uiOffsetY = 0;
}

// Desenha a janela de um submenu (key "a:(II)V") ou seu cursor (key
// "b:(II)V") com a mesma transformação. O cursor do bytecode é chamado pelo
// g.void_c() FORA do desenho principal, então também precisa ser mapeado,
// senão a caixa de seleção aparece nas coordenadas do layout pequeno.
static void submenu_scaled_call(VM& vm, Value* args, Value* ret, const char* cls,
                                const char* key) {
  if (std::getenv("HL_NO_UI_SCALE")) {
    invokeClassOriginal(vm, cls, key, args, ret);
    return;
  }
  GraphicsObj* g = g_screenGraphics;
  Object* selfObj = args[0].o;
  if (!selfObj || !g) {
    invokeClassOriginal(vm, cls, key, args, ret);
    return;
  }
  float s;
  int ox, oy, offx, offy;
  if (!computeSubmenuUi(vm, args[1].i, args[2].i, s, ox, oy, offx, offy)) {
    invokeClassOriginal(vm, cls, key, args, ret);
    return;
  }
  // O desenho inicia um novo grupo de overlay; o cursor não, senão apagaria
  // o texto do menu que está sendo complementado.
  if (std::strcmp(key, "a:(II)V") == 0) CjkFont::beginMenuOverlay();
  applyUiTransform(g, s, ox, oy, offx, offy);
  invokeClassOriginal(vm, cls, key, args, ret);
  clearUiTransform(g);
}

static void submenu_scaled_draw(VM& vm, Value* args, Value* ret, const char* cls) {
  submenu_scaled_call(vm, args, ret, cls, "a:(II)V");
}

static void submenu_scaled_cursor(VM& vm, Value* args, Value* ret, const char* cls) {
  submenu_scaled_call(vm, args, ret, cls, "b:(II)V");
}

static void m_draw_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_draw(vm, args, ret, "m");
}

static void m_cursor_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_cursor(vm, args, ret, "m");
}

static void bm_draw_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_draw(vm, args, ret, "bm");
}

static void bm_cursor_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_cursor(vm, args, ret, "bm");
}

static void y_draw_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_draw(vm, args, ret, "y");
}

static void y_cursor_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_cursor(vm, args, ret, "y");
}

static void ad_draw_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_draw(vm, args, ret, "ad");
}

static void av_draw_native(VM& vm, Value* args, Value* ret) {
  submenu_scaled_draw(vm, args, ret, "av");
}

// -------------------------------------------------------------
// 装备 (co): janela ampliada + painel do conjunto à direita.
//
// O jogo só considera o conjunto ativo quando capacete (slot 1), arma
// (slot 3) e armadura (slot 4) têm o mesmo p.c != 0 (b.n()); nesse caso o
// bytecode soma +2 aos cinco atributos. O painel mostra o nome do conjunto
// e os bônus reais concedidos.
// -------------------------------------------------------------
static void coDrawText(GraphicsObj* g, const char* s, int x, int y, uint32_t color,
                       int maxSize, int maxW) {
  if (!s || !*s) return;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(s);
  const size_t len = std::strlen(s);
  if (CjkFont::smoothAvailable()) {
    int pt = maxSize;
    while (pt > 10 && CjkFont::measureSmoothWidth(d, len, pt) > maxW) --pt;
    g->setColor(color);
    CjkFont::drawSmooth(g, x, y, d, len, pt);
  } else {
    g->setColor(color);
    if (CjkFont::measureWidthScaled(d, len, 2) <= maxW)
      CjkFont::drawScaled(g, x, y, d, len, 2);
    else
      CjkFont::drawScaled(g, x, y, d, len, 1);
  }
}

static const char* coSetNameZh(int c) {
  switch (c) {
    case 1: return "风之套装";
    case 2: return "恐怖套装";
    case 3: return "红狮子套装";
    case 4: return "贝尔迪奇套装";
    case 5: return "幻影套装";
    default: return "套装";
  }
}

static const char* coSetNameEn(int c) {
  switch (c) {
    case 1: return "Wind Set";
    case 2: return "Terror Set";
    case 3: return "Red Lion Set";
    case 4: return "Beldich Set";
    case 5: return "Phantom Set";
    default: return "Set";
  }
}

static void coDrawSetPanel(VM& vm, GraphicsObj* g, int x, int y, int w, int h) {
  if (!g || w < 120 || h < 110) return;
  const bool zh = (Platform::getCurrentLanguage() == "zh");

  ClassInfo* uCls = vm.findClass("u");
  FieldInfo* fUPlayer = uCls ? vm.findField(uCls, "a:Lb;") : nullptr;
  Object* player = (fUPlayer && fUPlayer->isStatic && fUPlayer->index >= 0)
                       ? uCls->statics[fUPlayer->index].o
                       : nullptr;
  Array* equip = nullptr;
  if (player && player->kind == K_INST) {
    Instance* pi = static_cast<Instance*>(player);
    FieldInfo* fEq = vm.findField(pi->cls, "a:[Lp;");
    if (fEq && fEq->index >= 0 && fEq->index < (int)pi->f.size()) {
      Object* o = pi->f[fEq->index].o;
      if (o && o->kind == K_ARRAY) equip = static_cast<Array*>(o);
    }
  }
  auto itemC = [&](int slot) -> int {
    if (!equip || slot < 0 || slot >= equip->len) return -1;
    Object* o = equip->refs()[slot];
    if (!o || o->kind != K_INST) return -1;
    Instance* it = static_cast<Instance*>(o);
    FieldInfo* f = vm.findField(it->cls, "c:B");
    if (!f || f->index < 0 || f->index >= (int)it->f.size()) return -1;
    return it->f[f->index].i;
  };

  int cHelm = itemC(1);
  const int cWeap = itemC(3);
  const int cArm = itemC(4);
  bool active = (cHelm > 0 && cHelm == cWeap && cHelm == cArm);
  // Dev: HL_DEBUG_SET força o painel de conjunto ativo para validar o layout.
  if (std::getenv("HL_DEBUG_SET") && !active) {
    active = true;
    if (cHelm <= 0) cHelm = 1;
  }

  // Moldura no mesmo estilo do menu principal.
  g->setClip(0, 0, g_screenWidth, g_screenHeight);
  g->setColor(0);
  g->fillRect(x - 2, y - 2, w + 4, h + 4);
  g->setColor(6970180);
  g->fillRect(x, y, w, h);
  g->setColor(0);
  g->fillRect(x, y, w, 24);
  g->setColor(10193521);
  g->drawLine(x + 2, y, x + 2, y + h - 1);
  g->drawLine(x + w - 3, y, x + w - 3, y + h - 1);
  g->setColor(4009755);
  g->drawLine(x + 2, y + 24, x + w - 3, y + 24);
  g->drawLine(x + 2, y + h - 6, x + w - 3, y + h - 6);

  const char* title = zh ? "套装" : "SET";
  {
    const uint8_t* d = reinterpret_cast<const uint8_t*>(title);
    const int tw = CjkFont::smoothAvailable() ? CjkFont::measureSmoothWidth(d, std::strlen(title), 18)
                                              : CjkFont::measureWidthScaled(d, std::strlen(title), 2);
    coDrawText(g, title, x + (w - tw) / 2, y + 2, 0xFFFFFF, 18, w - 12);
  }

  const int tx = x + 10;
  const int maxW = w - 20;
  int ty = y + 32;
  if (active) {
    coDrawText(g, zh ? coSetNameZh(cHelm) : coSetNameEn(cHelm), tx, ty, 0xFFD76A, 20, maxW);
    ty += 26;
    coDrawText(g, zh ? "已集齐 3/3" : "Complete 3/3", tx, ty, 0xFFFFFF, 16, maxW);
    ty += 26;
    coDrawText(g, zh ? "套装效果" : "Set bonus", tx, ty, 0x9FD0FF, 16, maxW);
    ty += 22;
    static const char* kZh[5] = {"力量 +2", "敏捷 +2", "体力 +2", "意志 +2", "智力 +2"};
    static const char* kEn[5] = {"STR +2", "AGI +2", "VIT +2", "WIL +2", "INT +2"};
    for (int i = 0; i < 5; ++i) {
      coDrawText(g, zh ? kZh[i] : kEn[i], tx + 6, ty, 0xFFFFFF, 16, maxW - 6);
      ty += 20;
    }
  } else {
    coDrawText(g, zh ? "未激活套装" : "No active set", tx, ty, 0xB0B0B0, 18, maxW);
    ty += 26;
    coDrawText(g, zh ? "需要同套装备：" : "Need matching:", tx, ty, 0xB0B0B0, 14, maxW);
    ty += 20;
    coDrawText(g, zh ? "头盔 / 武器 / 装甲" : "Helm / Weapon / Armor", tx, ty, 0xFFFFFF, 14, maxW);
    ty += 22;
    coDrawText(g, zh ? "集齐后全属性 +2" : "Complete: all stats +2", tx, ty, 0xFFD76A, 14, maxW);
  }
  g->setClip(0, 0, g_screenWidth, g_screenHeight);
}

static bool coComputeUi(VM& vm, float& s, int& offx, int& offy, int& wpx, int& hpx,
                        bool& sidePanel) {
  const int sw = netStaticInt(vm, "bw", "g:I");
  const int sh = netStaticInt(vm, "bw", "h:I");
  if (sw <= 0 || sh <= 0) return false;
  s = 2.0f;
  s = std::min(s, (float)(sw - 24) / 190.0f);
  s = std::min(s, (float)(sh - 24) / 117.0f);
  if (s < 1.0f) s = 1.0f;
  wpx = (int)(190.0f * s + 0.5f);
  hpx = (int)(117.0f * s + 0.5f);
  sidePanel = (sw - wpx >= 180);
  offx = sidePanel ? 16 : (sw - wpx) / 2;
  offy = (sh - hpx) / 2;
  return true;
}

// ---- Equipamento: rótulos em chinês ----
// O menu 装备 original desenha "ATK/DEF/HP" com bitmaps e usa "ATK/DEF" no
// rodapé do item selecionado. Substituímos por 攻击/防御/生命 com a fonte
// suave, mantendo os valores do jogador/itens.
static int coMapX(int nx, int n2, float s, int offx) {
  return offx + (int)std::lround((double)(nx - (n2 - 35)) * (double)s);
}
static int coMapY(int ny, int n3, float s, int offy) {
  return offy + (int)std::lround((double)(ny - n3) * (double)s);
}
static int coTextW(const std::string& t, int px) {
  if (t.empty()) return 0;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(t.data());
  if (CjkFont::smoothAvailable()) return CjkFont::measureSmoothWidth(d, t.size(), px);
  return CjkFont::measureWidthScaled(d, t.size(), 2);
}
static void coTextAt(GraphicsObj* g, const std::string& t, int x, int y,
                     uint32_t color, int px) {
  if (t.empty()) return;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(t.data());
  g->setColor(color);
  if (CjkFont::smoothAvailable()) CjkFont::drawSmooth(g, x, y, d, t.size(), px);
  else CjkFont::drawScaled(g, x, y, d, t.size(), 2);
}

// Linha de atributos do personagem (原 ATK/DEF/HP).
static void coDrawStatRow(VM& vm, GraphicsObj* g, Object* selfObj, int n2, int n3,
                          float s, int offx, int offy) {
  static bool looked = false;
  static ClassInfo* coCls = nullptr;
  static FieldInfo* fPlayer = nullptr;
  static FieldInfo* fAtk = nullptr;
  static FieldInfo* fDef = nullptr;
  static FieldInfo* fHp = nullptr;
  if (!looked) {
    looked = true;
    coCls = vm.findClass("co");
    if (coCls) fPlayer = vm.findField(coCls, "a:Lb;");
    ClassInfo* bCls = vm.findClass("b");
    if (bCls) {
      fAtk = vm.findField(bCls, "g:I");
      fDef = vm.findField(bCls, "i:I");
      fHp = vm.findField(bCls, "a:I");
    }
  }
  if (!fPlayer || !fAtk || !fDef || !fHp) return;
  Object* po = bpFieldObj(static_cast<Instance*>(selfObj), fPlayer);
  if (!po || po->kind != K_INST) return;
  Instance* p = static_cast<Instance*>(po);
  const std::string atk = std::to_string(bpFieldInt(p, fAtk));
  const std::string def = std::to_string(bpFieldInt(p, fDef));
  const std::string hp = std::to_string(bpFieldInt(p, fHp));

  // cobre a linha original (ATK xx DEF yy HP zz)
  const int cx0 = coMapX(n2 + 4, n2, s, offx);
  const int cy0 = coMapY(n3 + 80, n3, s, offy);
  const int cx1 = coMapX(n2 + 124, n2, s, offx);
  const int cy1 = coMapY(n3 + 93, n3, s, offy);
  g->setColor(6970180);
  g->fillRect(cx0, cy0, cx1 - cx0, cy1 - cy0);

  const bool zhCo = (Platform::getCurrentLanguage() == "zh");
  const std::string l1 = zhCo ? "攻击" : "ATK";
  const std::string l2 = zhCo ? "防御" : "DEF";
  const std::string l3 = zhCo ? "生命" : "HP";
  int fontPx = (int)std::lround(12.0f * s);
  int gap = std::max(8, fontPx / 2);
  const int x0 = coMapX(n2 + 6, n2, s, offx);
  const int avail = coMapX(n2 + 154, n2, s, offx) - x0;
  auto totalW = [&](int px, int gp) {
    return coTextW(l1, px) + 4 + coTextW(atk, px) + gp +
           coTextW(l2, px) + 4 + coTextW(def, px) + gp +
           coTextW(l3, px) + 4 + coTextW(hp, px);
  };
  while (fontPx > 10 && totalW(fontPx, gap) > avail) {
    --fontPx;
    gap = std::max(6, fontPx / 2);
  }
  int x = x0;
  const int y = coMapY(n3 + 80, n3, s, offy);
  coTextAt(g, l1, x, y, 0xFFD76A, fontPx);
  x += coTextW(l1, fontPx) + 4;
  coTextAt(g, atk, x, y, 0xFFFFFF, fontPx);
  x += coTextW(atk, fontPx) + gap;
  coTextAt(g, l2, x, y, 0xFFD76A, fontPx);
  x += coTextW(l2, fontPx) + 4;
  coTextAt(g, def, x, y, 0xFFFFFF, fontPx);
  x += coTextW(def, fontPx) + gap;
  coTextAt(g, l3, x, y, 0xFFD76A, fontPx);
  x += coTextW(l3, fontPx) + 4;
  coTextAt(g, hp, x, y, 0xFFFFFF, fontPx);
}

// Rodapé do item selecionado: troca "ATK xxx"/"DEF xxx" por 攻击/防御.
static void coDrawItemFooter(VM& vm, GraphicsObj* g, Object* selfObj, int n2, int n3,
                             float s, int offx, int offy) {
  static bool looked = false;
  static ClassInfo* coCls = nullptr;
  static FieldInfo* fh = nullptr;
  static Method* cpA = nullptr;
  static ClassInfo* cfCls = nullptr;
  static ClassInfo* amCls = nullptr;
  static Method* cfAtk = nullptr;
  static Method* amDef = nullptr;
  if (!looked) {
    looked = true;
    coCls = vm.findClass("co");
    if (coCls) {
      fh = vm.findField(coCls, "h:B");
      cpA = vm.findMethod(coCls, "a:(B)Lcp;");
    }
    cfCls = vm.findClass("cf");
    amCls = vm.findClass("am");
    if (cfCls) cfAtk = vm.findMethod(cfCls, "b:()S");
    if (amCls) amDef = vm.findMethod(amCls, "a:()I");
  }
  if (!coCls || !fh || !cpA) return;
  const int h = bpFieldInt(static_cast<Instance*>(selfObj), fh);
  Value ca[2];
  ca[0].o = selfObj;
  ca[1].i = h;
  Value cr[2];
  vm.invoke(cpA, ca, cr);
  Object* item = cr[0].o;
  if (!item || item->kind != K_INST) return;
  int value = 0;
  bool weapon = false;
  if (cfCls && vm.isInstance(item, cfCls) && cfAtk) {
    Value a[1]; a[0].o = item; Value r[2];
    vm.invoke(cfAtk, a, r);
    value = r[0].i;
    weapon = true;
  } else if (amCls && vm.isInstance(item, amCls) && amDef) {
    Value a[1]; a[0].o = item; Value r[2];
    vm.invoke(amDef, a, r);
    value = r[0].i;
  } else {
    return;
  }
  const std::string orig = std::string(weapon ? "ATK" : "DEF") + std::to_string(value);
  const int ow = CjkFont::measureWidth(
      reinterpret_cast<const uint8_t*>(orig.data()), orig.size());
  const int right = n2 + 128;       // g.a centraliza o texto em n2+128
  const int topY = n3 + 106;        // g.a recebe n3+95; texto em +11
  // O texto original é CENTRADO em `right` (bk alinhamento 1). A cobertura
  // antiga [right-ow-3, right+3] deixava a metade direita visível — e, no
  // overlay, os glifos gravados pelo bytecode continuavam sendo desenhados
  // por cima do painel ("ATK" duplicado/deslocado). Cobre os dois lados e
  // apaga os glifos do overlay no mesmo retângulo.
  const int half = ow / 2;
  const int cx0 = coMapX(right - half - 4, n2, s, offx);
  const int cy0 = coMapY(topY - 4, n3, s, offy);
  const int cx1 = coMapX(right + half + 4, n2, s, offx);
  const int cy1 = coMapY(std::min(topY + 15, n3 + 117), n3, s, offy);
  g->setColor(0);
  g->fillRect(cx0, cy0, cx1 - cx0, cy1 - cy0);
  const bool zhFooter = (Platform::getCurrentLanguage() == "zh");
  const std::string cn = std::string(weapon ? (zhFooter ? "攻击" : "ATK")
                                            : (zhFooter ? "防御" : "DEF")) +
                         " " + std::to_string(value);
  int fontPx = (int)std::lround(12.0f * s);
  int cw = coTextW(cn, fontPx);
  int maxW = coMapX(right, n2, s, offx) - coMapX(n2 - 45, n2, s, offx);
  while (fontPx > 10 && cw > maxW) { --fontPx; cw = coTextW(cn, fontPx); }
  coTextAt(g, cn, coMapX(right, n2, s, offx) - cw,
           coMapY(topY, n3, s, offy), 0xFFFFFF, fontPx);
}

static void co_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  CjkFont::beginMenuOverlay();
  if (std::getenv("HL_NO_UI_SCALE")) {
    invokeClassOriginal(vm, "co", kKey, args, ret);
    return;
  }
  GraphicsObj* g = g_screenGraphics;
  if (!args[0].o || !g) {
    invokeClassOriginal(vm, "co", kKey, args, ret);
    return;
  }
  float s;
  int offx, offy, wpx, hpx;
  bool side;
  if (!coComputeUi(vm, s, offx, offy, wpx, hpx, side)) {
    invokeClassOriginal(vm, "co", kKey, args, ret);
    return;
  }
  const int n2 = args[1].i;
  const int n3 = args[2].i;
  applyUiTransform(g, s, n2 - 35, n3, offx, offy);
  // O rodapé ATK/DEF do bytecode é suprimido; o painel nativo desenha a
  // versão nova logo abaixo (evita o texto duplicado no overlay).
  s_suppressAtkDefText = true;
  invokeClassOriginal(vm, "co", kKey, args, ret);
  s_suppressAtkDefText = false;
  clearUiTransform(g);
  g->setClip(offx, offy, wpx, hpx);
  coDrawStatRow(vm, g, args[0].o, n2, n3, s, offx, offy);
  coDrawItemFooter(vm, g, args[0].o, n2, n3, s, offx, offy);
  g->setClip(0, 0, g_screenWidth, g_screenHeight);
  if (side) {
    const int px = offx + wpx + 8;
    const int pw = g_screenWidth - px - 12;
    coDrawSetPanel(vm, g, px, offy, pw, hpx);
  }
}

static void co_cursor_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "b:(II)V";
  if (std::getenv("HL_NO_UI_SCALE")) {
    invokeClassOriginal(vm, "co", kKey, args, ret);
    return;
  }
  GraphicsObj* g = g_screenGraphics;
  if (!args[0].o || !g) {
    invokeClassOriginal(vm, "co", kKey, args, ret);
    return;
  }
  float s;
  int offx, offy, wpx, hpx;
  bool side;
  if (!coComputeUi(vm, s, offx, offy, wpx, hpx, side)) {
    invokeClassOriginal(vm, "co", kKey, args, ret);
    return;
  }
  applyUiTransform(g, s, args[1].i - 35, args[2].i, offx, offy);
  invokeClassOriginal(vm, "co", kKey, args, ret);
  clearUiTransform(g);
}

static int instIntFieldByKey(VM& vm, Object* o, const char* key, int def) {
  if (!o || o->kind != K_INST) return def;
  Instance* inst = static_cast<Instance*>(o);
  FieldInfo* f = vm.findField(inst->cls, key);
  if (!f || f->index < 0 || f->index >= (int)inst->f.size()) return def;
  return inst->f[f->index].i;
}

// Diálogos aninhados (mensagem/confirmação de save, ajuda e opções) são
// desenhados centralizados na tela (bw.i/bw.j); por isso a transformação é
// ancorada no centro da tela, mantendo-os centralizados ao ampliar.
static void nested_dialog_scaled_call(VM& vm, Value* args, Value* ret, const char* cls,
                                      const char* key) {
  if (std::getenv("HL_NO_UI_SCALE")) {
    invokeClassOriginal(vm, cls, key, args, ret);
    return;
  }
  GraphicsObj* g = g_screenGraphics;
  Object* selfObj = args[0].o;
  const int sw = netStaticInt(vm, "bw", "g:I");
  const int sh = netStaticInt(vm, "bw", "h:I");
  if (!selfObj || !g || sw <= 0 || sh <= 0) {
    invokeClassOriginal(vm, cls, key, args, ret);
    return;
  }

  int boxW = 190;
  int boxH = 117;
  if (std::strcmp(cls, "ba") == 0 || std::strcmp(cls, "bx") == 0) {
    boxW = 200;
    boxH = instIntFieldByKey(vm, selfObj, "a:I", 60);  // var_int_a (altura)
  }
  if (boxH < 30) boxH = 30;
  float s = 2.0f;
  s = std::min(s, (float)(sw - 16) / (float)boxW);
  s = std::min(s, (float)(sh - 24) / (float)boxH);
  if (s < 1.0f) s = 1.0f;

  if (std::strcmp(key, "a:(II)V") == 0) CjkFont::beginMenuOverlay();
  applyUiTransform(g, s, sw / 2, sh / 2, sw / 2, sh / 2);
  invokeClassOriginal(vm, cls, key, args, ret);
  clearUiTransform(g);
}

static void nested_dialog_scaled_draw(VM& vm, Value* args, Value* ret, const char* cls) {
  nested_dialog_scaled_call(vm, args, ret, cls, "a:(II)V");
}

static void ba_draw_native(VM& vm, Value* args, Value* ret) {
  nested_dialog_scaled_draw(vm, args, ret, "ba");
}
static void ba_cursor_native(VM& vm, Value* args, Value* ret) {
  nested_dialog_scaled_call(vm, args, ret, "ba", "b:(II)V");
}
static void bx_dialog_draw_native(VM& vm, Value* args, Value* ret) {
  nested_dialog_scaled_draw(vm, args, ret, "bx");
}
#if !defined(__ANDROID__) && !defined(__SWITCH__)
// PC: a página 基本控制 do /t/help lista as teclas do teclado J2ME
// (2/4/6/8, 5, 1/3/7/9, 0, #, *, R). No desktop o jogador usa WASD/setas,
// J, U/O/K/L, R, T, M e Esc/I; troca a entrada da tabela antes de o `ai`
// calcular a paginação, para o texto e o número de páginas saírem corretos.
static void patchPcHelpControls(VM& vm) {
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* fH = asCls ? vm.findField(asCls, "h:Le;") : nullptr;
  if (!fH || !fH->isStatic || fH->index < 0) return;
  Object* eObj = asCls->statics[fH->index].o;
  if (!eObj || eObj->kind != K_INST) return;
  ClassInfo* eCls = vm.findClass("e");
  FieldInfo* fEntries = eCls ? vm.findField(eCls, "a:[Ljava/lang/Object;") : nullptr;
  if (!fEntries || fEntries->index < 0) return;
  Instance* eInst = static_cast<Instance*>(eObj);
  if (fEntries->index >= (int)eInst->f.size()) return;
  Object* arrObj = eInst->f[fEntries->index].o;
  if (!arrObj || arrObj->kind != K_ARRAY) return;
  Array* entries = static_cast<Array*>(arrObj);
  Object** refs = entries->refs();
  if (!refs || entries->len <= 8) return;

  const bool zh = (Platform::getCurrentLanguage() == "zh");
  const std::string text =
      zh ? "\xE7\xA7\xBB\xE5\x8A\xA8\xEF\xBC\x9AW/A/S/D \xE6\x88\x96\xE6\x96\xB9\xE5\x90\x91\xE9\x94\xAE;"
           "\xE6\xA3\x80\xE6\x9F\xA5/\xE8\xB0\x88\xE8\xAF\x9D\xEF\xBC\x9AJ;"
           "\xE6\x99\xAE\xE9\x80\x9A\xE6\x94\xBB\xE5\x87\xBB\xEF\xBC\x9AJ;"
           "\xE6\x8A\x80\xE8\x83\xBD\xEF\xBC\x9AU\xE3\x80\x81O\xE3\x80\x81K\xE3\x80\x81L;"
           "\xE6\x81\xA2\xE5\xA4\x8D\xE9\x81\x93\xE5\x85\xB7\xEF\xBC\x9AR;"
           "\xE5\x88\x87\xE6\x8D\xA2\xE6\x81\xA2\xE5\xA4\x8D\xE9\x81\x93\xE5\x85\xB7\xEF\xBC\x9AT;"
           "\xE8\xBF\xB7\xE4\xBD\xA0\xE5\x9C\xB0\xE5\x9B\xBE\xEF\xBC\x9AM;"
           "\xE8\x8F\x9C\xE5\x8D\x95\xEF\xBC\x9A" "Esc/I"
         : "Move: W/A/S/D or Arrows;"
           "Inspect/Talk: J;"
           "Normal Attack: J;"
           "Skill: U, O, K, L;"
           "Recovery Item: R;"
           "Switch Recovery Item: T;"
           "Mini-map: M;"
           "Menu: Esc/I";
  Array* arr = vm.newArray('B', (int)text.size());
  if (!arr) return;
  std::memcpy(arr->data.data(), text.data(), text.size());
  refs[8] = arr;  // entrada 8 = conteúdo da página 基本控制
}
#endif

// ai.a(B): seleciona a página da ajuda (lê /t/help e pagina com bk).
static void ai_page_native(VM& vm, Value* args, Value* ret) {
#if !defined(__ANDROID__) && !defined(__SWITCH__)
  if ((signed char)args[1].i == 0) patchPcHelpControls(vm);
#endif
  invokeClassOriginal(vm, "ai", "a:(B)V", args, ret);
}

static void ai_draw_native(VM& vm, Value* args, Value* ret) {
  nested_dialog_scaled_draw(vm, args, ret, "ai");
}

// -------------------------------------------------------------
// NPCs de serviço no estilo ampliado.
//
// Menus com a janela padrão de 190x117 (lojas, listas de itens, alquimista,
// ferreiro, mestre de espíritos) usam a mesma transformação dos submenus.
// Diálogos centrados de 200px (menu 你想要什么 do comerciante, quantidade,
// compra de espírito) usam a transformação ancorada no centro, como ba/bx.
// -------------------------------------------------------------
static void k_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "k"); }
static void k_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "k"); }
static void aw_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "aw"); }
static void aw_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "aw"); }
static void bi_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "bi"); }
static void bi_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "bi"); }
static void x_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "x"); }
static void x_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "x"); }
static void cm_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "cm"); }
static void cm_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "cm"); }
static void z_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "z"); }
static void z_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "z"); }
static void cq_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "cq"); }
static void cq_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "cq"); }
static void h_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "h"); }
static void h_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "h"); }
static void d_draw_native(VM& vm, Value* args, Value* ret) { submenu_scaled_draw(vm, args, ret, "d"); }
static void d_cursor_native(VM& vm, Value* args, Value* ret) { submenu_scaled_cursor(vm, args, ret, "d"); }
static void o_draw_native(VM& vm, Value* args, Value* ret) { nested_dialog_scaled_draw(vm, args, ret, "o"); }
static void o_cursor_native(VM& vm, Value* args, Value* ret) { nested_dialog_scaled_call(vm, args, ret, "o", "b:(II)V"); }
static void br_draw_native(VM& vm, Value* args, Value* ret) { nested_dialog_scaled_draw(vm, args, ret, "br"); }
static void br_cursor_native(VM& vm, Value* args, Value* ret) { nested_dialog_scaled_call(vm, args, ret, "br", "b:(II)V"); }
static void bs_draw_native(VM& vm, Value* args, Value* ret) { nested_dialog_scaled_draw(vm, args, ret, "bs"); }

// Rede local: menu de 2 itens (ouro/itens), sem a categoria de cartas.
static void cl_init_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "<init>:(Lg;)V";
  invokeClassOriginal(vm, "cl", kKey, args, ret);
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* self = static_cast<Instance*>(selfObj);
  FieldInfo* fi = vm.findField(self->cls, "i:B");
  netSetByte(self, fi, 2);
}

// Desenho do menu do armazém (cl) e das telas de itens/ouro (a/aa): cada
// redesenho inicia um novo grupo de overlay (mesmo padrão dos demais menus).
// Sem isso o texto gravado na entrada permanece no grupo Menu enquanto os
// redesenhos disparados pelas teclas caem no grupo World (transitório):
// ao segurar a direção o texto é desenhado duas vezes num quadro e some no
// seguinte, causando a piscada ao trocar 金币/物品.
static void cl_draw_native(VM& vm, Value* args, Value* ret) {
  CjkFont::beginMenuOverlay();
  invokeClassOriginal(vm, "cl", "a:(II)V", args, ret);
}
static Object* gameTdfEntry(VM& vm, const char* cls, const char* fieldKey, int idx) {
  ClassInfo* c = vm.findClass(cls);
  FieldInfo* f = c ? vm.findField(c, fieldKey) : nullptr;
  if (!c || !f || !f->isStatic || f->index < 0 || f->index >= (int)c->statics.size())
    return nullptr;
  Object* eObj = c->statics[f->index].o;
  if (!eObj || eObj->kind != K_INST) return nullptr;
  ClassInfo* eCls = vm.findClass("e");
  Method* m = eCls ? vm.findMethod(eCls, "a:(I)[B") : nullptr;
  if (!m) return nullptr;
  Value a[2]; a[0].o = eObj; a[1].i = idx; Value r[2];
  vm.invoke(m, a, r);
  return r[0].o;
}

static Object* cpFieldObj(VM& vm, Instance* cp, const char* key) {
  FieldInfo* f = vm.findField(cp->cls, key);
  if (!f || f->index < 0 || f->index >= (int)cp->f.size()) return nullptr;
  return cp->f[f->index].o;
}

static int cpFieldInt(VM& vm, Instance* cp, const char* key, int def = 0) {
  FieldInfo* f = vm.findField(cp->cls, key);
  if (!f || f->index < 0 || f->index >= (int)cp->f.size()) return def;
  return cp->f[f->index].i;
}

static void drawSmoothCentered(GraphicsObj* g, int cx, int y, const uint8_t* d,
                               size_t len, int px, uint32_t color) {
  if (!d || len == 0) return;
  const int w = CjkFont::measureSmoothWidth(d, len, px);
  g->setColor(color);
  CjkFont::drawSmooth(g, cx - w / 2, y, d, len, px);
}

// Texto em várias linhas: usa a paginação do renderizador (mesmas quebras do
// 9-arg de bk) e desenha cada linha com a fonte suave.
static void drawSmoothWrapped(GraphicsObj* g, int x, int y, const uint8_t* d,
                              size_t len, int maxW, int px, int lineH,
                              uint32_t color) {
  if (!d || len == 0) return;
  g->setColor(color);
  size_t start = 0;
  while (start < len) {
    int n = CjkFont::pageLength(d, len, (int)start, maxW, 1);
    if (n <= 0) break;
    CjkFont::drawSmooth(g, x, y, d + start, (size_t)n, px);
    y += lineH;
    start += (size_t)n;
  }
}

// Tela 物品 do armazém local: o desenho original cobre só 96px e a descrição
// (maxWidth 140) transbordava para o corpo marrom, deixando resíduos de
// quadros antigos. Para itens comuns, cobre a área toda com preto e redesenha
// nome/preço/descrição em Noto, com quebra e clip corretos. Equipamentos
// continuam com o painel original (ATK/DEF/bônus já cabem no layout).
static bool drawWarehouseItemPanel(VM& vm, Instance* self, int n2, int n3,
                                  bool draw) {
  GraphicsObj* g = g_screenGraphics;
  if (!g) return false;
  FieldInfo* fVec = vm.findField(self->cls, "a:Ljava/util/Vector;");
  FieldInfo* fTab = vm.findField(self->cls, "b:B");
  ClassInfo* gCls = vm.findClass("g");
  FieldInfo* fSel = gCls ? vm.findField(gCls, "h:B") : nullptr;
  if (!fVec || !fTab || !fSel) return false;
  const int tab = netGetByte(self, fTab);
  const int sel = netGetByte(self, fSel);
  Object* vecObj = (fVec->index >= 0 && fVec->index < (int)self->f.size())
                       ? self->f[fVec->index].o
                       : nullptr;
  if (!vecObj || vecObj->kind != K_VECTOR) return false;
  Vec* vec = static_cast<Vec*>(vecObj);
  const int idx = sel + tab;
  if (idx < 0 || idx >= (int)vec->v.size()) return false;
  Object* cpObj = vec->v[idx];
  if (!cpObj || cpObj->kind != K_INST) return false;
  Instance* cp = static_cast<Instance*>(cpObj);
  ClassInfo* pCls = vm.findClass("p");
  if (pCls && vm.isInstance(cp, pCls)) return false;  // equipamento: original
  if (!draw) return true;

  const int x0 = n2 + 19, y0 = n3 + 20, pw = 147, ph = 89;
  g->setClip(0, 0, g_screenWidth, g_screenHeight);
  g->setColor(0);
  g->fillRect(x0, y0, pw, ph);

  const int bw_i = netStaticInt(vm, "bw", "i:I");
  for (int i = 0; i < 2; ++i) {
    Object* t = gameTdfEntry(vm, "r", "a:Le;", 11 + i);
    int len = 0;
    const uint8_t* d = byteArrayData(t, len);
    drawSmoothCentered(g, bw_i - 25 + i * 50, n3 + 2, d, (size_t)len, 12,
                       i == tab ? 0xFFFFFF : 0x7F7F7F);
  }

  int nl = 0;
  const uint8_t* nd = byteArrayData(cpFieldObj(vm, cp, "j:[B"), nl);
  if (nd && nl > 0) {
    int px = 14;
    while (px > 10 && CjkFont::measureSmoothWidth(nd, (size_t)nl, px) > pw - 8) --px;
    g->setColor(0xFFFFFF);
    CjkFont::drawSmooth(g, x0 + 4, y0 + 2, nd, (size_t)nl, px);
  }

  const bool zh = (Platform::getCurrentLanguage() == "zh");
  const int price = cpFieldInt(vm, cp, "d:I", 0) >> 2;
  const std::string label = zh ? "价格" : "Price";
  const uint8_t* ld = reinterpret_cast<const uint8_t*>(label.data());
  const int lw = CjkFont::measureSmoothWidth(ld, label.size(), 12);
  g->setColor(0xE6C46A);
  CjkFont::drawSmooth(g, x0 + 4, y0 + 20, ld, label.size(), 12);
  char pbuf[24];
  std::snprintf(pbuf, sizeof(pbuf), "%d", price);
  g->setColor(0xFFFFFF);
  CjkFont::drawSmooth(g, x0 + 4 + lw + 6, y0 + 20,
                      reinterpret_cast<const uint8_t*>(pbuf), std::strlen(pbuf), 12);

  int dl = 0;
  const uint8_t* dd = byteArrayData(cpFieldObj(vm, cp, "k:[B"), dl);
  if (dd && dl > 0) {
    g->setClip(x0 + 1, y0 + 1, pw - 2, ph - 2);
    drawSmoothWrapped(g, x0 + 4, y0 + 38, dd, (size_t)dl, pw - 10, 12, 15, 0x9F9F9F);
    g->setClip(0, 0, g_screenWidth, g_screenHeight);
  }

  const int total = (int)vec->v.size() - tab;
  if (total > 6) {
    const int trackX = x0 + pw - 5;
    const int trackY = y0 + 3, trackH = ph - 6;
    int thumbH = trackH * 6 / (total > 0 ? total : 1);
    if (thumbH < 12) thumbH = 12;
    const int maxSel = total > 1 ? total - 1 : 1;
    int thumbY = trackY + (trackH - thumbH) * (sel < 0 ? 0 : sel) / maxSel;
    g->setColor(0x2A3A4A);
    g->fillRect(trackX, trackY, 3, trackH);
    g->setColor(0xC9A45C);
    g->fillRect(trackX, thumbY, 3, thumbH);
  }
  return true;
}

static void a_draw_native(VM& vm, Value* args, Value* ret) {
  CjkFont::beginMenuOverlay();
  invokeClassOriginal(vm, "a", "a:(II)V", args, ret);
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* self = static_cast<Instance*>(selfObj);
  if (!drawWarehouseItemPanel(vm, self, args[1].i, args[2].i, false)) return;
  // Descarta os glifos do desenho original (abas/nome/preço) e registra só os
  // do painel novo. O framebuffer da área coberta foi substituído pelo preto.
  CjkFont::beginMenuOverlay();
  drawWarehouseItemPanel(vm, self, args[1].i, args[2].i, true);
}
static void aa_draw_native(VM& vm, Value* args, Value* ret) {
  CjkFont::beginMenuOverlay();
  invokeClassOriginal(vm, "aa", "a:(II)V", args, ret);
}

// Drops: ignora cartas (tipo 34) ao final do combate.
static void ah_drop_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(BBBB)V";
  if (args[3].i == 34) return;
  invokeClassOriginal(vm, "ah", kKey, args, ret);
}

// -------------------------------------------------------------
// bf: inventário e bolsa de materiais com 9x7 = 63 slots.
//
// O original é fixo em 7x4 (28 slots): capacidade ci(28), janela 190x117 e
// grade 7x4 no bytecode. Aqui a capacidade é elevada para 63, o construtor de
// bf passa i=63/j=9(colunas)/k=7(linhas) e o painel é redesenhado em 190x224
// com a grade 9x7. Para livros de receita (tipo 23, classe s) o rodapé mostra
// o produto (com ATK/DEF) e os materiais necessários, com a quantidade que o
// jogador possui. A mesma classe serve inventário e bolsa de materiais.
// -------------------------------------------------------------
namespace {

struct BfCache {
  bool ready = false;
  FieldInfo* fh = nullptr;
  FieldInfo* fInv = nullptr;
  FieldInfo* fInvMode = nullptr;
  FieldInfo* fVec = nullptr;
  FieldInfo* fCap = nullptr;
  FieldInfo* pFlag = nullptr;
  FieldInfo* cpType = nullptr;
  FieldInfo* cpId = nullptr;
  FieldInfo* cpCount = nullptr;
  FieldInfo* cpName = nullptr;
  FieldInfo* cpDesc = nullptr;
  FieldInfo* pRarity = nullptr;
  FieldInfo* pSet = nullptr;
  FieldInfo* pBonus = nullptr;
  FieldInfo* pRefine = nullptr;
  FieldInfo* amMax = nullptr;
  FieldInfo* cfAbility = nullptr;
  ClassInfo* qCls = nullptr;
  FieldInfo* qAtk = nullptr;
  FieldInfo* qDef = nullptr;
  FieldInfo* qHp = nullptr;
  FieldInfo* qSp = nullptr;
  FieldInfo* fGold = nullptr;
  FieldInfo* fi = nullptr;
  FieldInfo* fj = nullptr;
  FieldInfo* fk = nullptr;
  FieldInfo* sProdType = nullptr;
  FieldInfo* sProdId = nullptr;
  FieldInfo* sMatType = nullptr;
  FieldInfo* sMatId = nullptr;
  ClassInfo* sCls = nullptr;
  ClassInfo* cfCls = nullptr;
  ClassInfo* amCls = nullptr;
  ClassInfo* pCls = nullptr;
  FieldInfo* amJob = nullptr;
  FieldInfo* amO = nullptr;
  FieldInfo* pLevel = nullptr;
  Method* bk5 = nullptr;
  Method* bk6 = nullptr;
  Method* bdIcon = nullptr;
  Method* fNum = nullptr;
  Method* gInfo = nullptr;
  Method* gGold = nullptr;
  Method* gCursor = nullptr;
  Method* cpFactory = nullptr;
  Method* cfAtk = nullptr;
  Method* amDef = nullptr;
};

BfCache s_bf;

struct ItemMeta {
  bool loaded = false;
  std::string name;
  std::string desc;  // cp.k:[B (descrição; equipamentos geralmente vazios)
  int atk = 0;
  int def = 0;
  int lv = 0;         // p.a:B (nível mínimo para equipar)
  int job = -1;       // am.k:B (posto/mérito exigido; hero.tdf[4+k])
  int armorType = 0;  // am.o:B (0 = leve, >0 = pesada; itmtp[56+o])
  int rarity = -1;    // p.b:B (0..3; cor em g.c[])
  int set = 0;        // p.c:B (1..5 = conjunto)
};

std::unordered_map<int, ItemMeta> s_itemMeta;  // chave = (tipo << 8) | id

void bfEnsure(VM& vm) {
  if (s_bf.ready) return;
  ClassInfo* bfCls = vm.findClass("bf");
  ClassInfo* ciCls = vm.findClass("ci");
  ClassInfo* cpCls = vm.findClass("cp");
  ClassInfo* uCls = vm.findClass("u");
  ClassInfo* gCls = vm.findClass("g");
  ClassInfo* bkCls = vm.findClass("bk");
  ClassInfo* bdCls = vm.findClass("bd");
  ClassInfo* fCls = vm.findClass("f");
  ClassInfo* sCls = vm.findClass("s");
  ClassInfo* cfCls = vm.findClass("cf");
  ClassInfo* amCls = vm.findClass("am");
  ClassInfo* qCls = vm.findClass("q");
  if (!bfCls || !ciCls || !cpCls || !uCls || !gCls || !bkCls || !bdCls || !fCls ||
      !sCls || !cfCls || !amCls) return;
  s_bf.fh = vm.findField(bfCls, "h:B");
  s_bf.fInv = vm.findField(bfCls, "a:Lci;");
  s_bf.fInvMode = vm.findField(bfCls, "a:Z");
  s_bf.fVec = vm.findField(ciCls, "a:Ljava/util/Vector;");
  s_bf.fCap = vm.findField(ciCls, "b:B");
  s_bf.pFlag = vm.findField(vm.findClass("p"), "f:B");
  s_bf.cpType = vm.findField(cpCls, "g:B");
  s_bf.cpId = vm.findField(cpCls, "h:B");
  s_bf.cpCount = vm.findField(cpCls, "c:I");
  s_bf.cpName = vm.findField(cpCls, "j:[B");
  s_bf.cpDesc = vm.findField(cpCls, "k:[B");
  s_bf.fGold = vm.findField(uCls, "f:I");
  s_bf.fi = vm.findField(bfCls, "i:B");
  s_bf.fj = vm.findField(bfCls, "j:B");
  s_bf.fk = vm.findField(bfCls, "k:B");
  s_bf.sCls = sCls;
  s_bf.cfCls = cfCls;
  s_bf.amCls = amCls;
  ClassInfo* pCls = vm.findClass("p");
  s_bf.pCls = pCls;
  s_bf.amJob = vm.findField(amCls, "k:B");
  s_bf.amO = vm.findField(amCls, "o:B");
  s_bf.pLevel = pCls ? vm.findField(pCls, "a:B") : nullptr;
  s_bf.pRarity = pCls ? vm.findField(pCls, "b:B") : nullptr;
  s_bf.pSet = pCls ? vm.findField(pCls, "c:B") : nullptr;
  s_bf.pBonus = pCls ? vm.findField(pCls, "i:[B") : nullptr;
  s_bf.pRefine = pCls ? vm.findField(pCls, "d:B") : nullptr;
  s_bf.amMax = vm.findField(amCls, "m:B");
  s_bf.cfAbility = vm.findField(cfCls, "i:B");
  s_bf.qCls = qCls;
  s_bf.qAtk = qCls ? vm.findField(qCls, "a:S") : nullptr;
  s_bf.qDef = qCls ? vm.findField(qCls, "b:S") : nullptr;
  s_bf.qHp = qCls ? vm.findField(qCls, "a:I") : nullptr;
  s_bf.qSp = qCls ? vm.findField(qCls, "b:I") : nullptr;
  s_bf.sProdType = vm.findField(sCls, "a:B");
  s_bf.sProdId = vm.findField(sCls, "b:B");
  s_bf.sMatType = vm.findField(sCls, "i:[B");
  s_bf.sMatId = vm.findField(sCls, "l:[B");
  s_bf.bk5 = vm.findMethod(bkCls, "a:(Ljavax/microedition/lcdui/Graphics;II[BI)V");
  s_bf.bk6 = vm.findMethod(bkCls, "a:(Ljavax/microedition/lcdui/Graphics;II[BII)V");
  s_bf.bdIcon = vm.findMethod(bdCls, "a:(IIB)V");
  s_bf.fNum = vm.findMethod(fCls, "a:(Ljavax/microedition/lcdui/Graphics;IIIII)V");
  s_bf.gInfo = vm.findMethod(gCls, "a:(Ljavax/microedition/lcdui/Graphics;IILcp;ZZZ)V");
  s_bf.gGold = vm.findMethod(gCls, "c:(Ljavax/microedition/lcdui/Graphics;III)V");
  s_bf.gCursor = vm.findMethod(gCls, "a:(IIII)V");
  s_bf.cpFactory = vm.findMethod(cpCls, "a:(BBZZ)Lcp;");
  // g.a(...): o ATK exibido para armas é cf.b:()S (am.b + refino), não cf.a:()S.
  s_bf.cfAtk = vm.findMethod(cfCls, "b:()S");
  s_bf.amDef = vm.findMethod(amCls, "a:()I");
  s_bf.ready = true;
}

Object* asTextTable(VM& vm) {
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* f = asCls ? vm.findField(asCls, "a:Le;") : nullptr;
  if (!asCls || !f || f->index < 0 || f->index >= (int)asCls->statics.size()) return nullptr;
  return asCls->statics[f->index].o;
}

Object* heroTextTable(VM& vm) {
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* f = asCls ? vm.findField(asCls, "f:Le;") : nullptr;
  if (!asCls || !f || f->index < 0 || f->index >= (int)asCls->statics.size()) return nullptr;
  return asCls->statics[f->index].o;
}

std::string bfArrayText(Object* o) {
  if (!o || o->kind != K_ARRAY) return std::string();
  Array* a = static_cast<Array*>(o);
  if (a->type != 'B' || a->data.empty()) return std::string();
  return std::string(reinterpret_cast<const char*>(a->data.data()), a->data.size());
}

int bfArrayByte(Object* o, int idx) {
  if (!o || o->kind != K_ARRAY) return 255;
  Array* a = static_cast<Array*>(o);
  if (a->type != 'B' || idx < 0 || idx >= (int)a->data.size()) return 255;
  return a->data[(size_t)idx];
}

// Livros de receita carregados de save não guardam os campos extras do `s`
// (a/b/i/l não são serializados). Por isso a UI reconstrói a receita a partir
// do id do livro, lendo /itm/23 novamente e cacheando por id.
struct RecipeData {
  bool loaded = false;
  std::string name;
  int prodType = 0;
  int prodId = 0;
  int matType[3] = {255, 255, 255};
  int matId[3] = {255, 255, 255};
};

std::unordered_map<int, RecipeData> s_recipeCache;

const RecipeData* bfRecipeData(VM& vm, int recipeId) {
  if (recipeId < 0 || recipeId > 255) return nullptr;
  static std::string s_recipeLang;
  const std::string lang = Platform::getCurrentLanguage();
  if (s_recipeLang != lang) {
    s_recipeCache.clear();
    s_recipeLang = lang;
  }
  auto it = s_recipeCache.find(recipeId);
  if (it != s_recipeCache.end()) return it->second.loaded ? &it->second : nullptr;
  RecipeData rd;
  if (s_bf.cpFactory && s_bf.sCls) {
    Value a[4];
    a[0].i = 23;
    a[1].i = recipeId;
    a[2].i = 1;
    a[3].i = 0;
    Value r[2];
    vm.invokeRaw(s_bf.cpFactory, a, r);
    Object* o = r[0].o;
    if (o && o->kind == K_INST && vm.isInstance(o, s_bf.sCls)) {
      Instance* inst = static_cast<Instance*>(o);
      rd.prodType = bpFieldInt(inst, s_bf.sProdType);
      rd.prodId = bpFieldInt(inst, s_bf.sProdId);
      Object* mt = bpFieldObj(inst, s_bf.sMatType);
      Object* mi = bpFieldObj(inst, s_bf.sMatId);
      for (int i = 0; i < 3; ++i) {
        rd.matType[i] = bfArrayByte(mt, i);
        rd.matId[i] = bfArrayByte(mi, i);
      }
      rd.name = bfArrayText(bpFieldObj(inst, s_bf.cpName));
      rd.loaded = true;
    }
  }
  auto res = s_recipeCache.emplace(recipeId, rd);
  return res.first->second.loaded ? &res.first->second : nullptr;
}

// Cria o cp do item (tipo/id) e guarda nome/ATK/DEF para reutilizar.
const ItemMeta* bfItemMeta(VM& vm, int type, int id) {
  if (type < 0 || type > 63 || id < 0 || id > 255) return nullptr;
  // O cache guarda nome/descrição no idioma da primeira carga; descarta ao
  // trocar o idioma (senão 物品详情/材料袋 continuam no idioma anterior).
  static std::string s_itemMetaLang;
  const std::string lang = Platform::getCurrentLanguage();
  if (s_itemMetaLang != lang) {
    s_itemMeta.clear();
    s_itemMetaLang = lang;
  }
  const int key = (type << 8) | id;
  auto it = s_itemMeta.find(key);
  if (it != s_itemMeta.end()) return it->second.loaded ? &it->second : nullptr;
  ItemMeta meta;
  if (s_bf.cpFactory) {
    Value a[4];
    a[0].i = type;
    a[1].i = id;
    a[2].i = 1;
    a[3].i = 0;
    Value r[2];
    vm.invokeRaw(s_bf.cpFactory, a, r);
    Object* o = r[0].o;
    if (o && o->kind == K_INST) {
      Instance* inst = static_cast<Instance*>(o);
      meta.name = bfArrayText(bpFieldObj(inst, s_bf.cpName));
      meta.desc = bfArrayText(bpFieldObj(inst, s_bf.cpDesc));
      const bool isArmor = s_bf.amCls && vm.isInstance(o, s_bf.amCls);
      if (isArmor && s_bf.amJob &&
          s_bf.amJob->index >= 0 && s_bf.amJob->index < (int)inst->f.size()) {
        meta.job = (signed char)inst->f[s_bf.amJob->index].i;
      }
      if (isArmor && s_bf.amO &&
          s_bf.amO->index >= 0 && s_bf.amO->index < (int)inst->f.size()) {
        meta.armorType = (signed char)inst->f[s_bf.amO->index].i;
      }
      if (s_bf.pCls && vm.isInstance(o, s_bf.pCls)) {
        if (s_bf.pRarity && s_bf.pRarity->index >= 0 &&
            s_bf.pRarity->index < (int)inst->f.size()) {
          meta.rarity = (signed char)inst->f[s_bf.pRarity->index].i;
        }
        if (s_bf.pSet && s_bf.pSet->index >= 0 &&
            s_bf.pSet->index < (int)inst->f.size()) {
          meta.set = (signed char)inst->f[s_bf.pSet->index].i;
        }
      }
      if (s_bf.pCls && s_bf.pLevel && vm.isInstance(o, s_bf.pCls) &&
          s_bf.pLevel->index >= 0 && s_bf.pLevel->index < (int)inst->f.size()) {
        meta.lv = (signed char)inst->f[s_bf.pLevel->index].i;
      }
      if (s_bf.cfCls && vm.isInstance(o, s_bf.cfCls) && s_bf.cfAtk) {
        Value ca[1]; ca[0].o = o; Value cr[2];
        vm.invokeRaw(s_bf.cfAtk, ca, cr);
        meta.atk = cr[0].i;
      } else if (isArmor && s_bf.amDef) {
        Value da[1]; da[0].o = o; Value dr[2];
        vm.invokeRaw(s_bf.amDef, da, dr);
        meta.def = dr[0].i;
      }
      meta.loaded = true;
    }
  }
  auto res = s_itemMeta.emplace(key, meta);
  return res.first->second.loaded ? &res.first->second : nullptr;
}

int bfOwnedCount(Vec* vec, int type, int id) {
  int n = 0;
  if (!vec) return 0;
  for (Object* o : vec->v) {
    if (!o || o->kind != K_INST) continue;
    Instance* inst = static_cast<Instance*>(o);
    if (bpFieldInt(inst, s_bf.cpType) != type) continue;
    if (bpFieldInt(inst, s_bf.cpId) != id) continue;
    n += bpFieldInt(inst, s_bf.cpCount);
  }
  return n;
}

// Materiais podem estar no inventário (armas/armaduras) OU na bolsa
// (itens tipo 23/30/31/32), então somamos os dois contêineres.
int bfOwnedCountAll(VM& vm, Vec* current, int type, int id) {
  int n = bfOwnedCount(current, type, id);
  static bool looked = false;
  static ClassInfo* uCls = nullptr;
  static FieldInfo* fa = nullptr;
  static FieldInfo* fb = nullptr;
  if (!looked) {
    looked = true;
    uCls = vm.findClass("u");
    fa = uCls ? vm.findField(uCls, "a:Lci;") : nullptr;
    fb = uCls ? vm.findField(uCls, "b:Lci;") : nullptr;
  }
  if (!uCls) return n;
  FieldInfo* slots[2] = {fa, fb};
  for (FieldInfo* f : slots) {
    if (!f || f->index < 0 || f->index >= (int)uCls->statics.size()) continue;
    Object* ciObj = uCls->statics[f->index].o;
    if (!ciObj || ciObj->kind != K_INST) continue;
    Object* vecObj = bpFieldObj(static_cast<Instance*>(ciObj), s_bf.fVec);
    Vec* v = (vecObj && vecObj->kind == K_VECTOR) ? static_cast<Vec*>(vecObj) : nullptr;
    if (!v || v == current) continue;
    n += bfOwnedCount(v, type, id);
  }
  return n;
}

// -------------------------------------------------------------
// Janelas de item (bf = grade 9x7, aq = detalhes): texto suave, layout
// ampliado e coluna de informações. A tabela /t/itmtp (as.c) fornece os
// rótulos já traduzidos (tipo, raridade, nível, ATK/DEF, bônus).
// -------------------------------------------------------------
Object* itmTextTable(VM& vm) {
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* f = asCls ? vm.findField(asCls, "c:Le;") : nullptr;
  if (!asCls || !f || f->index < 0 || f->index >= (int)asCls->statics.size()) return nullptr;
  return asCls->statics[f->index].o;
}

std::string bfItmText(VM& vm, int idx) {
  Object* table = itmTextTable(vm);
  Array* t = table ? tdfEntry(vm, table, idx) : nullptr;
  return t ? bfArrayText(t) : std::string();
}

void bfOut(GraphicsObj* g, const std::string& s, int x, int y, uint32_t color,
           int size, int maxW = 0) {
  if (!g || s.empty()) return;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(s.data());
  const size_t len = s.size();
  g->setColor(color);
  if (CjkFont::smoothAvailable()) {
    int pt = size;
    while (pt > 9 && maxW > 0 && CjkFont::measureSmoothWidth(d, len, pt) > maxW) --pt;
    CjkFont::drawSmooth(g, x, y, d, len, pt);
  } else if (maxW <= 0 || CjkFont::measureWidthScaled(d, len, 2) <= maxW) {
    CjkFont::drawScaled(g, x, y, d, len, 2);
  } else {
    CjkFont::drawScaled(g, x, y, d, len, 1);
  }
}

int bfOutW(const std::string& s, int size) {
  if (s.empty()) return 0;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(s.data());
  return CjkFont::smoothAvailable()
             ? CjkFont::measureSmoothWidth(d, s.size(), size)
             : CjkFont::measureWidthScaled(d, s.size(), 2);
}

// Quebra em largura maxW; ';' é quebra forçada (usado nas descrições de
// receita, ex.: "刀片;钢铁;抛光粉").
std::vector<std::string> bfWrap(const std::string& s, int size, int maxW, int maxLines) {
  std::vector<std::string> out;
  if (maxLines <= 0 || maxW <= 0) return out;
  std::string cur;
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char ch = (unsigned char)s[i];
    if (ch == ';') {
      if (!cur.empty()) out.push_back(cur);
      cur.clear();
      ++i;
      if ((int)out.size() >= maxLines) return out;
      continue;
    }
    size_t j = i + 1;
    if ((ch & 0xE0) == 0xC0) j = i + 2;
    else if ((ch & 0xF0) == 0xE0) j = i + 3;
    else if ((ch & 0xF8) == 0xF0) j = i + 4;
    if (j > s.size()) j = s.size();
    const std::string cp = s.substr(i, j - i);
    if (!cur.empty() && bfOutW(cur + cp, size) > maxW) {
      out.push_back(cur);
      cur = cp;
      if ((int)out.size() >= maxLines) { cur.clear(); break; }
    } else {
      cur += cp;
    }
    i = j;
  }
  if (!cur.empty() && (int)out.size() < maxLines) out.push_back(cur);
  if (i < s.size() && !out.empty() && !out.back().empty()) out.back() += "...";
  return out;
}

struct BfLayout {
  int sw = 0, sh = 0, W = 0, H = 0, x0 = 0, y0 = 0;
  bool wide = false;
  int gridX = 0, gridY = 0, cellW = 0, cellH = 0;
  int infoX = 0, infoY = 0, infoW = 0, infoH = 0;
};

BfLayout bfLayout() {
  BfLayout L;
  L.sw = g_screenWidth;
  L.sh = g_screenHeight;
  L.W = std::min(520, L.sw - 8);
  L.H = std::min(250, L.sh - 8);
  L.x0 = (L.sw - L.W) / 2;
  L.y0 = (L.sh - L.H) / 2;
  L.wide = L.W >= 430;
  if (L.wide) {
    L.cellW = std::max(18, std::min(34, (L.W - 218) / 9));
    L.cellH = std::max(16, std::min(26, (L.H - 66) / 7));
    L.gridX = L.x0 + 12;
    L.gridY = L.y0 + 36;
    L.infoX = L.gridX + 9 * L.cellW + 8;
    L.infoY = L.gridY - 2;
    L.infoW = L.x0 + L.W - 10 - L.infoX;
    L.infoH = 7 * L.cellH + 4;
  } else {
    L.cellW = std::max(16, (L.W - 24) / 9);
    L.cellH = std::max(14, std::min(22, (L.H - 110) / 7));
    L.gridX = L.x0 + (L.W - 9 * L.cellW) / 2;
    L.gridY = L.y0 + 32;
    L.infoX = L.x0 + 8;
    L.infoY = L.gridY + 7 * L.cellH + 4;
    L.infoW = L.W - 16;
    L.infoH = L.y0 + L.H - 8 - L.infoY;
  }
  return L;
}

uint32_t bfRarityColor(int rarity) {
  static const uint32_t kRar[4] = {0xFFFFFF, 0xFFFF00, 0x00FF00, 0xFF00FF};
  return (rarity >= 0 && rarity < 4) ? kRar[rarity] : 0xFFFFFF;
}

std::string bfTypeName(VM& vm, int type) {
  // Tipo 29 = 材料袋; o /t/itmtp original rotula esse índice como "配方书"
  // (duplicado do 23). O nome do próprio item já diz o que é.
  if (type < 0 || type > 32 || type == 7 || type == 29) return std::string();
  return bfItmText(vm, type);
}

std::string bfRarityName(VM& vm, int rarity) {
  if (rarity < 0 || rarity > 3) return std::string();
  return bfItmText(vm, 35 + rarity);
}

std::string bfRankName(VM& vm, int rank) {
  if (rank < 0 || rank > 28) return std::string();
  Object* heroTable = heroTextTable(vm);
  Array* t = heroTable ? tdfEntry(vm, heroTable, 4 + rank) : nullptr;
  return t ? bfArrayText(t) : std::string();
}

// /t/itmatt (as.g) nomeia a habilidade especial das armas (cf.i 1..6).
std::string bfAbilityName(VM& vm, int ability) {
  ClassInfo* asCls = vm.findClass("as");
  FieldInfo* f = asCls ? vm.findField(asCls, "g:Le;") : nullptr;
  if (!asCls || !f || f->index < 0 || f->index >= (int)asCls->statics.size())
    return std::string();
  Object* table = asCls->statics[f->index].o;
  Array* t = table ? tdfEntry(vm, table, ability - 1) : nullptr;
  return t ? bfArrayText(t) : std::string();
}

void bfDrawIcon(VM& vm, GraphicsObj* g, int type, int x, int y, int size) {
  if (!s_bf.bdIcon || size <= 0) return;
  g->uiScale = (float)size / 12.0f;
  g->uiOriginX = 0;
  g->uiOriginY = 0;
  g->uiOffsetX = x;
  g->uiOffsetY = y;
  Value a[3];
  a[0].i = 0;
  a[1].i = 0;
  a[2].i = (type == 23) ? 29 : type;
  Value r[2];
  vm.invokeRaw(s_bf.bdIcon, a, r);
  clearUiTransform(g);
}

struct ItemView {
  bool valid = false;
  bool isRecipe = false;
  bool isEquip = false;
  bool isWeapon = false;
  bool isAccessory = false;
  bool hasArmorClass = false;
  int type = 0, id = 0, count = 0;
  int rarity = -1, setId = 0, level = 0;
  int atk = 0, def = 0, hp = 0, sp = 0;
  int rank = -1, armorClass = -1;
  int refine = 0, refineMax = -1;
  int ability = 0;
  int bonus[5] = {0, 0, 0, 0, 0};
  std::string name, desc;
};

void bfItemView(VM& vm, Instance* cpi, ItemView& v) {
  if (!cpi) return;
  v.valid = true;
  v.type = bpFieldInt(cpi, s_bf.cpType);
  v.id = bpFieldInt(cpi, s_bf.cpId);
  v.count = bpFieldInt(cpi, s_bf.cpCount);
  v.isRecipe = s_bf.sCls && vm.isInstance(cpi, s_bf.sCls);
  v.name = bfArrayText(bpFieldObj(cpi, s_bf.cpName));
  v.desc = bfArrayText(bpFieldObj(cpi, s_bf.cpDesc));
  const ItemMeta* meta = bfItemMeta(vm, v.type, v.id);
  if (meta) {
    if (!meta->name.empty()) v.name = meta->name;
    if (v.desc.empty()) v.desc = meta->desc;
    v.atk = meta->atk;
    v.def = meta->def;
    v.level = meta->lv;
    v.rank = meta->job;
    v.armorClass = meta->armorType;
    v.rarity = meta->rarity;
    v.setId = meta->set;
  }
  if (s_bf.pCls && vm.isInstance(cpi, s_bf.pCls)) {
    v.isEquip = true;
    if (s_bf.pRarity && s_bf.pRarity->index >= 0 &&
        s_bf.pRarity->index < (int)cpi->f.size())
      v.rarity = (signed char)cpi->f[s_bf.pRarity->index].i;
    if (s_bf.pSet && s_bf.pSet->index >= 0 &&
        s_bf.pSet->index < (int)cpi->f.size())
      v.setId = (signed char)cpi->f[s_bf.pSet->index].i;
    if (s_bf.pLevel && s_bf.pLevel->index >= 0 &&
        s_bf.pLevel->index < (int)cpi->f.size())
      v.level = (signed char)cpi->f[s_bf.pLevel->index].i;
    if (s_bf.pRefine && s_bf.pRefine->index >= 0 &&
        s_bf.pRefine->index < (int)cpi->f.size())
      v.refine = (signed char)cpi->f[s_bf.pRefine->index].i;
    Object* bonus = bpFieldObj(cpi, s_bf.pBonus);
    if (bonus && bonus->kind == K_ARRAY) {
      Array* ba = static_cast<Array*>(bonus);
      for (int i = 0; i < 5 && i < (int)ba->data.size(); ++i)
        v.bonus[i] = (signed char)ba->data[(size_t)i];
    }
  }
  if (s_bf.qCls && vm.isInstance(cpi, s_bf.qCls)) {
    v.isAccessory = true;
    auto rf = [&](FieldInfo* f) -> int {
      if (!f || f->index < 0 || f->index >= (int)cpi->f.size()) return 0;
      return cpi->f[f->index].i;
    };
    v.atk = rf(s_bf.qAtk);
    v.def = rf(s_bf.qDef);
    v.hp = rf(s_bf.qHp);
    v.sp = rf(s_bf.qSp);
  }
  if (s_bf.cfCls && vm.isInstance(cpi, s_bf.cfCls)) {
    v.isEquip = true;
    v.isWeapon = true;
    if (s_bf.cfAtk) {
      Value a[1]; a[0].o = cpi; Value r[2];
      vm.invokeRaw(s_bf.cfAtk, a, r);
      v.atk = r[0].i;
    }
    if (s_bf.cfAbility && s_bf.cfAbility->index >= 0 &&
        s_bf.cfAbility->index < (int)cpi->f.size())
      v.ability = (signed char)cpi->f[s_bf.cfAbility->index].i;
  } else if (s_bf.amCls && vm.isInstance(cpi, s_bf.amCls)) {
    v.isEquip = true;
    v.hasArmorClass = true;
    if (s_bf.amDef) {
      Value a[1]; a[0].o = cpi; Value r[2];
      vm.invokeRaw(s_bf.amDef, a, r);
      v.def = r[0].i;
    }
    if (s_bf.amMax && s_bf.amMax->index >= 0 &&
        s_bf.amMax->index < (int)cpi->f.size())
      v.refineMax = (signed char)cpi->f[s_bf.amMax->index].i;
  }
}

Object* bfSelectedCp(VM& vm, Object* selfObj) {
  if (!selfObj || selfObj->kind != K_INST) return nullptr;
  bfEnsure(vm);
  if (!s_bf.ready) return nullptr;
  Instance* self = static_cast<Instance*>(selfObj);
  Object* invObj = bpFieldObj(self, s_bf.fInv);
  Object* vecObj = (invObj && invObj->kind == K_INST)
                       ? bpFieldObj(static_cast<Instance*>(invObj), s_bf.fVec)
                       : nullptr;
  Vec* vec = (vecObj && vecObj->kind == K_VECTOR) ? static_cast<Vec*>(vecObj) : nullptr;
  const int h = netGetByte(self, s_bf.fh);
  if (!vec || h < 0 || h >= (int)vec->v.size()) return nullptr;
  return vec->v[h];
}

bool bfIsRecipe(VM& vm, Object* cp) {
  if (!cp || cp->kind != K_INST) return false;
  if (s_bf.sCls && vm.isInstance(cp, s_bf.sCls)) return true;
  // Fallback pelo tipo (23 = livro de receita) para itens vindos de save.
  return bpFieldInt(static_cast<Instance*>(cp), s_bf.cpType) == 23;
}

}  // namespace

// O menu de itens ganhou um painel de detalhes à direita, então a opção
// "查看详情" virou redundante para itens comuns. Este hook filtra essa
// entrada do diálogo de opções criado por g.a(byte,int,byte[][]):
//   3 → {查看详情, 丢弃} / 6,7 → {使用, 查看详情, 丢弃}
// Livros de receita (tipo 23) mantêm o diálogo original, pois o detalhe
// (aq) mostra de onde vêm os materiais.
bool bf_filterItemDialog(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(BI[[B)V";
  ClassInfo* bfCls = vm.findClass("bf");
  Object* selfObj = args[0].o;
  if (!bfCls || !selfObj || selfObj->kind != K_INST || !vm.isInstance(selfObj, bfCls))
    return false;
  bfEnsure(vm);
  if (!s_bf.ready) return false;
  if (bfIsRecipe(vm, bfSelectedCp(vm, selfObj))) return false;
  const int code = args[1].i;
  const int viewIdx = (code == 3) ? 0 : ((code == 6 || code == 7) ? 1 : -1);
  Array* opts = (args[3].o && args[3].o->kind == K_ARRAY) ? static_cast<Array*>(args[3].o) : nullptr;
  if (!opts || opts->type != 'L' || viewIdx < 0 || viewIdx >= opts->len) return false;
  Object* viewObj = opts->refs()[viewIdx];
  Array* viewTxt = (viewObj && viewObj->kind == K_ARRAY) ? static_cast<Array*>(viewObj) : nullptr;
  Object* ckTexts = ckTextTable(vm);
  Array* ckView = ckTexts ? tdfEntry(vm, ckTexts, 31) : nullptr;
  const bool matches = viewTxt && ckView && viewTxt->type == 'B' && ckView->type == 'B' &&
                       viewTxt->data.size() == ckView->data.size() &&
                       (viewTxt->data.empty() ||
                        std::memcmp(viewTxt->data.data(), ckView->data.data(),
                                    viewTxt->data.size()) == 0);
  if (!matches) return false;
  for (int i = viewIdx; i + 1 < opts->len; ++i) opts->refs()[i] = opts->refs()[i + 1];
  opts->refs()[opts->len - 1] = nullptr;
  opts->len -= 1;
  if (opts->len <= 0) return true;  // nenhuma opção restante: não abre o diálogo
  Value a[4];
  a[0] = args[0];
  a[1] = args[1];
  a[2].i = opts->len;
  a[3].o = opts;
  invokeClassOriginal(vm, "g", kKey, a, ret);
  return true;
}

// Com "查看详情" removido do diálogo, os índices escolhidos mudam:
//   código 3: 0 = 丢弃 (antes 1)
//   códigos 6/7: 0 = 使用 (igual), 1 = 丢弃 (antes 2)
static void bf_action_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(BB)V";
  Object* selfObj = args[0].o;
  int by2 = args[1].i;
  int by3 = args[2].i;
  bool remap = false;
  Object* cp = bfSelectedCp(vm, selfObj);
  if (cp && !bfIsRecipe(vm, cp)) {
    if (by2 == 3 && by3 == 0) {
      by3 = 1;  // 丢弃
      remap = true;
    } else if ((by2 == 6 || by2 == 7) && by3 == 1) {
      by3 = 2;  // 丢弃
      remap = true;
    }
  }
  if (remap) {
    Value a[3];
    a[0] = args[0];
    a[1].i = by2;
    a[2].i = by3;
    invokeClassOriginal(vm, "bf", kKey, a, ret);
    return;
  }
  invokeClassOriginal(vm, "bf", kKey, args, ret);
}


#if defined(HL_DEV_SCREENSHOTS)
// Dev: injeta um livro de receita na bolsa de materiais para validar a UI.
void debugGrantRecipe(VM& vm, int recipeIdx) {
  static bool done = false;
  if (done) return;
  ClassInfo* uCls = vm.findClass("u");
  ClassInfo* ciCls = vm.findClass("ci");
  ClassInfo* cpCls = vm.findClass("cp");
  if (!uCls || !ciCls || !cpCls) return;
  FieldInfo* fb = vm.findField(uCls, "b:Lci;");
  if (!fb || fb->index < 0 || fb->index >= (int)uCls->statics.size()) return;
  Object* ciObj = uCls->statics[fb->index].o;
  if (!ciObj || ciObj->kind != K_INST) return;
  Method* fac = vm.findMethod(cpCls, "a:(BBZZ)Lcp;");
  Method* add = vm.findMethod(ciCls, "a:(Lcp;B)I");
  if (!fac || !add) return;
  Value a[4];
  a[0].i = 23;
  a[1].i = recipeIdx;
  a[2].i = 1;
  a[3].i = 0;
  Value r[2];
  vm.invokeRaw(fac, a, r);
  Object* cpObj = r[0].o;
  if (!cpObj || cpObj->kind != K_INST) return;
  Value aa[3];
  aa[0].o = ciObj;
  aa[1].o = cpObj;
  aa[2].i = 1;
  Value rr[2];
  vm.invokeRaw(add, aa, rr);
  // Dev: adiciona a Dark Killer's Sword (2,12) ao inventário para validar a
  // contagem de materiais (a arma fica em var_ci_a, o livro em var_ci_b).
  {
    FieldInfo* fa = vm.findField(uCls, "a:Lci;");
    if (fa && fa->index >= 0 && fa->index < (int)uCls->statics.size()) {
      Object* inv = uCls->statics[fa->index].o;
      if (inv && inv->kind == K_INST) {
        Value sa[4];
        sa[0].i = 2; sa[1].i = 12; sa[2].i = 1; sa[3].i = 0;
        Value sr[2];
        vm.invokeRaw(fac, sa, sr);
        if (sr[0].o && sr[0].o->kind == K_INST) {
          Value ia[3];
          ia[0].o = inv; ia[1].o = sr[0].o; ia[2].i = 2;  // dev: 2 espadas para validar 2/1
          Value ir[2];
          vm.invokeRaw(add, ia, ir);
        }
      }
    }
  }
  // Simula um livro carregado de save: o byte_arr_a do s não persiste a/b/i/l.
  ClassInfo* sCls = vm.findClass("s");
  if (sCls && vm.isInstance(cpObj, sCls)) {
    Instance* si = static_cast<Instance*>(cpObj);
    for (const char* key : {"a:B", "b:B"}) {
      FieldInfo* f = vm.findField(sCls, key);
      if (f && f->index >= 0 && f->index < (int)si->f.size()) si->f[f->index].i = 0;
    }
    for (const char* key : {"i:[B", "l:[B"}) {
      FieldInfo* f = vm.findField(sCls, key);
      if (f && f->index >= 0 && f->index < (int)si->f.size() && si->f[f->index].o &&
          si->f[f->index].o->kind == K_ARRAY) {
        Array* arr = static_cast<Array*>(si->f[f->index].o);
        std::fill(arr->data.begin(), arr->data.end(), 0);
      }
    }
  }
  done = true;
}
#endif

#if defined(HL_DEV_SCREENSHOTS)
// Dev: abre diretamente um serviço de NPC (6 ferreiro, 7 loja, 8 alquimista,
// 9 mestre de espíritos) sem refazer o caminho até o NPC. Equivale ao que o
// evento de mapa faz: u.h(modo) + <serviço>.void_a().
void debugOpenService(VM& vm, int kind) {
  // 6/7/8/9 = menu principal do serviço; 17/18 = k/bs sobre o comerciante;
  // 19 = bi (menu de criação) sobre o alquimista.
  int baseKind = kind;
  if (kind == 17 || kind == 18) baseKind = 7;
  if (kind == 19) baseKind = 8;
  const char* cls = nullptr;
  const char* acc = nullptr;
  switch (baseKind) {
    case 6: cls = "cq"; acc = "a:()Lcq;"; break;
    case 7: cls = "o";  acc = "a:()Lo;";  break;
    case 8: cls = "bv"; acc = "a:()Lbv;"; break;
    case 9: cls = "cm"; acc = "a:()Lcm;"; break;
    default: return;
  }
  ClassInfo* uCls = vm.findClass("u");
  ClassInfo* c = vm.findClass(cls);
  Method* mh = uCls ? vm.findMethod(uCls, "h:(I)V") : nullptr;
  Method* mAcc = c ? vm.findMethod(c, acc) : nullptr;
  Method* mInit = c ? vm.findMethod(c, "a:()V") : nullptr;
  if (!mh || !mAcc || !mInit) {
    boot_log("[devservice] metodos ausentes (%s)\n", cls);
    return;
  }
  Value r[2];
  vm.invokeRaw(mAcc, nullptr, r);
  Object* svc = r[0].o;
  if (!svc || svc->kind != K_INST) return;
  Value ma[1]; ma[0].i = baseKind; Value mr[2];
  vm.invokeRaw(mh, ma, mr);
  // Em mapas de loja as.o() preenche o.var_java_util_Vector_arr_a; o warp
  // dev cai em outro mapa, então montamos as listas aqui.
  if (baseKind == 7) {
    ClassInfo* cpCls = vm.findClass("cp");
    ClassInfo* oCls = vm.findClass("o");
    Method* mb = cpCls ? vm.findMethod(cpCls, "a:()[Ljava/util/Vector;") : nullptr;
    FieldInfo* fVecs = oCls ? vm.findField(oCls, "a:[Ljava/util/Vector;") : nullptr;
    if (mb && fVecs && fVecs->index >= 0 && fVecs->index < (int)oCls->statics.size()) {
      Value vr[2];
      vm.invokeRaw(mb, nullptr, vr);
      oCls->statics[fVecs->index].o = vr[0].o;
    }
  }
  Value ia[1]; ia[0].o = svc;
  vm.invokeRaw(mInit, ia, mr);

  ClassInfo* gCls = vm.findClass("g");
  FieldInfo* fChild = gCls ? vm.findField(gCls, "b:Lg;") : nullptr;
  auto attach = [&](Object* child) {
    if (child && fChild && fChild->index >= 0 &&
        fChild->index < (int)static_cast<Instance*>(svc)->f.size()) {
      static_cast<Instance*>(svc)->f[fChild->index].o = child;
    }
  };

  if (kind == 17) {
    ClassInfo* kCls = vm.findClass("k");
    Method* ctor = kCls ? vm.findMethod(kCls, "<init>:(Lg;B)V") : nullptr;
    if (kCls && ctor) {
      Object* child = vm.newObject(kCls);
      Value a[3]; a[0].o = child; a[1].o = svc; a[2].i = 0;
      Value cr[2];
      vm.invoke(ctor, a, cr);
      attach(child);
    }
  } else if (kind == 18) {
    ClassInfo* bsCls = vm.findClass("bs");
    Method* ctor = bsCls ? vm.findMethod(bsCls, "<init>:(Lg;II)V") : nullptr;
    if (bsCls && ctor) {
      Object* child = vm.newObject(bsCls);
      Value a[4]; a[0].o = child; a[1].o = svc; a[2].i = 100; a[3].i = 99;
      Value cr[2];
      vm.invoke(ctor, a, cr);
      attach(child);
    }
  } else if (kind == 19) {
    ClassInfo* biCls = vm.findClass("bi");
    Method* ctor = biCls ? vm.findMethod(biCls, "<init>:(Lg;)V") : nullptr;
    if (biCls && ctor) {
      Object* child = vm.newObject(biCls);
      Value a[2]; a[0].o = child; a[1].o = svc;
      Value cr[2];
      vm.invoke(ctor, a, cr);
      // Remove a caixa de aviso criada pelo construtor para ver o menu bi.
      if (fChild && fChild->index >= 0 &&
          fChild->index < (int)static_cast<Instance*>(child)->f.size())
        static_cast<Instance*>(child)->f[fChild->index].o = nullptr;
      attach(child);
    }
  }
  boot_log("[devservice] frame aberto servico %d (%s)\n", kind, cls);
}
#endif

// HL2: Kit inicial de personagem novo.
// u.q:()V é o trecho de inicialização de novo jogo (u.x) que zera o ouro e
// chama ci.d() para criar a arma/material bag iniciais. Depois do bytecode
// original, grava 10.000 de ouro e adiciona 5 pilhas de 99 Poções Avançadas
// (tipo 25 = 高级药水/High Potion, id 0) ao inventário (u.var_ci_a).
// Como q() nunca é chamado ao carregar um save, personagens existentes não
// recebem os itens.
static void u_newgame_starter_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "q:()V";
  invokeClassOriginal(vm, "u", kKey, args, ret);

  ClassInfo* uCls = vm.findClass("u");
  ClassInfo* ciCls = vm.findClass("ci");
  ClassInfo* cpCls = vm.findClass("cp");
  if (!uCls || !ciCls || !cpCls) return;

  // Ouro inicial (u.f:I). O bytecode original grava 0 (ou o valor de debug
  // n.h); o kit fixa 10.000 para todo personagem novo.
  FieldInfo* fGold = vm.findField(uCls, "f:I");
  if (fGold && fGold->isStatic && fGold->index >= 0 &&
      fGold->index < (int)uCls->statics.size()) {
    uCls->statics[fGold->index].i = 10000;
  }

  FieldInfo* fInv = vm.findField(uCls, "a:Lci;");
  if (!fInv || !fInv->isStatic || fInv->index < 0 ||
      fInv->index >= (int)uCls->statics.size()) {
    return;
  }
  Object* invObj = uCls->statics[fInv->index].o;
  if (!invObj || invObj->kind != K_INST || invObj->cls != ciCls) return;

  Method* mCreate = vm.findMethod(cpCls, "a:(BBZZ)Lcp;");
  Method* mAdd = vm.findMethod(ciCls, "a:(Lcp;I)Z");
  if (!mCreate || !mAdd) return;

  int added = 0;
  try {
    for (int i = 0; i < 5; ++i) {
      Value ca[5];
      ca[0].i = 25; // tipo: Poção Avançada (High Potion)
      ca[1].i = 0;  // id 0 (único registro de itm/25)
      ca[2].i = 1;  // carregar nome/preço do asset
      ca[3].i = 0;
      ca[4].l = 0;
      Value cr[2];
      vm.invoke(mCreate, ca, cr);
      Object* potion = cr[0].o;
      if (!potion || potion->kind != K_INST) break;

      Value aa[3];
      aa[0].o = invObj;
      aa[1].o = potion;
      aa[2].i = 99;
      Value ar[2];
      vm.invoke(mAdd, aa, ar);
      if (ar[0].i) ++added;
    }
  } catch (JavaThrow&) {
    boot_log("[Starter] Falha Java ao criar as pocoes iniciais\n");
  } catch (...) {
    boot_log("[Starter] Falha inesperada ao criar as pocoes iniciais\n");
  }

  int gold = (fGold && fGold->isStatic && fGold->index >= 0 &&
              fGold->index < (int)uCls->statics.size())
                 ? uCls->statics[fGold->index].i
                 : -1;
  int invCount = -1;
  Method* mCount = vm.findMethod(ciCls, "a:()I");
  if (mCount) {
    Value cargs[1]; cargs[0].o = invObj;
    Value cret[2];
    vm.invoke(mCount, cargs, cret);
    invCount = cret[0].i;
  }
  int potionTotal = -1;
  Method* mTotal = vm.findMethod(ciCls, "a:(BB)I");
  if (mTotal) {
    Value sargs[3]; sargs[0].o = invObj; sargs[1].i = 25; sargs[2].i = 0;
    Value sret[2];
    vm.invoke(mTotal, sargs, sret);
    potionTotal = sret[0].i;
  }
  boot_log("[Starter] Novo personagem: %d pilhas, ouro=%d, inventario=%d itens, pocoes(tipo25)=%d\n",
           added, gold, invCount, potionTotal);
}

void ensureInventorySizes(VM& vm) {
  static bool looked = false;
  static ClassInfo* uCls = nullptr;
  static ClassInfo* ciCls = nullptr;
  static FieldInfo* fa = nullptr;
  static FieldInfo* fb = nullptr;
  static FieldInfo* cap = nullptr;
  if (!looked) {
    looked = true;
    uCls = vm.findClass("u");
    ciCls = vm.findClass("ci");
    fa = uCls ? vm.findField(uCls, "a:Lci;") : nullptr;
    fb = uCls ? vm.findField(uCls, "b:Lci;") : nullptr;
    cap = ciCls ? vm.findField(ciCls, "b:B") : nullptr;
  }
  if (!uCls || !ciCls || !cap || cap->index < 0) return;
  FieldInfo* slots[2] = {fa, fb};
  for (FieldInfo* f : slots) {
    if (!f || f->index < 0 || f->index >= (int)uCls->statics.size()) continue;
    Object* o = uCls->statics[f->index].o;
    if (!o || o->kind != K_INST || o->cls != ciCls) continue;
    Instance* inst = static_cast<Instance*>(o);
    if (cap->index < (int)inst->f.size()) inst->f[cap->index].i = 63;
  }
}

static void bf_init_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "<init>:(Lg;Lci;Z)V";
  invokeClassOriginal(vm, "bf", kKey, args, ret);
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* self = static_cast<Instance*>(selfObj);
  bfEnsure(vm);
  if (!s_bf.ready) return;
  if (s_bf.fi && s_bf.fi->index >= 0 && s_bf.fi->index < (int)self->f.size()) self->f[s_bf.fi->index].i = 63;
  if (s_bf.fj && s_bf.fj->index >= 0 && s_bf.fj->index < (int)self->f.size()) self->f[s_bf.fj->index].i = 9;
  if (s_bf.fk && s_bf.fk->index >= 0 && s_bf.fk->index < (int)self->f.size()) self->f[s_bf.fk->index].i = 7;
}

static void bf_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  CjkFont::beginMenuOverlay();
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) { invokeClassOriginal(vm, "bf", kKey, args, ret); return; }
  bfEnsure(vm);
  if (!s_bf.ready) { invokeClassOriginal(vm, "bf", kKey, args, ret); return; }
  Instance* self = static_cast<Instance*>(selfObj);
  GraphicsObj* g = g_screenGraphics;
  if (!g) return;

  Object* invObj = bpFieldObj(self, s_bf.fInv);
  Object* vecObj = (invObj && invObj->kind == K_INST) ? bpFieldObj(static_cast<Instance*>(invObj), s_bf.fVec) : nullptr;
  Vec* vec = (vecObj && vecObj->kind == K_VECTOR) ? static_cast<Vec*>(vecObj) : nullptr;
  const int h = netGetByte(self, s_bf.fh);
  const bool inventoryMode = netGetByte(self, s_bf.fInvMode) != 0;
  const int gold = netStaticInt(vm, "u", "f:I");

  const BfLayout L = bfLayout();

  // Moldura ampliada, igual aos demais menus nativos.
  g->setClip(0, 0, g_screenWidth, g_screenHeight);
  g->setColor(0);
  g->fillRect(L.x0 - 3, L.y0 - 3, L.W + 6, L.H + 6);
  g->setColor(6970180);
  g->fillRect(L.x0, L.y0, L.W, L.H);
  g->setColor(0);
  g->fillRect(L.x0, L.y0, L.W, 26);
  g->fillRect(L.x0, L.y0 + L.H - 8, L.W, 8);
  g->setColor(10193521);
  g->drawLine(L.x0 + 2, L.y0, L.x0 + 2, L.y0 + L.H - 1);
  g->drawLine(L.x0 + L.W - 3, L.y0, L.x0 + L.W - 3, L.y0 + L.H - 1);
  g->setColor(4009755);
  g->drawLine(L.x0 + 2, L.y0 + 26, L.x0 + L.W - 3, L.y0 + 26);
  g->drawLine(L.x0 + 2, L.y0 + L.H - 8, L.x0 + L.W - 3, L.y0 + L.H - 8);

  // Título: 物品 (inventário) ou 材料袋 (bolsa de materiais).
  {
    Object* ckTexts = ckTextTable(vm);
    Array* t = ckTexts ? tdfEntry(vm, ckTexts, inventoryMode ? 14 : 57) : nullptr;
    const std::string title = t ? bfArrayText(t) : std::string(inventoryMode ? "物品" : "材料袋");
    const int tw = bfOutW(title, 19);
    bfOut(g, title, L.x0 + (L.W - tw) / 2, L.y0 + 3, 0xFFFFFF, 19, L.W - 20);
  }
  if (inventoryMode) {
    Object* comTexts = asTextTable(vm);
    Array* t = comTexts ? tdfEntry(vm, comTexts, 20) : nullptr;
    const std::string label = t ? bfArrayText(t) : std::string("金币");
    const std::string gs = label + " " + std::to_string(gold);
    bfOut(g, gs, L.x0 + L.W - 10 - bfOutW(gs, 14), L.y0 + 5, 0xFFD76A, 14, 140);
  }

  // Grade 9x7 (a mesma ordem de h usada pelo bytecode: linha = h/9).
  ClassInfo* pCls = vm.findClass("p");
  const int iconSize = std::max(10, std::min(L.cellW - 8, L.cellH - 6));
  for (int row = 0; row < 7; ++row) {
    for (int col = 0; col < 9; ++col) {
      const int idx = row * 9 + col;
      const int cx = L.gridX + col * L.cellW;
      const int cy = L.gridY + row * L.cellH;
      g->setColor(0);
      g->fillRect(cx + 1, cy + 1, L.cellW - 2, L.cellH - 2);
      Object* cp = (vec && idx < (int)vec->v.size()) ? vec->v[idx] : nullptr;
      if (!cp || cp->kind != K_INST) continue;
      Instance* cpi = static_cast<Instance*>(cp);
      const int type = bpFieldInt(cpi, s_bf.cpType);
      bfDrawIcon(vm, g, type, cx + (L.cellW - iconSize) / 2,
                 cy + (L.cellH - iconSize) / 2, iconSize);
      const int count = bpFieldInt(cpi, s_bf.cpCount);
      if (count > 1) {
        const std::string cs = std::to_string(count);
        const int cw = bfOutW(cs, 12);
        bfOut(g, cs, cx + L.cellW - cw - 2, cy + L.cellH - 14, 0xFFFFFF, 12, L.cellW - 4);
      }
      bool marked = false;
      if (pCls && vm.isInstance(cp, pCls) && s_bf.pFlag &&
          s_bf.pFlag->index >= 0 && s_bf.pFlag->index < (int)cpi->f.size()) {
        marked = (signed char)cpi->f[s_bf.pFlag->index].i > -1;
      }
      if (marked) {
        g->setColor(0xFF0000);
        g->drawRect(cx, cy, L.cellW, L.cellH);
      }
    }
  }

  // Painel do item selecionado.
  Object* selObj = (vec && h >= 0 && h < (int)vec->v.size()) ? vec->v[h] : nullptr;
  ItemView v;
  if (selObj && selObj->kind == K_INST) bfItemView(vm, static_cast<Instance*>(selObj), v);

  g->setColor(0);
  g->fillRect(L.infoX - 2, L.infoY - 2, L.infoW + 4, L.infoH + 4);
  g->setColor(0x4A6480);
  g->drawRect(L.infoX - 2, L.infoY - 2, L.infoW + 4, L.infoH + 4);

  {
    const int tx = L.infoX + 4;
    const int maxY = L.infoY + L.infoH - 3;
    const int tw = L.infoW - 8;
    int ty = L.infoY + 3;
    if (!v.valid) {
      Object* comTexts = asTextTable(vm);
      Array* t = comTexts ? tdfEntry(vm, comTexts, 19) : nullptr;
      const std::string empty = t ? bfArrayText(t) : std::string("空槽位");
      bfOut(g, empty, tx, ty, 0x7F7F7F, 15, tw);
    } else {
      const int nameSize = L.infoW >= 180 ? 17 : 15;
      for (const auto& ln : bfWrap(v.name, nameSize, tw, 2)) {
        if (ty + nameSize > maxY) break;
        bfOut(g, ln, tx, ty, bfRarityColor(v.rarity), nameSize, tw);
        ty += nameSize + 1;
      }
      std::string sub = bfTypeName(vm, v.type);
      const std::string rar = bfRarityName(vm, v.rarity);
      if (!rar.empty()) sub += (sub.empty() ? "" : " - ") + rar;
      if (v.count > 1) sub += (sub.empty() ? "" : "  ") + std::string("x") + std::to_string(v.count);
      if (!sub.empty() && ty < maxY) {
        bfOut(g, sub, tx, ty, 0xC8C8C8, 12, tw);
        ty += 14;
      }
      std::string stat;
      if (v.level > 0) stat = bfItmText(vm, 39) + " " + std::to_string(v.level);
      if (v.atk > 0) {
        if (!stat.empty()) stat += "  ";
        stat += bfItmText(vm, 42) + " " + std::to_string(v.atk);
      }
      if (v.def > 0) {
        if (!stat.empty()) stat += "  ";
        stat += bfItmText(vm, 43) + " " + std::to_string(v.def);
      }
      if (!stat.empty() && ty < maxY) {
        bfOut(g, stat, tx, ty, 0x80FF80, 12, tw);
        ty += 14;
      }
      if ((v.hp > 0 || v.sp > 0) && ty < maxY) {
        std::string hs;
        if (v.hp > 0) hs = "HP " + std::to_string(v.hp);
        if (v.sp > 0) {
          if (!hs.empty()) hs += "  ";
          hs += "SP " + std::to_string(v.sp);
        }
        bfOut(g, hs, tx, ty, 0xFF8080, 12, tw);
        ty += 14;
      }
      if (v.refineMax >= 1 && ty < maxY) {
        const std::string rl = bfItmText(vm, 44) + " " + std::to_string(v.refine) +
                               "/" + std::to_string(v.refineMax);
        bfOut(g, rl, tx, ty, 0xC8C8C8, 12, tw);
        ty += 14;
      }
      if (v.ability > 0 && ty < maxY) {
        const std::string an = bfAbilityName(vm, v.ability);
        if (!an.empty()) {
          bfOut(g, (Platform::getCurrentLanguage() == "zh" ? "特殊：" : "Special: ") + an,
                tx, ty, 0x66E0FF, 12, tw);
          ty += 14;
        }
      }
      {
        std::string line;
        if (v.hasArmorClass && v.armorClass >= 0)
          line = bfItmText(vm, 56 + (v.armorClass > 0 ? 1 : 0));
        const std::string rn = bfRankName(vm, v.rank);
        if (!rn.empty()) {
          if (!line.empty()) line += "  ";
          line += rn;
        }
        if (!line.empty() && ty < maxY) {
          bfOut(g, line, tx, ty, 0xFFB060, 12, tw);
          ty += 14;
        }
      }
      if (v.setId >= 1 && v.setId <= 5 && ty < maxY) {
        const std::string sn = bfItmText(vm, 58 + v.setId);
        if (!sn.empty()) {
          bfOut(g, sn, tx, ty, 0xFF6060, 13, tw);
          ty += 15;
        }
      }
      {
        std::string bl;
        for (int i = 0; i < 5; ++i) {
          if (v.bonus[i] <= 0) continue;
          const std::string piece = bfItmText(vm, 45 + i) + " +" + std::to_string(v.bonus[i]);
          const std::string cand = bl.empty() ? piece : bl + "  " + piece;
          if (!bl.empty() && bfOutW(cand, 12) > tw) {
            if (ty < maxY) { bfOut(g, bl, tx, ty, 0x9FD8FF, 12, tw); ty += 13; }
            bl = piece;
          } else {
            bl = cand;
          }
        }
        if (!bl.empty() && ty < maxY) { bfOut(g, bl, tx, ty, 0x9FD8FF, 12, tw); ty += 13; }
      }
      if (v.isRecipe) {
        const RecipeData* rd = bfRecipeData(vm, v.id);
        if (rd) {
          for (int m = 0; m < 3 && ty + 12 <= maxY; ++m) {
            const int mt = rd->matType[m];
            const int mi = rd->matId[m];
            if (mt == 255 && mi == 255) continue;
            const ItemMeta* mat = bfItemMeta(vm, mt, mi);
            if (!mat) continue;
            const int owned = bfOwnedCountAll(vm, vec, mt, mi);
            const std::string line = mat->name + "  " + std::to_string(owned) + "/1";
            bfOut(g, line, tx, ty, 0xFFFFFF, 12, tw);
            ty += 13;
          }
        }
      } else if (!v.desc.empty()) {
        const int lines = (maxY - ty) / 13;
        if (lines > 0) {
          for (const auto& ln : bfWrap(v.desc, 12, tw, std::min(lines, 6))) {
            if (ty >= maxY) break;
            bfOut(g, ln, tx, ty, 0xB0B0B0, 12, tw);
            ty += 13;
          }
        }
      }
    }
  }

  if (L.wide) {
    // Sem referência à tecla 8: no Android/PC o botão virtual já mostra 返回.
    const std::string hint = (Platform::getCurrentLanguage() == "zh")
                                 ? "确定：选项    返回"
                                 : "Confirm: options    Back";
    bfOut(g, hint, L.x0 + (L.W - bfOutW(hint, 12)) / 2, L.y0 + L.H - 24, 0x9FA8B8, 12, L.W - 20);
  }

  g->setClip(0, 0, g_screenWidth, g_screenHeight);
}

// -------------------------------------------------------------
// aq: detalhes do livro de receita — mostra de onde vem cada material
// (monstros que soltam e/ou loja), em vez de repetir a lista de materiais.
// -------------------------------------------------------------
namespace {

struct MatSource {
  bool loaded = false;
  bool shop = false;
  std::vector<std::string> monsters;
};

std::unordered_map<int, MatSource> s_matSources;

ClassInfo* s_aqCls = nullptr;
FieldInfo* s_aqItem = nullptr;
Method* s_gWindowMethod = nullptr;
Method* s_bk5Aq = nullptr;
bool s_aqLooked = false;

void aqLookupStatic(VM& vm) {
  if (s_aqLooked) return;
  s_aqLooked = true;
  s_aqCls = vm.findClass("aq");
  ClassInfo* gCls = vm.findClass("g");
  ClassInfo* bkCls = vm.findClass("bk");
  if (s_aqCls) s_aqItem = vm.findField(s_aqCls, "a:Lcp;");
  if (gCls) s_gWindowMethod = vm.findMethod(gCls, "a:(Ljavax/microedition/lcdui/Graphics;II)V");
  if (bkCls) s_bk5Aq = vm.findMethod(bkCls, "a:(Ljavax/microedition/lcdui/Graphics;II[BI)V");
}

bool forshopHas(VM& vm, int type, int id) {
  std::vector<uint8_t> data = Platform::readAsset("itm/forshop");
  size_t pos = 0;
  while (pos + 2 < data.size()) {
    const int blen = data[pos];
    if (blen <= 0 || pos + 1 + (size_t)blen > data.size()) break;
    const int t = data[pos + 1];
    const int i = data[pos + 2];
    if (t == type && i == id) return true;
    pos += 1 + (size_t)blen;
  }
  return false;
}

const MatSource* matSource(VM& vm, int type, int id) {
  // Monstros vêm de enm/enm (localizado); refaz o cache ao trocar idioma.
  static std::string s_matSourceLang;
  const std::string lang = Platform::getCurrentLanguage();
  if (s_matSourceLang != lang) {
    s_matSources.clear();
    s_matSourceLang = lang;
  }
  const int key = (type << 8) | id;
  auto it = s_matSources.find(key);
  if (it != s_matSources.end()) return it->second.loaded ? &it->second : nullptr;
  MatSource src;
  aqLookupStatic(vm);
  src.shop = forshopHas(vm, type, id);
  // Lê /enm/enm direto: cada registro é [2B len]["1.03"][len nome][nome]...
  // O número de drops fica em 38+nameLen e a tabela (5 bytes/entrada) logo após.
  std::vector<uint8_t> data = Platform::readAsset("enm/enm");
  size_t pos = 0;
  while (pos + 2 < data.size()) {
    const int len = (data[pos] << 8) | data[pos + 1];
    pos += 2;
    if (len <= 0 || pos + (size_t)len > data.size()) break;
    const uint8_t* rec = data.data() + pos;
    if (len > 5) {
      const int nameLen = rec[4];
      if (5 + nameLen < len) {
        const std::string name(reinterpret_cast<const char*>(rec + 5), (size_t)nameLen);
        const int dropNumPos = 38 + nameLen;
        if (dropNumPos < len) {
          const int count = rec[dropNumPos];
          const int dropStart = dropNumPos + 1;
          bool matched = false;
          for (int j = 0; j < count; ++j) {
            const int off = dropStart + j * 5;
            if (off + 4 >= len) break;
            int et = rec[off];
            if (et == 29) et = 23;
            const int emin = rec[off + 1];
            const int emax = rec[off + 2];
            if (et == type && id >= emin && id <= emax) { matched = true; break; }
          }
          if (matched) {
            bool dup = false;
            for (const auto& n : src.monsters) if (n == name) { dup = true; break; }
            if (!dup) src.monsters.push_back(name);
            if (src.monsters.size() >= 2) break;  // cabe em uma linha de 190px
          }
        }
      }
    }
    pos += (size_t)len;
  }
  src.loaded = true;
  auto res = s_matSources.emplace(key, src);
  return res.first->second.loaded ? &res.first->second : nullptr;
}


}  // namespace

// -------------------------------------------------------------
// Guia de conjuntos (item 套装 do menu in-game).
// Reutiliza o mesmo estilo do menu principal: janela centralizada, faixas
// pretas, texto Noto Sans (suave). Lista os 5 conjuntos e, para cada peça,
// como obtê-la (drops de /enm/enm, loja /itm/forshop, missão e receita).
// -------------------------------------------------------------
namespace {
struct SetPieceInfo {
  int type;
  int id;
  const char* zh;
  const char* en;
};
struct SetInfo {
  const char* zh;
  const char* en;
  const SetPieceInfo* pieces;
  int count;
};

const SetPieceInfo kWindPieces[] = {
    {0, 17, "风挥剑", "Wind Brandish"},
    {3, 17, "风之爪", "Wind's Claw"},
    {5, 10, "风帽", "Wind Hat"},
    {6, 24, "风皮盔甲", "Wind Leather Armor"},
};
const SetPieceInfo kTerrorPieces[] = {
    {0, 23, "恐怖的剑", "Sword of Terror"},
    {3, 23, "恐怖的钉", "Nail of Terror"},
    {4, 23, "恐怖之锤", "Hammer of Terror"},
    {5, 18, "恐怖的头盔", "Helmet of Terror"},
    {6, 42, "恐怖的盔甲", "Armor of Terror"},
};
const SetPieceInfo kLionPieces[] = {
    {1, 18, "红狮斧", "Red Lion Axe"},
    {2, 18, "红狮子的剑", "Red Lion's Sword"},
    {5, 19, "红狮子头盔", "Red Lion Helmet"},
    {6, 43, "红狮子胸甲", "Red Lion's Breastplate"},
};
const SetPieceInfo kBeldichPieces[] = {
    {1, 24, "伯迪奇的斧头", "Berdiche's Axe"},
    {2, 24, "贝尔迪奇的剑", "Berdiche's Sword"},
    {5, 23, "贝尔迪奇的头盔", "Berdiche's Helmet"},
    {6, 44, "贝尔迪奇的长袍", "Berdiche's Garb"},
};
const SetPieceInfo kPhantomPieces[] = {
    {0, 32, "幻刀", "Phantom Blade"},
    {3, 32, "幻影奎德", "Phantom Quaid"},
    {4, 31, "幻影星锤", "Phantom Star"},
    {5, 26, "幽灵头盔", "Phantom Helm"},
    {6, 50, "幽灵皮革盔甲", "Phantom Leather Armor"},
};
const SetInfo kSetGuides[5] = {
    {"风之套装", "Wind Set", kWindPieces, 4},
    {"恐怖套装", "Terror Set", kTerrorPieces, 5},
    {"红狮子套装", "Red Lion Set", kLionPieces, 4},
    {"贝尔迪奇套装", "Berdiche Set", kBeldichPieces, 4},
    {"幻影套装", "Phantom Set", kPhantomPieces, 5},
};

struct GuideSource {
  bool shop = false;
  std::vector<std::string> monsters;
};
std::unordered_map<int, GuideSource> s_guideSources;

const GuideSource& guideItemSource(VM& vm, int type, int id) {
  static std::string s_guideSourceLang;
  const std::string lang = Platform::getCurrentLanguage();
  if (s_guideSourceLang != lang) {
    s_guideSources.clear();
    s_guideSourceLang = lang;
  }
  const int key = (type << 8) | id;
  auto it = s_guideSources.find(key);
  if (it != s_guideSources.end()) return it->second;
  GuideSource src;
  src.shop = forshopHas(vm, type, id);
  std::vector<uint8_t> data = Platform::readAsset("enm/enm");
  size_t pos = 0;
  while (pos + 2 < data.size()) {
    const int len = (data[pos] << 8) | data[pos + 1];
    pos += 2;
    if (len <= 0 || pos + (size_t)len > data.size()) break;
    const uint8_t* rec = data.data() + pos;
    if (len > 5) {
      const int nameLen = rec[4];
      if (5 + nameLen < len) {
        const std::string name(reinterpret_cast<const char*>(rec + 5), (size_t)nameLen);
        const int dropNumPos = 38 + nameLen;
        if (dropNumPos < len) {
          const int count = rec[dropNumPos];
          bool matched = false;
          for (int j = 0; j < count; ++j) {
            const int off = dropNumPos + 1 + j * 5;
            if (off + 4 >= len) break;
            int et = rec[off];
            if (et == 29) et = 23;
            if (et == type && id >= rec[off + 1] && id <= rec[off + 2]) { matched = true; break; }
          }
          if (matched) {
            bool dup = false;
            for (const auto& n : src.monsters) {
              if (n == name) { dup = true; break; }
            }
            if (!dup && src.monsters.size() < 6) src.monsters.push_back(name);
          }
        }
      }
    }
    pos += (size_t)len;
  }
  auto res = s_guideSources.emplace(key, std::move(src));
  return res.first->second;
}

void guideText(GraphicsObj* g, const std::string& s, int x, int y, uint32_t color,
               int size, int maxW) {
  if (s.empty()) return;
  const uint8_t* d = reinterpret_cast<const uint8_t*>(s.data());
  const size_t len = s.size();
  if (CjkFont::smoothAvailable()) {
    int pt = size;
    while (pt > 9 && CjkFont::measureSmoothWidth(d, len, pt) > maxW) --pt;
    g->setColor(color);
    CjkFont::drawSmooth(g, x, y, d, len, pt);
  } else {
    g->setColor(color);
    if (CjkFont::measureWidthScaled(d, len, 2) <= maxW) CjkFont::drawScaled(g, x, y, d, len, 2);
    else CjkFont::drawScaled(g, x, y, d, len, 1);
  }
}

std::vector<std::string> guideWrap(const std::string& s, int size, int maxW, int maxLines) {
  std::vector<std::string> lines;
  std::string cur;
  size_t i = 0;
  auto width = [&](const std::string& t) -> int {
    if (t.empty()) return 0;
    if (CjkFont::smoothAvailable())
      return CjkFont::measureSmoothWidth(reinterpret_cast<const uint8_t*>(t.data()), t.size(), size);
    return CjkFont::measureWidthScaled(reinterpret_cast<const uint8_t*>(t.data()), t.size(), 1);
  };
  while (i < s.size()) {
    size_t j = i + 1;
    const unsigned char c = (unsigned char)s[i];
    if ((c & 0xE0) == 0xC0) j = i + 2;
    else if ((c & 0xF0) == 0xE0) j = i + 3;
    else if ((c & 0xF8) == 0xF0) j = i + 4;
    if (j > s.size()) j = s.size();
    std::string cp = s.substr(i, j - i);
    if (!cur.empty() && width(cur + cp) > maxW) {
      lines.push_back(cur);
      cur = cp;
      if ((int)lines.size() >= maxLines) { cur.clear(); break; }
    } else {
      cur += cp;
    }
    i = j;
  }
  if (!cur.empty() && (int)lines.size() < maxLines) lines.push_back(cur);
  if (i < s.size() && !lines.empty()) lines.back() += "…";
  return lines;
}

std::string guideSourceText(VM& vm, const SetPieceInfo& p, bool zh) {
  const GuideSource& src = guideItemSource(vm, p.type, p.id);
  std::string out;
  if (!src.monsters.empty()) {
    out += zh ? "掉落：" : "Drops: ";
    const int n = std::min((int)src.monsters.size(), 3);
    for (int i = 0; i < n; ++i) {
      if (i) out += zh ? "、" : ", ";
      out += src.monsters[i];
    }
    if ((int)src.monsters.size() > n) out += zh ? " 等" : " etc";
  }
  auto append = [&](const std::string& part) {
    if (part.empty()) return;
    if (!out.empty()) out += "  ";
    out += part;
  };
  if (p.type == 5 && p.id == 18) {
    append(zh ? "任务：逮捕走私者路易丝（艾玛）" : "Quest: Arrest Louise (Emma)");
  }
  if (p.type == 0 && p.id == 17) append(zh ? "制作：风之挥击" : "Craft: Wind Brandish");
  if (p.type == 3 && p.id == 17) append(zh ? "制作：风之爪" : "Craft: Wind's Claw");
  if (src.shop) append(zh ? "商店" : "Shop");
  if (out.empty()) out = zh ? "暂无资料" : "No data";
  return out;
}
}  // namespace

static void drawSetGuide(VM& vm, GraphicsObj* g) {
  if (!g) return;
  const bool zh = (Platform::getCurrentLanguage() == "zh");
  const int sw = g_screenWidth;
  const int sh = g_screenHeight;

  // Retrato (Android 240x320) / janelas estreitas: uma coluna com abas no
  // topo. O layout largo de duas colunas deixava a coluna de detalhes com
  // menos de 50px e as fontes de 17px estouravam a tela.
  if (sw < 420) {
    const int W = std::min(sw - 8, 300);
    const int H = sh - 8;
    const int x = (sw - W) / 2;
    const int y = (sh - H) / 2;

    g->setClip(0, 0, sw, sh);
    g->setColor(0);
    g->fillRect(x - 2, y - 2, W + 4, H + 4);
    g->setColor(6970180);
    g->fillRect(x, y, W, H);
    g->setColor(0);
    g->fillRect(x, y, W, 24);
    g->fillRect(x, y + H - 4, W, 4);
    g->setColor(10193521);
    g->drawLine(x + 2, y, x + 2, y + H - 1);
    g->drawLine(x + W - 3, y, x + W - 3, y + H - 1);
    g->setColor(4009755);
    g->drawLine(x + 2, y + 24, x + W - 3, y + 24);

    const std::string title = zh ? "套装图鉴" : "SET GUIDE";
    {
      const int tw = CjkFont::smoothAvailable()
                         ? CjkFont::measureSmoothWidth(reinterpret_cast<const uint8_t*>(title.data()),
                                                       title.size(), 15)
                         : CjkFont::measureWidthScaled(reinterpret_cast<const uint8_t*>(title.data()),
                                                       title.size(), 2);
      guideText(g, title, x + (W - tw) / 2, y + 3, 0xFFFFFF, 15, W - 12);
    }

    // Cinco abas com nomes curtos (o nome completo não cabe em ~41px).
    static const char* kShortZh[5] = {"风", "恐怖", "红狮", "伯迪奇", "幻影"};
    static const char* kShortEn[5] = {"Wind", "Terror", "Lion", "Berdiche", "Phantom"};
    const int tabGap = 2;
    const int tabW = (W - 12 - tabGap * 4) / 5;
    const int tabX0 = x + (W - (tabW * 5 + tabGap * 4)) / 2;
    const int tabY = y + 27;
    const int tabH = 20;
    for (int i = 0; i < 5; ++i) {
      const int tx = tabX0 + i * (tabW + tabGap);
      const bool sel = (i == s_setGuideSel);
      g->setColor(sel ? 0x1A2634 : 0x000000);
      g->fillRect(tx, tabY, tabW, tabH);
      g->setColor(sel ? 0x4A6480 : 0x2A3A4A);
      g->drawRect(tx, tabY, tabW - 1, tabH - 1);
      guideText(g, zh ? kShortZh[i] : kShortEn[i], tx + 3, tabY + 3,
                sel ? 0xFFFFFF : 0xA0A0A0, 10, tabW - 4);
    }

    const SetInfo& si = kSetGuides[s_setGuideSel];
    const int rx = x + 10;
    const int rw = W - 20;
    int cy = tabY + tabH + 4;
    guideText(g, zh ? si.zh : si.en, rx, cy, 0xFFC040, 13, rw);
    cy += 15;
    const std::string effect = zh ? "头盔 + 武器 + 装甲：全属性 +2"
                                  : "Helm + Weapon + Armor -> all stats +2";
    for (const auto& ln : guideWrap(effect, 10, rw, 2)) {
      guideText(g, ln, rx, cy, 0x9FD0FF, 10, rw);
      cy += 12;
    }
    cy += 2;
    for (int i = 0; i < si.count && cy < y + H - 22; ++i) {
      const SetPieceInfo& p = si.pieces[i];
      guideText(g, zh ? p.zh : p.en, rx, cy, 0xFFFFFF, 12, rw);
      cy += 14;
      const std::string src = guideSourceText(vm, p, zh);
      for (const auto& ln : guideWrap(src, 10, rw - 8, 2)) {
        if (cy > y + H - 14) break;
        guideText(g, ln, rx + 8, cy, 0xC0C0C0, 10, rw - 8);
        cy += 11;
      }
      cy += 2;
    }

    const std::string hint = zh ? "左/右 切换套装    返回" : "Left/Right: set    Back";
    guideText(g, hint, x + 10, y + H - 15, 0x7F7F7F, 10, W - 20);
    g->setClip(0, 0, sw, sh);
    return;
  }

  const int W = std::min(520, sw - 20);
  const int H = std::min(300, sh - 12);
  const int x = (sw - W) / 2;
  const int y = (sh - H) / 2;

  g->setClip(0, 0, sw, sh);
  g->setColor(0);
  g->fillRect(x - 3, y - 3, W + 6, H + 6);
  g->setColor(6970180);
  g->fillRect(x, y, W, H);
  g->setColor(0);
  g->fillRect(x, y, W, 26);
  g->fillRect(x, y + H - 8, W, 8);
  g->setColor(10193521);
  g->drawLine(x + 2, y, x + 2, y + H - 1);
  g->drawLine(x + W - 3, y, x + W - 3, y + H - 1);
  g->setColor(4009755);
  g->drawLine(x + 2, y + 26, x + W - 3, y + 26);
  g->drawLine(x + 2, y + H - 8, x + W - 3, y + H - 8);

  const std::string title = zh ? "套装图鉴" : "SET GUIDE";
  {
    const int tw = CjkFont::smoothAvailable()
                       ? CjkFont::measureSmoothWidth(reinterpret_cast<const uint8_t*>(title.data()), title.size(), 18)
                       : CjkFont::measureWidthScaled(reinterpret_cast<const uint8_t*>(title.data()), title.size(), 2);
    guideText(g, title, x + (W - tw) / 2, y + 3, 0xFFFFFF, 18, W - 20);
  }

  const int listX = x + 12;
  const int listW = 140;
  const int listTop = y + 34;
  const int rowH = 30;
  for (int i = 0; i < 5; ++i) {
    const int ry = listTop + i * rowH;
    const bool sel = (i == s_setGuideSel);
    g->setColor(0);
    g->fillRect(listX, ry, listW, rowH - 2);
    guideText(g, zh ? kSetGuides[i].zh : kSetGuides[i].en, listX + 8, ry + 5,
              sel ? 0xFFFFFF : 0xB0B0B0, 17, listW - 12);
  }

  const SetInfo& si = kSetGuides[s_setGuideSel];
  const int rx = listX + listW + 14;
  const int rw = x + W - rx - 12;
  int cy = y + 34;
  guideText(g, zh ? "效果：头盔 + 武器 + 装甲，全属性 +2"
                  : "Bonus: Helm + Weapon + Armor -> all stats +2",
            rx, cy, 0x9FD0FF, 13, rw);
  cy += 22;
  for (int i = 0; i < si.count; ++i) {
    if (cy > y + H - 46) break;
    const SetPieceInfo& p = si.pieces[i];
    guideText(g, zh ? p.zh : p.en, rx, cy, 0xFFFFFF, 15, rw);
    cy += 17;
    const std::string src = guideSourceText(vm, p, zh);
    const std::vector<std::string> lines = guideWrap(src, 12, rw - 10, 2);
    for (const auto& ln : lines) {
      if (cy > y + H - 30) break;
      guideText(g, ln, rx + 10, cy, 0xC0C0C0, 12, rw - 10);
      cy += 14;
    }
    cy += 4;
  }

  const std::string hint = zh ? "上/下 选择套装    返回" : "Up/Down: select    Back";
  guideText(g, hint, x + 12, y + H - 20, 0x7F7F7F, 12, W - 24);
  g->setClip(0, 0, sw, sh);
}

static void aq_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  // Diálogo 物品详情 aberto a partir da lista/材料袋: inicia um novo grupo de
  // overlay. Sem isso os glifos da janela anterior (rodapé 确定：选项/返回
  // e os números de quantidade das pilhas) continuam no grupo e são
  // redesenhados por cima deste painel — resíduo branco sobre o diálogo.
  CjkFont::beginMenuOverlay();
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) { invokeClassOriginal(vm, "aq", kKey, args, ret); return; }
  aqLookupStatic(vm);
  bfEnsure(vm);
  if (!s_bf.ready) { invokeClassOriginal(vm, "aq", kKey, args, ret); return; }
  Instance* self = static_cast<Instance*>(selfObj);
  Object* item = s_aqItem ? bpFieldObj(self, s_aqItem) : nullptr;
  GraphicsObj* g = g_screenGraphics;
  if (!g) return;

  const int sw = g_screenWidth;
  const int sh = g_screenHeight;
  const int W = std::min(520, sw - 8);
  const int H = std::min(250, sh - 8);
  const int x0 = (sw - W) / 2;
  const int y0 = (sh - H) / 2;
  const bool showIcon = W >= 380;

  ItemView v;
  if (item && item->kind == K_INST) bfItemView(vm, static_cast<Instance*>(item), v);

  // Livro de receita: mostra também os dados do produto e de onde vêm os
  // materiais (drops de /enm/enm e loja /itm/forshop).
  const RecipeData* rd = nullptr;
  const ItemMeta* prodMeta = nullptr;
  if (v.isRecipe) {
    rd = bfRecipeData(vm, v.id);
    if (rd) prodMeta = bfItemMeta(vm, rd->prodType, rd->prodId);
    if (prodMeta) {
      if (!prodMeta->name.empty()) v.name = prodMeta->name;
      v.atk = prodMeta->atk;
      v.def = prodMeta->def;
      v.level = prodMeta->lv;
      v.rank = prodMeta->job;
      v.armorClass = prodMeta->armorType;
      v.rarity = prodMeta->rarity;
      v.setId = prodMeta->set;
      v.isEquip = rd->prodType <= 12;
      v.isWeapon = rd->prodType <= 4;
      v.hasArmorClass = rd->prodType >= 5 && rd->prodType <= 10;
    }
  }

  // Moldura no mesmo estilo dos demais menus nativos.
  g->setClip(0, 0, sw, sh);
  g->setColor(0);
  g->fillRect(x0 - 3, y0 - 3, W + 6, H + 6);
  g->setColor(6970180);
  g->fillRect(x0, y0, W, H);
  g->setColor(0);
  g->fillRect(x0, y0, W, 26);
  g->fillRect(x0, y0 + H - 8, W, 8);
  g->setColor(10193521);
  g->drawLine(x0 + 2, y0, x0 + 2, y0 + H - 1);
  g->drawLine(x0 + W - 3, y0, x0 + W - 3, y0 + H - 1);
  g->setColor(4009755);
  g->drawLine(x0 + 2, y0 + 26, x0 + W - 3, y0 + 26);
  g->drawLine(x0 + 2, y0 + H - 8, x0 + W - 3, y0 + H - 8);

  // Título = ck[22] 物品详情.
  {
    Object* ckTexts = ckTextTable(vm);
    Array* t = ckTexts ? tdfEntry(vm, ckTexts, 22) : nullptr;
    const std::string title = t ? bfArrayText(t) : std::string("物品详情");
    bfOut(g, title, x0 + (W - bfOutW(title, 18)) / 2, y0 + 4, 0xFFFFFF, 18, W - 20);
  }
  if (v.valid && v.rarity >= 0) {
    const std::string rar = bfRarityName(vm, v.rarity);
    if (!rar.empty())
      bfOut(g, rar, x0 + W - 12 - bfOutW(rar, 13), y0 + 6, bfRarityColor(v.rarity), 13, 100);
  }

  int tx = x0 + 12;
  int tw = W - 24;
  int ty = y0 + 32;
  const int maxY = y0 + H - 28;

  if (showIcon) {
    const int box = 84;
    const int bx = x0 + 16;
    const int by = y0 + 42;
    g->setColor(0);
    g->fillRect(bx, by, box, box);
    g->setColor(v.valid ? bfRarityColor(v.rarity) : 0x4A6480);
    g->drawRect(bx, by, box, box);
    if (v.valid) bfDrawIcon(vm, g, v.type, bx + 6, by + 6, box - 12);
    if (v.valid && v.count > 1) {
      const std::string cs = std::string("x") + std::to_string(v.count);
      bfOut(g, cs, bx + (box - bfOutW(cs, 13)) / 2, by + box + 4, 0xFFFFFF, 13, box);
    }
    tx = bx + box + 16;
    tw = x0 + W - 14 - tx;
  }

  if (!v.valid) {
    Object* comTexts = asTextTable(vm);
    Array* t = comTexts ? tdfEntry(vm, comTexts, 19) : nullptr;
    const std::string empty = t ? bfArrayText(t) : std::string("空槽位");
    bfOut(g, empty, tx, ty, 0x7F7F7F, 16, tw);
  } else {
    // Nome (cor da raridade), até 2 linhas.
    const int nameSize = showIcon ? 20 : 18;
    for (const auto& ln : bfWrap(v.name, nameSize, tw, 2)) {
      if (ty + nameSize > maxY) break;
      bfOut(g, ln, tx, ty, bfRarityColor(v.rarity), nameSize, tw);
      ty += nameSize + 2;
    }
    // Tipo - raridade.
    {
      std::string sub = bfTypeName(vm, v.type);
      const std::string rar = bfRarityName(vm, v.rarity);
      if (!rar.empty()) sub += (sub.empty() ? "" : " - ") + rar;
      if (!sub.empty() && ty < maxY) {
        bfOut(g, sub, tx, ty, 0xC8C8C8, 13, tw);
        ty += 15;
      }
    }
    // 等级 / ATK / DEF.
    {
      std::string stat;
      if (v.level > 0) stat = bfItmText(vm, 39) + " " + std::to_string(v.level);
      if (v.atk > 0) {
        if (!stat.empty()) stat += "  ";
        stat += bfItmText(vm, 42) + " " + std::to_string(v.atk);
      }
      if (v.def > 0) {
        if (!stat.empty()) stat += "  ";
        stat += bfItmText(vm, 43) + " " + std::to_string(v.def);
      }
      if (!stat.empty() && ty < maxY) {
        bfOut(g, stat, tx, ty, 0x80FF80, 14, tw);
        ty += 16;
      }
    }
    if ((v.hp > 0 || v.sp > 0) && ty < maxY) {
      std::string hs;
      if (v.hp > 0) hs = "HP " + std::to_string(v.hp);
      if (v.sp > 0) {
        if (!hs.empty()) hs += "  ";
        hs += "SP " + std::to_string(v.sp);
      }
      bfOut(g, hs, tx, ty, 0xFF8080, 13, tw);
      ty += 15;
    }
    if (v.refineMax >= 1 && ty < maxY) {
      const std::string rl = bfItmText(vm, 44) + " " + std::to_string(v.refine) +
                             "/" + std::to_string(v.refineMax);
      bfOut(g, rl, tx, ty, 0xC8C8C8, 13, tw);
      ty += 15;
    }
    if (v.ability > 0 && ty < maxY) {
      const std::string an = bfAbilityName(vm, v.ability);
      if (!an.empty()) {
        bfOut(g, (Platform::getCurrentLanguage() == "zh" ? "特殊：" : "Special: ") + an,
              tx, ty, 0x66E0FF, 13, tw);
        ty += 15;
      }
    }
    // Classe de armadura (leve/pesada) + posto exigido.
    {
      std::string line;
      if (v.hasArmorClass && v.armorClass >= 0)
        line = bfItmText(vm, 56 + (v.armorClass > 0 ? 1 : 0));
      const std::string rn = bfRankName(vm, v.rank);
      if (!rn.empty()) {
        if (!line.empty()) line += "  ";
        line += rn;
      }
      if (!line.empty() && ty < maxY) {
        bfOut(g, line, tx, ty, 0xFFB060, 13, tw);
        ty += 15;
      }
    }
    // Conjunto.
    if (v.setId >= 1 && v.setId <= 5) {
      if (ty < maxY) {
        const std::string sn = bfItmText(vm, 58 + v.setId);
        if (!sn.empty()) {
          bfOut(g, sn, tx, ty, 0xFF6060, 14, tw);
          ty += 16;
        }
      }
      // Efeito real do conjunto (b.n): capacete + arma + armadura do mesmo
      // p.c → +2 em todos os cinco atributos.
      if (ty < maxY) {
        bfOut(g, Platform::getCurrentLanguage() == "zh"
                       ? "套装效果：集齐头盔、武器、装甲，全属性 +2"
                       : "Set: Helm + Weapon + Armor, all stats +2",
              tx, ty, 0xA0A8B0, 12, tw);
        ty += 14;
      }
    }
    // Bônus aleatórios (p.i).
    {
      std::string bl;
      for (int i = 0; i < 5; ++i) {
        if (v.bonus[i] <= 0) continue;
        const std::string piece = bfItmText(vm, 45 + i) + " +" + std::to_string(v.bonus[i]);
        const std::string cand = bl.empty() ? piece : bl + "  " + piece;
        if (!bl.empty() && bfOutW(cand, 13) > tw) {
          if (ty < maxY) { bfOut(g, bl, tx, ty, 0x9FD8FF, 13, tw); ty += 15; }
          bl = piece;
        } else {
          bl = cand;
        }
      }
      if (!bl.empty() && ty < maxY) { bfOut(g, bl, tx, ty, 0x9FD8FF, 13, tw); ty += 15; }
    }

    if (v.isRecipe) {
      // Materiais + origem (drops/loja).
      const int maxX = x0 + W - 14;
      bool anyMat = false;
      for (int m = 0; m < 3 && ty + 15 <= maxY; ++m) {
        const int mt = rd ? rd->matType[m] : 255;
        const int mi = rd ? rd->matId[m] : 255;
        if (mt == 255 && mi == 255) continue;
        const ItemMeta* mat = bfItemMeta(vm, mt, mi);
        if (!mat) continue;
        const MatSource* src = matSource(vm, mt, mi);
        int cx = tx;
        bfOut(g, mat->name, cx, ty, 0xFFFFFF, 13, maxX - cx);
        cx += bfOutW(mat->name, 13);
        // O renderizador suave ignora espaços iniciais de cada string; a folga
        // é aplicada no avanço (antes "BladeDrops:" ficava colado em inglês).
        const bool zhAq = (Platform::getCurrentLanguage() == "zh");
        const int labelGap = 7;
        cx += labelGap;
        const std::string label = zhAq ? "掉落：" : "Drops: ";
        bfOut(g, label, cx, ty, 0x9FB0C8, 12, maxX - cx);
        cx += bfOutW(label, 12);
        const std::string shopSuffix = zhAq ? "·商店" : "·Shop";
        const int suffixW =
            (src && src->shop) ? (labelGap + bfOutW(shopSuffix, 12)) : 0;
        if (src && !src->monsters.empty()) {
          std::string joined;
          for (const auto& mn : src->monsters) {
            const std::string piece = (joined.empty() ? "" : ",") + mn;
            if (cx + bfOutW(joined + piece, 12) + suffixW > maxX) break;
            joined += piece;
          }
          if (!joined.empty()) {
            bfOut(g, joined, cx, ty, 0x80FF80, 12, maxX - cx);
            cx += bfOutW(joined, 12);
          }
        } else {
          const std::string none =
              (Platform::getCurrentLanguage() == "zh") ? "无资料" : "No data";
          bfOut(g, none, cx, ty, 0x8A8A8A, 12, maxX - cx);
          cx += bfOutW(none, 12);
        }
        if (src && src->shop && cx + labelGap + bfOutW(shopSuffix, 12) <= maxX) {
          cx += labelGap;
          bfOut(g, shopSuffix, cx, ty, 0xFFB060, 12, maxX - cx);
        }
        ty += 16;
        anyMat = true;
      }
      if (!anyMat) {
        const std::string none =
            (Platform::getCurrentLanguage() == "zh") ? "无材料信息" : "No material info";
        bfOut(g, none, tx, ty, 0x7F7F7F, 13, tw);
      }
    } else if (!v.desc.empty()) {
      const int lines = (maxY - ty) / 14;
      if (lines > 0) {
        for (const auto& ln : bfWrap(v.desc, 13, tw, std::min(lines, 6))) {
          if (ty >= maxY) break;
          bfOut(g, ln, tx, ty, 0xB0B0B0, 13, tw);
          ty += 14;
        }
      }
    }
  }

  const std::string hint = (Platform::getCurrentLanguage() == "zh") ? "返回" : "Back";
  bfOut(g, hint, x0 + (W - bfOutW(hint, 12)) / 2, y0 + H - 22, 0x9FA8B8, 12, W - 20);

  g->setClip(0, 0, sw, sh);
}

static void bf_cursor_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "b:(II)V";
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) { invokeClassOriginal(vm, "bf", kKey, args, ret); return; }
  bfEnsure(vm);
  if (!s_bf.ready) { invokeClassOriginal(vm, "bf", kKey, args, ret); return; }
  Instance* self = static_cast<Instance*>(selfObj);
  GraphicsObj* g = g_screenGraphics;
  if (!g) return;
  const BfLayout L = bfLayout();
  const int h = netGetByte(self, s_bf.fh);
  const int row = h / 9;
  const int col = h % 9;
  if (row < 0 || row > 6 || col < 0 || col > 8) return;
  const int cx = L.gridX + col * L.cellW;
  const int cy = L.gridY + row * L.cellH;
  g->setColor(0xFFFFFF);
  g->drawRect(cx, cy, L.cellW, L.cellH);
  g->setColor(0x9FD8FF);
  g->drawRect(cx + 1, cy + 1, L.cellW - 2, L.cellH - 2);
}

// -------------------------------------------------------------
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
  FieldInfo* bdForceHud = nullptr;     // bd.a:Z (var_boolean_a, redesenho total)
  FieldInfo* bFlashHp = nullptr;       // b.a:S
  FieldInfo* bFlashSp = nullptr;       // b.b:S
  FieldInfo* asFlashImgs = nullptr;    // as.g:[Ljavax/microedition/lcdui/Image;
  FieldInfo* bdTarget = nullptr;       // bd.a:Lag; (alvo atual)
  FieldInfo* bdTargetImg = nullptr;    // bd.a:Ljavax/microedition/lcdui/Image; (caixa antiga)
  FieldInfo* bdColors = nullptr;       // bd.a:[I (cor por elemento)
  ClassInfo* agCls = nullptr;
  ClassInfo* ayCls = nullptr;
  FieldInfo* agType = nullptr;         // ag.a:Lay;
  FieldInfo* agHpMax = nullptr;        // ag.a:S
  FieldInfo* agHpCur = nullptr;        // ag.b:S
  FieldInfo* agLevel = nullptr;        // ag.m:B
  FieldInfo* agState = nullptr;        // ag.s:B (herdado de bb)
  FieldInfo* ayName = nullptr;         // ay.a:[B
  FieldInfo* ayColor = nullptr;        // ay.f:B
  Method* ciSelect = nullptr;          // ci.b()V
  Method* ciCurrent = nullptr;         // ci.a()Lcp;
  Method* bdSkillSlot = nullptr;       // bd.d(BII)V
  FieldInfo* uSkills = nullptr;        // u.j:[B (4 slots)
  FieldInfo* uCooldowns = nullptr;     // u.a:[I (cooldown por slot)
  FieldInfo* bCg = nullptr;            // b.a:Lcg; (classe/profissão)
  FieldInfo* cgIcons = nullptr;        // cg.j:[B (ids de ícone das habilidades)
  FieldInfo* cgTotals = nullptr;       // cg.a:[S (tempo total)
  FieldInfo* asPotionSheet = nullptr;  // as.q (folha de ícones de poção)
  FieldInfo* asSkillSheet = nullptr;   // as.u (folha de ícones de skill)
  FieldInfo* asAbilityIcons = nullptr; // as.i:[L...Image; (ícones de habilidade)
  Method* bSkillTotal = nullptr;       // b.a:(I)S (tempo total de skill comum)
  Method* bdIcon = nullptr;            // bd.a(IIB)V
  Method* fNum = nullptr;              // f.a(Graphics;IIIII)V
};

HudCache s_hud;

// Texto do último aviso (item/ouro obtido). Capturado em bd.a:([BII)V para
// ser redesenhado maior que a imagem original de 16px.
std::vector<uint8_t> s_pickupText;

// Popups de dano/MISS ancorados nas barras de HP (jogador e alvo).
struct DamagePopup {
  int value = 0;
  bool miss = false;
  int timer = 0;
};
DamagePopup s_popupPlayer;
DamagePopup s_popupEnemy;
int s_enemyBoxX = 0, s_enemyBoxW = 0;
bool s_enemyBoxVisible = false;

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
  s_hud.bdForceHud = vm.findField(bdCls, "a:Z");
  s_hud.bFlashHp = vm.findField(bCls, "a:S");
  s_hud.bFlashSp = vm.findField(bCls, "b:S");
  s_hud.asFlashImgs = vm.findField(asCls, "g:[Ljavax/microedition/lcdui/Image;");
  ClassInfo* agCls = vm.findClass("ag");
  ClassInfo* ayCls = vm.findClass("ay");
  s_hud.agCls = agCls;
  s_hud.ayCls = ayCls;
  s_hud.bdTarget = vm.findField(bdCls, "a:Lag;");
  s_hud.bdTargetImg = vm.findField(bdCls, "a:Ljavax/microedition/lcdui/Image;");
  s_hud.bdColors = vm.findField(bdCls, "a:[I");
  if (agCls) {
    s_hud.agType = vm.findField(agCls, "a:Lay;");
    s_hud.agHpMax = vm.findField(agCls, "a:S");
    s_hud.agHpCur = vm.findField(agCls, "b:S");
    s_hud.agLevel = vm.findField(agCls, "m:B");
    s_hud.agState = vm.findField(agCls, "s:B");
  }
  if (ayCls) {
    s_hud.ayName = vm.findField(ayCls, "a:[B");
    s_hud.ayColor = vm.findField(ayCls, "f:B");
  }
  s_hud.ciSelect = vm.findMethod(ciCls, "b:()V");
  s_hud.ciCurrent = vm.findMethod(ciCls, "a:()Lcp;");
  s_hud.bdSkillSlot = vm.findMethod(bdCls, "d:(BII)V");
  s_hud.uSkills = vm.findField(uCls, "j:[B");
  s_hud.uCooldowns = vm.findField(uCls, "a:[I");
  s_hud.bCg = vm.findField(bCls, "a:Lcg;");
  ClassInfo* cgCls = vm.findClass("cg");
  if (cgCls) {
    s_hud.cgIcons = vm.findField(cgCls, "j:[B");
    s_hud.cgTotals = vm.findField(cgCls, "a:[S");
  }
  s_hud.asPotionSheet = vm.findField(asCls, "q:Ljavax/microedition/lcdui/Image;");
  s_hud.asSkillSheet = vm.findField(asCls, "u:Ljavax/microedition/lcdui/Image;");
  s_hud.asAbilityIcons = vm.findField(asCls, "i:[Ljavax/microedition/lcdui/Image;");
  s_hud.bSkillTotal = vm.findMethod(bCls, "a:(I)S");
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

// Liga bd.var_boolean_a (redesenho total da HUD). O bytecode original só
// desenha os ícones de skill "prontos" (cooldown < 0) nesse modo; ele zera a
// flag no fim de bd.d()V, então é preciso religá-la antes das nossas chamadas.
void hudForceRedraw() {
  if (s_hud.bdCls && s_hud.bdForceHud && s_hud.bdForceHud->index >= 0 &&
      s_hud.bdForceHud->index < (int)s_hud.bdCls->statics.size()) {
    s_hud.bdCls->statics[s_hud.bdForceHud->index].i = 1;
  }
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

// Texto de popup (dano/MISS) em negrito com contorno preto, centralizado em
// centerX. O contorno de 8 direções + o "negrito" 2x2 destacam o número do
// cenário, que é bastante colorido.
void hudPopupText(GraphicsObj* g, int centerX, int y, const std::string& text,
                  uint32_t color, int size) {
  if (!g || text.empty()) return;
  const uint8_t* tb = reinterpret_cast<const uint8_t*>(text.data());
  const size_t tl = text.size();
  const bool smooth = CjkFont::smoothAvailable();
  const int w = smooth ? CjkFont::measureSmoothWidth(tb, tl, size) : bpTextWidth(text);
  const int x = centerX - w / 2;
  auto drawAt = [&](int dx, int dy, uint32_t col) {
    if (smooth) {
      g->setColor(col);
      CjkFont::drawSmooth(g, x + dx, y + dy, tb, tl, size);
    } else {
      bpText(g, x + dx, y + dy, text, col);
    }
  };
  static const int kOutline[8][2] = {
      {-1, -1}, {0, -1}, {1, -1}, {-1, 0},
      {1, 0},   {-1, 1}, {0, 1},  {1, 1},
  };
  for (const auto& o : kOutline) drawAt(o[0], o[1], 0x000000);
  // Negrito: desenha o glifo em um bloco 2x2.
  drawAt(0, 0, color);
  drawAt(1, 0, color);
  drawAt(0, 1, color);
  drawAt(1, 1, color);
}

// Desenha uma região de imagem ampliada (nearest) com alpha blending.
// keyBlack: ignora pixels pretos (fundo preto dos sprites de poção).
void hudDrawImageScaled(GraphicsObj* g, ImageObj* img, int sx, int sy, int sw, int sh,
                        int dx, int dy, int dw, int dh, bool keyBlack = false) {
  if (!g || !img || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
  if (sx < 0 || sy < 0 || sx + sw > img->width || sy + sh > img->height) return;
  int tW = g->target ? g->target->width : g_screenWidth;
  int tH = g->target ? g->target->height : g_screenHeight;
  uint32_t* dst = g->target ? g->target->pixels.data() : g_screenBuffer;
  if (!dst) return;
  const int clipX0 = g->clipX, clipY0 = g->clipY;
  const int clipX1 = g->clipX + g->clipW, clipY1 = g->clipY + g->clipH;
  const int tx = g->transX, ty = g->transY;
  for (int y = 0; y < dh; ++y) {
    const int py = dy + y + ty;
    if (py < clipY0 || py >= clipY1 || py < 0 || py >= tH) continue;
    const int srcY = sy + (int)((long long)y * sh / dh);
    const uint32_t* srcLine = img->pixels.data() + (size_t)srcY * img->width;
    uint32_t* dstLine = dst + (size_t)py * tW;
    for (int x = 0; x < dw; ++x) {
      const int px = dx + x + tx;
      if (px < clipX0 || px >= clipX1 || px < 0 || px >= tW) continue;
      const int srcX = sx + (int)((long long)x * sw / dw);
      const uint32_t p = srcLine[srcX];
      if (keyBlack && (p & 0xFFFFFF) == 0) continue;
      const uint32_t a = (p >> 24) & 0xFF;
      if (a == 0) continue;
      if (a == 255) { dstLine[px] = p; continue; }
      const uint32_t dp = dstLine[px];
      const uint32_t sr = (p >> 16) & 0xFF, sg = (p >> 8) & 0xFF, sb = p & 0xFF;
      const uint32_t dr = (dp >> 16) & 0xFF, dg = (dp >> 8) & 0xFF, db = dp & 0xFF;
      const uint32_t inv = 255 - a;
      dstLine[px] = 0xFF000000u | (((sr * a + dr * inv) / 255) << 16) |
                    (((sg * a + dg * inv) / 255) << 8) | ((sb * a + db * inv) / 255);
    }
  }
}

// Caixa do alvo (canto superior direito): nome em 16px (fonte suave), nivel,
// ponto de cor do elemento e barra de HP de 12px com valor e porcentagem.
// elemColor 0 = sem ponto; oldW = largura da caixa antiga (para cobri-la).
void hudDrawEnemyBox(GraphicsObj* g, int sw, const std::string& name,
                     int level, int hpCur, int hpMax,
                     uint32_t elemColor, int oldW) {
  if (!g || name.empty()) return;
  const bool smooth = CjkFont::smoothAvailable();
  // Em retrato a caixa do alvo original (mínimo 200px de 240) ocupava quase
  // a tela toda; usa fonte e barra menores e um mínimo de 136px.
  const bool compact = sw < 420;
  const int padX = compact ? 6 : 8;
  const uint8_t* nb = reinterpret_cast<const uint8_t*>(name.data());
  const size_t nl = name.size();
  const std::string lv = "Lv " + std::to_string(level);
  const uint8_t* lb = reinterpret_cast<const uint8_t*>(lv.data());
  const size_t ll = lv.size();
  const int nameSize = smooth ? (compact ? 12 : 16) : 12;
  const int lvSize = smooth ? (compact ? 9 : 12) : 8;
  const int nameW = smooth ? CjkFont::measureSmoothWidth(nb, nl, nameSize) : bpTextWidth(name);
  const int lvW = smooth ? CjkFont::measureSmoothWidth(lb, ll, lvSize) : bpTextWidth(lv);
  const int lvGap = compact ? 5 : 8;
  int W = std::max(compact ? 136 : 200, padX + nameW + lvGap + lvW + padX);
  W = std::max(W, oldW + 4);
  W = std::min(W, sw - (compact ? 12 : 8));
  if (compact) W = std::min(W, 190);
  const int H = compact ? 34 : 46;
  const int x = sw - W;
  const int y = 0;
  s_enemyBoxX = x;
  s_enemyBoxW = W;
  s_enemyBoxVisible = true;

  g->setClip(0, 0, sw, g_screenHeight);
  g->setColor(0x000000);
  g->fillRect(x, y, W, H);
  g->setColor(0x4A6480);
  g->drawRect(x, y, W - 1, H - 1);

  // Nome (clipado se nao couber ao lado do nivel).
  const int nameY = y + (compact ? 3 : 6);
  const int lvX = x + W - padX - lvW;
  const int nameMax = std::max(0, lvX - lvGap - (x + padX));
  g->setClip(x + padX, y + 3, nameMax, compact ? 16 : 22);
  g->setColor(0xFFFFFF);
  if (smooth) CjkFont::drawSmooth(g, x + padX, nameY, nb, nl, nameSize);
  else bpText(g, x + padX, nameY, name, 0xFFFFFF);

  // Nivel a direita.
  g->setClip(0, 0, sw, g_screenHeight);
  g->setColor(0xC8C8C8);
  if (smooth) CjkFont::drawSmooth(g, lvX, y + (compact ? 4 : 9), lb, ll, lvSize);
  else bpText(g, lvX, y + (compact ? 4 : 9), lv, 0xC8C8C8);

  // Ponto da cor do elemento.
  if (elemColor != 0) {
    const int dotS = compact ? 5 : 6;
    const int dotX = x + padX + std::min(nameW, nameMax) + (compact ? 4 : 6);
    if (dotX + dotS <= lvX - 4) {
      g->setColor(elemColor & 0xFFFFFF);
      g->fillRect(dotX, y + (compact ? 8 : 12), dotS, dotS);
    }
  }

  // Barra de HP (12px no layout largo, 10px no retrato) com valor e
  // porcentagem dentro.
  const int bx = x + padX;
  const int by = y + (compact ? 20 : 28);
  const int bw = W - padX * 2;
  const int bh = compact ? 10 : 12;
  hudBarFrame(g, bx, by, bw, bh, hpCur, hpMax,
              0x5A2A2A, 0x2A0E0E, 0xE03A3A, 0xFF9C9C);
  int pct = (hpMax > 0) ? (int)((long long)hpCur * 100 / hpMax) : 0;
  if (pct < 0) pct = 0;
  char buf[64];
  snprintf(buf, sizeof(buf), "%d/%d %d%%", hpCur, hpMax, pct);
  const std::string hs(buf);
  const uint8_t* hb = reinterpret_cast<const uint8_t*>(hs.data());
  const int valSize = compact ? 9 : 12;
  const int hw = smooth ? CjkFont::measureSmoothWidth(hb, hs.size(), valSize) : bpTextWidth(hs);
  const int htx = bx + bw - 4 - hw;
  const int hty = by + (compact ? -1 : 0);
  if (smooth) {
    g->setColor(0x000000);
    CjkFont::drawSmooth(g, htx + 1, hty + 1, hb, hs.size(), valSize);
    g->setColor(0xFFFFFF);
    CjkFont::drawSmooth(g, htx, hty, hb, hs.size(), valSize);
  } else {
    bpText(g, htx + 1, hty + 1, hs, 0x000000);
    bpText(g, htx, hty, hs, 0xFFFFFF);
  }
  g->setClip(0, 0, sw, g_screenHeight);
}

// Valor dentro da barra: "atual/máx pct%" alinhado à direita, com sombra de
// 1px para continuar legível tanto sobre o preenchimento quanto no trilho.
void hudBarValue(GraphicsObj* g, int x, int y, int w, int cur, int max) {
  int pct = (max > 0) ? (int)((long long)cur * 100 / max) : 0;
  if (pct < 0) pct = 0;
  char buf[48];
  snprintf(buf, sizeof(buf), "%d/%d %d%%", cur, max, pct);
  std::string s(buf);
  int tw = bpTextWidth(s);
  int tx = x + w - 4 - tw;
  if (tx < x + 3) tx = x + 3;
  bpText(g, tx + 1, y + 1, s, 0x000000);  // sombra
  bpText(g, tx, y, s, 0xFFFFFF);
}

// '#' 5x5 no mesmo estilo dos dígitos pequenos do HUD (badge roxo-escuro
// 0x3F1F3F com glifo branco): dica de que a tecla '#' troca a poção rápida
// (keyPressed # = ci.void_b()).
void hudHashGlyph(GraphicsObj* g, int x, int y) {
  static const uint8_t rows[5] = {0x0A, 0x1F, 0x0A, 0x1F, 0x0A};
  g->setColor(0x3F1F3F);
  g->fillRect(x, y, 5, 5);
  g->setColor(0xFFFFFF);
  for (int r = 0; r < 5; ++r)
    for (int c = 0; c < 5; ++c)
      if (rows[r] & (1 << (4 - c))) g->fillRect(x + c, y + r, 1, 1);
}

// Etiqueta de tecla no estilo dos dígitos do HUD (fundo roxo 0x3F1F3F,
// glifo branco). No PC substitui os números do teclado J2ME (1/3/7/9/0/#)
// pelas teclas reais do teclado (U/O/K/L, R, T).
[[maybe_unused]] void hudKeyBadge(GraphicsObj* g, int centerX, int y,
                                  const uint8_t rows[5]) {
  const int x = centerX - 3;
  g->setColor(0x3F1F3F);
  g->fillRect(x, y, 7, 7);
  g->setColor(0xFFFFFF);
  for (int r = 0; r < 5; ++r)
    for (int c = 0; c < 5; ++c)
      if (rows[r] & (1 << (4 - c))) g->fillRect(x + 1 + c, y + 1 + r, 1, 1);
}

}  // namespace

// Aviso de item/ouro: guarda o texto e mantém a imagem original (coberta
// pela HUD) para preservar contadores/flags do bytecode.
static void bd_message_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:([BII)V";
  if (args[1].o && args[1].o->kind == K_ARRAY) {
    Array* a = static_cast<Array*>(args[1].o);
    s_pickupText.assign(a->data.begin(), a->data.end());
  } else {
    s_pickupText.clear();
  }
  invokeClassOriginal(vm, "bd", kKey, args, ret);
}

// Registra o efeito bh no ator e captura os popups de dano/MISS:
// bh(-4) = dano/cura no jogador, bh(-5) = dano no monstro,
// bh(-1) = MISS do jogador (esquiva), bh(-2) = MISS do monstro.
static void bb_add_effect_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "b:(Lbt;)V";
  static ClassInfo* bhCls = nullptr;
  static FieldInfo* fType = nullptr;
  static FieldInfo* fValue = nullptr;
  static ClassInfo* uCls = nullptr;
  static FieldInfo* fPlayer = nullptr;
  if (!bhCls) {
    bhCls = vm.findClass("bh");
    if (bhCls) {
      fType = vm.findField(bhCls, "c:B");
      fValue = vm.findField(bhCls, "b:I");
    }
    uCls = vm.findClass("u");
    if (uCls) fPlayer = vm.findField(uCls, "a:Lb;");
  }
  Object* owner = args[0].o;
  Object* eff = args[1].o;
  if (bhCls && owner && eff && eff->kind == K_INST && vm.isInstance(eff, bhCls)) {
    Instance* bh = static_cast<Instance*>(eff);
    const int type = (signed char)hudInt(bh, fType);
    Object* playerObj = nullptr;
    if (uCls && fPlayer && fPlayer->index >= 0 &&
        fPlayer->index < (int)uCls->statics.size())
      playerObj = uCls->statics[fPlayer->index].o;
    const bool playerSide = (owner == playerObj);
    if (type == -4 || type == -5) {
      DamagePopup& p = playerSide ? s_popupPlayer : s_popupEnemy;
      p.value = hudInt(bh, fValue);
      p.miss = false;
      p.timer = 45;
    } else if (type == -1 || type == -2) {
      DamagePopup& p = playerSide ? s_popupPlayer : s_popupEnemy;
      p.value = 0;
      p.miss = true;
      p.timer = 45;
    }
  }
  invokeClassOriginal(vm, "bb", kKey, args, ret);
}

// Suprime o desenho dos popups que foram movidos para as barras de HP.
// Outros tipos de bh (ícones de status) continuam desenhando normalmente.
static void bh_draw_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "a:(II)V";
  static ClassInfo* bhCls = nullptr;
  static FieldInfo* fType = nullptr;
  if (!bhCls) {
    bhCls = vm.findClass("bh");
    if (bhCls) fType = vm.findField(bhCls, "c:B");
  }
  Object* self = args[0].o;
  if (self && self->kind == K_INST) {
    const int type = (signed char)hudInt(static_cast<Instance*>(self), fType);
    if (type == -4 || type == -5 || type == -1 || type == -2) return;
  }
  invokeClassOriginal(vm, "bh", kKey, args, ret);
}

// Fundo antigo (touros + faixas): neutralizado.
static void bd_hud_bg_native(VM&, Value*, Value*) {
}

static void bd_hud_native(VM& vm, Value* args, Value* ret) {
  static const char* kKey = "d:()V";

  // Redesenho real do HUD: substitui os glifos persistentes do rodapé.
  CjkFont::beginHudOverlay();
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

  // Força o redesenho total da HUD original (bd.var_boolean_a). Sem isso, o
  // bytecode só desenha os ícones de skill em estado "pronto" (cooldown < 0)
  // nos quadros de redesenho; como a faixa nova repinta o rodapé todo frame,
  // os ícones prontos sumiriam (durante o cooldown eles são redesenhados
  // sempre, por isso continuavam visíveis).
  hudForceRedraw();

  invokeClassOriginal(vm, "bd", kKey, args, ret);
  GraphicsObj* g = g_screenGraphics;
  if (!g || !s_hud.ready) return;

  Object* playerObj = hudStaticObj(s_hud.uCls, s_hud.uPlayer);
  Object* invObj = hudStaticObj(s_hud.uCls, s_hud.uInv);
  if (!playerObj || playerObj->kind != K_INST) return;
  Instance* player = static_cast<Instance*>(playerObj);

  const int sw = netStaticInt(vm, "bw", "g:I");
  const int sh = netStaticInt(vm, "bw", "h:I");
  // Retrato (Android 240x320): as barras ocupam a largura inteira e os slots
  // de skill viram uma linha compacta embaixo. No layout horizontal eles
  // dividiam a mesma linha e as barras ficavam com ~87px de 240.
  const bool narrowHud = sw < 420;
  const int hudH = narrowHud ? 66 : 46;
  const int top = sh - hudH;
  const int slot = narrowHud ? 17 : 26;
  const int slotGap = narrowHud ? 6 : 5;
  const int skillAreaW = slot * 4 + slotGap * 3;
  const int potionGap = 8;
  const int blockW = skillAreaW + potionGap + slot;
  // Bloco centralizado: em telas largas (Android/16:9) o conteúdo não pode
  // encostar nas bordas, pois os controles virtuais ocupam os cantos.
  const int hudW = narrowHud ? sw - 12 : std::min(sw - 16, 380);
  const int blockX = (sw - hudW) >> 1;
  const int rightX = narrowHud ? (sw - blockW) / 2 : blockX + hudW - blockW;
  const int barX = blockX;
  const int barW = narrowHud ? hudW : hudW - blockW - 14;
  const int slotY = top + (narrowHud ? 39 : 3);
  const int labelY = slotY + slot + (narrowHud ? 1 : 2);
  s_enemyBoxVisible = false;

  g->setClip(0, 0, sw, sh);
  g->setColor(0x000000);
  g->fillRect(0, top, sw, hudH);
  g->setColor(0x2A3A4A);
  g->drawLine(0, top, sw, top);
  g->setColor(0x101820);
  g->drawLine(0, top + 1, sw, top + 1);

  // Barras: HP (vermelho), SP (azul) e EXP (violeta), cada uma com o valor
  // atual/máximo e a porcentagem desenhados dentro da barra.
  const int hpCur = hudInt(player, s_hud.fHpCur);
  const int hpMax = hudInt(player, s_hud.fHpMax);
  const int spCur = hudInt(player, s_hud.fSpCur);
  const int spMax = hudInt(player, s_hud.fSpMax);
  const int expCur = hudInt(player, s_hud.fExpCur);
  const int expMax = hudInt(player, s_hud.fExpMax);
  const int barH = narrowHud ? 11 : 12;
  const int barY0 = top + (narrowHud ? 2 : 3);
  const int barStep = narrowHud ? 12 : 14;

  hudBarFrame(g, barX, barY0, barW, barH, hpCur, hpMax,
              0x5A2A2A, 0x2A0E0E, 0xE03A3A, 0xFF9C9C);
  hudBarValue(g, barX, barY0 - 1, barW, hpCur, hpMax);

  hudBarFrame(g, barX, barY0 + barStep, barW, barH, spCur, spMax,
              0x35505F, 0x121A2E, 0x3E86FF, 0xC0D8FF);
  hudBarValue(g, barX, barY0 + barStep - 1, barW, spCur, spMax);

  hudBarFrame(g, barX, barY0 + barStep * 2, barW, barH, expCur, expMax,
              0x4A3A6A, 0x141024, 0x8A6AE0, 0xD8C8FF);
  hudBarValue(g, barX, barY0 + barStep * 2 - 1, barW, expCur, expMax);

  // Quatro slots de skill (teclas originais 1/3/7/9). Os ícones 12x12 são
  // desenhados ampliados 2x (24x24) para preencher a caixa de 26px.
  [[maybe_unused]] static const int kSkillKeys[4] = {1, 3, 7, 9};
  for (int i = 0; i < 4; ++i)
    hudSlotBox(g, rightX + i * (slot + slotGap), slotY, slot, slot);

  // Poção rápida (tecla 0).
  const int px = rightX + skillAreaW + potionGap;
  hudSlotBox(g, px, slotY, slot, slot);

  // Dados de skills/poções vindos da VM.
  Array* skillArr = nullptr;
  Array* cdArr = nullptr;
  if (s_hud.uSkills) {
    Object* o = hudStaticObj(s_hud.uCls, s_hud.uSkills);
    if (o && o->kind == K_ARRAY) skillArr = static_cast<Array*>(o);
  }
  if (s_hud.uCooldowns) {
    Object* o = hudStaticObj(s_hud.uCls, s_hud.uCooldowns);
    if (o && o->kind == K_ARRAY) cdArr = static_cast<Array*>(o);
  }
  Instance* cgInst = nullptr;
  if (s_hud.bCg) {
    Value* cv = hudField(player, s_hud.bCg);
    if (cv && cv->o && cv->o->kind == K_INST) cgInst = static_cast<Instance*>(cv->o);
  }
  Instance* asInst = nullptr;
  ImageObj* potionSheet = nullptr;
  if (s_hud.asCls) {
    FieldInfo* asSelf = vm.findField(s_hud.asCls, "a:Las;");
    Object* ao = asSelf ? hudStaticObj(s_hud.asCls, asSelf) : nullptr;
    if (ao && ao->kind == K_INST) asInst = static_cast<Instance*>(ao);
    Object* po = hudStaticObj(s_hud.asCls, s_hud.asPotionSheet);
    if (po && po->kind == K_IMAGE) potionSheet = static_cast<ImageObj*>(po);
  }
  ImageObj* skillSheet = nullptr;
  Array* abilityIcons = nullptr;
  if (asInst) {
    Value* iv = hudField(asInst, s_hud.asSkillSheet);
    if (iv && iv->o && iv->o->kind == K_IMAGE) skillSheet = static_cast<ImageObj*>(iv->o);
    Value* ia = hudField(asInst, s_hud.asAbilityIcons);
    if (ia && ia->o && ia->o->kind == K_ARRAY) abilityIcons = static_cast<Array*>(ia->o);
  }
  const int iconSize = slot - 2;  // interior de 24px (moldura de 1px)
  for (int i = 0; i < 4; ++i) {
    const int bx = rightX + i * (slot + slotGap);
    const int ix = bx + 1;
    const int iy = slotY + 1;
    if (skillArr && i < skillArr->len) {
      const int val = (signed char)skillArr->as<int8_t>()[i];
      if (val >= 0) {
        const bool ability = val / 10 > 0;
        const int idx = ability ? (val % 10) : (val - 1);
        int cd = 0;
        if (cdArr && i < cdArr->len) cd = cdArr->as<int32_t>()[i];
        ImageObj* icon = nullptr;
        int srcX = 0;
        if (ability) {
          // O bytecode usa cg.j[idx] como id do ícone em as.i (bd.c:(BII)V),
          // não o índice da definição da habilidade.
          int iconId = -1;
          if (cgInst && s_hud.cgIcons) {
            Value* iv = hudField(cgInst, s_hud.cgIcons);
            if (iv && iv->o && iv->o->kind == K_ARRAY) {
              Array* ia = static_cast<Array*>(iv->o);
              if (idx >= 0 && idx < ia->len) iconId = (signed char)ia->as<int8_t>()[idx];
            }
          }
          if (abilityIcons && iconId >= 0 && iconId < abilityIcons->len) {
            Object* io = abilityIcons->refs()[iconId];
            if (io && io->kind == K_IMAGE) icon = static_cast<ImageObj*>(io);
          }
        } else {
          icon = skillSheet;
          srcX = idx * 12;
        }
        if (icon && srcX >= 0 && srcX + 12 <= icon->width && 12 <= icon->height) {
          hudDrawImageScaled(g, icon, srcX, 0, 12, 12, ix, iy, iconSize, iconSize);
        }
        if (cd > 0) {
          // Cooldown: máscara preta sólida na fração restante (topo).
          int total = 0;
          if (ability) {
            if (cgInst && s_hud.cgTotals) {
              Value* tv = hudField(cgInst, s_hud.cgTotals);
              if (tv && tv->o && tv->o->kind == K_ARRAY) {
                Array* ta = static_cast<Array*>(tv->o);
                if (idx >= 0 && idx < ta->len) total = ta->as<int16_t>()[idx];
              }
            }
          } else if (s_hud.bSkillTotal && playerObj) {
            Value a2[1]; a2[0].i = idx; Value r2[2];
            vm.invokeVirtual(playerObj, "a:(I)S", a2, 1, r2);
            total = r2[0].i;
          }
          if (total < 1) total = 1;
          int oh = (int)((long long)iconSize * cd / total);
          if (oh < 1) oh = 1;
          if (oh > iconSize) oh = iconSize;
          g->setColor(0x000000);
          g->fillRect(ix, iy, iconSize, oh);
        }
      }
    }
#if !defined(__ANDROID__) && !defined(__SWITCH__)
    // PC: mostra as teclas do teclado (U/O/K/L) em vez dos números do J2ME.
    static const uint8_t kPcSkillKeys[4][5] = {
        {0x11, 0x11, 0x11, 0x11, 0x0E},  // U
        {0x0E, 0x11, 0x11, 0x11, 0x0E},  // O
        {0x11, 0x12, 0x1C, 0x12, 0x11},  // K
        {0x10, 0x10, 0x10, 0x10, 0x1F},  // L
    };
    hudKeyBadge(g, bx + slot / 2, labelY, kPcSkillKeys[i]);
#else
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
      // f.a termina restaurando o clip da HUD original (0,0,bw.g,bw.h-26 = 294).
      // Sem repor o clip cheio, os ícones dos slots seguintes (3/7/9) são cortados
      // no rodapé: em retrato somem por completo (slotY=294+) e em paisagem
      // perdem as últimas linhas, parecendo "meio preto" após o cooldown.
      g->setClip(0, 0, sw, sh);
    }
#endif
  }

  // Ícone e contagem da poção (ícone 12x12 desenhado 2x).
  if (invObj && invObj->kind == K_INST) {
    Instance* ci = static_cast<Instance*>(invObj);
#if defined(HL_DEV_SCREENSHOTS)
    // Teste dev: injeta uma poção (tipo 24) na mochila para validar o ícone.
    if (std::getenv("HL_DEBUG_POTION")) {
      static bool injected = false;
      if (!injected) {
        FieldInfo* vecF = vm.findField(ci->cls, "a:Ljava/util/Vector;");
        ClassInfo* cpCls = vm.findClass("cp");
        Method* factory = cpCls ? vm.findMethod(cpCls, "a:(BBZZ)Lcp;") : nullptr;
        if (vecF && factory) {
          Value fa[4]; fa[0].i = 24; fa[1].i = 0; fa[2].i = 1; fa[3].i = 0;
          Value fr[2];
          vm.invokeRaw(factory, fa, fr);
          Object* cpObj = fr[0].o;
          Value* vv = hudField(ci, vecF);
          if (cpObj && cpObj->kind == K_INST && vv && vv->o && vv->o->kind == K_VECTOR) {
            Value* cv = hudField(static_cast<Instance*>(cpObj), s_hud.cpCount);
            if (cv) cv->i = 5;
            static_cast<Vec*>(vv->o)->v.push_back(cpObj);
            injected = true;
          }
        }
      }
    }
    // Teste dev: injeta uma arma (tipo 0, id 0) na mochila para validar a
    // lista de equipamentos e os rótulos ATK/DEF traduzidos.
    if (std::getenv("HL_DEBUG_EQUIP")) {
      static bool injectedEquip = false;
      if (!injectedEquip) {
        FieldInfo* vecF = vm.findField(ci->cls, "a:Ljava/util/Vector;");
        ClassInfo* cpCls = vm.findClass("cp");
        Method* factory = cpCls ? vm.findMethod(cpCls, "a:(BBZZ)Lcp;") : nullptr;
        if (vecF && factory) {
          Value fa[4]; fa[0].i = 0; fa[1].i = 0; fa[2].i = 1; fa[3].i = 0;
          Value fr[2];
          vm.invokeRaw(factory, fa, fr);
          Object* cpObj = fr[0].o;
          Value* vv = hudField(ci, vecF);
          if (cpObj && cpObj->kind == K_INST && vv && vv->o && vv->o->kind == K_VECTOR) {
            static_cast<Vec*>(vv->o)->v.push_back(cpObj);
            injectedEquip = true;
            printf("[devequip] arma tipo 0 id 0 injetada\n");
          }
        }
      }
    }
    // Teste dev: injeta um livro de receita (tipo 23, id 0) com quantidade 2
    // no início da mochila para validar o diálogo 物品详情 (aq) e o resíduo
    // do rodapé/contadores da lista.
    if (std::getenv("HL_DEBUG_RECIPE")) {
      static bool injectedRecipe = false;
      if (!injectedRecipe) {
        FieldInfo* vecF = vm.findField(ci->cls, "a:Ljava/util/Vector;");
        ClassInfo* cpCls = vm.findClass("cp");
        Method* factory = cpCls ? vm.findMethod(cpCls, "a:(BBZZ)Lcp;") : nullptr;
        if (vecF && factory) {
          Value fa[4]; fa[0].i = 23; fa[1].i = 0; fa[2].i = 1; fa[3].i = 0;
          Value fr[2];
          vm.invokeRaw(factory, fa, fr);
          Object* cpObj = fr[0].o;
          Value* vv = hudField(ci, vecF);
          if (cpObj && cpObj->kind == K_INST && vv && vv->o && vv->o->kind == K_VECTOR) {
            Value* cv = hudField(static_cast<Instance*>(cpObj), s_hud.cpCount);
            if (cv) cv->i = 2;
            Vec* vec = static_cast<Vec*>(vv->o);
            vec->v.insert(vec->v.begin(), cpObj);
            injectedRecipe = true;
            printf("[devrecipe] livro tipo 23 id 0 x2 injetado\n");
          }
        }
      }
    }
#endif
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
    if (cp) {
      const int type = hudInt(static_cast<Instance*>(cp), s_hud.cpType);
      if (potionSheet) {
        const int row = (type < 8) ? type : (type - 1);
        if (row >= 0 && 12 <= potionSheet->width && row * 12 + 12 <= potionSheet->height) {
          // Zoom leve (28x28, recortado no interior de 24px) para o frasco
          // preencher melhor o slot; o fundo preto do sprite é ignorado.
          g->setClip(px + 1, slotY + 1, iconSize, iconSize);
          hudDrawImageScaled(g, potionSheet, 0, row * 12, 12, 12,
                             px + 1 - 2, slotY + 1 - 2, iconSize + 4, iconSize + 4, true);
          g->setClip(0, 0, sw, sh);
        }
      }
      const int cnt = hudInt(static_cast<Instance*>(cp), s_hud.cpCount);
      if (cnt > 1 && s_hud.fNum) {
        Value na[6];
        na[0].o = g;
        na[1].i = cnt;
        na[2].i = px + slot - 3;
        na[3].i = slotY + slot - 9;
        na[4].i = 8;  // RIGHT
        na[5].i = 0;
        Value nr[2];
        vm.invokeRaw(s_hud.fNum, na, nr);
      }
    } else {
      // Slot vazio (pilha acabou / nada atribuído): X cinza, para deixar claro
      // que não é um cooldown preto.
      g->setColor(0x3A4E64);
      g->drawLine(px + 6, slotY + 6, px + slot - 6, slotY + slot - 6);
      g->drawLine(px + slot - 6, slotY + 6, px + 6, slotY + slot - 6);
    }
  }
#if !defined(__ANDROID__) && !defined(__SWITCH__)
  // PC: T troca a poção rápida, R usa. Substitui "#" + "0" do teclado J2ME.
  // O contador da poção usa f.a, que deixa o clip em sh-26 (294): as
  // etiquetas ficam em labelY=305 e sumiriam sem repor o clip cheio.
  static const uint8_t kPcKeyT[5] = {0x1F, 0x04, 0x04, 0x04, 0x04};
  static const uint8_t kPcKeyR[5] = {0x1E, 0x11, 0x1E, 0x14, 0x11};
  g->setClip(0, 0, sw, sh);
  // No retrato o slot tem 17px: aproxima o T para as duas etiquetas caberem.
  hudKeyBadge(g, px + (narrowHud ? 4 : 6), labelY, kPcKeyT);
  hudKeyBadge(g, px + slot / 2 + (narrowHud ? 4 : 3), labelY, kPcKeyR);
#else
  if (s_hud.fNum) {
    Value na[6];
    na[0].o = g;
    na[1].i = 0;
    na[2].i = px + slot / 2 + 3;
    na[3].i = labelY;
    na[4].i = 1;
    na[5].i = 0;
    Value nr[2];
    vm.invokeRaw(s_hud.fNum, na, nr);
  }
  // Dica "#" (troca de poção). f.a restaura o clip para sh-26; volta ao
  // clip cheio antes de desenhar a etiqueta na parte inferior da faixa.
  g->setClip(0, 0, sw, sh);
  hudHashGlyph(g, px + 4, labelY + 1);
#endif

#if defined(HL_DEV_SCREENSHOTS)
  // Teste dev dos badges/aviso (sem depender de level-up ou drop).
  if (std::getenv("HL_DEBUG_POINTS")) {
    Value* sv = hudField(player, s_hud.bFlashHp);
    Value* kv = hudField(player, s_hud.bFlashSp);
    if (sv) sv->i = 3;
    if (kv) kv->i = 2;
  }
  if (std::getenv("HL_DEBUG_MSG") && self) {
    static int tick = 0;
    if ((tick++ % 20) == 0) {
      const std::string msg =
          "\xE8\x8E\xB7\xE5\xBE\x97 "
          "\xE9\xBB\x91\xE6\x9A\x97\xE6\x9D\x80\xE6\x89\x8B\xE7\x9A\x84\xE5\x89\x91";
      s_pickupText.assign(msg.begin(), msg.end());
      Array* arr = vm.newArray('B', (int)msg.size());
      std::memcpy(arr->data.data(), msg.data(), msg.size());
      ClassInfo* bdCls = vm.findClass("bd");
      Method* m = bdCls ? vm.findMethod(bdCls, "a:([BII)V") : nullptr;
      if (m) {
        Value a[4]; a[0].o = self; a[1].o = arr; a[2].i = 16; a[3].i = 0;
        Value r[2];
        vm.invokeRaw(m, a, r);
      }
    }
  }
#endif

  // Avisos (item/ouro obtido): texto ampliado (18px) numa caixa preta acima
  // da faixa; a imagem original de 16px fica coberta pela faixa.
  g->setClip(0, 0, sw, sh);
  if (!tipSuppressed && self && s_hud.bdTipFrames) {
    Value* frames = hudField(self, s_hud.bdTipFrames);
    if (frames && frames->i > 0) {
      const int tipX = netStaticInt(vm, "bw", "i:I");
      if (!s_pickupText.empty() && CjkFont::smoothAvailable()) {
        const uint8_t* tb = s_pickupText.data();
        const size_t tl = s_pickupText.size();
        int ts = 18;
        int tw = CjkFont::measureSmoothWidth(tb, tl, ts);
        if (tw > sw - 64) { ts = 16; tw = CjkFont::measureSmoothWidth(tb, tl, ts); }
        if (tw > sw - 64) { ts = 14; tw = CjkFont::measureSmoothWidth(tb, tl, ts); }
        const int bw = std::min(tw + 24, sw - 16);
        const int bh = ts + 10;
        const int bx = tipX - bw / 2;
        const int by = top - 4 - bh;
        g->setColor(0x000000);
        g->fillRect(bx, by, bw, bh);
        g->setColor(0x4A6480);
        g->drawRect(bx, by, bw - 1, bh - 1);
        g->setClip(bx + 2, by + 1, bw - 4, bh - 2);
        g->setColor(0xFFFFFF);
        CjkFont::drawSmooth(g, bx + (bw - tw) / 2, by + 4, tb, tl, ts);
        g->setClip(0, 0, sw, sh);
      } else {
        Value* iv = hudField(self, s_hud.bdTipImg);
        Object* img = iv ? iv->o : nullptr;
        if (img && img->kind == K_IMAGE) {
          ImageObj* io = static_cast<ImageObj*>(img);
          g->drawImage(io, tipX, top - 2 - io->height, 17);  // TOP | HCENTER
        }
      }
    }
  }

  // Badges grandes dos pontos disponíveis. O original desenhava dois ícones
  // pequenos e piscantes: b.a:S = pontos de atributo (dourado) e b.b:S =
  // pontos de skill (azul). Ficam visíveis enquanto houver pontos.
  if (self && player) {
    Value* statv = hudField(player, s_hud.bFlashHp);
    Value* skillv = hudField(player, s_hud.bFlashSp);
    Object* arrObj = hudStaticObj(s_hud.asCls, s_hud.asFlashImgs);
    Array* arr = (arrObj && arrObj->kind == K_ARRAY) ? static_cast<Array*>(arrObj) : nullptr;
    int bx = blockX;
    const int badgeY = top - 4 - 26;
    auto drawBadge = [&](Object* imgObj, int count, uint32_t border) {
      if (count <= 0) return;
      g->setClip(0, 0, sw, sh);
      g->setColor(0x000000);
      g->fillRect(bx, badgeY, 26, 26);
      g->setColor(border);
      g->drawRect(bx, badgeY, 25, 25);
      if (imgObj && imgObj->kind == K_IMAGE) {
        ImageObj* io = static_cast<ImageObj*>(imgObj);
        hudDrawImageScaled(g, io, 0, 0, io->width, io->height,
                           bx + 3, badgeY + 3, 20, 20);
      }
      if (s_hud.fNum) {
        Value na[6];
        na[0].o = g; na[1].i = count; na[2].i = bx + 23; na[3].i = badgeY + 18;
        na[4].i = 8; na[5].i = 0;
        Value nr[2];
        vm.invokeRaw(s_hud.fNum, na, nr);
      }
      bx += 30;
    };
    drawBadge(arr && arr->len > 0 ? arr->refs()[0] : nullptr,
              statv ? statv->i : 0, 0xFFC040);
    drawBadge(arr && arr->len > 1 ? arr->refs()[1] : nullptr,
              skillv ? skillv->i : 0, 0x60A0FF);
  }

  // -----------------------------------------------------------
  // Caixa do alvo (canto superior direito) ampliada: nome em 16px, nivel,
  // cor do elemento e barra de HP de 12px com valor/porcentagem. Substitui
  // a caixa original de 28px de altura (barra de 2px) do bytecode.
  // -----------------------------------------------------------
  if (self && s_hud.agCls && s_hud.bdTarget) {
    Value* tv = hudField(self, s_hud.bdTarget);
    Object* tgt = tv ? tv->o : nullptr;
    if (tgt && tgt->kind == K_INST && vm.isInstance(tgt, s_hud.agCls)) {
      Instance* ag = static_cast<Instance*>(tgt);
      if (hudInt(ag, s_hud.agState) != 7) {
        std::string name;
        int colorIdx = -1;
        Value* av = hudField(ag, s_hud.agType);
        Object* ayObj = av ? av->o : nullptr;
        if (ayObj && ayObj->kind == K_INST) {
          Instance* ay = static_cast<Instance*>(ayObj);
          Value* nv = hudField(ay, s_hud.ayName);
          if (nv && nv->o && nv->o->kind == K_ARRAY) {
            Array* na = static_cast<Array*>(nv->o);
            name.assign(reinterpret_cast<const char*>(na->data.data()), na->data.size());
          }
          colorIdx = hudInt(ay, s_hud.ayColor);
        }
        uint32_t elemColor = 0;
        if (colorIdx >= 0 && s_hud.bdColors) {
          Object* co = hudStaticObj(s_hud.bdCls, s_hud.bdColors);
          if (co && co->kind == K_ARRAY) {
            Array* ca = static_cast<Array*>(co);
            if (colorIdx < ca->len && ca->type == 'I')
              elemColor = (uint32_t)ca->as<int32_t>()[colorIdx];
          }
        }
        int oldW = 0;
        if (s_hud.bdTargetImg) {
          Value* iv = hudField(self, s_hud.bdTargetImg);
          if (iv && iv->o && iv->o->kind == K_IMAGE)
            oldW = static_cast<ImageObj*>(iv->o)->width;
        }
        hudDrawEnemyBox(g, sw, name, hudInt(ag, s_hud.agLevel),
                        hudInt(ag, s_hud.agHpCur), hudInt(ag, s_hud.agHpMax),
                        elemColor, oldW);
      }
    }
  }
#if defined(HL_DEV_SCREENSHOTS)
  // Teste dev: caixa de exemplo sem combate (HL_DEBUG_ENEMY=1).
  if (std::getenv("HL_DEBUG_ENEMY")) {
    hudDrawEnemyBox(g, sw, "\xE5\xB8\x9D\xE5\x9B\xBD\xE6\xB3\x95\xE5\xB8\x88\xE5\x85\xB5",
                    12, 321, 456, 0x80FF80, 0);
  }
#endif

#if defined(HL_DEV_SCREENSHOTS)
  if (std::getenv("HL_DEBUG_POPUP")) {
    s_popupPlayer.value = 37;
    s_popupPlayer.miss = false;
    s_popupPlayer.timer = 45;
    s_popupEnemy.value = 123;
    s_popupEnemy.miss = false;
    s_popupEnemy.timer = 45;
  }
#endif

  // Popups de dano/MISS ancorados nas barras de HP (substituem os números
  // que o original desenhava flutuando sobre os personagens).
  g->setClip(0, 0, sw, sh);
  if (s_popupPlayer.timer > 0) {
    const std::string txt =
        s_popupPlayer.miss ? "MISS" : ("-" + std::to_string(s_popupPlayer.value));
    hudPopupText(g, barX + barW / 2, top - 24, txt,
                 s_popupPlayer.miss ? 0xD8D8D8 : 0xE01818, 16);
    --s_popupPlayer.timer;
  }
  if (s_popupEnemy.timer > 0) {
    const std::string txt =
        s_popupEnemy.miss ? "MISS" : ("-" + std::to_string(s_popupEnemy.value));
    const int cx = s_enemyBoxVisible ? (s_enemyBoxX + s_enemyBoxW / 2) : (sw - 100);
    const int cy = s_enemyBoxVisible ? 48 : 8;
    hudPopupText(g, cx, cy, txt, s_popupEnemy.miss ? 0xD8D8D8 : 0xFFB000, 16);
    --s_popupEnemy.timer;
  }
  g->setClip(0, 0, sw, sh);
}

// -------------------------------------------------------------
// Minimapa (ah.h:()V). O original desenha cada tile do mapa como um quadrado
// de 2x2 px, deixando o minimapa minúsculo (ex.: 60x60 numa tela 240x320).
// Aqui o tile é dimensionado para o mapa ocupar a maior área possível abaixo
// da faixa com o nome, limitado a 16px por tile.
// -------------------------------------------------------------
static void ah_minimap_native(VM& vm, Value* args, Value* ret) {
  (void)ret;
  Object* selfObj = args[0].o;
  GraphicsObj* g = g_screenGraphics;
  if (!selfObj || selfObj->kind != K_INST || !g) return;
  Instance* self = static_cast<Instance*>(selfObj);

  static bool looked = false;
  static ClassInfo* ahCls = nullptr;
  static ClassInfo* bwCls = nullptr;
  static ClassInfo* uCls = nullptr;
  static FieldInfo* fDimW = nullptr;
  static FieldInfo* fDimH = nullptr;
  static FieldInfo* fGrid = nullptr;
  static FieldInfo* fName = nullptr;
  static FieldInfo* fType = nullptr;
  static FieldInfo* fColors = nullptr;
  static FieldInfo* fGroups = nullptr;
  static FieldInfo* fBwW = nullptr;
  static FieldInfo* fBwH = nullptr;
  static FieldInfo* fBlink = nullptr;
  static FieldInfo* fPlayer = nullptr;
  static FieldInfo* fPH = nullptr;
  static FieldInfo* fPI = nullptr;
  static Method* fVisited = nullptr;
  if (!looked) {
    looked = true;
    ahCls = vm.findClass("ah");
    if (ahCls) {
      fDimW = vm.findField(ahCls, "d:B");
      fDimH = vm.findField(ahCls, "e:B");
      fGrid = vm.findField(ahCls, "c:[[B");
      fName = vm.findField(ahCls, "i:[B");
      fType = vm.findField(ahCls, "c:B");
      fColors = vm.findField(ahCls, "a:[I");
      fGroups = vm.findField(ahCls, "a:[Ljava/lang/Object;");
    }
    bwCls = vm.findClass("bw");
    if (bwCls) {
      fBwW = vm.findField(bwCls, "g:I");
      fBwH = vm.findField(bwCls, "h:I");
      fBlink = vm.findField(bwCls, "l:I");
    }
    uCls = vm.findClass("u");
    if (uCls) fPlayer = vm.findField(uCls, "a:Lb;");
    ClassInfo* bCls = vm.findClass("b");
    if (bCls) {
      fPH = vm.findField(bCls, "h:B");
      fPI = vm.findField(bCls, "i:B");
    }
    ClassInfo* aeCls = vm.findClass("ae");
    // Nome canônico do javap: `ae.a:(B)Z` (o CFR o renomeia para
    // boolean_a, mas o .class só tem `a`).
    if (aeCls) fVisited = vm.findMethod(aeCls, "a:(B)Z");
  }
  if (!ahCls || !fGrid || !fDimW || !fDimH) return;

  auto staticOf = [](ClassInfo* cls, FieldInfo* f) -> Value* {
    if (!cls || !f || !f->isStatic || f->index < 0 || f->index >= (int)cls->statics.size())
      return nullptr;
    return &cls->statics[f->index];
  };
  Value* dimWv = staticOf(ahCls, fDimW);
  Value* dimHv = staticOf(ahCls, fDimH);
  if (!dimWv || !dimHv) return;
  const int mw = dimWv->i;
  const int mh = dimHv->i;
  if (mw <= 0 || mh <= 0) return;

  Value* gv = (fGrid->index >= 0 && fGrid->index < (int)self->f.size()) ? &self->f[fGrid->index] : nullptr;
  Object* go = gv ? gv->o : nullptr;
  if (!go || go->kind != K_ARRAY) return;
  Array* grid = static_cast<Array*>(go);

  Value* bwWv = staticOf(bwCls, fBwW);
  Value* bwHv = staticOf(bwCls, fBwH);
  const int sw = bwWv ? bwWv->i : g_screenWidth;
  const int sh = bwHv ? bwHv->i : g_screenHeight;
  if (sw <= 0 || sh <= 0) return;

  clearUiTransform(g);
  g->setClip(0, 0, sw, sh);

  const bool narrow = sw < 420;
  const int titleH = narrow ? 22 : 24;
  const int titleSize = narrow ? 15 : 18;

  // O minimapa é um overlay: o mapa principal continua visível em volta.
  // Só a faixa do título e o retângulo do minimapa são pintados.
  g->setColor(0x000000);
  g->fillRect(0, 0, sw, titleH);

  // Faixa com o nome do mapa (mesmo estilo da faixa de troca de mapa).
  Value* nvv = (fName && fName->index >= 0 && fName->index < (int)self->f.size())
                   ? &self->f[fName->index] : nullptr;
  if (nvv && nvv->o && nvv->o->kind == K_ARRAY) {
    Array* na = static_cast<Array*>(nvv->o);
    if (!na->data.empty()) {
      const uint8_t* nb = reinterpret_cast<const uint8_t*>(na->data.data());
      const size_t nl = na->data.size();
      int tw = 0;
      if (CjkFont::smoothAvailable()) {
        tw = CjkFont::measureSmoothWidth(nb, nl, titleSize);
        g->setColor(0xFFFFFF);
        CjkFont::drawSmooth(g, (sw - tw) / 2, 3, nb, nl, titleSize);
      } else {
        std::string ns(reinterpret_cast<const char*>(na->data.data()), na->data.size());
        tw = bpTextWidth(ns);
        bpText(g, (sw - tw) / 2, 3, ns, 0xFFFFFF);
      }
    }
  }
  g->setColor(14663551);
  g->drawLine(0, titleH - 1, sw, titleH - 1);
  g->setColor(0x2A3A4A);
  g->drawLine(0, titleH - 3, sw, titleH - 3);

  // Escala: grande o bastante para ler, mas deixando o mapa principal
  // visível em volta (margens de ~32px no retrato e ~48px no widescreen).
  int maxDim = narrow ? std::min(sw - 64, sh - titleH - 96)
                      : std::min(sw - 96, sh - titleH - 96);
  if (maxDim < 32) maxDim = std::max(16, std::min(sw - 8, sh - titleH - 8));
  int cell = std::min(maxDim / mw, maxDim / mh);
  if (cell < 1) cell = 1;
  if (cell > 16) cell = 16;
  const int mapW = mw * cell;
  const int mapH = mh * cell;
  const int mapX = (sw - mapW) / 2;
  const int mapY = titleH + std::max(2, (sh - titleH - mapH) / 2);

  g->setColor(0x000000);
  g->fillRect(mapX - 3, mapY - 3, mapW + 6, mapH + 6);
  g->setColor(0x4A6480);
  g->drawRect(mapX - 2, mapY - 2, mapW + 4, mapH + 4);

  // Cores do terreno (mesma tabela do original).
  static const int32_t kFallbackColors[6] = {
      0xBFBFBF, 0x3F3F3F, 12451641, 1588281, 0xBFBFDF, 0x5F5F3F};
  const int32_t* cols = kFallbackColors;
  Value* cov = staticOf(ahCls, fColors);
  Object* co = cov ? cov->o : nullptr;
  if (co && co->kind == K_ARRAY) {
    Array* ca = static_cast<Array*>(co);
    if (ca->type == 'I' && ca->len >= 6) cols = ca->as<int32_t>();
  }

  int n9 = 2;
  const int mapType = (fType && fType->index >= 0 && fType->index < (int)self->f.size())
                          ? self->f[fType->index].i : -1;
  if (mapType == 0 || mapType == 2) n9 = 0;
  else if (mapType == 1 || mapType == 6) n9 = 1;

  int groupCount = 0;
  Value* gav = staticOf(ahCls, fGroups);
  Object* ga = gav ? gav->o : nullptr;
  if (ga && ga->kind == K_ARRAY) groupCount = static_cast<Array*>(ga)->len;

  // Cache por valor de tile: ae.a:(B)Z percorre os grupos de warp e seria
  // chamado centenas de vezes por quadro sem necessidade.
  unsigned char visited[128] = {0};  // 0 = desconhecido, 1 = falso, 2 = verdadeiro
  auto isVisited = [&](int av) -> bool {
    if (av < 1 || av > 127) return false;
    if (visited[av] != 0) return visited[av] == 2;
    bool res = false;
    if (fVisited && av - 1 < groupCount) {
      Value va[1];
      va[0].i = av;
      Value vr[2];
      try {
        vm.invoke(fVisited, va, vr);
        res = vr[0].i != 0;
      } catch (JavaThrow&) {
        res = false;
      }
    }
    visited[av] = res ? 2 : 1;
    return res;
  };

  for (int r = 0; r < mh && r < grid->len; ++r) {
    Object* ro = grid->refs()[r];
    if (!ro || ro->kind != K_ARRAY) continue;
    Array* row = static_cast<Array*>(ro);
    if (row->type != 'B') continue;
    const int8_t* cells = row->as<int8_t>();
    const int n = std::min(mw, (int)row->data.size());
    const int py = mapY + r * cell;
    for (int c = 0; c < n; ++c) {
      const int v = cells[c];
      int32_t color = (v < 0) ? cols[n9 * 2 + 1] : cols[n9 * 2];
      if (v != 0 && v != -128 && isVisited(v < 0 ? -v : v)) color = 0x397DFF;
      g->setColor((uint32_t)color);
      g->fillRect(mapX + c * cell, py, cell, cell);
    }
  }

  // Jogador: quadrado vermelho piscante (mesmo contador bw.l do original).
  Value* bv = staticOf(bwCls, fBlink);
  const int blink = bv ? bv->i : 0;
  Value* pv = staticOf(uCls, fPlayer);
  Object* po = pv ? pv->o : nullptr;
  if (po && po->kind == K_INST && fPH && fPI) {
    Instance* pl = static_cast<Instance*>(po);
    const int ph = (fPH->index >= 0 && fPH->index < (int)pl->f.size()) ? pl->f[fPH->index].i : 0;
    const int pi = (fPI->index >= 0 && fPI->index < (int)pl->f.size()) ? pl->f[fPI->index].i : 0;
    if (ph >= 0 && ph < mw && pi >= 0 && pi < mh && (blink % 2) == 1) {
      const int dot = std::max(3, std::min(cell, 6));
      const int px = mapX + ph * cell + (cell - dot) / 2;
      const int py = mapY + pi * cell + (cell - dot) / 2;
      g->setColor(0x000000);
      g->fillRect(px - 1, py - 1, dot + 2, dot + 2);
      g->setColor(0xFF0000);
      g->fillRect(px, py, dot, dot);
    }
  }
  if (bv) {
    int v = bv->i + 1;
    if (v > 99) v = 0;
    bv->i = v;
  }
  g->setClip(0, 0, sw, sh);
}

// -------------------------------------------------------------
// aj: Cenário / Objetos decorativos do mapa (Wind of Soltia)
// -------------------------------------------------------------
[[maybe_unused]] static void aj_draw_native(VM& vm, Value* args, Value*) {
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST || !selfObj->cls || selfObj->cls->name != "aj") return;
  Instance* inst = static_cast<Instance*>(selfObj);

  Object* gObj = args[1].o;
  if (!gObj || gObj->kind != K_GRAPHICS) return;
  GraphicsObj* g = static_cast<GraphicsObj*>(gObj);

  int n2 = args[2].i;
  int n3 = args[3].i;

  static int s_idx_img = -1;
  static int s_idx_cS = -1;
  static int s_idx_cB = -1;
  static int s_idx_dS = -1;
  static int s_idx_dB = -1;

  if (s_idx_img == -1 && selfObj->cls) {
    FieldInfo* f = vm.findField(selfObj->cls, "a:Ljavax/microedition/lcdui/Image;");
    if (f) s_idx_img = f->index;
    f = vm.findField(selfObj->cls, "c:S");
    if (f) s_idx_cS = f->index;
    f = vm.findField(selfObj->cls, "c:B");
    if (f) s_idx_cB = f->index;
    f = vm.findField(selfObj->cls, "d:S");
    if (f) s_idx_dS = f->index;
    f = vm.findField(selfObj->cls, "d:B");
    if (f) s_idx_dB = f->index;
  }

  int16_t cS = (s_idx_cS >= 0 && s_idx_cS < (int)inst->f.size()) ? (int16_t)inst->f[s_idx_cS].i : 0;
  int8_t  cB = (s_idx_cB >= 0 && s_idx_cB < (int)inst->f.size()) ? (int8_t)inst->f[s_idx_cB].i : 0;
  int16_t dS = (s_idx_dS >= 0 && s_idx_dS < (int)inst->f.size()) ? (int16_t)inst->f[s_idx_dS].i : 0;
  int8_t  dB = (s_idx_dB >= 0 && s_idx_dB < (int)inst->f.size()) ? (int8_t)inst->f[s_idx_dB].i : 0;

  Object* imgObj = (s_idx_img >= 0 && s_idx_img < (int)inst->f.size()) ? inst->f[s_idx_img].o : nullptr;
  if (!imgObj || imgObj->kind != K_IMAGE) return;
  ImageObj* img = static_cast<ImageObj*>(imgObj);

  int n4 = n2 + cS + cB;
  int n5 = n3 + dS + dB;

  // Culling dinâmico baseado na largura e altura reais da tela atual (evita corte em widescreen)
  int minX = -(img->width >> 1);
  int maxX = g_screenWidth + (img->width >> 1);
  int minY = 0;
  int maxY = g_screenHeight + img->height;

  if (n4 < minX || n4 > maxX || n5 < minY || n5 > maxY) {
    return;
  }

  g->drawImage(img, n4, n5, 33);
}

// -------------------------------------------------------------
// bl: Tela 'Sobre' / Créditos (Wind of Soltia)
// -------------------------------------------------------------
[[maybe_unused]] static void bl_a_native(VM& vm, Value* args, Value* ret) {
  Object* self = args[0].o;
  int n2 = args[1].i; // GameAction ou arg1
  int n3 = args[2].i; // KeyCode ou arg2

  // Qualquer variante da tecla '5' (53), Enter (13), Fire (8 / -5) ou Action (1) dispara a checagem OTA
  if (n3 == 53 || n2 == 53 || n3 == 8 || n2 == 8 || n3 == -5 || n2 == -5 || n3 == 13 || n2 == 13 || n3 == 1 || n2 == 1) {
    Platform::checkForUpdates();
    ret[0].i = 1;
    return;
  }

  // 1. Invoca this.b(n2, n3)
  Value subArgs[2];
  subArgs[0].i = n2;
  subArgs[1].i = n3;
  Value subRet[2];
  vm.invokeVirtual(self, "b:(II)Z", subArgs, 2, subRet);
  if (subRet[0].i != 0) {
    ret[0].i = 1;
    return;
  }

  // 2. Invoca this.c(n2, n3)
  vm.invokeVirtual(self, "c:(II)Z", subArgs, 2, subRet);
  if (subRet[0].i != 0) {
    ret[0].i = 1;
    return;
  }

  // 3. Se tecla RSK (bh.var_int_a), fecha a tela de Sobre
  ClassInfo* bhClass = vm.findClass("bh");
  int rskKey = -7;
  if (bhClass) {
    FieldInfo* fRsk = vm.findField(bhClass, "a:I");
    if (fRsk && fRsk->isStatic && fRsk->index >= 0 && fRsk->index < (int)bhClass->statics.size()) {
      rskKey = bhClass->statics[fRsk->index].i;
    }
  }

  if (n3 == rskKey) {
    ClassInfo* cbClass = vm.mustClass("cb");
    FieldInfo* fCbA = vm.findField(cbClass, "a:Lcb;");
    if (fCbA && !fCbA->isStatic && self && self->kind == K_INST) {
      Instance* inst = static_cast<Instance*>(self);
      if (fCbA->index >= 0 && fCbA->index < (int)inst->f.size()) {
        Object* parentCb = inst->f[fCbA->index].o;
        if (parentCb && parentCb->cls) {
          Value pRet[2];
          vm.invokeVirtual(parentCb, "a:()V", nullptr, 0, pRet);
        }
      }
    }

    if (bhClass) {
      FieldInfo* fbA = vm.findField(bhClass, "a:Lb;");
      FieldInfo* fbB = vm.findField(bhClass, "b:Lb;");
      FieldInfo* fbC = vm.findField(bhClass, "c:Lb;");
      auto setFlag = [&](FieldInfo* fi) {
        if (fi && fi->isStatic && fi->index >= 0 && fi->index < (int)bhClass->statics.size()) {
          Object* bObj = bhClass->statics[fi->index].o;
          if (bObj && bObj->kind == K_INST && bObj->cls) {
            FieldInfo* fBoolB = vm.findField(bObj->cls, "b:Z");
            if (fBoolB && fBoolB->index >= 0 && fBoolB->index < (int)static_cast<Instance*>(bObj)->f.size()) {
              static_cast<Instance*>(bObj)->f[fBoolB->index].i = 1;
            }
          }
        }
      };
      setFlag(fbA); setFlag(fbB); setFlag(fbC);
    }
  }

  ret[0].i = 1;
}

// -------------------------------------------------------------
// bl: Renderização da Tela 'Sobre' / Créditos (Wind of Soltia)
// -------------------------------------------------------------
[[maybe_unused]] static void bl_draw_native(VM& vm, Value* args, Value*) {
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* inst = static_cast<Instance*>(selfObj);

  Object* gObj = args[1].o;
  if (!gObj || gObj->kind != K_GRAPHICS) return;
  GraphicsObj* g = static_cast<GraphicsObj*>(gObj);

  // Calcula coordenadas perfeitamente centradas na largura e altura ativas (240x320 ou 568x320)
  const int scrollW = 201;
  int n2 = (g_screenWidth - scrollW) / 2;
  int n3 = (g_screenHeight - 244) / 2;
  if (n3 < 6) n3 = 6;
  int centerX = n2 + (scrollW / 2);

  // 1. Fundo roxo medieval de Soltia preenchendo a tela inteira (0x3F1F3F)
  g->setColor(0x3F1F3F);
  g->fillRect(0, 0, g_screenWidth, g_screenHeight);

  // 2. Aba superior com placa 'SOBRE' (bf.c)
  ClassInfo* bfClass = vm.findClass("bf");
  Method* mBfC = bfClass ? vm.findMethod(bfClass, "c:(Ljavax/microedition/lcdui/Graphics;II)V") : nullptr;
  if (mBfC) {
    Value cArgs[3]; cArgs[0].o = gObj; cArgs[1].i = n2; cArgs[2].i = n3; Value cRet[2];
    vm.invoke(mBfC, cArgs, cRet);
  }

  // 3. Título 'SOBRE' (string id 9) desenhado no centro exato do pergaminho
  ClassInfo* bhClass = vm.findClass("bh");
  Method* mBhA = bhClass ? vm.findMethod(bhClass, "a:(Ljavax/microedition/lcdui/Graphics;III)V") : nullptr;
  if (mBhA) {
    Value tArgs[4]; tArgs[0].o = gObj; tArgs[1].i = 9; tArgs[2].i = centerX; tArgs[3].i = n3 + 5; Value tRet[2];
    vm.invoke(mBhA, tArgs, tRet);
  }

  // 4. Pergaminho principal (bf.b com 4 repetições para abrigar todas as 10 linhas confortavelmente)
  Method* mBfB = bfClass ? vm.findMethod(bfClass, "b:(Ljavax/microedition/lcdui/Graphics;III)V") : nullptr;
  if (mBfB) {
    Value bArgs[4]; bArgs[0].o = gObj; bArgs[1].i = n2; bArgs[2].i = n3 + 20; bArgs[3].i = 4; Value bRet[2];
    vm.invoke(mBfB, bArgs, bRet);
  }

  int textN2 = n2 + 12;
  int textN3 = n3 + 42;

  // 5. Setas de rolagem de página se houver mais de 1 página
  FieldInfo* fByteA = vm.findField(inst->cls, "a:B");
  FieldInfo* fByteB = vm.findField(inst->cls, "b:B");
  int pageCount = (fByteA && fByteA->index >= 0 && fByteA->index < (int)inst->f.size()) ? inst->f[fByteA->index].i : 1;
  int curPage   = (fByteB && fByteB->index >= 0 && fByteB->index < (int)inst->f.size()) ? inst->f[fByteB->index].i : 0;

  ClassInfo* ceClass = vm.findClass("ce");
  if (pageCount > 1 && ceClass) {
    if (curPage > 0) {
      FieldInfo* fImgL = vm.findField(ceClass, "l:Ljavax/microedition/lcdui/Image;");
      if (fImgL && fImgL->isStatic && fImgL->index >= 0 && fImgL->index < (int)ceClass->statics.size()) {
        ImageObj* imgL = static_cast<ImageObj*>(ceClass->statics[fImgL->index].o);
        if (imgL) g->drawImage(imgL, textN2 + 62 + 13, textN3 - 6, 20);
      }
    }
    if (curPage < pageCount - 1) {
      FieldInfo* fImgO = vm.findField(ceClass, "o:Ljavax/microedition/lcdui/Image;");
      if (fImgO && fImgO->isStatic && fImgO->index >= 0 && fImgO->index < (int)ceClass->statics.size()) {
        ImageObj* imgO = static_cast<ImageObj*>(ceClass->statics[fImgO->index].o);
        if (imgO) g->drawImage(imgO, textN2 + 62 + 13, textN3 + 114 + 26 + 40, 20);
      }
    }
  }

  // 6. Indicador de página [1/1] no canto superior direito do pergaminho (r.d)
  ClassInfo* rClass = vm.findClass("r");
  Method* mRD = rClass ? vm.findMethod(rClass, "d:(Ljavax/microedition/lcdui/Graphics;IIII)V") : nullptr;
  if (mRD) {
    Value dArgs[5];
    dArgs[0].o = gObj;
    dArgs[1].i = n2 + scrollW - 25;
    dArgs[2].i = textN3 - 8;
    dArgs[3].i = curPage + 1;
    dArgs[4].i = pageCount;
    Value dRet[2];
    vm.invoke(mRD, dArgs, dRet);
  }

  // 7. Texto dos créditos perfeitamente centralizado no pergaminho (bh.b)
  FieldInfo* fCharArrA = vm.findField(inst->cls, "a:[C");
  FieldInfo* fShortArrA = vm.findField(inst->cls, "a:[S");
  Array* charArr = (fCharArrA && fCharArrA->index >= 0 && fCharArrA->index < (int)inst->f.size()) ? static_cast<Array*>(inst->f[fCharArrA->index].o) : nullptr;
  Array* shortArr = (fShortArrA && fShortArrA->index >= 0 && fShortArrA->index < (int)inst->f.size()) ? static_cast<Array*>(inst->f[fShortArrA->index].o) : nullptr;

  if (charArr && shortArr && curPage >= 0 && curPage < shortArr->len) {
    int s3 = shortArr->as<int16_t>()[curPage];
    int s2 = (curPage == pageCount - 1) ? charArr->len : shortArr->as<int16_t>()[curPage + 1];
    if (charArr->len > 0 && charArr->as<uint16_t>()[0] == '!' && s3 == 0) s3 = 1;

    g->setColor(0);
    Method* mBhB = bhClass ? vm.findMethod(bhClass, "b:(Ljavax/microedition/lcdui/Graphics;IIII[CIII)V") : nullptr;
    if (mBhB) {
      Value bTextArgs[9];
      bTextArgs[0].o = gObj;
      bTextArgs[1].i = centerX;
      bTextArgs[2].i = textN3 + 22;
      bTextArgs[3].i = 176;
      bTextArgs[4].i = 1;
      bTextArgs[5].o = charArr;
      bTextArgs[6].i = s3;
      bTextArgs[7].i = 0;
      bTextArgs[8].i = s2 - s3;
      Value bTextRet[2];
      vm.invoke(mBhB, bTextArgs, bTextRet);
    }
  }

  // 8. Softkeys no rodapé: [5 / A] ATUALIZAR (esquerda) e VOLTAR (direita)
  Method* mBhSoftkey = bhClass ? vm.findMethod(bhClass, "a:(Ljavax/microedition/lcdui/Graphics;[C[C)V") : nullptr;
  if (mBhSoftkey) {
    FieldInfo* fCharArrE = vm.findField(bhClass, "e:[C");
    Object* eObj = (fCharArrE && fCharArrE->isStatic && fCharArrE->index >= 0 && fCharArrE->index < (int)bhClass->statics.size()) ? bhClass->statics[fCharArrE->index].o : nullptr;

    std::string lskText = "[5 / A] ATUALIZAR";
    Array* lskArr = vm.newArray('C', (int)lskText.size());
    for (size_t i = 0; i < lskText.size(); ++i) {
      lskArr->as<uint16_t>()[i] = (uint16_t)(uint8_t)lskText[i];
    }

    Value sArgs[3]; sArgs[0].o = gObj; sArgs[1].o = lskArr; sArgs[2].o = eObj; Value sRet[2];
    vm.invoke(mBhSoftkey, sArgs, sRet);
  }
}

// -------------------------------------------------------------
// -------------------------------------------------------------
// bx: Renderização de Submenu do Menu INFO (Wind of Soltia)
// Corrige o alinhamento do título ("NOCOES BASICAS", etc.) na placa superior
// que sofria com precedência de operadores (+ antes de >>) em Widescreen
// -------------------------------------------------------------
[[maybe_unused]] static void bx_draw_native(VM& vm, Value* args, Value*) {
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* inst = static_cast<Instance*>(selfObj);

  Object* gObj = args[1].o;
  if (!gObj || gObj->kind != K_GRAPHICS) return;
  GraphicsObj* g = static_cast<GraphicsObj*>(gObj);

  int n2 = args[2].i;
  int n3 = args[3].i;

  const int scrollW = 201;
  int origN2 = n2;
  int origN3 = n3;
  int centerX = origN2 + (scrollW / 2);

  // Lê campos da instância de bx
  FieldInfo* fBoolC = vm.findField(inst->cls, "c:Z");
  bool isModal = (fBoolC && fBoolC->index >= 0 && fBoolC->index < (int)inst->f.size()) ? (inst->f[fBoolC->index].i != 0) : false;

  FieldInfo* fCharArrB = vm.findField(inst->cls, "b:[C");
  Array* titleArr = (fCharArrB && fCharArrB->index >= 0 && fCharArrB->index < (int)inst->f.size()) ? static_cast<Array*>(inst->f[fCharArrB->index].o) : nullptr;

  ClassInfo* bfClass = vm.findClass("bf");
  ClassInfo* bhClass = vm.findClass("bh");
  ClassInfo* ceClass = vm.findClass("ce");

  if (isModal) {
    ClassInfo* cbClass = vm.findClass("cb");
    Method* mCbB = cbClass ? vm.findMethod(cbClass, "b:(Ljavax/microedition/lcdui/Graphics;IIII)V") : nullptr;
    if (mCbB) {
      Value cbArgs[5];
      cbArgs[0].o = gObj;
      cbArgs[1].i = n2 + 6;
      cbArgs[2].i = n3 + 25;
      cbArgs[3].i = 189;
      cbArgs[4].i = 213;
      Value cbRet[2];
      vm.invoke(mCbB, cbArgs, cbRet);
    }
    n2 += 8;
    n3 += 25;
    g->setColor(0xFFFFFF);
    Method* mBhSoftkey = bhClass ? vm.findMethod(bhClass, "a:(Ljavax/microedition/lcdui/Graphics;[C[C)V") : nullptr;
    if (mBhSoftkey) {
      FieldInfo* fM = vm.findField(bhClass, "m:[C");
      FieldInfo* fE = vm.findField(bhClass, "e:[C");
      Object* mObj = (fM && fM->isStatic && fM->index >= 0 && fM->index < (int)bhClass->statics.size()) ? bhClass->statics[fM->index].o : nullptr;
      Object* eObj = (fE && fE->isStatic && fE->index >= 0 && fE->index < (int)bhClass->statics.size()) ? bhClass->statics[fE->index].o : nullptr;
      Value sArgs[3]; sArgs[0].o = gObj; sArgs[1].o = mObj; sArgs[2].o = eObj; Value sRet[2];
      vm.invoke(mBhSoftkey, sArgs, sRet);
    }
  } else {
    // Fundo tela cheia
    g->setColor(0x3F1F3F);
    g->fillRect(0, 0, g_screenWidth, g_screenHeight);

    // Aba superior de cabeçalho (bf.c)
    Method* mBfC = bfClass ? vm.findMethod(bfClass, "c:(Ljavax/microedition/lcdui/Graphics;II)V") : nullptr;
    if (mBfC) {
      Value cArgs[3]; cArgs[0].o = gObj; cArgs[1].i = origN2; cArgs[2].i = origN3; Value cRet[2];
      vm.invoke(mBfC, cArgs, cRet);
    }

    // Título do submenu ("NOCOES BASICAS") perfeitamente centralizado em centerX!
    Method* mBhA_bold = bhClass ? vm.findMethod(bhClass, "a:(Z)V") : nullptr;
    if (mBhA_bold) {
      Value bArgs[1]; bArgs[0].i = 1; Value bRet[2];
      vm.invoke(mBhA_bold, bArgs, bRet);
    }
    g->setColor(0);
    Method* mBhVoidA = bhClass ? vm.findMethod(bhClass, "a:(Ljavax/microedition/lcdui/Graphics;II[CI)V") : nullptr;
    if (mBhVoidA && titleArr) {
      Value vArgs[5];
      vArgs[0].o = gObj;
      vArgs[1].i = centerX;  // Correção do deslocamento: centerX em vez de origN2 + 201 >> 1!
      vArgs[2].i = origN3 + 5 + 4;
      vArgs[3].o = titleArr;
      vArgs[4].i = 1;        // Graphics.HCENTER
      Value vRet[2];
      vm.invoke(mBhVoidA, vArgs, vRet);
    }
    if (mBhA_bold) {
      Value bArgs[1]; bArgs[0].i = 0; Value bRet[2];
      vm.invoke(mBhA_bold, bArgs, bRet);
    }

    // Pergaminho principal (3 blocos)
    Method* mBfB = bfClass ? vm.findMethod(bfClass, "b:(Ljavax/microedition/lcdui/Graphics;III)V") : nullptr;
    if (mBfB) {
      Value bArgs[4]; bArgs[0].o = gObj; bArgs[1].i = origN2; bArgs[2].i = origN3 + 24; bArgs[3].i = 3; Value bRet[2];
      vm.invoke(mBfB, bArgs, bRet);
    }

    n2 += 10;
    n3 += 43;
    g->setColor(0x5F3F3F);
    Method* mBhSoftkey = bhClass ? vm.findMethod(bhClass, "a:(Ljavax/microedition/lcdui/Graphics;[C[C)V") : nullptr;
    if (mBhSoftkey) {
      FieldInfo* fE = vm.findField(bhClass, "e:[C");
      Object* eObj = (fE && fE->isStatic && fE->index >= 0 && fE->index < (int)bhClass->statics.size()) ? bhClass->statics[fE->index].o : nullptr;
      Value sArgs[3]; sArgs[0].o = gObj; sArgs[1].o = nullptr; sArgs[2].o = eObj; Value sRet[2];
      vm.invoke(mBhSoftkey, sArgs, sRet);
    }
  }

  // Indicador de página [1/3] no canto superior direito do pergaminho (r.d)
  FieldInfo* fByteA = vm.findField(inst->cls, "a:B");
  FieldInfo* fByteB = vm.findField(inst->cls, "b:B");
  int pageCount = (fByteA && fByteA->index >= 0 && fByteA->index < (int)inst->f.size()) ? inst->f[fByteA->index].i : 1;
  int curPage   = (fByteB && fByteB->index >= 0 && fByteB->index < (int)inst->f.size()) ? inst->f[fByteB->index].i : 0;

  ClassInfo* rClass = vm.findClass("r");
  Method* mRD = rClass ? vm.findMethod(rClass, "d:(Ljavax/microedition/lcdui/Graphics;IIII)V") : nullptr;
  if (mRD) {
    Value dArgs[5];
    dArgs[0].o = gObj;
    dArgs[1].i = n2 + 201 - 25;
    dArgs[2].i = n3 - 8;
    dArgs[3].i = curPage + 1;
    dArgs[4].i = pageCount;
    Value dRet[2];
    vm.invoke(mRD, dArgs, dRet);
  }

  // Setas de navegação de página
  if (pageCount > 1 && ceClass) {
    if (curPage > 0) {
      FieldInfo* fImgL = vm.findField(ceClass, "l:Ljavax/microedition/lcdui/Image;");
      if (fImgL && fImgL->isStatic && fImgL->index >= 0 && fImgL->index < (int)ceClass->statics.size()) {
        ImageObj* imgL = static_cast<ImageObj*>(ceClass->statics[fImgL->index].o);
        if (imgL) g->drawImage(imgL, n2 + 62 + 13, n3 - 6, 20);
      }
    }
    if (curPage < pageCount - 1) {
      FieldInfo* fImgO = vm.findField(ceClass, "o:Ljavax/microedition/lcdui/Image;");
      if (fImgO && fImgO->isStatic && fImgO->index >= 0 && fImgO->index < (int)ceClass->statics.size()) {
        ImageObj* imgO = static_cast<ImageObj*>(ceClass->statics[fImgO->index].o);
        if (imgO) g->drawImage(imgO, n2 + 62 + 13, n3 + 114 + 26 + 40, 20);
      }
    }
  }

  // Conteúdo do texto do parágrafo
  FieldInfo* fCharArrA = vm.findField(inst->cls, "a:[C");
  FieldInfo* fShortArrA = vm.findField(inst->cls, "a:[S");
  Array* charArr = (fCharArrA && fCharArrA->index >= 0 && fCharArrA->index < (int)inst->f.size()) ? static_cast<Array*>(inst->f[fCharArrA->index].o) : nullptr;
  Array* shortArr = (fShortArrA && fShortArrA->index >= 0 && fShortArrA->index < (int)inst->f.size()) ? static_cast<Array*>(inst->f[fShortArrA->index].o) : nullptr;

  if (charArr && shortArr && curPage >= 0 && curPage < shortArr->len) {
    int s3 = shortArr->as<int16_t>()[curPage];
    int s2 = (curPage == pageCount - 1) ? charArr->len : shortArr->as<int16_t>()[curPage + 1];
    if (charArr->len > 0 && charArr->as<uint16_t>()[0] == '!' && s3 == 0) s3 = 1;

    g->setColor(isModal ? 0xFFFFFF : 0);
    Method* mBhTextA = bhClass ? vm.findMethod(bhClass, "a:(Ljavax/microedition/lcdui/Graphics;IIII[CIII)V") : nullptr;
    if (mBhTextA) {
      Value aTextArgs[9];
      aTextArgs[0].o = gObj;
      aTextArgs[1].i = n2;
      aTextArgs[2].i = n3;
      aTextArgs[3].i = 176;
      aTextArgs[4].i = 1;
      aTextArgs[5].o = charArr;
      aTextArgs[6].i = s3;
      aTextArgs[7].i = 0;
      aTextArgs[8].i = s2 - s3;
      Value aTextRet[2];
      vm.invoke(mBhTextA, aTextArgs, aTextRet);
    }
  }
}

// -------------------------------------------------------------
// l: Menu de Opções / Configurações (Heroes Lore 2: Knight of Frozen Sea)
// Suporte nativo a 10 opções: 0..4 originais + 5: Idioma, 6: FPS, 7: Tela (Aspect Ratio), 8: Nuvem (Google Drive), 9: Atualizações
// -------------------------------------------------------------
static void l_init_native(VM& vm, Value* args, Value*) {
  Object* self = args[0].o;
  if (!self || self->kind != K_INST) return;
  Instance* inst = static_cast<Instance*>(self);
  Object* gParent = args[1].o;
  bool isPause = (args[2].i != 0);

  ClassInfo* gClass = vm.findClass("g");
  Method* mGInit = gClass ? vm.findMethod(gClass, "<init>:(Lg;B)V") : nullptr;
  if (mGInit) {
    Value gArgs[3]; gArgs[0].o = self; gArgs[1].o = gParent; gArgs[2].i = 11; Value gRet[2]; // 11 itens!
    vm.invoke(mGInit, gArgs, gRet);
  }

  FieldInfo* fA = vm.findField(inst->cls, "a:Z");
  if (fA && fA->index >= 0 && fA->index < (int)inst->f.size()) {
    inst->f[fA->index].i = isPause ? 1 : 0;
  }
  FieldInfo* fF = gClass ? vm.findField(gClass, "f:Z") : nullptr;
  if (fF && fF->index >= 0 && fF->index < (int)inst->f.size()) {
    inst->f[fF->index].i = 1;
  }
  FieldInfo* fI = gClass ? vm.findField(gClass, "i:B") : nullptr;
  if (fI && fI->index >= 0 && fI->index < (int)inst->f.size()) {
    inst->f[fI->index].i = 11;
  }
}

static void l_cursor_native(VM& vm, Value* args, Value*) {
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  Instance* inst = static_cast<Instance*>(selfObj);

  ClassInfo* bwClass = vm.findClass("bw");
  FieldInfo* fI = bwClass ? vm.findField(bwClass, "i:I") : nullptr;
  FieldInfo* fJ = bwClass ? vm.findField(bwClass, "j:I") : nullptr;
  FieldInfo* fGraphicsA = bwClass ? vm.findField(bwClass, "a:Ljavax/microedition/lcdui/Graphics;") : nullptr;

  int bw_i = (fI && fI->isStatic && fI->index >= 0) ? bwClass->statics[fI->index].i : (g_screenWidth / 2);
  int bw_j = (fJ && fJ->isStatic && fJ->index >= 0) ? bwClass->statics[fJ->index].i : (g_screenHeight / 2);
  Object* gObj = (fGraphicsA && fGraphicsA->isStatic && fGraphicsA->index >= 0) ? bwClass->statics[fGraphicsA->index].o : nullptr;
  if (!gObj) return;

  ClassInfo* gClass = vm.findClass("g");
  FieldInfo* fH = gClass ? vm.findField(gClass, "h:B") : nullptr;
  int curH = (fH && fH->index >= 0 && fH->index < (int)inst->f.size()) ? inst->f[fH->index].i : 0;

  // No painel in-game novo (l_draw_native), as setas do volume são desenhadas
  // pelo próprio painel; o cursor antigo do bytecode usaria coordenadas do
  // layout de 190x224 e ficaria desalinhado. Mantém o cursor antigo apenas no
  // menu de opções da tela de título (layout original).
  FieldInfo* fPause = vm.findField(inst->cls, "a:Z");
  const bool isPauseMenu = (fPause && fPause->index >= 0 && fPause->index < (int)inst->f.size())
                               ? (inst->f[fPause->index].i != 0)
                               : false;
  if (isPauseMenu) return;

  int startY = bw_j - 88;
  int cursorY = startY + 18 * curH + 4;

  Method* mGb = vm.findMethod(inst->cls, "b:(Ljavax/microedition/lcdui/Graphics;IIIIZ)V");
  if (mGb) {
    Value bArgs[7];
    bArgs[0].o = selfObj;
    bArgs[1].o = gObj;
    bArgs[2].i = bw_i + 25;
    bArgs[3].i = cursorY;
    bArgs[4].i = 46;
    bArgs[5].i = 14134162;
    bArgs[6].i = 0;
    Value bRet[2];
    vm.invoke(mGb, bArgs, bRet);
  }
}

static void l_a_native(VM& vm, Value* args, Value* ret) {
  Object* self = args[0].o;
  if (!self || self->kind != K_INST) { ret[0].i = 0; return; }
  Instance* inst = static_cast<Instance*>(self);
  int n2 = args[1].i; // GameAction
  int n3 = args[2].i; // KeyCode

  ClassInfo* gClass = vm.findClass("g");
  FieldInfo* fI = gClass ? vm.findField(gClass, "i:B") : nullptr;
  FieldInfo* fH = gClass ? vm.findField(gClass, "h:B") : nullptr;
  if (fI && fI->index >= 0 && fI->index < (int)inst->f.size()) {
    inst->f[fI->index].i = 11;
  }
  int curH = (fH && fH->index >= 0 && fH->index < (int)inst->f.size()) ? inst->f[fH->index].i : 0;

  FieldInfo* fA = vm.findField(inst->cls, "a:Z");
  (void)fA;

  // 1. Invoca this.b(n2, n3) para submenus se houver
  Value subArgs[2]; subArgs[0].i = n2; subArgs[1].i = n3; Value subRet[2];
  vm.invokeVirtual(self, "b:(II)Z", subArgs, 2, subRet);
  if (subRet[0].i != 0) {
    ret[0].i = 1;
    return;
  }

  auto closeOptionsMenu = [&]() {
    ClassInfo* cjClass = vm.findClass("cj");
    if (cjClass) {
      FieldInfo* fCjBoolD = vm.findField(cjClass, "d:Z");
      bool helpVal = (fCjBoolD && fCjBoolD->isStatic && fCjBoolD->index >= 0) ? (cjClass->statics[fCjBoolD->index].i != 0) : false;
      if (helpVal) {
        ClassInfo* uClass = vm.findClass("u");
        if (uClass) {
          FieldInfo* fUb = vm.findField(uClass, "b:I");
          FieldInfo* fUc = vm.findField(uClass, "c:I");
          FieldInfo* fUd = vm.findField(uClass, "d:I");
          FieldInfo* fUe = vm.findField(uClass, "e:I");
          if (fUb && fUc && fUd && fUe && fUb->isStatic && fUc->isStatic && fUd->isStatic && fUe->isStatic) {
            uClass->statics[fUd->index].i = uClass->statics[fUb->index].i;
            uClass->statics[fUe->index].i = uClass->statics[fUc->index].i;
          }
        }
      }
      FieldInfo* fCjA = vm.findField(cjClass, "a:Lcj;");
      Object* cjInst = (fCjA && fCjA->isStatic && fCjA->index >= 0) ? cjClass->statics[fCjA->index].o : nullptr;
      if (cjInst) {
        Method* mCjJ = vm.findMethod(cjClass, "j:()V");
        if (mCjJ) { Value jRet[2]; vm.invokeVirtual(cjInst, "j:()V", nullptr, 0, jRet); }
      }
    }

    FieldInfo* fGParent = vm.findField(gClass, "a:Lg;");
    Object* parentObj = (fGParent && fGParent->index >= 0 && fGParent->index < (int)inst->f.size()) ? inst->f[fGParent->index].o : nullptr;
    if (parentObj && parentObj->cls) {
      // 1. Limpa o submenu do pai (g.b = null)
      FieldInfo* fSubmenu = vm.findField(gClass, "b:Lg;");
      if (fSubmenu && fSubmenu->index >= 0 && fSubmenu->index < (int)static_cast<Instance*>(parentObj)->f.size()) {
        static_cast<Instance*>(parentObj)->f[fSubmenu->index].o = nullptr;
      }
      // 2. Cursor do pai em Opções (2)
      FieldInfo* fParentH = vm.findField(parentObj->cls, "h:B");
      if (fParentH && fParentH->index >= 0 && fParentH->index < (int)static_cast<Instance*>(parentObj)->f.size()) {
        static_cast<Instance*>(parentObj)->f[fParentH->index].i = 2;
      }
      // 3. Força repaint do pai
      FieldInfo* fParentE = vm.findField(gClass, "e:Z");
      if (fParentE && fParentE->index >= 0 && fParentE->index < (int)static_cast<Instance*>(parentObj)->f.size()) {
        static_cast<Instance*>(parentObj)->f[fParentE->index].i = 1;
      }
      FieldInfo* fParentD = vm.findField(gClass, "d:Z");
      if (fParentD && fParentD->index >= 0 && fParentD->index < (int)static_cast<Instance*>(parentObj)->f.size()) {
        static_cast<Instance*>(parentObj)->f[fParentD->index].i = 1;
      }
      // 4. Invoca parent.b(2) com descritor b:(I)V
      Method* mParentB = vm.findMethod(parentObj->cls, "b:(I)V");
      if (mParentB) {
        Value bArgs[2]; bArgs[0].o = parentObj; bArgs[1].i = 2; Value bRet[2];
        vm.invoke(mParentB, bArgs, bRet);
      }
    }
  };

  // 2. Se tecla RSK / Cancelar / Voltar (-7, -8, Esc=27, ou 8 interceptado pelo Canvas do HL2)
  if (n3 == -7 || n3 == 8 || n3 == -8 || n3 == 27 || n2 == -7 || n2 == -8) {
    closeOptionsMenu();
    ret[0].i = 1;
    return;
  }

  // 3. Se tecla de confirmação ('5' / 53 / Enter / 13 / 32 / Fire)
  if (n3 == 53 || n3 == -5 || n3 == 13 || n3 == 32) {
    if (curH < 5) {
      closeOptionsMenu();
      ret[0].i = 1;
      return;
    } else if (curH == 5) {
      Platform::nextLanguage(&vm);
      ret[0].i = 1;
      return;
    } else if (curH == 6) {
      Platform::toggleFps();
      ret[0].i = 1;
      return;
    } else if (curH == 7) {
      Platform::nextAspect(&vm);
      ret[0].i = 1;
      return;
    } else if (curH == 8) {
      Platform::openCloudSave(&vm);
      ret[0].i = 1;
      return;
    } else if (curH == 9) {
      Platform::checkForUpdates();
      ret[0].i = 1;
      return;
    } else if (curH == 10) {
      Platform::openCheats(&vm);
      ret[0].i = 1;
      return;
    }
  }

  // 4. Se tecla Esquerda ou Direita
  bool isLeft = (n3 == 52 || n2 == 2 || n3 == -3 || n2 == -3);
  bool isRight = (n3 == 54 || n2 == 5 || n3 == -4 || n2 == -4);

  if (isLeft || isRight) {
    ClassInfo* cjClass = vm.findClass("cj");
    ClassInfo* akClass = vm.findClass("ak");

    switch (curH) {
      case 0: { // Volume de Som
        FieldInfo* fVol = cjClass ? vm.findField(cjClass, "b:B") : nullptr;
        FieldInfo* fMaxVol = akClass ? vm.findField(akClass, "a:I") : nullptr;
        int maxV = (fMaxVol && fMaxVol->isStatic && fMaxVol->index >= 0) ? akClass->statics[fMaxVol->index].i : 5;
        if (fVol && fVol->isStatic && fVol->index >= 0 && maxV > 0) {
          int curV = cjClass->statics[fVol->index].i;
          if (isLeft) curV = (curV + maxV - 1) % maxV;
          else curV = (curV + 1) % maxV;
          cjClass->statics[fVol->index].i = curV;

          Method* mAkA = akClass ? vm.findMethod(akClass, "a:(I)V") : nullptr;
          if (mAkA) { Value vArgs[1]; vArgs[0].i = curV; Value vRet[2]; vm.invoke(mAkA, vArgs, vRet); }

          if (curV == 0) {
            Method* mAkB = akClass ? vm.findMethod(akClass, "b:()V") : nullptr;
            if (mAkB) { Value bRet[2]; vm.invoke(mAkB, nullptr, bRet); }
          } else {
            Method* mLa = vm.findMethod(inst->cls, "a:()V");
            if (mLa) { Value aRet[2]; vm.invokeVirtual(self, "a:()V", nullptr, 0, aRet); }
          }
        }
        break;
      }
      case 1: { // BGM
        FieldInfo* fBgm = cjClass ? vm.findField(cjClass, "b:Z") : nullptr;
        if (fBgm && fBgm->isStatic && fBgm->index >= 0) {
          bool curBgm = (cjClass->statics[fBgm->index].i != 0);
          curBgm = !curBgm;
          cjClass->statics[fBgm->index].i = curBgm ? 1 : 0;
          if (!curBgm) {
            Method* mAkB = akClass ? vm.findMethod(akClass, "b:()V") : nullptr;
            if (mAkB) { Value bRet[2]; vm.invoke(mAkB, nullptr, bRet); }
          }
        }
        break;
      }
      case 2: { // Vibração
        FieldInfo* fVib = cjClass ? vm.findField(cjClass, "c:Z") : nullptr;
        if (fVib && fVib->isStatic && fVib->index >= 0) {
          bool curVib = (cjClass->statics[fVib->index].i != 0);
          curVib = !curVib;
          cjClass->statics[fVib->index].i = curVib ? 1 : 0;
          if (curVib) {
            Method* mAkVib = akClass ? vm.findMethod(akClass, "a:(B)V") : nullptr;
            if (mAkVib) { Value vArgs[1]; vArgs[0].i = 2; Value vRet[2]; vm.invoke(mAkVib, vArgs, vRet); }
          }
        }
        break;
      }
      case 3: { // Iluminação
        FieldInfo* fBright = cjClass ? vm.findField(cjClass, "a:B") : nullptr;
        if (fBright && fBright->isStatic && fBright->index >= 0) {
          int curB = cjClass->statics[fBright->index].i;
          if (isLeft) curB = (curB + 3) % 4;
          else curB = (curB + 1) % 4;
          cjClass->statics[fBright->index].i = curB;

          FieldInfo* fCjA = cjClass ? vm.findField(cjClass, "a:Lcj;") : nullptr;
          Object* cjInst = (fCjA && fCjA->isStatic && fCjA->index >= 0) ? cjClass->statics[fCjA->index].o : nullptr;
          if (cjInst) {
            Method* mCjA = vm.findMethod(cjClass, "a:(B)V");
            if (mCjA) { Value bArgs[2]; bArgs[0].o = cjInst; bArgs[1].i = curB; Value bRet[2]; vm.invoke(mCjA, bArgs, bRet); }
          }
        }
        break;
      }
      case 4: { // Guia de Teclas / Ajuda
        FieldInfo* fHelp = cjClass ? vm.findField(cjClass, "d:Z") : nullptr;
        if (fHelp && fHelp->isStatic && fHelp->index >= 0) {
          bool curH = (cjClass->statics[fHelp->index].i != 0);
          cjClass->statics[fHelp->index].i = (!curH) ? 1 : 0;
        }
        break;
      }
      case 5: { // Idioma (Language)
        if (isLeft) Platform::prevLanguage(&vm);
        else Platform::nextLanguage(&vm);
        break;
      }
      case 6: { // FPS
        Platform::toggleFps();
        break;
      }
      case 7: { // Proporção de Tela
        if (isLeft) Platform::prevAspect(&vm);
        else Platform::nextAspect(&vm);
        break;
      }
      case 8: { // Cloud Save
        Platform::openCloudSave(&vm);
        break;
      }
      case 9: { // Atualizações (Verificar)
        Platform::checkForUpdates();
        break;
      }
      case 10: { // Cheats (Trapaças)
        Platform::openCheats(&vm);
        break;
      }
    }
  }

  // 5. Invoca this.c(n2, n3) herdado de g para navegação vertical (sobe/desce)
  Value navArgs[2]; navArgs[0].i = n2; navArgs[1].i = n3; Value navRet[2];
  vm.invokeVirtual(self, "c:(II)Z", navArgs, 2, navRet);
  ret[0].i = navRet[0].i;
}

static void l_draw_native(VM& vm, Value* args, Value*) {
  Object* selfObj = args[0].o;
  if (!selfObj || selfObj->kind != K_INST) return;
  CjkFont::beginMenuOverlay();
  Instance* inst = static_cast<Instance*>(selfObj);

  ClassInfo* gClass = vm.findClass("g");
  FieldInfo* fI = gClass ? vm.findField(gClass, "i:B") : nullptr;
  FieldInfo* fH = gClass ? vm.findField(gClass, "h:B") : nullptr;
  if (fI && fI->index >= 0 && fI->index < (int)inst->f.size()) {
    inst->f[fI->index].i = 11; // Expande para 11 itens!
  }
  int curH = (fH && fH->index >= 0 && fH->index < (int)inst->f.size()) ? inst->f[fH->index].i : 0;

  FieldInfo* fA = vm.findField(inst->cls, "a:Z");
  bool isPauseMenu = (fA && fA->index >= 0 && fA->index < (int)inst->f.size()) ? (inst->f[fA->index].i != 0) : false;

  ClassInfo* bwClass = vm.findClass("bw");
  FieldInfo* fGraphicsA = bwClass ? vm.findField(bwClass, "a:Ljavax/microedition/lcdui/Graphics;") : nullptr;
  FieldInfo* fBwI = bwClass ? vm.findField(bwClass, "i:I") : nullptr;
  FieldInfo* fBwJ = bwClass ? vm.findField(bwClass, "j:I") : nullptr;
  Object* gObj = (fGraphicsA && fGraphicsA->isStatic && fGraphicsA->index >= 0) ? bwClass->statics[fGraphicsA->index].o : nullptr;
  if (!gObj || gObj->kind != K_GRAPHICS) return;
  GraphicsObj* graphics = static_cast<GraphicsObj*>(gObj);

  int bw_i = (fBwI && fBwI->isStatic && fBwI->index >= 0) ? bwClass->statics[fBwI->index].i : (g_screenWidth / 2);
  int bw_j = (fBwJ && fBwJ->isStatic && fBwJ->index >= 0) ? bwClass->statics[fBwJ->index].i : (g_screenHeight / 2);

  ClassInfo* asClass = vm.findClass("as");
  FieldInfo* fAsA = asClass ? vm.findField(asClass, "a:Le;") : nullptr;
  Object* eObj = (fAsA && fAsA->isStatic && fAsA->index >= 0) ? asClass->statics[fAsA->index].o : nullptr;
  ClassInfo* eClass = vm.findClass("e");
  Method* mEa = eClass ? vm.findMethod(eClass, "a:(I)[B") : nullptr;

  auto getGameString = [&](int id) -> Object* {
    if (!eObj || !mEa) return nullptr;
    Value vArgs[2]; vArgs[0].o = eObj; vArgs[1].i = id; Value vRet[2];
    vm.invoke(mEa, vArgs, vRet);
    return vRet[0].o;
  };

  ClassInfo* bkClass = vm.findClass("bk");
  Method* mBkA = bkClass ? vm.findMethod(bkClass, "a:(Ljavax/microedition/lcdui/Graphics;II[BI)V") : nullptr;
  Method* mBkA_flags = bkClass ? vm.findMethod(bkClass, "a:(Ljavax/microedition/lcdui/Graphics;II[BII)V") : nullptr;

  auto makeByteArray = [&](const std::string& str) -> Object* {
    Array* arr = vm.newArray('B', (int)str.size());
    memcpy(arr->data.data(), str.data(), str.size());
    return arr;
  };

  // 1. Desenha o fundo da tela / janela modal
  if (isPauseMenu) {
    // Painel in-game no mesmo estilo do menu principal: janela maior,
    // linhas pretas sobre corpo marrom e texto Noto Sans 18px (suave).
    const int sw = g_screenWidth;
    const int sh = g_screenHeight;
    const int rowH = 20;
    const int headerH = 26;
    const int panelW = std::max(220, std::min(400, sw - 20));
    const int panelH = headerH + 11 * rowH + 8;
    const int boxX = (sw - panelW) / 2;
    const int boxY = (sh - panelH) / 2;

    graphics->setClip(0, 0, sw, sh);
    graphics->setColor(0);
    graphics->fillRect(boxX - 3, boxY - 3, panelW + 6, panelH + 6);
    graphics->setColor(6970180);
    graphics->fillRect(boxX, boxY, panelW, panelH);
    graphics->setColor(0);
    graphics->fillRect(boxX, boxY, panelW, headerH);
    graphics->fillRect(boxX, boxY + panelH - 8, panelW, 8);
    graphics->setColor(10193521);
    graphics->drawLine(boxX + 2, boxY, boxX + 2, boxY + panelH - 1);
    graphics->drawLine(boxX + panelW - 3, boxY, boxX + panelW - 3, boxY + panelH - 1);
    graphics->setColor(4009755);
    graphics->drawLine(boxX + 2, boxY + headerH, boxX + panelW - 3, boxY + headerH);
    graphics->drawLine(boxX + 2, boxY + panelH - 8, boxX + panelW - 3, boxY + panelH - 8);

    auto objBytes = [&](Object* o, int& len) -> const uint8_t* {
      len = 0;
      if (!o || o->kind != K_ARRAY) return nullptr;
      Array* a = static_cast<Array*>(o);
      len = a->len;
      return a->data.data();
    };
    // px explícito: rótulos longos em inglês (ex.: "Camera Movement") são
    // reduzidos para não encostar no valor à direita.
    auto textW = [&](const uint8_t* d, int len, int px) -> int {
      if (!d || len <= 0) return 0;
      return CjkFont::smoothAvailable() ? CjkFont::measureSmoothWidth(d, (size_t)len, px)
                                        : CjkFont::measureWidthScaled(d, (size_t)len, 2);
    };
    auto drawTxt = [&](const uint8_t* d, int len, int x, int y, uint32_t col, int px) {
      if (!d || len <= 0) return;
      graphics->setColor(col);
      if (CjkFont::smoothAvailable()) CjkFont::drawSmooth(graphics, x, y, d, (size_t)len, px);
      else CjkFont::drawScaled(graphics, x, y, d, (size_t)len, 2);
    };

    // Título "设置" centralizado no cabeçalho.
    {
      int len = 0;
      const uint8_t* d = objBytes(getGameString(2), len);
      if (d && len > 0) {
        const int w = CjkFont::smoothAvailable() ? CjkFont::measureSmoothWidth(d, (size_t)len, 20)
                                                 : CjkFont::measureWidthScaled(d, (size_t)len, 2);
        graphics->setColor(0xFFFFFF);
        if (CjkFont::smoothAvailable()) CjkFont::drawSmooth(graphics, boxX + (panelW - w) / 2, boxY + 2, d, (size_t)len, 20);
        else CjkFont::drawScaled(graphics, boxX + (panelW - w) / 2, boxY + 2, d, (size_t)len, 2);
      }
    }

    // Valores atuais nos mesmos campos estáticos do jogo.
    ClassInfo* cjClass2 = vm.findClass("cj");
    FieldInfo* fVol = cjClass2 ? vm.findField(cjClass2, "b:B") : nullptr;
    FieldInfo* fBgm = cjClass2 ? vm.findField(cjClass2, "b:Z") : nullptr;
    FieldInfo* fSfx = cjClass2 ? vm.findField(cjClass2, "c:Z") : nullptr;
    FieldInfo* fSpeed = cjClass2 ? vm.findField(cjClass2, "a:B") : nullptr;
    FieldInfo* fCam = cjClass2 ? vm.findField(cjClass2, "d:Z") : nullptr;
    const int volVal = (fVol && fVol->isStatic && fVol->index >= 0) ? cjClass2->statics[fVol->index].i : 0;
    const bool bgmVal = (fBgm && fBgm->isStatic && fBgm->index >= 0) ? (cjClass2->statics[fBgm->index].i != 0) : true;
    const bool sfxVal = (fSfx && fSfx->isStatic && fSfx->index >= 0) ? (cjClass2->statics[fSfx->index].i != 0) : true;
    const int speedVal = (fSpeed && fSpeed->isStatic && fSpeed->index >= 0) ? cjClass2->statics[fSpeed->index].i : 0;
    const bool camVal = (fCam && fCam->isStatic && fCam->index >= 0) ? (cjClass2->statics[fCam->index].i != 0) : false;
    const bool isZh2 = (Platform::getCurrentLanguage() == "zh");

    for (int i = 0; i < 11; ++i) {
      const int ry = boxY + headerH + i * rowH;
      const bool sel = (curH == i);
      const uint32_t col = sel ? 0xFFFFFF : 0xB0B0B0;
      graphics->setColor(0);
      graphics->fillRect(boxX + 10, ry, panelW - 20, rowH - 2);

      Object* lbl = nullptr;
      if (i < 5) lbl = getGameString(26 + i);
      else if (i == 5) lbl = makeByteArray(isZh2 ? "\xE8\xAF\xAD\xE8\xA8\x80" : "Language");
      else if (i == 6) lbl = makeByteArray("FPS");
      else if (i == 7) lbl = makeByteArray(isZh2 ? "\xE7\x94\xBB\xE9\x9D\xA2" : "Aspect");
      else if (i == 8) lbl = makeByteArray(isZh2 ? "\xE4\xBA\x91\xE7\xAB\xAF" : "Cloud");
      else if (i == 9) lbl = makeByteArray(isZh2 ? "\xE6\x9B\xB4\xE6\x96\xB0" : "Update");
      else lbl = makeByteArray(isZh2 ? "\xE4\xBD\x9C\xE5\xBC\x8A" : "Cheats");
      int ll = 0;
      const uint8_t* ld = objBytes(lbl, ll);

      if (i == 0) {
        drawTxt(ld, ll, boxX + 24, ry + 1, col, 18);
        // Barra de volume (0..10) no lugar do valor.
        const int barW = 90;
        const int barH = 8;
        const int bx = boxX + panelW - 24 - barW;
        const int by = ry + 5;
        graphics->setColor(0x7F7F7F);
        graphics->drawRect(bx, by, barW, barH);
        graphics->setColor(0);
        graphics->fillRect(bx + 1, by + 1, barW - 2, barH - 2);
        int fillW = (barW - 4) * volVal / 10;
        if (fillW < 0) fillW = 0;
        if (fillW > 0) {
          graphics->setColor(sel ? 0xFFFFFF : 0xB0B0B0);
          graphics->fillRect(bx + 2, by + 2, fillW, barH - 4);
        }
        if (sel) {
          // Setas ◀ ▶ somente no item 声音 (volume), alinhadas à barra.
          graphics->setColor(0xFFFFFF);
          const int cy = by + barH / 2;
          for (int k = 0; k < 5; ++k) {
            graphics->drawLine(bx - 11 + k, cy - k, bx - 11 + k, cy + k);
            graphics->drawLine(bx + barW + 7 - k, cy - k, bx + barW + 7 - k, cy + k);
          }
        }
        continue;
      }

      Object* val = nullptr;
      if (i == 1) val = getGameString(bgmVal ? 24 : 25);
      else if (i == 2) val = getGameString(sfxVal ? 24 : 25);
      else if (i == 3) val = getGameString(32 + speedVal);
      else if (i == 4) val = getGameString(camVal ? 24 : 25);
      else if (i == 5) val = makeByteArray(Platform::getLanguageDisplayName());
      else if (i == 6) val = makeByteArray(Platform::getTargetFps() == 15 ? "15" : "30");
      else if (i == 7) {
        const int asp = Platform::getAspectMode();
        val = makeByteArray(asp == 0 ? "Auto" : (asp == 1 ? "3:4" : "16:9"));
      } else if (i == 8) val = makeByteArray("Google");
      else if (i == 9) val = makeByteArray(isZh2 ? "\xE6\xA3\x80\xE6\x9F\xA5" : "Check");
      else val = makeByteArray(isZh2 ? "\xE6\x89\x93\xE5\xBC\x80" : "Open");

      int vl = 0;
      const uint8_t* vd = objBytes(val, vl);
      const int vw = textW(vd, vl, 18);
      const int valueX = boxX + panelW - 24 - vw;
      // Reduz o rótulo (até 11px) quando não cabe entre a coluna esquerda e
      // o valor — caso de "Camera Movement" em inglês no retrato.
      int lblPx = 18;
      const int maxLblW = valueX - 8 - (boxX + 24);
      while (lblPx > 11 && textW(ld, ll, lblPx) > maxLblW) --lblPx;
      drawTxt(ld, ll, boxX + 24, ry + 1, col, lblPx);
      drawTxt(vd, vl, valueX, ry + 1, col, 18);
    }

    graphics->setClip(0, 0, sw, sh);
    return;
  } else {
    // Menu de Título (moldura de tela cheia)
    Method* mGa = vm.findMethod(inst->cls, "a:(Ljavax/microedition/lcdui/Graphics;)V");
    if (mGa) {
      Value aArgs[2]; aArgs[0].o = selfObj; aArgs[1].o = gObj; Value aRet[2];
      vm.invoke(mGa, aArgs, aRet);
    }
    graphics->setColor(14467940);
    Object* titleBytes = getGameString(2);
    if (titleBytes && mBkA) {
      Value tArgs[5]; tArgs[0].o = gObj; tArgs[1].i = bw_i - 20; tArgs[2].i = bw_j - 98; tArgs[3].o = titleBytes; tArgs[4].i = 0; Value tRet[2];
      vm.invoke(mBkA, tArgs, tRet);
    }
  }

  // 2. Desenha as 11 linhas de opções
  int startY = bw_j - 88;
  graphics->setColor(14134162);

  // Rótulos dos itens originais 0..4
  for (int i = 0; i < 5; ++i) {
    Object* lbl = getGameString(26 + i);
    if (lbl && mBkA) {
      Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 18 * i; lArgs[3].o = lbl; lArgs[4].i = 0; Value lRet[2];
      vm.invoke(mBkA, lArgs, lRet);
    }
  }

  // Lê campos de som / exibição de cj
  ClassInfo* cjClass = vm.findClass("cj");
  FieldInfo* fCjByteB = cjClass ? vm.findField(cjClass, "b:B") : nullptr;
  FieldInfo* fCjBoolB = cjClass ? vm.findField(cjClass, "b:Z") : nullptr;
  FieldInfo* fCjBoolC = cjClass ? vm.findField(cjClass, "c:Z") : nullptr;
  FieldInfo* fCjByteA = cjClass ? vm.findField(cjClass, "a:B") : nullptr;
  FieldInfo* fCjBoolD = cjClass ? vm.findField(cjClass, "d:Z") : nullptr;

  int volVal = (fCjByteB && fCjByteB->isStatic && fCjByteB->index >= 0) ? cjClass->statics[fCjByteB->index].i : 0;
  bool bgmVal = (fCjBoolB && fCjBoolB->isStatic && fCjBoolB->index >= 0) ? (cjClass->statics[fCjBoolB->index].i != 0) : true;
  bool vibVal = (fCjBoolC && fCjBoolC->index >= 0) ? (cjClass->statics[fCjBoolC->index].i != 0) : true;
  int brightVal = (fCjByteA && fCjByteA->isStatic && fCjByteA->index >= 0) ? cjClass->statics[fCjByteA->index].i : 0;
  bool helpVal = (fCjBoolD && fCjBoolD->isStatic && fCjBoolD->index >= 0) ? (cjClass->statics[fCjBoolD->index].i != 0) : false;

  // Valor 0: Barra de volume
  Method* mLe = vm.findMethod(inst->cls, "e:(Ljavax/microedition/lcdui/Graphics;III)V");
  if (mLe) {
    Value eArgs[5]; eArgs[0].o = selfObj; eArgs[1].o = gObj; eArgs[2].i = bw_i + 30; eArgs[3].i = startY; eArgs[4].i = volVal; Value eRet[2];
    vm.invoke(mLe, eArgs, eRet);
  }

  // Valor 1: BGM
  Method* mLbToggle = vm.findMethod(inst->cls, "b:(Ljavax/microedition/lcdui/Graphics;IIZ)V");
  graphics->setColor(curH == 1 ? 0xFFFFFF : 0x7F7F7F);
  if (mLbToggle) {
    Value bArgs[5]; bArgs[0].o = selfObj; bArgs[1].o = gObj; bArgs[2].i = bw_i + 49; bArgs[3].i = startY + 18; bArgs[4].i = bgmVal ? 1 : 0; Value bRet[2];
    vm.invoke(mLbToggle, bArgs, bRet);
  }

  // Valor 2: Vibração
  graphics->setColor(curH == 2 ? 0xFFFFFF : 0x7F7F7F);
  if (mLbToggle) {
    Value bArgs[5]; bArgs[0].o = selfObj; bArgs[1].o = gObj; bArgs[2].i = bw_i + 49; bArgs[3].i = startY + 36; bArgs[4].i = vibVal ? 1 : 0; Value bRet[2];
    vm.invoke(mLbToggle, bArgs, bRet);
  }

  // Valor 3: Iluminação
  graphics->setColor(curH == 3 ? 0xFFFFFF : 0x7F7F7F);
  Object* brightStr = getGameString(32 + brightVal);
  if (brightStr && mBkA_flags) {
    Value brArgs[6]; brArgs[0].o = gObj; brArgs[1].i = bw_i + 49; brArgs[2].i = startY + 54; brArgs[3].o = brightStr; brArgs[4].i = 0; brArgs[5].i = 1; Value brRet[2];
    vm.invoke(mBkA_flags, brArgs, brRet);
  }

  // Valor 4: Guia de Teclas / Ajuda
  graphics->setColor(curH == 4 ? 0xFFFFFF : 0x7F7F7F);
  if (mLbToggle) {
    Value bArgs[5]; bArgs[0].o = selfObj; bArgs[1].o = gObj; bArgs[2].i = bw_i + 49; bArgs[3].i = startY + 72; bArgs[4].i = helpVal ? 1 : 0; Value bRet[2];
    vm.invoke(mLbToggle, bArgs, bRet);
  }

  bool isZh = (Platform::getCurrentLanguage() == "zh");

  // Item 5: Idioma (Language)
  graphics->setColor(14134162);
  Object* lblLang = makeByteArray(isZh ? "\xE8\xAF\xAD\xE8\xA8\x80" : "Language");
  if (lblLang && mBkA) {
    Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 90; lArgs[3].o = lblLang; lArgs[4].i = 0; Value lRet[2];
    vm.invoke(mBkA, lArgs, lRet);
  }
  graphics->setColor(curH == 5 ? 0xFFFFFF : 0x7F7F7F);
  std::string txtLang = Platform::getLanguageDisplayName();
  Object* valLang = makeByteArray(txtLang);
  if (valLang && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i + 49; vArgs[2].i = startY + 90; vArgs[3].o = valLang; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // Item 6: Taxa de Quadros (FPS)
  graphics->setColor(14134162);
  Object* lblFps = makeByteArray("FPS");
  if (lblFps && mBkA) {
    Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 108; lArgs[3].o = lblFps; lArgs[4].i = 0; Value lRet[2];
    vm.invoke(mBkA, lArgs, lRet);
  }
  graphics->setColor(curH == 6 ? 0xFFFFFF : 0x7F7F7F);
  std::string txtFps = (Platform::getTargetFps() == 15) ? "15" : "30";
  Object* valFps = makeByteArray(txtFps);
  if (valFps && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i + 49; vArgs[2].i = startY + 108; vArgs[3].o = valFps; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // Item 7: Proporção de Tela (Aspect Ratio)
  graphics->setColor(14134162);
  Object* lblTela = makeByteArray(isZh ? "\xE7\x94\xBB\xE9\x9D\xA2" : "Aspect");
  if (lblTela && mBkA) {
    Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 126; lArgs[3].o = lblTela; lArgs[4].i = 0; Value lRet[2];
    vm.invoke(mBkA, lArgs, lRet);
  }
  graphics->setColor(curH == 7 ? 0xFFFFFF : 0x7F7F7F);
  int curAspect = Platform::getAspectMode();
  std::string txtAspect = (curAspect == 0) ? "Auto" : ((curAspect == 1) ? "3:4" : "16:9");
  Object* valTela = makeByteArray(txtAspect);
  if (valTela && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i + 49; vArgs[2].i = startY + 126; vArgs[3].o = valTela; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // Item 8: Cloud Save (Google Drive)
  graphics->setColor(14134162);
  Object* lblCloud = makeByteArray(isZh ? "\xE4\xBA\x91\xE7\xAB\xAF" : "Cloud");
  if (lblCloud && mBkA) {
    Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 144; lArgs[3].o = lblCloud; lArgs[4].i = 0; Value lRet[2];
    vm.invoke(mBkA, lArgs, lRet);
  }
  graphics->setColor(curH == 8 ? 0xFFFFFF : 0x7F7F7F);
  std::string txtCloud = "Google";
  Object* valCloud = makeByteArray(txtCloud);
  if (valCloud && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i + 49; vArgs[2].i = startY + 144; vArgs[3].o = valCloud; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // Item 9: Atualizações (Verificar)
  graphics->setColor(14134162);
  Object* lblUpdate = makeByteArray(isZh ? "\xE6\x9B\xB4\xE6\x96\xB0" : "Update");
  if (lblUpdate && mBkA) {
    Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 162; lArgs[3].o = lblUpdate; lArgs[4].i = 0; Value lRet[2];
    vm.invoke(mBkA, lArgs, lRet);
  }
  graphics->setColor(curH == 9 ? 0xFFFFFF : 0x7F7F7F);
  std::string txtUpdate = isZh ? "\xE6\xA3\x80\xE6\x9F\xA5" : "Check";
  Object* valUpdate = makeByteArray(txtUpdate);
  if (valUpdate && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i + 49; vArgs[2].i = startY + 162; vArgs[3].o = valUpdate; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // Item 10: Cheats (Menu Secreto de Trapaças)
  graphics->setColor(14134162);
  Object* lblCheats = makeByteArray(isZh ? "\xE4\xBD\x9C\xE5\xBC\x8A" : "Cheats");
  if (lblCheats && mBkA) {
    Value lArgs[5]; lArgs[0].o = gObj; lArgs[1].i = bw_i - 67; lArgs[2].i = startY + 180; lArgs[3].o = lblCheats; lArgs[4].i = 0; Value lRet[2];
    vm.invoke(mBkA, lArgs, lRet);
  }
  graphics->setColor(curH == 10 ? 0xFFFFFF : 0x7F7F7F);
  std::string txtCheats = isZh ? "\xE6\x89\x93\xE5\xBC\x80" : "Open";
  Object* valCheats = makeByteArray(txtCheats);
  if (valCheats && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i + 49; vArgs[2].i = startY + 180; vArgs[3].o = valCheats; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }
}

// -------------------------------------------------------------
// bw: Tela de Abertura e Fundo do Menu de Título (Heroes Lore 2)
// Renderiza o fundo, o logotipo, o código da versão original ("V.1.0.2")
// e, logo abaixo, o código da versão do recompilador ("v0.2.2")
// -------------------------------------------------------------
static void bw_a_native(VM& vm, Value* args, Value*) {
  Object* gObj = args[1].o;
  if (!gObj || gObj->kind != K_GRAPHICS) return;
  GraphicsObj* graphics = static_cast<GraphicsObj*>(gObj);

  ClassInfo* bwClass = vm.findClass("bw");
  FieldInfo* fG = bwClass ? vm.findField(bwClass, "g:I") : nullptr;
  FieldInfo* fH = bwClass ? vm.findField(bwClass, "h:I") : nullptr;
  FieldInfo* fI = bwClass ? vm.findField(bwClass, "i:I") : nullptr;
  FieldInfo* fJ = bwClass ? vm.findField(bwClass, "j:I") : nullptr;

  int bw_g = (fG && fG->isStatic && fG->index >= 0) ? bwClass->statics[fG->index].i : g_screenWidth;
  int bw_h = (fH && fH->isStatic && fH->index >= 0) ? bwClass->statics[fH->index].i : g_screenHeight;
  int bw_i = (fI && fI->isStatic && fI->index >= 0) ? bwClass->statics[fI->index].i : (bw_g / 2);
  int bw_j = (fJ && fJ->isStatic && fJ->index >= 0) ? bwClass->statics[fJ->index].i : (bw_h / 2);

  // 1. Limpa tela com preto
  graphics->setColor(0);
  graphics->fillRect(0, 0, bw_g, bw_h);

  ClassInfo* asClass = vm.findClass("as");
  FieldInfo* fImgO = asClass ? vm.findField(asClass, "o:[Ljavax/microedition/lcdui/Image;") : nullptr;
  Array* arrO = (fImgO && fImgO->isStatic && fImgO->index >= 0) ? static_cast<Array*>(asClass->statics[fImgO->index].o) : nullptr;

  auto getArrayElem = [](Array* arr, int idx) -> Object* {
    if (!arr || idx < 0 || idx >= arr->len) return nullptr;
    Object** r = arr->refs();
    return r ? r[idx] : nullptr;
  };

  // 2. Logo do jogo (arrO[1]) em (bw_i, bw_j + 3, anchor=33)
  Object* img1 = getArrayElem(arrO, 1);
  if (img1 && img1->kind == K_IMAGE) {
    graphics->drawImage(static_cast<ImageObj*>(img1), bw_i, bw_j + 3, 33);
  }

  // 3. Texto da versão original "V.1.0.2"
  ClassInfo* bkClass = vm.findClass("bk");
  Method* mBkA_flags = bkClass ? vm.findMethod(bkClass, "a:(Ljavax/microedition/lcdui/Graphics;II[BII)V") : nullptr;

  auto makeByteArray = [&](const std::string& str) -> Object* {
    Array* arr = vm.newArray('B', (int)str.size());
    memcpy(arr->data.data(), str.data(), str.size());
    return arr;
  };

  graphics->setColor(0xFFFFFF);
  Object* origVerBytes = makeByteArray("V.1.0.2");
  if (origVerBytes && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i; vArgs[2].i = bw_j + 5; vArgs[3].o = origVerBytes; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // 4. Texto da nossa versão nativa logo abaixo: "v0.2.2" (tom azul celeste Frozen Sea)
  graphics->setColor(0x80C0FF);
  std::string recompVer = "v" HL_VERSION_NUM;
  Object* recompVerBytes = makeByteArray(recompVer);
  if (recompVerBytes && mBkA_flags) {
    Value vArgs[6]; vArgs[0].o = gObj; vArgs[1].i = bw_i; vArgs[2].i = bw_j + 18; vArgs[3].o = recompVerBytes; vArgs[4].i = 0; vArgs[5].i = 1; Value vRet[2];
    vm.invoke(mBkA_flags, vArgs, vRet);
  }

  // 5. Logo operadora/SKT (arrO[2]) em (5, 5, anchor=20)
  Object* img2 = getArrayElem(arrO, 2);
  if (img2 && img2->kind == K_IMAGE) {
    graphics->drawImage(static_cast<ImageObj*>(img2), 5, 5, 20);
  }

  // 6. Rodapé do jogo (arrO[0]) em (bw_i, bw_h - 26, anchor=17)
  Object* img0 = getArrayElem(arrO, 0);
  if (img0 && img0->kind == K_IMAGE) {
    graphics->drawImage(static_cast<ImageObj*>(img0), bw_i, bw_h - 26, 17);
  }
}

// -------------------------------------------------------------
// b.b:(I)V — Dano e Cura do jogador (God Mode)
// -------------------------------------------------------------
static void player_takeDamage_native(VM& vm, Value* args, Value*) {
  Instance* inst = static_cast<Instance*>(args[0].o);
  int amount = args[1].i;
  if (!inst) return;

  ClassInfo* bCls = vm.findClass("b");
  if (!bCls) return;

  FieldInfo* fA = vm.findField(bCls, "a:I"); // HP atual
  FieldInfo* fD = vm.findField(bCls, "d:I"); // HP maximo
  if (!fA || !fD) return;

  int curHp = inst->f[fA->index].i;
  int maxHp = inst->f[fD->index].i;

  if (Cheats::isGodMode()) {
    // Modo Deus: HP sempre travado no maximo, ignora completamente danos
    inst->f[fA->index].i = maxHp;
  } else {
    curHp += amount;
    if (curHp > maxHp) curHp = maxHp;
    else if (curHp < 0) curHp = 0;
    inst->f[fA->index].i = curHp;
  }

  // Notifica o HUD bd para redesenhar a barra de vida
  ClassInfo* bdCls = vm.findClass("bd");
  if (bdCls) {
    FieldInfo* fInst = vm.findField(bdCls, "a:Lbd;");
    if (fInst && fInst->isStatic && fInst->index >= 0 && fInst->index < (int)bdCls->statics.size()) {
      Instance* bdObj = static_cast<Instance*>(bdCls->statics[fInst->index].o);
      if (bdObj) {
        FieldInfo* fFlagD = vm.findField(bdCls, "d:Z");
        if (fFlagD && fFlagD->index >= 0 && fFlagD->index < (int)bdObj->f.size()) {
          bdObj->f[fFlagD->index].i = 1;
        }
      }
    }
  }

  // Morte do jogador (apenas se nao estiver em God Mode)
  if (!Cheats::isGodMode() && inst->f[fA->index].i == 0) {
    ClassInfo* nCls = vm.findClass("n");
    int nb = 0;
    if (nCls) {
      FieldInfo* fNb = vm.findField(nCls, "b:Z");
      if (fNb && fNb->isStatic && fNb->index >= 0 && fNb->index < (int)nCls->statics.size()) {
        nb = nCls->statics[fNb->index].i;
      }
    }
    if (!nb) {
      Method* mF = vm.findMethod(inst->cls, "f:(B)V");
      if (mF) {
        Value fArgs[2]; fArgs[0].o = inst; fArgs[1].i = 6; Value fRet[2];
        vm.invoke(mF, fArgs, fRet);
      }
      FieldInfo* fV = vm.findField(inst->cls, "v:B");
      if (fV && fV->index >= 0 && fV->index < (int)inst->f.size()) {
        inst->f[fV->index].i = 0;
      }
    }
  }
}

// -------------------------------------------------------------
// b.a:(I)V — Consumo e Recuperação de SP (SP Infinito)
// -------------------------------------------------------------
static void player_changeSp_native(VM& vm, Value* args, Value*) {
  Instance* inst = static_cast<Instance*>(args[0].o);
  int amount = args[1].i;
  if (!inst) return;

  ClassInfo* bCls = vm.findClass("b");
  if (!bCls) return;

  FieldInfo* fB = vm.findField(bCls, "b:I"); // SP atual
  FieldInfo* fE = vm.findField(bCls, "e:I"); // SP maximo
  if (!fB || !fE) return;

  int curSp = inst->f[fB->index].i;
  int maxSp = inst->f[fE->index].i;

  if (Cheats::isInfiniteSp()) {
    // SP Infinito: SP sempre no maximo, nenhum gasto
    inst->f[fB->index].i = maxSp;
  } else {
    curSp += amount;
    if (curSp > maxSp) curSp = maxSp;
    else if (curSp < 0) curSp = 0;
    inst->f[fB->index].i = curSp;
  }

  // Notifica o HUD bd para redesenhar a barra de SP
  ClassInfo* bdCls = vm.findClass("bd");
  if (bdCls) {
    FieldInfo* fInst = vm.findField(bdCls, "a:Lbd;");
    if (fInst && fInst->isStatic && fInst->index >= 0 && fInst->index < (int)bdCls->statics.size()) {
      Instance* bdObj = static_cast<Instance*>(bdCls->statics[fInst->index].o);
      if (bdObj) {
        FieldInfo* fFlagE = vm.findField(bdCls, "e:Z");
        if (fFlagE && fFlagE->index >= 0 && fFlagE->index < (int)bdObj->f.size()) {
          bdObj->f[fFlagE->index].i = 1;
        }
      }
    }
  }
}

}  // namespace hl
