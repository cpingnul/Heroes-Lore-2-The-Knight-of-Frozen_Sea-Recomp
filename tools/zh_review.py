#!/usr/bin/env python3
"""
tools/zh_review.py — exporta/importa a tradução chinesa para revisão manual.

  python tools/zh_review.py export
      Gera reference/lang_zh/review/zh_review.tsv (UTF-8 com BOM), uma linha por
      string: id | EN (original) | ZH (atual). Edite SOMENTE a coluna ZH.

  python tools/zh_review.py import [caminho.tsv]
      Lê o TSV revisado e grava nos pacotes zh (assets/lang/zh e cópia android).
      Aplica a normalização de pontuação e recusa linhas que quebrem as regras
      (códigos de controle diferentes do original, ou tamanho acima do limite).

Ids:
  t/<arquivo>.tdf#<n>        menus/sistema/habilidades (n = índice da string)
  itm/<arquivo>#<n>.name     nome do item  |  #<n>.desc  descrição
  m/m/<mapa>.m#name          nome da região
  m/m/<mapa>.m#<n>           diálogo número n
  enm/enm#<n>                nome de inimigo/chefe (n = registro)
"""

import os
import sys
import csv
import glob

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_zh_full_translation as rz  # parsers/packers já testados
from zh_punctuation import normalize_zh_punct

