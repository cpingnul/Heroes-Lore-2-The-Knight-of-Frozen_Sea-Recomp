#!/usr/bin/env python3
"""
tools/build_zh_enemies.py — nomes de monstros e chefes em chinês (assets/lang/zh/enm/enm).

reference/extracted/enm/enm contém 102 registros de inimigos (ex.: "Bandit Boss").
Cada registro = prefixo BE de 2 bytes (tamanho) + "1.03" + [len][nome] + atributos.
Os nomes não passavam pela localização (só t/, itm/ e m/m/ eram redirecionados),
então ficavam em inglês no pacote zh. Este script gera o arquivo traduzido:
  - troca apenas o nome (e atualiza o comprimento do nome e o prefixo do registro);
  - os atributos seguintes são lidos sequencialmente por ay.a(), então o novo
    tamanho é seguro;
  - cada índice é validado contra o nome inglês original antes de substituir.

Uso:
  python tools/build_zh_enemies.py
"""

import os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(BASE, "reference", "extracted", "enm", "enm")
DST_ROOTS = [
    os.path.join(BASE, "assets", "lang", "zh", "enm", "enm"),
    os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh", "enm", "enm"),
]

# índice -> (nome original em inglês, nome em chinês)
NAMES = [
    (0, "Brown Bear", "棕熊"),
    (1, "Black Bear", "黑熊"),
    (2, "White Bear", "白熊"),
    (3, "Moon Bear", "月熊"),
    (4, "Eagle", "雄鹰"),
    (5, "Thunderbird", "雷鸟"),
    (6, "Bee Swarm", "蜂群"),
    (7, "Hornet Swarm", "大黄蜂群"),
    (8, "Imperial Soldier", "帝国士兵"),
    (9, "Imperial Elite Soldier", "帝国精英士兵"),
    (10, "Imperial Mage Soldier", "帝国法师兵"),
    (11, "Specter", "幽灵"),
    (12, "Banshee", "女妖"),
    (13, "Ghost", "鬼魂"),
    (14, "Ghost Knight", "幽灵骑士"),
    (15, "Automaton", "自动人偶"),
    (16, "Infernal", "地狱恶魔"),
    (17, "Crystal Golem", "水晶魔像"),
    (18, "Phoenix", "凤凰"),
    (19, "Elder Phoenix", "古老凤凰"),
    (20, "Deep Sea Wraith", "深海怨灵"),
    (21, "Red Lion", "红狮"),
    (22, "King Lizard", "蜥蜴王"),
    (23, "Priest", "祭司"),
    (24, "Priest Soldier", "祭司士兵"),
    (25, "Priest Soldier", "祭司士兵"),
    (26, "Rebel Spy", "叛军间谍"),
    (27, "Rebel Combat Soldier", "叛军战士"),
    (28, "Rebel Mage Soldier", "叛军法师"),
    (29, "Skeleton", "骷髅"),
    (30, "Skeleton", "骷髅"),
    (31, "Demi Skeleton", "半骷髅"),
    (32, "Bandit", "强盗"),
    (33, "Iron-Hide Boar", "铁皮野猪"),
    (34, "Snow Boar", "雪野猪"),
    (35, "Black Boar", "黑野猪"),
    (36, "Wolfgang's Henchman", "沃尔夫冈的手下"),
    (37, "Suspicious Man", "可疑男子"),
    (38, "Highwayman", "拦路强盗"),
    (39, "Wanted Criminal", "通缉犯"),
    (40, "Wanted Fugitive", "通缉逃犯"),
    (41, "Old Automaton", "老旧自动人偶"),
    (42, "Reinforced Golem", "强化魔像"),
    (43, "Abandoned Golem", "废弃魔像"),
    (44, "Ancient Golem", "远古魔像"),
    (45, "Crystal Guardian", "水晶守卫"),
    (46, "Lava Guardian", "熔岩守卫"),
    (47, "Flame Wraith", "火焰怨灵"),
    (48, "Hollow Knight", "空洞骑士"),
    (49, "Manticore", "曼提柯"),
    (50, "Guardian Spirit", "守护灵"),
    (51, "Phantom", "幻影"),
    (52, "Shadow", "暗影"),
    (53, "Ancient Wraith", "远古怨灵"),
    (54, "Wandering Wraith", "游荡的怨灵"),
    (55, "Wandering Spirit", "游荡的灵魂"),
    (56, "Demonic Soul", "恶魔之魂"),
    (57, "Corrupted", "堕落者"),
    (58, "Revenant", "复仇亡魂"),
    (59, "Forest Bee Swarm", "森林蜂群"),
    (60, "Flame Bug", "火焰甲虫"),
    (61, "Killer Hornet", "杀人蜂"),
    (62, "Skeleton Soldier", "骷髅士兵"),
    (63, "Skeleton Knight", "骷髅骑士"),
    (64, "Rebel Commander", "叛军指挥官"),
    (65, "Tyrant Thunder Hawk", "暴君雷鹰"),
    (66, "Yeti", "雪人"),
    (67, "Sasquatch", "大脚怪"),
    (68, "Snow Beast", "雪兽"),
    (69, "Ancient Snow Beast", "远古雪兽"),
    (70, "Berserk Snow Beast", "狂暴雪兽"),
    (71, "Hedgehog", "刺猬"),
    (72, "Ice Thorn", "冰刺"),
    (73, "Flame Thorn", "火刺"),
    (74, "Thunder Hedgehog", "雷刺猬"),
    (75, "Sewer Rat", "下水道老鼠"),
    (76, "Enraged Ice Spirit", "狂怒冰灵"),
    (77, "Ice Spirit", "冰灵"),
    (78, "Fire Spirit", "火灵"),
    (79, "Ancient Flame", "远古火焰"),
    (80, "Spider", "蜘蛛"),
    (81, "Sea Spider", "海蜘蛛"),
    (82, "Sewer Spider", "下水道蜘蛛"),
    (83, "Vagrant", "流浪者"),
    (84, "Bounty Hunter", "赏金猎人"),
    (85, "Red Poison Toad", "红毒蟾蜍"),
    (86, "Toad", "蟾蜍"),
    (87, "Sea Frog", "海蛙"),
    (88, "Giant Toad", "巨型蟾蜍"),
    (89, "Ian", "伊恩"),
    (90, "Bandit Boss", "强盗头目"),
    (91, "Rumored Swordsman", "传闻中的剑客"),
    (92, "Dimitri", "迪米特里"),
    (93, "Head of the Reed Family", "芦苇家族的家主"),
    (94, "Heinz", "海因茨"),
    (95, "Ulrike", "乌尔丽克"),
    (96, "Ancient Guardian", "远古守护者"),
    (97, "Odin", "奥丁"),
    (98, "Guardian of Ruin", "毁灭守护者"),
    (99, "Guardian of Retribution", "惩罚守护者"),
    (100, "Hand of Vengeance", "复仇之手"),
    (101, "Hand of Judgment", "审判之手"),
]


