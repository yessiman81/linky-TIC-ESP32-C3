# Placement automatique des repères de sérigraphie (sans chevauchement).
# Entrée : geom.json (pastilles et courtyards absolus). Sortie : silk.json
#   boxes : contour sérigraphié de chaque composant (None = pas de contour)
#   labels: ref -> (x, y, h) centre et hauteur du texte
import json, itertools
G = json.load(open('/home/claude/kicad2/geom.json'))
BW, BH = 58.0, 30.0
PADCLR, SILKCLR = 0.15, 0.12

def tsize(s, h):                       # largeur, hauteur du texte (police filaire 4x6)
    k = h / 6; return len(s) * 5 * k - k, h

def padbox(ref, m=0.0):
    ps = G['pads'][ref]
    return (min(p['ax'] - p['aw'] / 2 for p in ps) - m, min(p['ay'] - p['ah'] / 2 for p in ps) - m,
            max(p['ax'] + p['aw'] / 2 for p in ps) + m, max(p['ay'] + p['ah'] / 2 for p in ps) + m)

boxes = {}
for r, b in G['crt'].items():
    if r in ('H1', 'H2') or r.startswith(('R', 'C', 'TP')) and r != 'C3': boxes[r] = None; continue
    if r == 'C3': boxes[r] = (27.6, 6.5, 49.6, 23.5); continue
    if r.startswith(('J',)): boxes[r] = b; continue
    if r == 'U3': boxes[r] = (14.6 - 3.25, 19.5 - 2.3, 14.6 + 3.25, 19.5 + 2.3); continue   # corps du boîtier
    boxes[r] = padbox(r, 0.2)

def ov(a, b, m=0.0):
    return not (a[2] + m <= b[0] or b[2] + m <= a[0] or a[3] + m <= b[1] or b[3] + m <= a[1])

pads = [(p['ax'] - p['aw'] / 2, p['ay'] - p['ah'] / 2, p['ax'] + p['aw'] / 2, p['ay'] + p['ah'] / 2)
        for r in G['pads'] for p in G['pads'][r]]
def box_edges(b, w=0.12):              # traits du contour (4 rectangles fins)
    x1, y1, x2, y2 = b; h = w / 2
    return [(x1 - h, y1 - h, x2 + h, y1 + h), (x1 - h, y2 - h, x2 + h, y2 + h), (x1 - h, y1 - h, x1 + h, y2 + h), (x2 - h, y1 - h, x2 + h, y2 + h)]
fixed = [(r_, e) for r_, b in boxes.items() if b for e in box_edges(b)]
# textes fixes de la face avant
fixed += [('', e) for e in [(3.2, 5.0, 10.6, 6.2), (25.0, 6.6, 26.2, 7.8), (53.8, 9.6, 55.2, 20.4)]]

labels = {}
order = sorted(G['crt'], key=lambda r: (G['crt'][r][2] - G['crt'][r][0]) * (G['crt'][r][3] - G['crt'][r][1]))
for r in order:
    if r in ('H1', 'H2'): continue
    b = boxes[r] or padbox(r, 0.05)
    cx, cy = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2
    best = None
    for h in (0.8, 0.7, 0.6, 0.5):
        w, hh = tsize(r, h); g = 0.25
        cands = [(cx, b[1] - g - hh / 2), (cx, b[3] + g + hh / 2), (b[2] + g + w / 2, cy), (b[0] - g - w / 2, cy),
                 (b[2] + g + w / 2, b[1] + hh / 2), (b[0] - g - w / 2, b[1] + hh / 2),
                 (b[2] + g + w / 2, b[3] - hh / 2), (b[0] - g - w / 2, b[3] - hh / 2)]
        for dx, dy in [(0, 0)] + [(s * d, 0) for d in (0.3, 0.6, 0.9) for s in (-1, 1)]:
            for (x, y) in cands:
                x += dx
                t = (x - w / 2 - 0.08, y - hh / 2 - 0.08, x + w / 2 + 0.08, y + hh / 2 + 0.08)
                if t[0] < 0.3 or t[1] < 0.3 or t[2] > BW - 0.3 or t[3] > BH - 0.3: continue
                if any(ov(t, p, PADCLR) for p in pads): continue
                if any(ov(t, e, SILKCLR) for r_, e in fixed if r_ != r): continue
                if any(ov(t, l[3], SILKCLR) for l in labels.values()): continue
                best = (x, y, h, t); break
            if best: break
        if best: break
    if not best: raise SystemExit('pas de place pour ' + r)
    labels[r] = best
json.dump(dict(boxes=boxes, labels={r: v[:3] for r, v in labels.items()}), open('/home/claude/route/silk.json', 'w'), indent=0)
for r in sorted(labels): print(r, ['%.2f' % v for v in labels[r][:3]])
