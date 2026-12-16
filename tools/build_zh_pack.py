#!/usr/bin/env python3
"""
tools/build_zh_pack.py — AMOSTRA de idioma chinês do HL2.
Para o pacote completo use tools/run_zh_full_translation.py (NLLB/Bing).
(Executar este script sobrescreve os textos completos com a amostra.)

Traduz um subconjunto dos arquivos TDF originais (menus de título, sistema e
seleção de herói) e grava o resultado em:
  assets/lang/zh/t/*.tdf
  android/app/src/main/assets/lang/zh/t/*.tdf

Arquivos não listados continuam caindo no inglês original (fallback de
Platform::readAsset). Formato TDF: contagem de strings (1 byte), depois para
cada string comprimento big-endian (2 bytes) + bytes UTF-8.

Os textos usam os mesmos códigos de controle do renderizador original:
  @ | $ { } '  = cores
  ;            = quebra de linha
"""

import os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

ZH = {
    "com.tdf": {
        0: "新游戏",
        1: "继续游戏",
        2: "设置",
        3: "帮助",
        4: "网络仓库",
        5: "网络对战",
        6: "赠送礼物",
        7: "前往游戏区",
        8: "退出游戏",
        10: "普通",
        11: "硬核",
        12: "地狱",
        14: "是",
        15: "否",
        16: "选择战斗风格",
        17: "选择存档位;开始新游戏.",
        18: "存档位",
        19: "空存档位",
        20: "金币",
        21: "确定",
        22: " 获得",
        23: "空",
        24: "开",
        25: "关",
        26: "声音",
        27: "背景音乐",
        28: "音效",
        29: "游戏速度",
        30: "镜头移动",
        31: "完成度",
        32: "慢",
        33: "普通",
        34: "快",
        35: "更快",
        36: "游戏区功能",
        37: "游戏结束",
        38: "加载中",
        39: "继续游戏;请按任意键.",
        40: "确定",
        41: "按确定",
        42: "防御",
        43: "游戏过程中保存,",
        44: "现有数据将被",
        45: "删除.",
        46: "开始新游戏?",
        47: "连接网络时,",
        48: "将产生通话费用.",
        49: "连接?",
        50: "没有角色.",
        51: "输入数量.",
        52: "赠送礼物功能",
        53: "使用时将产生",
        54: "通话费用.",
        55: "连接?",
        56: "进入硬核模式",
        57: "进入地狱模式",
        58: "下载网络游戏",
        59: "功能?",
        60: "数据流量免费,",
        61: "但会产生通话费用.",
    },
    "gm.tdf": {
        0: "存档",
        1: "帮助",
        2: "选项",
        3: "退出",
        5: "状态",
        6: "物品",
        7: "装备",
        8: "技能",
        9: "魔兽",
        10: "任务",
        11: "卡片",
        12: "系统",
        13: "状态",
        14: "物品",
        15: "装备",
        16: "技能",
        17: "魔兽",
        18: "任务",
        19: "卡片",
        20: "系统",
        21: "保存游戏?",
        22: "物品详情",
        23: "被动",
        24: "主动",
        25: "普通攻击",
        26: "连击",
        27: "命中",
        28: "丢弃",
        29: "装备",
        30: "使用",
        31: "查看详情",
        32: "分配点数",
        33: "技能详情",
        34: "注册到槽位 1",
        35: "注册到槽位 3",
        36: "注册到槽位 7",
        37: "注册到槽位 9",
        38: "未激活",
        39: "保存中...",
        40: "已保存.",
        41: "狂战士无法装备此槽位.",
        42: "没有可装备的物品.",
        43: "没有进行中的任务.",
        44: "任务奖励",
        45: "主线任务",
        46: "支线任务",
        47: "丢弃?",
        48: "移动?",
        49: "卸下",
        50: "低",
        51: "中",
        52: "高",
        53: "装备已变更.",
        54: "应用?",
        55: "无法丢弃已装备的物品.",
        56: "装备中...",
        57: "材料袋",
        58: "选择装备.",
        59: "无法穿戴重甲",
        60: "网络仓库",
        61: "金币",
        62: "物品",
        63: "卡片",
        65: "上移",
        66: "下移",
        68: "无法选择已装备的物品.",
        69: "等级不足.",
        70: "首领地图无法存档.",
        76: "经验",
        77: "首领地图无法使用.",
    },
    "hero.tdf": {
        0: "克莱尔",
        1: "狂战士",
        2: "骑士",
        3: "盗贼",
        4: "新兵",
        5: "佣兵",
        6: "轻步兵",
        7: "轻骑兵",
        8: "下士",
        9: "百夫长",
        10: "侍从",
        11: "初级骑士",
        12: "正式骑士",
        13: "骑士团成员",
        14: "骑士队长",
        15: "皇家卫兵",
        16: "皇家卫队长",
        17: "指挥官",
        18: "力量",
        19: "敏捷",
        20: "体力",
        21: "意志",
        22: "智力",
        23: "战斗力",
        24: "防御",
        25: "荣誉",
        26: "空槽位",
        27: "槽位",
        28: "最高指挥官",
    },
}


