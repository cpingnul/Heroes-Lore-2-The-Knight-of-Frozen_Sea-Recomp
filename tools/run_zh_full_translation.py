#!/usr/bin/env python3
"""
tools/run_zh_full_translation.py — tradução integral EN -> ZH (chinês simplificado)
para Heroes Lore 2.

Cobre:
  - 19 arquivos TDF (menus, sistema, skills, missões, ajuda, loja, cutscenes)
  - 34 arquivos de itens (nome + descrição)
  - 111 mapas: nome da região + todos os diálogos de NPC/história

Motor: NLLB-200 distilled 600M (CTranslate2 int8), offline.
Modelo esperado em %NLLB_MODEL_DIR% (padrão: D:/ai_models/nllb_ct2).

Uso (com o venv que tem ctranslate2/transformers/sentencepiece):
  D:/ai_models/translate_venv/Scripts/python.exe tools/run_zh_full_translation.py

O script é idempotente e retomável: o cache fica em
reference/lang_zh/translation_cache.json.

Códigos de controle do renderizador original preservados literalmente:
  @ | $ { } '  = cores
  ;            = quebra de linha
Tags de interlocutor [Nome] usam um mapa fixo para manter nomes consistentes.
"""

import os
import re
import sys
import glob
import json
import time
import shutil
import unicodedata

sys.stdout.reconfigure(encoding="utf-8")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from zh_punctuation import normalize_zh_punct

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODEL_DIR = os.environ.get("NLLB_MODEL_DIR", r"D:/ai_models/nllb_ct2")
CACHE_DIR = os.path.join(BASE, "reference", "lang_zh")
ENGINE = os.environ.get("ZH_ENGINE", "bing").lower()
CACHE_FILE = os.path.join(
    CACHE_DIR, "translation_cache_bing.json" if ENGINE == "bing" else "translation_cache.json")
NLLB_CACHE_FILE = os.path.join(CACHE_DIR, "translation_cache.json")
OVERRIDE_FILE = os.path.join(CACHE_DIR, "overrides.json")
os.makedirs(CACHE_DIR, exist_ok=True)

BATCH_SIZE = 64  # NLLB
BING_BATCH_UNITS = 20
BING_BATCH_CHARS = 900
MAX_UNIT_CHARS = 600


# --------------------------------------------------------------------------
# Formatos binários originais
# --------------------------------------------------------------------------
def parse_tdf(path):
    """Retorna (lista de strings, bytes excedentes após a última string).
    Alguns TDF têm lixo/versão após a última entrada contada; preservamos."""
    b = open(path, "rb").read()
    count = b[0]
    p = 1
    out = []
    for _ in range(count):
        ln = (b[p] << 8) | b[p + 1]
        p += 2
        out.append(b[p:p + ln].decode("utf-8", "replace"))
        p += ln
    return out, b[p:]


def pack_tdf(strings, trailing=b""):
    b = bytearray()
    b.append(len(strings) & 0xFF)
    for s in strings:
        sb = s.encode("utf-8")
        b.append((len(sb) >> 8) & 0xFF)
        b.append(len(sb) & 0xFF)
        b.extend(sb)
    b.extend(trailing)
    return bytes(b)


def parse_itm(path):
    """Arquivo = sequência de registros prefixados por tamanho (2 bytes BE).
    Registro = 4 bytes de atributos + [1 byte len][nome] + [1 byte len][desc] + extra."""
    b = open(path, "rb").read()
    p = 0
    recs = []
    while p + 2 <= len(b):
        ln = (b[p] << 8) | b[p + 1]
        p += 2
        rec = b[p:p + ln]
        p += ln
        if len(rec) < 6:
            break
        attrs = rec[:4]
        name_len = rec[4]
        name = rec[5:5 + name_len].decode("utf-8", "replace")
        q = 5 + name_len
        if q >= len(rec):
            recs.append({"attrs": attrs, "name": name, "desc": "", "extra": b""})
            continue
        desc_len = rec[q]
        desc = rec[q + 1:q + 1 + desc_len].decode("utf-8", "replace")
        extra = rec[q + 1 + desc_len:]
        recs.append({"attrs": attrs, "name": name, "desc": desc, "extra": extra})
    return recs


