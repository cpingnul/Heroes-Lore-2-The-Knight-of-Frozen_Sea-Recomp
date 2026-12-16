import os, io

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ZH = os.path.join(BASE, 'assets', 'lang', 'zh', 'itm')

def load(root, t):
    p = os.path.join(root, '%02d' % t)
    if not os.path.exists(p):
        return []
    d = open(p, 'rb').read()
    out = []
    i = 0
    while i + 2 <= len(d):
        ln = int.from_bytes(d[i:i+2], 'big'); i += 2
        out.append(d[i:i+ln]); i += ln
    return out

def name_of(b):
    nl = b[4]
    return b[5:5+nl].decode('utf-8', 'replace')

target = '黑暗杀手的剑'
found = []
for t in range(0, 35):
    for i, b in enumerate(load(ZH, t)):
        try:
            if name_of(b) == target:
                found.append((t, i))
        except Exception:
            pass
print('found', found)

# drops in enm
enm = open(os.path.join(BASE, 'reference', 'extracted', 'enm', 'enm'), 'rb').read()
pos = 0
hits = []
while pos + 2 < len(enm):
    ln = (enm[pos] << 8) | enm[pos+1]; pos += 2
    rec = enm[pos:pos+ln]
    if len(rec) > 5:
        nl = rec[4]
        name = rec[5:5+nl].decode('utf-8', 'replace')
        dn = rec[38+nl] if 38+nl < len(rec) else 0
        for j in range(dn):
            off = 39 + nl + j*5
            if off + 4 >= len(rec):
                break
            et, emin, emax = rec[off], rec[off+1], rec[off+2]
            for (t, i) in found:
                if et == t and emin <= i <= emax:
                    hits.append((name, t, i, et, emin, emax))
    pos += ln
print('drop hits', hits)

# forshop
fs = open(os.path.join(ZH, 'forshop'), 'rb').read()
pos = 0
shop = []
while pos + 2 < len(fs):
    blen = fs[pos]
    if blen <= 0 or pos + 1 + blen > len(fs):
        break
    t, i = fs[pos+1], fs[pos+2]
    for (tt, ii) in found:
        if t == tt and i == ii:
            shop.append((t, i))
    pos += 1 + blen
print('shop hits', shop)
