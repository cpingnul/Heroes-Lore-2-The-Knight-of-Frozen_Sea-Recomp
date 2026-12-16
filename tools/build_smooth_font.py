# Gera a subconjunto da fonte vetorial Noto Sans SC (OFL) usada pelos textos
# grandes e suaves (menus ampliados). Recolhe os caracteres de assets/lang/zh
# e dos literais UTF-8 em src/, instancia o peso Regular (wght=400) e salva em
# assets/fonts/ e na cópia Android.
import os
import re
import sys
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools import subset

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_FONT = r'C:/Windows/Fonts/NotoSansSC-VF.ttf'
OUT = os.path.join(BASE, 'assets', 'fonts', 'NotoSansSC-Regular-subset.ttf')
ANDROID_OUT = os.path.join(BASE, 'android', 'app', 'src', 'main', 'assets', 'fonts',
                           'NotoSansSC-Regular-subset.ttf')


def interesting(ch):
    o = ord(ch)
    return (0x20 <= o <= 0x7E or 0xA0 <= o <= 0xFF or
            0x2000 <= o <= 0x206F or 0x3000 <= o <= 0x303F or
            0x4E00 <= o <= 0x9FFF or 0xFF00 <= o <= 0xFFEF)


chars = set()
roots = [os.path.join(BASE, 'assets', 'lang', 'zh'), os.path.join(BASE, 'src')]
for root in roots:
    for dirpath, _, files in os.walk(root):
        for fn in files:
            p = os.path.join(dirpath, fn)
            try:
                data = open(p, 'rb').read()
            except OSError:
                continue
            # .bdf e binários: decodifica tolerando erros; só codepoints válidos.
            text = data.decode('utf-8', 'ignore')
            for ch in text:
                if interesting(ch):
                    chars.add(ch)
            # Literais C++ com UTF-8 escapado (ex.: "\xE7\x94\xBB\xE9\x9D\xA2")
            # não aparecem como texto UTF-8 no arquivo; decodifica os escapes
            # para que rótulos nativos (画面/云端/作弊 etc.) entrem no subset.
            for m in re.finditer(rb'(?:\\x[0-9A-Fa-f]{2})+', data):
                raw = bytes(int(h, 16) for h in re.findall(rb'\\x([0-9A-Fa-f]{2})', m.group(0)))
                for ch in raw.decode('utf-8', 'ignore'):
                    if interesting(ch):
                        chars.add(ch)

# Garante os rótulos/mensagens nativas mais comuns mesmo que um arquivo falte.
chars.update(' 0123456789/%#:.,!?()-+=<>[]"\'')
chars.update('状态物品装备技能野兽任务系统金币攻击防御暴击闪避力量敏捷体力意志智力等级经验生命材料掉落商店无资料切换')

font = TTFont(SRC_FONT)
font = instantiateVariableFont(font, {'wght': 400})
print('instanciado, glifos:', font['maxp'].numGlyphs, 'chars:', len(chars))

opts = subset.Options()
opts.name_IDs = ['*']
opts.name_legacy = True
opts.layout_features = ['*']
opts.notdef_outline = True
opts.drop_tables += ['DSIG']
sub = subset.Subsetter(options=opts)
sub.populate(text=''.join(sorted(chars)))
sub.subset(font)

os.makedirs(os.path.dirname(OUT), exist_ok=True)
font.save(OUT)
os.makedirs(os.path.dirname(ANDROID_OUT), exist_ok=True)
font.save(ANDROID_OUT)
print('salvo', OUT, os.path.getsize(OUT), 'bytes')
print('salvo', ANDROID_OUT, os.path.getsize(ANDROID_OUT), 'bytes')