def parse_records(data):
    recs, p = [], 0
    while p + 2 <= len(data):
        ln = (data[p] << 8) | data[p + 1]
        recs.append(data[p + 2:p + 2 + ln])
        p += 2 + ln
    if p != len(data):
        raise ValueError("enm: formato inesperado (sobra lixo no fim)")
    return recs


def build(data, names):
    recs = parse_records(data)
    if len(recs) != len(names):
        raise ValueError(f"enm: {len(recs)} registros, esperado {len(names)}")
    out = bytearray()
    for (idx, en, zh), c in zip(names, recs):
        n = c[4]
        cur = c[5:5 + n].decode("ascii")
        if cur != en:
            raise ValueError(f"enm[{idx}]: nome '{cur}' != '{en}'")
        nb = zh.encode("utf-8")
        if len(nb) > 255:
            raise ValueError(f"enm[{idx}]: nome longo demais")
        content = bytes(c[:4]) + bytes([len(nb)]) + nb + bytes(c[5 + n:])
        if len(content) > 0xFFFF:
            raise ValueError(f"enm[{idx}]: registro grande demais")
        out += bytes([(len(content) >> 8) & 0xFF, len(content) & 0xFF]) + content
    return bytes(out)


def main():
    data = open(SRC, "rb").read()
    # sanidade: sem tradução, o reempacotamento deve ser idêntico ao original
    ident = [(i, en, en) for i, en, _ in NAMES]
    assert build(data, ident) == data, "reempacotamento não é idêntico"
    out = build(data, NAMES)
    for dst in DST_ROOTS:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(out)
        print("gravado:", dst, len(out), "bytes")


if __name__ == "__main__":
    main()