def pack_itm(recs):
    out = bytearray()
    for r in recs:
        name = r["name"].encode("utf-8")
        desc = r["desc"].encode("utf-8")
        rec = bytearray()
        rec.extend(r["attrs"])
        rec.append(len(name) & 0xFF)
        rec.extend(name)
        rec.append(len(desc) & 0xFF)
        rec.extend(desc)
        rec.extend(r.get("extra", b""))
        out.append((len(rec) >> 8) & 0xFF)
        out.append(len(rec) & 0xFF)
        out.extend(rec)
    return bytes(out)


def parse_map(orig):
    """Retorna (var_byte_c, header_mid, name, dialogues, tail)."""
    p = 0
    var_byte_c = orig[p]; p += 1
    name_len = orig[p]; p += 1
    name = orig[p:p + name_len].decode("utf-8", "replace"); p += name_len
    header_end = p

    by10 = orig[p]; p += 1; p += by10
    by11 = orig[p]; p += 1; p += by11
    var_byte_d = orig[p]; p += 1
    var_byte_e = orig[p]; p += 1
    p += var_byte_d * var_byte_e
    p += var_byte_d * var_byte_e
    by4 = orig[p]; p += 1
    for _ in range(by4):
        by7 = orig[p]; p += 1; p += by7 * 3
    n7 = orig[p]; p += 1; p += n7 * 5
    n5 = orig[p]; p += 1; p += n5 * 5
    n4 = orig[p]; p += 1; p += n4 * 5
    n3 = orig[p]; p += 1; p += n3 * 5
    by12 = orig[p]; p += 1; p += by12
    n8 = orig[p]; p += 1; p += n8 * 3
    by13 = orig[p]; p += 1; p += by13
    by2 = orig[p]; p += 1; p += by2 * 3
    n9 = orig[p]; p += 1
    for _ in range(n9):
        n10 = orig[p]; p += 1; p += n10 * 31
    dialogue_start = p
    nd = orig[p]; p += 1
    dialogues = []
    for _ in range(nd):
        ln = orig[p]; p += 1
        dialogues.append(orig[p:p + ln].decode("utf-8", "replace"))
        p += ln
    dialogue_end = p
    return var_byte_c, orig[header_end:dialogue_start], name, dialogues, orig[dialogue_end:]


def pack_map(var_byte_c, header_mid, name, dialogues, tail):
    nb = name.encode("utf-8")
    out = bytearray()
    out.append(var_byte_c)
    out.append(len(nb) & 0xFF)
    out.extend(nb)
    out.extend(header_mid)
    out.append(len(dialogues) & 0xFF)
    for d in dialogues:
        db = d.encode("utf-8")
        out.append(len(db) & 0xFF)
        out.extend(db)
    out.extend(tail)
    return bytes(out)


# --------------------------------------------------------------------------
# Controle de cores/quebras + tags de interlocutor
# --------------------------------------------------------------------------
def split_controls(s):
    parts = []
    codes = []
    buf = []
    for i, c in enumerate(s):
        ctrl = False
        if c == ";":
            ctrl = True
        elif c == "'":
            nxt = s[i + 1] if i + 1 < len(s) else ""
            ctrl = not ("a" <= nxt <= "z" or "A" <= nxt <= "Z")
        elif c == "@":
            ctrl = not (i >= 7 and s[i - 7:i] == "SUPPORT")
        elif c in "|${}":
            ctrl = True
        if ctrl:
            parts.append("".join(buf))
            buf = []
            codes.append(c)
        else:
            buf.append(c)
    parts.append("".join(buf))
    return parts, codes


