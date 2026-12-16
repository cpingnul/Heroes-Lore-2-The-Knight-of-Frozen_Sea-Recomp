#!/usr/bin/env python3
"""
tools/build_zh_beasts.py — nomes das bestas em chinês (assets/lang/zh/b/b.bdf).

reference/extracted/b/b.bdf contém os nomes das bestas/evoluções compradas no
"Beast Keeper" (menu cm). O formato é:
  - 13 bytes de cabeçalho;
  - 35 shorts big-endian com os IDs das bestas (offsets 13..82);
  - 35 shorts big-endian com os offsets dos nomes (offsets 83..152);
  - para cada besta: [len][nome][7 bytes de atributos][4 bytes de skills],
    onde `len` é o tamanho em bytes do nome e os 11 bytes finais são lidos
    sequencialmente por cg.a(int, boolean).

Como o jogo usa cg.i (os bytes do nome) diretamente nos menus, traduzir o
b.bdf é a única forma de exibir 幼崽/恶魔 etc. em vez de Kid/Demon. Este script
reescreve apenas os nomes (UTF-8) e recalcula a tabela de offsets; todo o resto
do arquivo é copiado byte a byte.

Uso:
  python tools/build_zh_beasts.py
"""

import os
import struct

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(BASE, "reference", "extracted", "b", "b.bdf")
DST_ROOTS = [
    os.path.join(BASE, "assets", "lang", "zh", "b", "b.bdf"),
    os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh", "b", "b.bdf"),
]

# índice -> (nome original em inglês, nome em chinês)
NAMES = [
    (0, "Kid", "幼崽"),
    (1, "Angel", "天使"),
    (2, "Demon", "恶魔"),
    (3, "Nuku", "努库"),
    (4, "Sol", "索尔"),
    (5, "Lantea", "兰蒂亚"),
    (6, "Fury", "狂怒"),
    (7, "Lana", "拉娜"),
    (8, "Elo", "埃洛"),
    (9, "Celest", "塞莱斯特"),
    (10, "Reiden", "雷登"),
    (11, "Metatron", "梅塔特隆"),
    (12, "Thor", "托尔"),
    (13, "Michael", "米迦勒"),
    (14, "Pure Witch", "纯白女巫"),
    (15, "Raphael", "拉斐尔"),
    (16, "Jeruel", "杰鲁尔"),
    (17, "Ahu", "阿胡"),
    (18, "Rei Witch", "蕾女巫"),
    (19, "Nuka Witch", "努卡女巫"),
    (20, "Bashin", "巴辛"),
    (21, "Kobal", "科巴尔"),
    (22, "Balrog", "巴洛格"),
    (23, "Lana Witch", "拉娜女巫"),
    (24, "Balvados", "巴尔瓦多斯"),
    (25, "Mara", "玛拉"),
    (26, "Beelzebub", "别西卜"),
    (27, "Nukura", "努库拉"),
    (28, "Sollin", "索林"),
    (29, "Lancest", "兰塞斯特"),
    (30, "Furial", "弗里尔"),
    (31, "Lagun", "拉贡"),
    (32, "Elia", "埃莉亚"),
    (33, "Celion", "塞利昂"),
    (34, "Ifrit", "伊夫利特"),
]

COUNT = 35
HEADER_LEN = 13
TAIL_LEN = 11  # 7 bytes de atributos + 4 IDs de skill


def main():
    data = open(SRC, "rb").read()
    ids = struct.unpack(">%dH" % COUNT, data[13:13 + COUNT * 2])
    offsets = struct.unpack(">%dH" % COUNT, data[83:83 + COUNT * 2])

    entries = []
    for i, off in enumerate(offsets):
        name_len = data[off]
        name = data[off + 1:off + 1 + name_len].decode("latin-1")
        tail = data[off + 1 + name_len:off + 1 + name_len + TAIL_LEN]
        if len(tail) != TAIL_LEN:
            raise SystemExit("b.bdf truncado no registro %d" % i)
        idx, expected, zh = NAMES[i]
        if idx != i:
            raise SystemExit("NAMES fora de ordem no índice %d" % i)
        if name != expected:
            raise SystemExit(
                "registro %d inesperado: %r (esperado %r)" % (i, name, expected))
        entries.append((zh.encode("utf-8"), tail))

    out = bytearray(data[:HEADER_LEN])
    out += data[13:13 + COUNT * 2]  # tabela de IDs permanece intacta

    name_table_off = HEADER_LEN + COUNT * 2      # 83
    first_name_off = name_table_off + COUNT * 2  # 153
    new_offsets = []
    body = bytearray()
    for name, tail in entries:
        if len(name) > 255:
            raise SystemExit("nome chinês longo demais: %d bytes" % len(name))
        new_offsets.append(first_name_off + len(body))
        body.append(len(name))
        body += name
        body += tail

    out += struct.pack(">%dH" % COUNT, *new_offsets)
    out += body

    for dst in DST_ROOTS:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(out)

    print("b.bdf zh gerado (%d bytes, %d bestas) em:" % (len(out), COUNT))
    for dst in DST_ROOTS:
        print("  " + os.path.relpath(dst, BASE))


if __name__ == "__main__":
    main()