# Amostra de diálogos do mapa inicial (00.m), preservando os códigos de cor.
MAP_00_NAME = "凛冬之心 - 中央市区"
MAP_00_DIALOGUES = [
    "$[年轻女士]@ 同时穿戴成套装备时,可以获得更强的能力.",
    "$[女士]@ 这是返回之门.设置返回点后,使用返回卷轴即可立刻回到这里.",
    "}已被锁住.@",
    "}将此设为返回点?@",
    "{凛冬之心 - 中央市区} 已设为返回点!@",
    "|[克莱尔]@ 伊恩现在大概正在城门那边闹事...",
    "$[卫兵]@ ...",
]


def read_tdf(path):
    data = open(path, "rb").read()
    count = data[0]
    p = 1
    out = []
    for _ in range(count):
        if p + 2 > len(data):
            break
        ln = (data[p] << 8) | data[p + 1]
        p += 2
        out.append(data[p:p + ln].decode("utf-8", "replace"))
        p += ln
    return out


def write_tdf(path, strings):
    out = bytearray()
    out.append(len(strings) & 0xFF)
    for s in strings:
        b = s.encode("utf-8")
        out.append((len(b) >> 8) & 0xFF)
        out.append(len(b) & 0xFF)
        out.extend(b)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(bytes(out))


def repack_map(orig_bytes, new_name, new_dialogues):
    """Reempacota um arquivo .m preservando o cabeçalho, eventos e cauda."""
    p = 0
    var_byte_c = orig_bytes[p]; p += 1
    name_len = orig_bytes[p]; p += 1
    p += name_len
    header_end = p

    by10 = orig_bytes[p]; p += 1; p += by10
    by11 = orig_bytes[p]; p += 1; p += by11
    var_byte_d = orig_bytes[p]; p += 1
    var_byte_e = orig_bytes[p]; p += 1
    p += var_byte_d * var_byte_e
    p += var_byte_d * var_byte_e
    by4 = orig_bytes[p]; p += 1
    for _ in range(by4):
        by7 = orig_bytes[p]; p += 1; p += by7 * 3
    n7 = orig_bytes[p]; p += 1; p += n7 * 5
    n5 = orig_bytes[p]; p += 1; p += n5 * 5
    n4 = orig_bytes[p]; p += 1; p += n4 * 5
    n3 = orig_bytes[p]; p += 1; p += n3 * 5
    by12 = orig_bytes[p]; p += 1; p += by12
    n8 = orig_bytes[p]; p += 1; p += n8 * 3
    by13 = orig_bytes[p]; p += 1; p += by13
    by2 = orig_bytes[p]; p += 1; p += by2 * 3
    n9 = orig_bytes[p]; p += 1
    for _ in range(n9):
        n10 = orig_bytes[p]; p += 1; p += n10 * 31
    dialogue_start = p
    n8_dialogues = orig_bytes[p]; p += 1
    for _ in range(n8_dialogues):
        n11 = orig_bytes[p]; p += 1
        p += n11
    dialogue_end = p
    tail = orig_bytes[dialogue_end:]

    name_bytes = new_name.encode("utf-8")
    out = bytearray()
    out.append(var_byte_c)
    out.append(len(name_bytes) & 0xFF)
    out.extend(name_bytes)
    out.extend(orig_bytes[header_end:dialogue_start])
    out.append(len(new_dialogues) & 0xFF)
    for d in new_dialogues:
        db = d.encode("utf-8")
        out.append(len(db) & 0xFF)
        out.extend(db)
    out.extend(tail)
    return bytes(out)


def main():
    # Amostra de mapa com diálogos traduzidos (testa o renderizador com
    # quebra de linha e efeito de máquina de escrever).
    map_src = os.path.join(BASE, "reference", "extracted", "m", "m", "00.m")
    if os.path.exists(map_src):
        packed = repack_map(open(map_src, "rb").read(), MAP_00_NAME, MAP_00_DIALOGUES)
        for dest in (
            os.path.join(BASE, "assets", "lang", "zh", "m", "m", "00.m"),
            os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh", "m", "m", "00.m"),
        ):
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            with open(dest, "wb") as f:
                f.write(packed)
        print(f"[zh] m/m/00.m: {len(MAP_00_DIALOGUES)} diálogos traduzidos")

    for name, mapping in ZH.items():
        src = os.path.join(BASE, "reference", "extracted", "t", name)
        if not os.path.exists(src):
            print(f"[zh] AVISO: original não encontrado: {src}")
            continue
        orig = read_tdf(src)
        out = [mapping.get(i, s) for i, s in enumerate(orig)]
        for dest in (
            os.path.join(BASE, "assets", "lang", "zh", "t", name),
            os.path.join(BASE, "android", "app", "src", "main", "assets", "lang", "zh", "t", name),
        ):
            write_tdf(dest, out)
        print(f"[zh] {name}: {len(orig)} strings ({len(mapping)} traduzidas)")


if __name__ == "__main__":
    main()