SPEAKER_ZH = {
    "Alchemist": "炼金术士",
    "Basil": "巴兹尔",
    "Beast Keeper": "驯兽师",
    "Blacksmith": "铁匠",
    "Bob-haired Girl": "短发女孩",
    "Bodyguard Knight": "护卫骑士",
    "Bored Kid": "无聊的孩子",
    "Claire": "克莱尔",
    "Claire's Mother": "克莱尔的母亲",
    "Clemens": "克莱门斯",
    "Cold-looking Man": "冷漠的男子",
    "Corvus Member": "科沃斯成员",
    "Cute Girl": "可爱的女孩",
    "Cute Grandson": "可爱的孙子",
    "Developer": "开发者",
    "Dimitri": "迪米特里",
    "Durian": "杜里安",
    "Elderly Grandmother": "老奶奶",
    "Emma": "艾玛",
    "Engineer's Lover": "工程师的恋人",
    "Familiar-looking Man": "面熟的男人",
    "Freelance Alchemist": "自由炼金术士",
    "Freelance Master": "自由大师",
    "Girl": "女孩",
    "Girl Eating Candy": "吃糖的女孩",
    "Girl Taking the Air": "透气的女孩",
    "Guard": "卫兵",
    "Guards": "卫兵们",
    "Guild Man": "公会成员",
    "Handel": "亨德尔",
    "Hans": "汉斯",
    "Heinz": "海因茨",
    "Hiding Kid": "躲藏的孩子",
    "Ian": "伊恩",
    "Ian's Subordinate": "伊恩的下属",
    "Idle Woman": "闲散的女子",
    "Innkeeper": "旅店老板",
    "Jess": "杰斯",
    "Kenneth": "肯尼思",
    "Kid": "孩子",
    "Kid Who's It": "玩捉迷藏的孩子",
    "Kind-looking Woman": "和善的女子",
    "Klaus": "克劳斯",
    "Knights": "骑士们",
    "Lea": "莉亚",
    "Little Kid": "小孩",
    "Louise": "路易丝",
    "Maid": "女仆",
    "Man": "男子",
    "Maro": "马罗",
    "Men": "男人们",
    "Merchant": "商人",
    "Old Woman": "老妇人",
    "Oliver": "奥利弗",
    "Pretty Woman": "漂亮的女子",
    "Priest": "祭司",
    "Purple-hooded Warrior": "紫兜帽战士",
    "Ralph": "拉尔夫",
    "Red-haired Young Man": "红发青年",
    "Sailor": "水手",
    "Ship Engineer": "船舶工程师",
    "Sindraf Knight": "辛德拉夫骑士",
    "Sleeping Twins": "熟睡的双胞胎",
    "Smart Girl": "聪明的女孩",
    "Smart Young Lady": "年轻女士",
    "Soldier": "士兵",
    "Stowaway": "偷渡者",
    "Sybille": "西比勒",
    "Temple Knight": "神殿骑士",
    "Till": "蒂尔",
    "Ulrike": "乌尔丽克",
    "Village Chief": "村长",
    "Village Man": "村民",
    "Village Woman": "村妇",
    "Villager": "村民",
    "Wary Man": "警惕的男子",
    "Wolfgang": "沃尔夫冈",
    "Woman": "女子",
    "Woman in a Dress": "穿裙子的女子",
    "Woman with a Blue Ribbon": "蓝丝带女子",
    "Worker": "工人",
    "Young Man": "年轻人",
}

SKIP_CORES = {"m", "M"}

# Termos de jogo traduzidos de forma fixa (evita "HP -> 惠普", "Bastard -> 混蛋").
EXACT_ZH = {
    "HP": "生命值", "SP": "魔力值", "ATK": "攻击力", "DEF": "防御力",
    "EXP": "经验值", "GP": "金币", "STR": "力量", "AGI": "敏捷",
    "VIT": "体力", "WIL": "意志", "INT": "智力",
    "Bastard": "杂种剑", "Brandish": "挥砍剑", "Heavy Brandish": "重挥砍剑",
    "Zweihander": "双手巨剑", "Beast Keeper": "驯兽师",
    "Return Scroll": "返回卷轴", "Return Gate": "返回之门",
    "Evolution Serum": "进化血清",
}

