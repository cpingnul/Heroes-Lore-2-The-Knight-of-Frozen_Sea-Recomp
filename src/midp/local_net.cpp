// local_net.cpp — armazém local do HL2 (ver local_net.h).
//
// Protocolo (reference/decompiled_cfr/r.java, af.java):
//   requisição do cliente: [op][...]          (af.a:([B)Z — este módulo)
//   resposta do "servidor": [op][status][X][n][len,blob]*n
//     enfileirada em af.a:([B)V; r.void_c a consome e chama r.boolean_a.
//   Status: 0 = sucesso e != 0 = falha, nos dois casos (11 e 19). Em 19 com
//   falha o cliente devolve o item ao inventário.
//
// Estado: lista de itens guardados (blobs opacos do cp.byte_arr_a()).
// Em 19 com r.e >= 0 o item é guardado; com r.e < 0 é uma movimentação
// interna do armazém (só confirmada, sem alterar a lista).
// Em 11 o item removido é o índice r.e (o servidor original recebia só a
// quantidade, então o índice vem do estado do cliente).
#include "local_net.h"
#include "../platform/platform.h"

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <vector>

namespace hl {

// Implementado em src/vm/natives.cpp: filtra o diálogo de opções do menu de
// itens (remove "查看详情", que virou redundante com o painel à direita).
bool bf_filterItemDialog(VM& vm, Value* args, Value* ret);

namespace LocalNet {
namespace {

// Capacidade do armazém local (pedido do usuário: 100 itens). O original tinha
// ci(15) (u.java), mas o limite é imposto aqui; a contagem cabe em 1 byte.
constexpr size_t kSlots = 100;
// Status no cliente (r.java): 0 = sucesso; != 0 = falha.
//   11 (retirar): 0 → o item vai para o inventário.
//   19 (guardar): != 0 → o cliente devolve o item ao inventário (e mostra aviso).
constexpr uint8_t kStatusOk = 0;
constexpr uint8_t kStatusFail = 1;

std::vector<std::vector<uint8_t>> s_items;
bool s_loaded = false;

// ---- Ouro do armazém de rede (protocolo op 17/20) ----
// op 17: [17][int32 saldo]                      — consulta (sem status)
// op 20: cliente envia [20][int32 delta];        delta > 0 = guardar (personagem→armazém),
//        delta < 0 = retirar (armazém→personagem). Resposta: [20][status][int32 saldo].
//        Em falha o cliente devolve o delta ao ouro do personagem e mostra o aviso.
// O limite de 999999999 é o mesmo do jogo (u.java, var_int_f).
constexpr int64_t kGoldMax = 999999999;
int32_t s_gold = 0;
bool s_goldLoaded = false;

std::string goldPath(VM& vm) {
  return Platform::getRmsDir(&vm) + "/heroes_gold.bin";
}

void loadGold(VM& vm) {
  if (s_goldLoaded) return;
  s_goldLoaded = true;
  std::ifstream in(goldPath(vm), std::ios::binary);
  if (!in) return;
  uint8_t b[4] = {0, 0, 0, 0};
  in.read(reinterpret_cast<char*>(b), 4);
  if (in.gcount() != 4) {
    boot_log("[LocalNet] arquivo de ouro truncado; saldo tratado como 0\n");
    s_gold = 0;
    return;
  }
  int64_t v = (int32_t)((uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 |
                        (uint32_t)b[2] << 8 | (uint32_t)b[3]);
  // Arquivo corrompido/legado: mantém o saldo dentro do limite do jogo.
  if (v < 0) v = 0;
  if (v > kGoldMax) v = kGoldMax;
  s_gold = (int32_t)v;
  boot_log("[LocalNet] ouro do armazem carregado: %d\n", (int)s_gold);
}

void saveGold(VM& vm) {
  std::ofstream out(goldPath(vm), std::ios::binary | std::ios::trunc);
  if (!out) {
    boot_log("[LocalNet] falha ao gravar o ouro do armazem\n");
    return;
  }
  const uint32_t v = (uint32_t)s_gold;
  const uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
  out.write(reinterpret_cast<const char*>(b), 4);
}

void appendBeInt(std::vector<uint8_t>& msg, int32_t v) {
  const uint32_t u = (uint32_t)v;
  msg.push_back((uint8_t)(u >> 24));
  msg.push_back((uint8_t)(u >> 16));
  msg.push_back((uint8_t)(u >> 8));
  msg.push_back((uint8_t)u);
}

std::string storePath(VM& vm) {
  return Platform::getRmsDir(&vm) + "/heroes_warehouse.bin";
}

void save(VM& vm);

void load(VM& vm) {
  if (s_loaded) return;
  s_loaded = true;
  s_items.clear();
  std::ifstream in(storePath(vm), std::ios::binary);
  if (!in) return;
  int count = in.get();
  if (count < 0) count = 0;
  for (int i = 0; i < count && in; ++i) {
    int len = in.get();
    if (len < 0) break;
    if (len == 0) continue;  // blob vazio é ignorado pelo cliente; não indexar
    std::vector<uint8_t> blob((size_t)len);
    in.read(reinterpret_cast<char*>(blob.data()), len);
    if (!in) break;
    s_items.push_back(blob);
  }
  // O armazém foi ampliado para 100 slots; arquivos antigos/corrompidos com
  // mais entradas são truncados para o limite (senão o contador de 1 byte da
  // UI estoura e os índices do cliente deixam de casar com os do servidor).
  if (s_items.size() > kSlots) {
    boot_log("[LocalNet] armazem com %d itens; truncando para %d\n",
             (int)s_items.size(), (int)kSlots);
    s_items.resize(kSlots);
    save(vm);
  }
  boot_log("[LocalNet] armazem carregado: %d itens\n", (int)s_items.size());
}

void save(VM& vm) {
  std::ofstream out(storePath(vm), std::ios::binary | std::ios::trunc);
  if (!out) {
    boot_log("[LocalNet] falha ao gravar o armazem\n");
    return;
  }
  // Remove blobs que o cliente ignoraria (vazios ou >255), para a contagem
  // gravada casar com os itens realmente escritos.
  s_items.erase(std::remove_if(s_items.begin(), s_items.end(),
                               [](const std::vector<uint8_t>& b) {
                                 return b.empty() || b.size() > 255;
                               }),
                s_items.end());
  if (s_items.size() > kSlots) s_items.resize(kSlots);
  out.put((char)(uint8_t)s_items.size());
  for (const auto& blob : s_items) {
    out.put((char)(uint8_t)blob.size());
    out.write(reinterpret_cast<const char*>(blob.data()), (std::streamsize)blob.size());
  }
}

// Campo estático de uma classe do jogo (chave "nome:desc", como no restante do VM).
bool readStatic(VM& vm, const char* cls, const char* key, int32_t& out) {
  ClassInfo* c = vm.findClass(cls);
  if (!c) return false;
  FieldInfo* f = vm.findField(c, key);
  if (!f || f->index < 0 || f->index >= (int)c->statics.size()) return false;
  out = c->statics[f->index].i;
  return true;
}

bool writeStatic(VM& vm, const char* cls, const char* key, int32_t v) {
  ClassInfo* c = vm.findClass(cls);
  if (!c) return false;
  FieldInfo* f = vm.findField(c, key);
  if (!f || f->index < 0 || f->index >= (int)c->statics.size()) return false;
  c->statics[f->index].i = v;
  return true;
}

// Coloca uma mensagem na fila que o jogo consome (af.a:([B)V).
void enqueue(VM& vm, const std::vector<uint8_t>& msg) {
  ClassInfo* af = vm.findClass("af");
  if (!af) return;
  Method* m = vm.findMethod(af, "a:([B)V");
  if (!m) return;
  Array* arr = vm.newArray('B', (int)msg.size());
  if (!msg.empty()) std::memcpy(arr->data.data(), msg.data(), msg.size());
  Value args[1];
  args[0].o = arr;
  Value ret{};
  vm.invoke(m, args, &ret);
}

// [op][status][X][n][len,blob]*n   (X é um byte que o cliente ignora)
std::vector<uint8_t> withList(uint8_t op, uint8_t status) {
  std::vector<uint8_t> msg{op, status, 0, (uint8_t)s_items.size()};
  for (const auto& blob : s_items) {
    msg.push_back((uint8_t)blob.size());
    msg.insert(msg.end(), blob.begin(), blob.end());
  }
  return msg;
}

// Inteiro big-endian (f.int_a do jogo), usado no cabeçalho do blob do item.
int32_t beInt(const std::vector<uint8_t>& b, size_t off) {
  if (b.size() < off + 4) return -1;
  return (int32_t)((uint32_t)b[off] << 24 | (uint32_t)b[off + 1] << 16 |
                   (uint32_t)b[off + 2] << 8 | (uint32_t)b[off + 3]);
}

// Log do cabeçalho do blob: [g tipo][h subtipo][c quantidade 4][f id 4]...
void logBlob(const char* acao, const std::vector<uint8_t>& blob) {
  if (blob.size() < 10) {
    boot_log("[LocalNet] %s: blob curto (%d bytes)\n", acao, (int)blob.size());
    return;
  }
  boot_log("[LocalNet] %s: tipo=%d sub=%d quantidade=%d id=%d\n", acao,
           (int)(int8_t)blob[0], (int)(int8_t)blob[1], beInt(blob, 2), beInt(blob, 6));
}

// [10][X][n][len,blob]*n — listagem pedida pelo cliente
std::vector<uint8_t> listOnly() {
  std::vector<uint8_t> msg = withList(10, 0);
  // remove o byte de status (a listagem 10 não tem status)
  msg.erase(msg.begin() + 1);
  return msg;
}

void handleRequest(VM& vm, const std::vector<uint8_t>& req) {
  if (req.empty()) return;
  const uint8_t op = req[0];
  if (op != 1) boot_log("[LocalNet] requisicao op=%d (%d bytes)\n", (int)op, (int)req.size());
  switch (op) {
    case 1:   // keep-alive (c.java)
      return;
    case 2:   // login: resposta sem dados extras (by2 = 0)
      enqueue(vm, {2, 0});
      return;
    case 5:  // aviso/notícia do servidor pós-login: não respondemos.
      // A resposta cria a tela az (página de texto "Notice"); sem servidor real
      // não há notícia a mostrar. Antes respondíamos texto vazio, o que fazia
      // az.a() indexar vetor vazio (AIOOBE a cada quadro).
      boot_log("[LocalNet] notificacao do servidor (op 5) ignorada\n");
      return;
    case 6:   // envio da conta: sem resposta própria
      return;
    case 10:  // listar armazém
      load(vm);
      enqueue(vm, listOnly());
      return;
    case 11: {  // retirar item de índice r.e
      load(vm);
      int32_t e = 0;
      readStatic(vm, "r", "e:B", e);
      const size_t idx = (size_t)(uint8_t)e;
      uint8_t status = kStatusFail;
      if ((int8_t)e >= 0 && idx < s_items.size()) {
        logBlob("retirar", s_items[idx]);
        s_items.erase(s_items.begin() + (long)idx);
        status = 0;  // 0 = sucesso para 11
        save(vm);
      }
      boot_log("[LocalNet] retirar idx=%d (req %d bytes) -> %s (%d itens)\n",
               (int)(int8_t)e, (int)req.size(), status == 0 ? "ok" : "falha",
               (int)s_items.size());
      enqueue(vm, withList(11, status));
      return;
    }
    case 17: {  // consulta do ouro do armazém (tela aa: Network/Single)
      loadGold(vm);
      std::vector<uint8_t> msg{17};
      appendBeInt(msg, s_gold);
      enqueue(vm, msg);
      boot_log("[LocalNet] ouro: consulta -> saldo=%d\n", (int)s_gold);
      return;
    }
    case 19: {  // guardar item: [19][len][blob]
      load(vm);
      int32_t e = 0;
      readStatic(vm, "r", "e:B", e);
      if (req.size() < 2 || req[1] == 0 || req.size() < 2 + (size_t)req[1]) {
        boot_log("[LocalNet] guardar: pedido truncado/vazio; falha\n");
        enqueue(vm, withList(19, kStatusFail));
        return;
      }
      const size_t len = req[1];
      if ((int8_t)e < 0) {
        // movimentação interna do armazém: só confirma (sem lista, como bl2 no cliente)
        boot_log("[LocalNet] movimentacao interna (e=%d)\n", (int)(int8_t)e);
        enqueue(vm, {19, kStatusOk});
        return;
      }
      if (s_items.size() >= kSlots) {
        // Armazém cheio: falha, e o cliente devolve o item ao inventário.
        boot_log("[LocalNet] armazem cheio (%d); item devolvido ao inventario\n", (int)kSlots);
        enqueue(vm, withList(19, kStatusFail));
        return;
      }
      s_items.emplace_back(req.begin() + 2, req.begin() + 2 + (long)len);
      save(vm);
      logBlob("guardar", s_items.back());
      boot_log("[LocalNet] guardar item (%d bytes) -> %d itens\n", (int)len,
               (int)s_items.size());
      enqueue(vm, withList(19, kStatusOk));
      return;
    }
    case 20: {  // transferência de ouro entre personagem e armazém (tela cr)
      loadGold(vm);
      if (req.size() < 5) {
        boot_log("[LocalNet] ouro: pedido de transferencia curto (%d bytes)\n", (int)req.size());
        std::vector<uint8_t> fail{20, kStatusFail};
        appendBeInt(fail, s_gold);
        enqueue(vm, fail);
        return;
      }
      const int32_t delta = beInt(req, 1);  // > 0 guardar; < 0 retirar
      const int32_t before = s_gold;
      bool ok = true;
      const int64_t next = (int64_t)s_gold + (int64_t)delta;
      if (delta > 0 && next > kGoldMax) ok = false;  // guardar estouraria o limite do jogo
      if (delta < 0 && next < 0) ok = false;         // saldo do armazém insuficiente
      if (ok) {
        s_gold = (int32_t)next;
        saveGold(vm);
      } else {
        s_gold = before;
      }
      const int64_t deltaAbs = (int64_t)delta >= 0 ? (int64_t)delta : -(int64_t)delta;
      boot_log("[LocalNet] ouro: %s %lld -> %s (saldo %d)\n",
               delta >= 0 ? "guardar" : "retirar", (long long)deltaAbs,
               ok ? "ok" : "falha", (int)s_gold);
      std::vector<uint8_t> msg{20, (uint8_t)(ok ? kStatusOk : kStatusFail)};
      appendBeInt(msg, s_gold);
      enqueue(vm, msg);
      return;
    }
    default:
      boot_log("[LocalNet] comando desconhecido %d (%d bytes)\n", (int)op, (int)req.size());
      return;
  }
}

// af.a:(Ljava/lang/String;Ljava/lang/String;ZZ)B — conexão. Não há socket:
// marca como conectado e devolve 48 (= sucesso do handshake original).
void Af_connect(VM& vm, Value*, Value* ret) {
  load(vm);
  writeStatic(vm, "af", "a:Z", 1);   // var_boolean_a (conectado)
  writeStatic(vm, "af", "b:Z", 0);   // var_boolean_b (ocupado)
  ret->i = 48;
  boot_log("[LocalNet] conexao local estabelecida\n");
}

// O login (op 2) cria um bx modal "Authenticating user..." direto em r.b
// (r.java, boolean_b case 2), sem passar por nenhum hook de diálogo. Como o
// login local é instantâneo, zera o ponteiro para o bx não ser exibido.
// ATENÇÃO: nomes de campo são os do bytecode/javap, não os do CFR:
//   r.var_r_a -> "a:Lr;" (javap: putstatic Field a:Lr;)
//   g.b       -> "b:Lg;" (javap: putfield Field g.b:Lg;)
void dismissLoginBox(VM& vm) {
  ClassInfo* rc = vm.findClass("r");
  if (!rc) return;
  FieldInfo* fr = vm.findField(rc, "a:Lr;");
  if (!fr || fr->index < 0 || fr->index >= (int)rc->statics.size()) {
    boot_log("[LocalNet] caixa de login: campo r.a:Lr; nao encontrado\n");
    return;
  }
  Object* rinst = rc->statics[fr->index].o;
  if (!rinst) return;
  FieldInfo* fb = vm.findField(rc, "b:Lg;");
  if (!fb || fb->index < 0) {
    boot_log("[LocalNet] caixa de login: campo g.b:Lg; nao encontrado\n");
    return;
  }
  Instance* inst = static_cast<Instance*>(rinst);
  if (fb->index >= (int)inst->f.size()) return;
  inst->f[fb->index].o = nullptr;
  boot_log("[LocalNet] caixa de login dispensada\n");
}

// af.a:([B)Z — envio. args[0] = mensagem de requisição.
void Af_send(VM& vm, Value* args, Value* ret) {
  Array* arr = static_cast<Array*>(args[0].o);
  std::vector<uint8_t> req;
  if (arr) req.assign(arr->data.begin(), arr->data.begin() + arr->len);
  if (!req.empty() && req[0] == 2) dismissLoginBox(vm);
  handleRequest(vm, req);
  ret->i = 1;
}

// j.run:()V — leitor de socket: não há socket, então a thread encerra.
void J_run(VM&, Value*, Value*) {}

// g.a:(BI[[B)V — abre um diálogo (ba). Na tela do Armazém de Rede (ca, modo 4)
// o diálogo "Conectar à rede? (custo de ligação)" é dispensado: segue direto
// para o callback de OK (ca.a:(BB)V com (2, 0)), que cria a sessão cl.
// Os demais diálogos executam o bytecode original.
void G_openDialog(VM& vm, Value* args, Value* ret) {
  Object* self = args[0].o;
  const int by2 = (int8_t)args[1].i;
  ClassInfo* caCls = vm.findClass("ca");
  if (self && by2 == 2 && caCls && vm.isInstance(self, caCls)) {
    FieldInfo* fMode = vm.findField(caCls, "a:B");
    Instance* inst = static_cast<Instance*>(self);
    if (fMode && fMode->index >= 0 && fMode->index < (int)inst->f.size() &&
        (int8_t)inst->f[fMode->index].i == 4) {
      Method* ok = vm.findMethod(self->cls, "a:(BB)V");
      if (ok) {
        Value cargs[3];
        cargs[0].o = self;
        cargs[1].i = 2;
        cargs[2].i = 0;
        vm.invoke(ok, cargs, ret);
        boot_log("[LocalNet] dialogo de conexao dispensado (armazem local)\n");
        return;
      }
    }
  }
  // Menu de itens (bf): o painel direito já mostra os detalhes, então a opção
  // "查看详情" é removida. Livros de receita mantêm o diálogo original.
  if (bf_filterItemDialog(vm, args, ret)) return;
  ClassInfo* gCls = vm.findClass("g");
  Method* orig = gCls ? vm.findMethod(gCls, "a:(BI[[B)V") : nullptr;
  if (orig) vm.invokeRaw(orig, args, ret);
}

// r.b:(B)V — encerramento/estado da sessão de rede. `r.run()` chama b(10)
// ("conexão perdida") ao terminar; se o usuário já saiu da sessão, `r.e()`
// zerou `r.var_e_a` e o bytecode original lança NPE ao buscar o texto do aviso.
// Nesse caso pulamos (a sessão já terminou e não há o que avisar); nos demais
// casos roda o bytecode original.
void R_b(VM& vm, Value* args, Value* ret) {
  const int by2 = (int)(int8_t)args[1].i;
  if (by2 == 10) {
    bool textoNulo = true;
    ClassInfo* rc = vm.findClass("r");
    if (rc) {
      // Campo do bytecode: r.var_e_a -> "a:Le;" (o CFR renomeia para var_e_a).
      FieldInfo* fv = vm.findField(rc, "a:Le;");
      if (fv && fv->index >= 0 && fv->index < (int)rc->statics.size()) {
        textoNulo = rc->statics[fv->index].o == nullptr;
      }
    }
    if (textoNulo) {
      boot_log("[LocalNet] fim de sessao: aviso de conexao perdida dispensado "
               "(textos ja liberados por r.e)\n");
      writeStatic(vm, "r", "d:B", -1);  // var_byte_d = -1, como no case 10
      return;
    }
  }
  ClassInfo* rc = vm.findClass("r");
  Method* orig = rc ? vm.findMethod(rc, "b:(B)V") : nullptr;
  if (orig) vm.invokeRaw(orig, args, ret);
}

// r.a:(BI)V — mostra um bx modal com a mensagem n2 de /t/nt e agenda a próxima
// requisição by2. Sem servidor real não há espera: os avisos "Connecting to
// server..." (0), "Processing on server..." (5), "Updating character..." (6) e
// "Server processing complete!" (9) só atualizam o estado, sem diálogo.
void R_netDialog(VM& vm, Value* args, Value* ret) {
  const int by2 = (int)(int8_t)args[1].i;
  const int msg = args[2].i;
  if (msg == 0 || msg == 5 || msg == 6 || msg == 9) {
    int32_t d = -1, c = 0;
    readStatic(vm, "r", "d:B", d);   // var_byte_d (requisição pendente)
    readStatic(vm, "r", "c:B", c);   // var_byte_c (estado da sessão)
    if (d != -1 || c == 2 || c == 11) return;  // mesmo guarda do original
    // O bx original seria modal e, ao ser confirmado, chamaria r.b(0)
    // (var_byte_c = 0 = pronto). Como não exibimos o bx, já deixamos o estado
    // "confirmado"; o estado 2 travaria o teclado da sessão (r.boolean_a).
    writeStatic(vm, "r", "c:B", 0);
    writeStatic(vm, "r", "d:B", by2);
    boot_log("[LocalNet] aviso de rede msg=%d dispensado (proxima req=%d)\n", msg, by2);
    return;
  }
  ClassInfo* rc = vm.findClass("r");
  Method* orig = rc ? vm.findMethod(rc, "a:(BI)V") : nullptr;
  if (orig) vm.invokeRaw(orig, args, ret);
}

// Força o redesenho da tela ativa (aa/a) depois de dispensar o modal de
// sucesso: sem isso o saldo/itens atualizados só apareciam após outra tecla.
void forceActiveMenuRedraw(VM& vm) {
  ClassInfo* rc = vm.findClass("r");
  FieldInfo* fr = rc ? vm.findField(rc, "a:Lr;") : nullptr;
  if (!rc || !fr || !fr->isStatic || fr->index < 0 ||
      fr->index >= (int)rc->statics.size())
    return;
  Object* ro = rc->statics[fr->index].o;
  if (!ro || ro->kind != K_INST) return;
  ClassInfo* gCls = vm.findClass("g");
  FieldInfo* fb = gCls ? vm.findField(gCls, "b:Lg;") : nullptr;
  if (!fb || fb->index < 0) return;
  Instance* ri = static_cast<Instance*>(ro);
  if (fb->index >= (int)ri->f.size()) return;
  Object* child = ri->f[fb->index].o;
  if (!child || child->kind != K_INST) return;
  Instance* ci = static_cast<Instance*>(child);
  FieldInfo* fd = vm.findField(gCls, "d:Z");
  FieldInfo* fe = vm.findField(gCls, "e:Z");
  if (fd && fd->index >= 0 && fd->index < (int)ci->f.size()) ci->f[fd->index].i = 1;
  if (fe && fe->index >= 0 && fe->index < (int)ci->f.size()) ci->f[fe->index].i = 1;
}

// r.a:(I)V — aviso final de uma operação (9 = "Server processing complete!").
// No armazém local a operação já terminou; as falhas (17/20) continuam visíveis.
// O original faz `this.b((byte)3)` depois de criar o bx de sucesso: grava
// var_byte_c = 3 e var_byte_d = -1. Isso é obrigatório — as telas de itens/ouro
// (a.boolean_a, aa.boolean_a) só aceitam teclas com var_byte_c == 3, então
// esquecer o c = 3 travava a tela logo após guardar/retirar um item.
void R_netStatus(VM& vm, Value* args, Value* ret) {
  const int msg = args[1].i;
  if (msg == 9) {
    writeStatic(vm, "r", "c:B", 3);   // equivale ao this.b((byte)3)
    writeStatic(vm, "r", "d:B", -1);
    forceActiveMenuRedraw(vm);
    boot_log("[LocalNet] aviso 'processamento concluido' dispensado (estado 3)\n");
    return;
  }
  ClassInfo* rc = vm.findClass("r");
  Method* orig = rc ? vm.findMethod(rc, "a:(I)V") : nullptr;
  if (orig) vm.invokeRaw(orig, args, ret);
}

}  // namespace

void registerNatives(const std::function<void(const std::string&, NativeFn)>& reg) {
  reg("af.a:(Ljava/lang/String;Ljava/lang/String;ZZ)B", Af_connect);
  reg("af.a:([B)Z", Af_send);
  reg("j.run:()V", J_run);
  reg("g.a:(BI[[B)V", G_openDialog);
  reg("r.b:(B)V", R_b);
  reg("r.a:(BI)V", R_netDialog);
  reg("r.a:(I)V", R_netStatus);
}

}  // namespace LocalNet
}  // namespace hl