EN_ROOT = os.path.join(BASE, "reference", "extracted")
ZH_ROOTS = [os.path.join(BASE, "assets", "lang", "zh"),
            os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh")]
REVIEW = os.path.join(BASE, "reference", "lang_zh", "review", "zh_review.tsv")
CTRL = set(";@|$'{}")
LIM_TDF = 65535   # TDF usa prefixo de 2 bytes
LIM_BYTE = 255    # itm, mapas e enm usam prefixo de 1 byte


def enm_records(path):
    if not os.path.exists(path):
        return []
    data = open(path, "rb").read()
    recs, p = [], 0
    while p + 2 <= len(data):
        ln = (data[p] << 8) | data[p + 1]
        recs.append(data[p + 2:p + 2 + ln])
        p += 2 + ln
    return recs


def load(root):
    """dict id -> (texto, limite_bytes) para uma raiz (EN ou ZH)."""
    out = {}
    for p in sorted(glob.glob(os.path.join(root, "t", "*.tdf"))):
        b = os.path.basename(p)
        strs, _ = rz.parse_tdf(p)
        for i, s in enumerate(strs):
            out[f"t/{b}#{i}"] = (s, LIM_TDF)
    for p in sorted(glob.glob(os.path.join(root, "itm", "*"))):
        b = os.path.basename(p)
        for i, r in enumerate(rz.parse_itm(p)):
            out[f"itm/{b}#{i}.name"] = (r["name"], LIM_BYTE)
            out[f"itm/{b}#{i}.desc"] = (r["desc"], LIM_BYTE)
    for p in sorted(glob.glob(os.path.join(root, "m", "m", "*.m"))):
        b = os.path.basename(p)
        _, _, name, dl, _ = rz.parse_map(open(p, "rb").read())
        out[f"m/m/{b}#name"] = (name, LIM_BYTE)
        for i, d in enumerate(dl):
            out[f"m/m/{b}#{i}"] = (d, LIM_BYTE)
    for i, c in enumerate(enm_records(os.path.join(root, "enm", "enm"))):
        n = c[4]
        out[f"enm/enm#{i}"] = (c[5:5 + n].decode("utf-8", "replace"), LIM_BYTE)
    return out


def ctrl_seq(s):
    """Códigos de controle na mesma regra de split_controls (run_zh_full_translation.py):
    ' só é controle se o próximo caractere não for letra; @ após 'SUPPORT' é texto."""
    out = []
    for i, c in enumerate(s):
        if c == "'":
            nxt = s[i + 1] if i + 1 < len(s) else ""
            if not ("a" <= nxt <= "z" or "A" <= nxt <= "Z"):
                out.append(c)
        elif c == "@":
            if not (i >= 7 and s[i - 7:i] == "SUPPORT"):
                out.append(c)
        elif c in CTRL:
            out.append(c)
    return out


def export():
    en = load(EN_ROOT)
    zh = load(ZH_ROOTS[0])
    os.makedirs(os.path.dirname(REVIEW), exist_ok=True)
    # stf.tdf (créditos originais) não é traduzido: fica de fora da revisão
    rows = [(k, en_txt, zh[k][0]) for k, (en_txt, _) in en.items() if k in zh]
    with open(REVIEW, "w", encoding="utf-8-sig", newline="") as f:
        w = csv.writer(f, delimiter="\t", quoting=csv.QUOTE_MINIMAL)
        w.writerow(["id", "EN", "ZH"])
        w.writerows(rows)
    warn = sum(1 for _, e, z in rows if z and ctrl_seq(e) != ctrl_seq(z))
    print(f"exportado: {len(rows)} linhas -> {REVIEW}")
    print(f"linhas com códigos de controle diferentes do original: {warn}")


def fix(key, new, en_txt, limit, errors):
    """Normaliza pontuação e valida. Retorna texto final ou None (recusado)."""
    t = normalize_zh_punct(new)
    if ctrl_seq(t) != ctrl_seq(en_txt):
        errors.append(f"{key}: códigos de controle diferem do original; linha ignorada")
        return None
    if len(t.encode("utf-8")) > limit:
        errors.append(f"{key}: {len(t.encode('utf-8'))} bytes > {limit}; linha ignorada")
        return None
    return t


def import_(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        edits = {r["id"]: r["ZH"] for r in csv.DictReader(f, delimiter="\t")}
    en = load(EN_ROOT)
    errors, applied = [], set()

    def pick(key, cur, limit):
        """Retorna novo texto se houver edição válida diferente do atual, senão None."""
        if key not in edits or edits[key] == cur:
            return None
        new = fix(key, edits[key], en[key][0], limit, errors)
        if new is not None and new != cur:
            applied.add(key)
            return new
        return None

    for root in ZH_ROOTS:
        # TDF
        for p in sorted(glob.glob(os.path.join(root, "t", "*.tdf"))):
            b = os.path.basename(p)
            strs, tr = rz.parse_tdf(p)
            changed = False
            for i in range(len(strs)):
                new = pick(f"t/{b}#{i}", strs[i], LIM_TDF)
                if new is not None:
                    strs[i] = new
                    changed = True
            if changed:
                open(p, "wb").write(rz.pack_tdf(strs, tr))
        # ITM
        for p in sorted(glob.glob(os.path.join(root, "itm", "*"))):
            b = os.path.basename(p)
            recs = rz.parse_itm(p)
            changed = False
            for i, r in enumerate(recs):
                for fld in ("name", "desc"):
                    new = pick(f"itm/{b}#{i}.{fld}", r[fld], LIM_BYTE)
                    if new is not None:
                        r[fld] = new
                        changed = True
            if changed:
                open(p, "wb").write(rz.pack_itm(recs))
        # MAPAS
        for p in sorted(glob.glob(os.path.join(root, "m", "m", "*.m"))):
            b = os.path.basename(p)
            vc, mid, name, dl, tail = rz.parse_map(open(p, "rb").read())
            changed = False
            new = pick(f"m/m/{b}#name", name, LIM_BYTE)
            if new is not None:
                name, changed = new, True
            for i in range(len(dl)):
                new = pick(f"m/m/{b}#{i}", dl[i], LIM_BYTE)
                if new is not None:
                    dl[i] = new
                    changed = True
            if changed:
                open(p, "wb").write(rz.pack_map(vc, mid, name, dl, tail))
        # ENM
        ep = os.path.join(root, "enm", "enm")
        recs = enm_records(ep)
        if recs:
            out, changed = bytearray(), False
            for i, c in enumerate(recs):
                n = c[4]
                cur = c[5:5 + n].decode("utf-8", "replace")
                new = pick(f"enm/enm#{i}", cur, LIM_BYTE)
                if new is not None:
                    cur, changed = new, True
                nb = cur.encode("utf-8")
                content = bytes(c[:4]) + bytes([len(nb)]) + nb + bytes(c[5 + n:])
                out += bytes([(len(content) >> 8) & 0xFF, len(content) & 0xFF]) + content
            if changed:
                open(ep, "wb").write(bytes(out))

    errors = list(dict.fromkeys(errors))  # cada linha recusada é reportada uma vez
    print(f"alterações aplicadas: {len(applied)} (gravadas em ambas as cópias)")
    for e in errors[:60]:
        print("[recusado]", e)
    if len(errors) > 60:
        print(f"[recusado] ... {len(errors) - 60} omitidos")


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "export":
        export()
    elif len(sys.argv) >= 2 and sys.argv[1] == "import":
        import_(sys.argv[2] if len(sys.argv) > 2 else REVIEW)
    else:
        print(__doc__)