# Termos protegidos por placeholder antes de enviar ao mecanismo de tradução.
GLOSSARY = {
    "HP": "生命值", "SP": "魔力值", "ATK": "攻击力", "DEF": "防御力",
    "EXP": "经验值", "GP": "金币", "STR": "力量", "AGI": "敏捷",
    "VIT": "体力", "WIL": "意志", "INT": "智力",
    "Beast Keeper": "驯兽师", "Return Scroll": "返回卷轴",
    "Return Gate": "返回之门", "Evolution Serum": "进化血清",
    "Two-Handed Greatsword": "双手巨剑", "Two-Handed Axe": "双手斧",
    "Two-Handed Sword": "双手剑", "Greatsword": "巨剑",
    "FPS": "帧率", "BGM": "背景音乐", "SFX": "音效",
}


def has_letters(s):
    return bool(re.search(r"[A-Za-z]", s))


def cap_utf8(s, max_bytes):
    if len(s.encode("utf-8")) <= max_bytes:
        return s
    out = s
    while out and len(out.encode("utf-8")) > max_bytes:
        out = out[:-1]
    return out.rstrip() + "..."


# --------------------------------------------------------------------------
# Cache e overrides (preserva as traduções manuais do sample)
# --------------------------------------------------------------------------
cache = {}
if os.path.exists(CACHE_FILE):
    try:
        cache = json.load(open(CACHE_FILE, encoding="utf-8"))
        print(f"[cache] {len(cache)} segmentos carregados de {CACHE_FILE}", flush=True)
    except Exception as e:
        print("[cache] erro ao ler cache:", e, flush=True)

if ENGINE == "bing":
    for _k, _v in EXACT_ZH.items():
        cache.setdefault(_k, _v)

override = {}


def load_sample_overrides():
    """Carrega os overrides manuais persistidos ou, na primeira execução,
    pareia os pacotes zh de amostra com o inglês original e os salva."""
    global override
    if os.path.exists(OVERRIDE_FILE):
        try:
            override = json.load(open(OVERRIDE_FILE, encoding="utf-8"))
            print(f"[override] {len(override)} textos manuais carregados de {OVERRIDE_FILE}",
                  flush=True)
            return
        except Exception as e:
            print("[override] erro ao ler overrides:", e, flush=True)

    made = 0
    for name in ("com.tdf", "gm.tdf", "hero.tdf"):
        src = os.path.join(BASE, "reference", "extracted", "t", name)
        dst = os.path.join(BASE, "assets", "lang", "zh", "t", name)
        if not (os.path.exists(src) and os.path.exists(dst)):
            continue
        orig, _ = parse_tdf(src)
        zh, _ = parse_tdf(dst)
        for a, b in zip(orig, zh):
            if a.strip() and b != a:
                override[a] = b
                made += 1

    src = os.path.join(BASE, "reference", "extracted", "m", "m", "00.m")
    dst = os.path.join(BASE, "assets", "lang", "zh", "m", "m", "00.m")
    if os.path.exists(src) and os.path.exists(dst):
        vc, mid, oname, odlg, tail = parse_map(open(src, "rb").read())
        vc2, mid2, zname, zdlg, tail2 = parse_map(open(dst, "rb").read())
        if oname.strip() and zname != oname:
            override[oname] = zname
            made += 1
        for a, b in zip(odlg, zdlg):
            if a.strip() and b != a:
                override[a] = b
                made += 1
    with open(OVERRIDE_FILE, "w", encoding="utf-8") as f:
        json.dump(override, f, ensure_ascii=False, indent=1)
    print(f"[override] {made} textos manuais preservados", flush=True)


# --------------------------------------------------------------------------
# Coleta dos textos-fonte
# --------------------------------------------------------------------------
def load_sources():
    tdf = {}
    for f in sorted(glob.glob(os.path.join(BASE, "reference", "extracted", "t", "*.tdf"))):
        name = os.path.basename(f)
        tdf[name] = parse_tdf(f)

    itm = {}
    for f in sorted(glob.glob(os.path.join(BASE, "reference", "extracted", "itm", "*"))):
        name = os.path.basename(f)
        if name == "forshop":  # tabela de loja em formato próprio, não é item
            continue
        itm[name] = parse_itm(f)

    maps = {}
    for f in sorted(glob.glob(os.path.join(BASE, "reference", "extracted", "m", "m", "*.m"))):
        maps[os.path.basename(f)] = parse_map(open(f, "rb").read())
    return tdf, itm, maps


