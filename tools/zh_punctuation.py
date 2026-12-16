#!/usr/bin/env python3
"""
tools/zh_punctuation.py — normalização de pontuação para os textos em chinês.

Converte a pontuação ASCII que sobrou nas traduções (, . ? ! : ( ) ...) para as
formas full-width usadas em chinês (， 。 ？ ！ ： （ ） ……), somente em strings
que contêm ideogramas. Não toca nos códigos de controle do renderizador
(@ | $ { } ' ;) nem em números/abreviações (1,000 / 3.5 / v1.2 / 12:30).

Também remove vírgulas/espaços soltos gerados pela tradução automática
(ex.: "@ ,我知道." -> "@ 我知道。").

Uso:
  python tools/zh_punctuation.py            # aplica nos pacotes zh (assets + android)
  python tools/zh_punctuation.py --check    # só relata, não grava
"""

import os
import re
import sys
import glob

CJK = re.compile(r"[\u4e00-\u9fff]")
CTRL = set(";@|$'{}")
MAP = {",": "，", "?": "？", "!": "！", "(": "（", ")": "）", ":": "："}
ALNUM = re.compile(r"[0-9A-Za-z]")
DIGIT = re.compile(r"[0-9]")


def normalize_zh_punct(s):
    if not s or not CJK.search(s):
        return s
    out = []
    i, n = 0, len(s)
    while i < n:
        c = s[i]
        prev = s[i - 1] if i > 0 else ""
        nxt = s[i + 1] if i + 1 < n else ""
        if c == ".":
            j = i
            while j < n and s[j] == ".":
                j += 1
            run = j - i
            if run >= 2:
                out.append("……")
            elif ALNUM.fullmatch(prev or " ") and ALNUM.fullmatch(nxt or " "):
                out.append(".")
            else:
                out.append("。")
            i = j
            continue
        if c in ",:":
            if c == "," and DIGIT.fullmatch(prev or " ") and DIGIT.fullmatch(nxt or " "):
                # "1,000" (milhar: grupo de 3 dígitos) fica; "1,3,7" (lista) vira "1、3、7"
                grp = re.match(r"[0-9]+", s[i + 1:])
                out.append("," if grp and len(grp.group(0)) == 3 else "、")
            elif c == ":" and DIGIT.fullmatch(prev or " ") and DIGIT.fullmatch(nxt or " "):
                out.append(c)
            else:
                out.append(MAP[c])
        elif c in MAP:
            out.append(MAP[c])
        else:
            out.append(c)
        i += 1
    t = "".join(out)
    # vírgula solta no início de frase / após quebra ou cor (antes dos espaços)
    t = re.sub(r"(^|[@;])([ \t]*)[，]+[ \t]*(?=\S)", r"\1\2", t)
    # espaços colados à pontuação full-width
    t = re.sub(r"([，。？！：、）》】…])[ \t]+", r"\1", t)
    t = re.sub(r"[ \t]+([，。？！：、（《【])", r"\1", t)
    # pontuação repetida
    t = re.sub(r"([，。])\1+", r"\1", t)
    return t


def _ctrl_seq(s):
    return [c for c in s if c in CTRL]


def _run(apply):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import run_zh_full_translation as rz  # reutiliza parsers/packers testados
    base = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    roots = [os.path.join(base, "assets", "lang", "zh"),
             os.path.join(base, "android", "app", "src", "main", "assets", "lang", "zh")]
    changed_files = changed_strings = 0
    errors = []

    def fix(s, limit, where):
        nonlocal changed_strings
        t = normalize_zh_punct(s)
        if t == s:
            return s
        if _ctrl_seq(t) != _ctrl_seq(s):
            errors.append(f"{where}: codigo de controle alterado, mantido original")
            return s
        if len(t.encode("utf-8")) > limit:
            errors.append(f"{where}: {len(t.encode('utf-8'))} bytes > {limit}, mantido original")
            return s
        changed_strings += 1
        return t

    for root in roots:
        if not os.path.isdir(root):
            continue
        for p in sorted(glob.glob(os.path.join(root, "t", "*.tdf"))):
            strings, tr = rz.parse_tdf(p)
            new = [fix(x, 65535, p) for x in strings]
            if new != strings:
                changed_files += 1
                if apply:
                    with open(p, "wb") as f:
                        f.write(rz.pack_tdf(new, tr))
        for p in sorted(glob.glob(os.path.join(root, "itm", "*"))):
            recs = rz.parse_itm(p)
            for r in recs:
                r["name"] = fix(r["name"], 255, p)
                r["desc"] = fix(r["desc"], 255, p)
            data = rz.pack_itm(recs)
            if data != open(p, "rb").read():
                changed_files += 1
                if apply:
                    open(p, "wb").write(data)
        for p in sorted(glob.glob(os.path.join(root, "m", "m", "*.m"))):
            raw = open(p, "rb").read()
            vc, mid, name, dl, tail = rz.parse_map(raw)
            name2 = fix(name, 255, p)
            dl2 = [fix(d, 255, p) for d in dl]
            data = rz.pack_map(vc, mid, name2, dl2, tail)
            if data != raw:
                changed_files += 1
                if apply:
                    open(p, "wb").write(data)

    print(f"{'gravado' if apply else 'verificado'}: {changed_files} arquivos, "
          f"{changed_strings} strings alteradas")
    for e in errors[:50]:
        print("[aviso]", e)
    if len(errors) > 50:
        print(f"[aviso] ... {len(errors) - 50} avisos omitidos")


if __name__ == "__main__":
    _run(apply="--check" not in sys.argv)