def collect_units(tdf, itm, maps):
    units = []
    seen = set()

    def add_core(core):
        if not core or len(core) <= 1 or not has_letters(core):
            return
        if core in SKIP_CORES or core in cache or core in seen:
            return
        seen.add(core)
        units.append(core)

    def add_part(part):
        m = re.fullmatch(r"\[([^\[\]]+)\]", part)
        if m:
            name = m.group(1)
            if name not in SPEAKER_ZH:
                add_core(name)
            return
        add_core(part.strip())

    def add_string(s):
        if not s or s in override:
            return
        parts, _ = split_controls(s)
        for part in parts:
            add_part(part)

    for name, (strings, trailing) in tdf.items():
        if name == "stf.tdf":  # créditos: mantém original
            continue
        for s in strings:
            add_string(s)

    for name, recs in itm.items():
        for r in recs:
            add_string(r["name"])
            add_string(r["desc"])

    for name, (vc, mid, mname, dialogues, tail) in maps.items():
        add_string(mname)
        for d in dialogues:
            add_string(d)
    return units


# --------------------------------------------------------------------------
# Tradução NLLB
# --------------------------------------------------------------------------
def load_translator():
    import ctranslate2
    import transformers
    tok = transformers.AutoTokenizer.from_pretrained(
        MODEL_DIR, src_lang="eng_Latn", tgt_lang="zho_Hans")
    tr = ctranslate2.Translator(
        MODEL_DIR, device="cpu", compute_type="int8", intra_threads=8)
    tgt = tok.convert_ids_to_tokens(tok.convert_tokens_to_ids("zho_Hans"))
    return tok, tr, tgt


def translate_units_nllb(units):
    if not units:
        return
    tok, tr, tgt = load_translator()
    print(f"[nllb] traduzindo {len(units)} segmentos únicos...", flush=True)
    t0 = time.time()
    done = 0
    for i in range(0, len(units), BATCH_SIZE):
        batch = units[i:i + BATCH_SIZE]
        src_tokens = [tok.convert_ids_to_tokens(tok.encode(u[:MAX_UNIT_CHARS])) for u in batch]
        results = tr.translate_batch(
            src_tokens,
            target_prefix=[[tgt]] * len(batch),
            beam_size=1,
            max_batch_size=BATCH_SIZE,
            max_decoding_length=512,
            repetition_penalty=1.05,
            no_repeat_ngram_size=6,
        )
        for u, r in zip(batch, results):
            zh = tok.decode(tok.convert_tokens_to_ids(r.hypotheses[0]),
                            skip_special_tokens=True).strip()
            # Sanidade: vazio, repetição patológica ou tamanho absurdo -> mantém inglês
            if (not zh or len(zh) > max(80, len(u) * 6)
                    or (len(zh) > 20 and len(set(zh)) <= 3)):
                zh = u
            cache[u] = zh
        done += len(batch)
        if (i // BATCH_SIZE) % 10 == 0 or done >= len(units):
            with open(CACHE_FILE, "w", encoding="utf-8") as f:
                json.dump(cache, f, ensure_ascii=False, indent=1)
            elapsed = max(0.1, time.time() - t0)
            print(f"[nllb] {done}/{len(units)} ({elapsed:.0f}s, "
                  f"{done / elapsed:.1f} seg/s)", flush=True)
    with open(CACHE_FILE, "w", encoding="utf-8") as f:
        json.dump(cache, f, ensure_ascii=False, indent=1)


# --------------------------------------------------------------------------
# Motor Bing/Youdao/Alibaba (com proteção de termos e fallback NLLB)
# --------------------------------------------------------------------------
def protect_terms(core):
    terms = []
    s = core
    for key in sorted(GLOSSARY, key=len, reverse=True):
        zh = GLOSSARY[key]
        pat = r"(?<![A-Za-z0-9])" + re.escape(key) + r"(?![A-Za-z0-9])"
        def repl(_m, _zh=zh):
            idx = len(terms)
            terms.append(_zh)
            return f"〔G{idx}〕"
        s = re.sub(pat, repl, s)
    return s, terms


def restore_terms(text, terms):
    def repl(m):
        try:
            i = int(m.group(1))
            if 0 <= i < len(terms):
                return terms[i]
        except Exception:
            pass
        return m.group(0)
    out = re.sub(r"〔G(\d+)〕", repl, text)
    return None if "〔G" in out else out


def _engine_call(text, engine):
    import translators as ts
    return ts.translate_text(text, translator=engine, from_language="en", to_language="zh")


def _bing_batch(batch):
    protected = []
    terms_list = []
    for u in batch:
        p, t = protect_terms(u)
        protected.append(p)
        terms_list.append(t)
    joined = "\n@@@\n".join(protected)
    for engine in ("bing", "youdao", "alibaba"):
        for attempt in range(2):
            try:
                out = _engine_call(joined, engine)
                parts = re.split(r"\s*@@@\s*", out)
                if len(parts) == len(batch):
                    res = []
                    ok = True
                    for part, terms in zip(parts, terms_list):
                        zh = restore_terms(part.strip(), terms)
                        if zh is None:
                            ok = False
                            break
                        res.append(zh)
                    if ok:
                        return res
            except Exception:
                pass
            time.sleep(1.2 * (attempt + 1))
        time.sleep(0.4)
    return [None] * len(batch)


def _bing_single(unit):
    p, terms = protect_terms(unit)
    for engine in ("bing", "youdao", "alibaba"):
        try:
            out = _engine_call(p, engine)
            zh = restore_terms(out.strip(), terms)
            if zh is not None:
                return zh
        except Exception:
            pass
        time.sleep(0.6)
    return None


def translate_units_bing(units):
    global cache
    if not units:
        return
    nllb_fallback = {}
    if os.path.exists(NLLB_CACHE_FILE):
        try:
            nllb_fallback = json.load(open(NLLB_CACHE_FILE, encoding="utf-8"))
        except Exception:
            nllb_fallback = {}
    print(f"[bing] traduzindo {len(units)} segmentos únicos...", flush=True)
    t0 = time.time()
    done = 0
    bi = 0
    i = 0
    while i < len(units):
        batch = []
        chars = 0
        while i < len(units) and len(batch) < BING_BATCH_UNITS:
            u = units[i]
            if batch and chars + len(u) > BING_BATCH_CHARS:
                break
            batch.append(u)
            chars += len(u)
            i += 1
        results = _bing_batch(batch)
        for u, zh in zip(batch, results):
            if zh is None:
                zh = _bing_single(u)
            if zh is None:
                fb = nllb_fallback.get(u)
                zh = fb if fb and fb != u else u
            zh = sanitize_translation(zh or u).replace("惠普", "生命值")
            cache[u] = zh
        done += len(batch)
        bi += 1
        if bi % 5 == 0 or done >= len(units):
            with open(CACHE_FILE, "w", encoding="utf-8") as f:
                json.dump(cache, f, ensure_ascii=False, indent=1)
            elapsed = max(0.1, time.time() - t0)
            print(f"[bing] {done}/{len(units)} ({elapsed:.0f}s, "
                  f"{done / elapsed:.1f} seg/s)", flush=True)
        time.sleep(0.25)
    with open(CACHE_FILE, "w", encoding="utf-8") as f:
        json.dump(cache, f, ensure_ascii=False, indent=1)


# --------------------------------------------------------------------------
# Montagem
# --------------------------------------------------------------------------
# Qualquer caractere de controle ASCII que a tradução introduza (ex.: '@' em
# um e-mail ou "'" em uma frase) seria interpretado pelo bk.class como cor ou
# quebra de linha. Convertemos para formas full-width inofensivas.
CTRL_SANITIZE = {
    ";": "；", "@": "＠", "|": "｜", "$": "＄", "{": "｛", "}": "｝",
    "'": "’", "\n": " ", "\r": " ", "\t": " ",
}


def sanitize_translation(s):
    return "".join(CTRL_SANITIZE.get(ch, ch) for ch in s)


def translate_core(core):
    return sanitize_translation(cache.get(core, core))


def translate_part(part):
    if not part:
        return part
    m = re.fullmatch(r"\[([^\[\]]+)\]", part)
    if m:
        name = m.group(1)
        zh = SPEAKER_ZH.get(name) or sanitize_translation(cache.get(name, name))
        return "[" + zh + "]"
    if not has_letters(part):
        return part
    lead = part[:len(part) - len(part.lstrip())]
    trail = part[len(part.rstrip()):]
    core = part.strip()
    if len(core) <= 1 or core in SKIP_CORES:
        return part
    return lead + translate_core(core) + trail


def translate_string(s):
    # Pontuação chinesa (， 。 ？ ！ ：) — ver tools/zh_punctuation.py
    return normalize_zh_punct(_translate_string_raw(s))


def _translate_string_raw(s):
    if not s:
        return s
    if s in override:
        return override[s]
    parts, codes = split_controls(s)
    out = []
    for i, part in enumerate(parts):
        out.append(translate_part(part))
        if i < len(codes):
            out.append(codes[i])
    return "".join(out)


# --------------------------------------------------------------------------
# Geração dos pacotes
# --------------------------------------------------------------------------
def write_pack(rel_path, data):
    for root in (os.path.join(BASE, "assets", "lang", "zh"),
                 os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh")):
        dst = os.path.join(root, rel_path)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(data)


def main():
    load_sample_overrides()
    tdf, itm, maps = load_sources()

    # Limpa pacotes antigos de amostra
    for root in (os.path.join(BASE, "assets", "lang", "zh"),
                 os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh")):
        if os.path.isdir(root):
            shutil.rmtree(root)

    units = collect_units(tdf, itm, maps)
    if ENGINE == "bing":
        translate_units_bing(units)
    else:
        translate_units_nllb(units)

    truncated = 0

    # TDF
    for name, (strings, trailing) in tdf.items():
        if name == "stf.tdf":
            continue  # créditos originais
        out = [translate_string(s) for s in strings]
        write_pack(os.path.join("t", name), pack_tdf(out, trailing))
    print(f"[pack] {len(tdf) - 1} arquivos TDF", flush=True)

    # ITENS
    for name, recs in itm.items():
        new_recs = []
        for r in recs:
            nm = translate_string(r["name"]) if r["name"].strip() else r["name"]
            ds = translate_string(r["desc"]) if r["desc"].strip() else r["desc"]
            nm2, ds2 = cap_utf8(nm, 250), cap_utf8(ds, 250)
            if nm2 != nm or ds2 != ds:
                truncated += 1
            new_recs.append({"attrs": r["attrs"], "name": nm2, "desc": ds2,
                             "extra": r.get("extra", b"")})
        write_pack(os.path.join("itm", name), pack_itm(new_recs))
    print(f"[pack] {len(itm)} arquivos de itens", flush=True)

    # MAPAS
    for name, (vc, mid, mname, dialogues, tail) in maps.items():
        zn = cap_utf8(translate_string(mname), 250)
        zd = []
        for d in dialogues:
            if d.strip():
                full = translate_string(d)
                t = cap_utf8(full, 250)
                if t != full:
                    truncated += 1
            else:
                t = d
            zd.append(t)
        write_pack(os.path.join("m", "m", name), pack_map(vc, mid, zn, zd, tail))
    print(f"[pack] {len(maps)} mapas (nome + diálogos)", flush=True)

    if truncated:
        print(f"[aviso] {truncated} textos truncados para caber no limite de 255 bytes",
              flush=True)

    print("=== CONCLUÍDO ===", flush=True)


if __name__ == "__main__":
    main()
