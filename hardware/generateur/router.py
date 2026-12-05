# Routeur labyrinthe 2 couches (A*), écrit pour le PCB linky-rev2. Aucune dépendance hors numpy.
import json, math, heapq, itertools, numpy as np, sys
G = json.load(open('/home/claude/kicad2/geom.json'))
BW, BH = 58.0, 30.0
g = 0.125                     # pas de grille (mm)
CLR = 0.2                     # isolement
EDGE = 0.35                   # distance au bord
KEEP_X = 51.0                 # zone antenne interdite au-delà
VIA_D, VIA_DR = 0.6, 0.3
EPS = g * 0.75                # marge de discrétisation
POWER = {"VCAP": 0.5, "5V_C3": 0.5, "VSW": 0.5, "VRECT": 0.5, "GND": 0.4}
NX, NY = int(BW / g) + 1, int(BH / g) + 1
XS = np.arange(NX) * g; YS = np.arange(NY) * g
X, Y = np.meshgrid(XS, YS, indexing='ij')

# ---- objets cuivre ----
pads = []
for ref, pl in G['pads'].items():
    for p in pl:
        layers = (0, 1) if p['kind'] in ('tht', 'npth') else (0,)
        circ = p['shape'] in ('circle', 'oval') or p['kind'] == 'npth'
        r = p['aw'] / 2 if circ else None
        if p['kind'] == 'npth': r = p['aw'] / 2 + 0.1
        pads.append(dict(ref=ref, num=p['num'], net=p['net'] or None, x=p['ax'], y=p['ay'], w=p['aw'], h=p['ah'], circ=circ, r=r, layers=layers,
                         kind=p['kind'], drill=p.get('drill')))
tracks = []   # dict(net, layer, x1,y1,x2,y2,w)
vias = []     # dict(net, x, y)

def dist_obj(o, Xs, Ys):
    if o['t'] == 'pad':
        if o['circ']: return np.hypot(Xs - o['x'], Ys - o['y']) - o['r']
        dx = np.maximum(np.abs(Xs - o['x']) - o['w'] / 2, 0); dy = np.maximum(np.abs(Ys - o['y']) - o['h'] / 2, 0)
        return np.hypot(dx, dy)
    if o['t'] == 'via': return np.hypot(Xs - o['x'], Ys - o['y']) - VIA_D / 2
    x1, y1, x2, y2 = o['x1'], o['y1'], o['x2'], o['y2']
    vx, vy = x2 - x1, y2 - y1; L2 = vx * vx + vy * vy
    t = np.clip(((Xs - x1) * vx + (Ys - y1) * vy) / L2, 0, 1) if L2 > 0 else 0
    return np.hypot(Xs - (x1 + t * vx), Ys - (y1 + t * vy)) - o['w'] / 2

def objects():
    for p in pads: yield dict(p, t='pad')
    for t in tracks: yield dict(t, t='seg', layers=(t['layer'],))
    for v in vias: yield dict(v, t='via', layers=(0, 1))

def bbox(o, m):
    if o['t'] == 'pad':
        ext = (o['r'] if o['circ'] else max(o['w'], o['h']) / 2) + m
        return o['x'] - ext, o['y'] - ext, o['x'] + ext, o['y'] + ext
    if o['t'] == 'via': e = VIA_D / 2 + m; return o['x'] - e, o['y'] - e, o['x'] + e, o['y'] + e
    e = o['w'] / 2 + m
    return min(o['x1'], o['x2']) - e, min(o['y1'], o['y2']) - e, max(o['x1'], o['x2']) + e, max(o['y1'], o['y2']) + e

def grids(net, w):
    """blocked[layer], via_ok, own[layer] pour un net donné"""
    blocked = np.zeros((2, NX, NY), bool); own = np.zeros((2, NX, NY), bool)
    viablk = np.zeros((NX, NY), bool)
    m = EDGE + w / 2
    edge = (X < m) | (Y < m) | (X > BW - m) | (Y > BH - m) | (X > KEEP_X - w / 2 - 0.1)
    blocked[0] |= edge; blocked[1] |= edge
    mv = EDGE + VIA_D / 2
    viablk |= (X < mv) | (Y < mv) | (X > BW - mv) | (Y > BH - mv) | (X > KEEP_X - VIA_D / 2 - 0.1)
    for o in objects():
        same = o.get('net') == net and net is not None
        marg = 0 if same else CLR + w / 2 + EPS
        mvia = CLR + VIA_D / 2 + EPS
        x1, y1, x2, y2 = bbox(o, max(marg, mvia))
        i1, i2 = max(int(x1 / g), 0), min(int(x2 / g) + 2, NX); j1, j2 = max(int(y1 / g), 0), min(int(y2 / g) + 2, NY)
        if i1 >= i2 or j1 >= j2: continue
        d = dist_obj(o, X[i1:i2, j1:j2], Y[i1:i2, j1:j2])
        for L in o['layers']:
            if same: own[L, i1:i2, j1:j2] |= d <= 0
            else: blocked[L, i1:i2, j1:j2] |= d < marg
        if not same: viablk[i1:i2, j1:j2] |= d < mvia
        if o['t'] == 'pad' and o['kind'] in ('tht', 'npth'):   # pas de via dans un trou
            viablk[i1:i2, j1:j2] |= d < 0.4
    return blocked, viablk, own

def astar(src, dst, blocked, viablk, goal_xy):
    INF = 1e9; gs = np.full((2, NX, NY), INF, np.float32); prev = {}
    h = lambda i, j: math.hypot(i * g - goal_xy[0], j * g - goal_xy[1]) / g * 0.9
    pq = []
    for (L, i, j) in src:
        gs[L, i, j] = 0; heapq.heappush(pq, (h(i, j), 0.0, L, i, j))
    moves = [(1, 0, 1), (-1, 0, 1), (0, 1, 1), (0, -1, 1), (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)]
    while pq:
        f, c, L, i, j = heapq.heappop(pq)
        if c > gs[L, i, j]: continue
        if dst[L, i, j]:
            path = [(L, i, j)]
            while path[-1] in prev: path.append(prev[path[-1]])
            return path[::-1]
        for di, dj, k in moves:
            a, b = i + di, j + dj
            if not (0 <= a < NX and 0 <= b < NY) or blocked[L, a, b]: continue
            if di and dj and (blocked[L, i + di, j] or blocked[L, i, j + dj]): continue
            nc = c + k + (0.15 if L == 1 else 0)
            if nc < gs[L, a, b]:
                gs[L, a, b] = nc; prev[(L, a, b)] = (L, i, j); heapq.heappush(pq, (nc + h(a, b), nc, L, a, b))
        if not viablk[i, j]:
            o = 1 - L; nc = c + 12
            if not blocked[o, i, j] and nc < gs[o, i, j]:
                gs[o, i, j] = nc; prev[(o, i, j)] = (L, i, j); heapq.heappush(pq, (nc + h(i, j), nc, o, i, j))
    return None

def path_to_copper(path, net, w):
    segs, vs = [], []
    run = [path[0]]
    def flush(run):
        if len(run) < 2: return
        pts = [run[0]]
        for k in range(1, len(run) - 1):
            a, b, c = run[k - 1], run[k], run[k + 1]
            if (b[1] - a[1], b[2] - a[2]) != (c[1] - b[1], c[2] - b[2]): pts.append(b)
        pts.append(run[-1])
        for p, q in zip(pts, pts[1:]):
            segs.append(dict(net=net, layer=int(p[0]), x1=float(p[1] * g), y1=float(p[2] * g), x2=float(q[1] * g), y2=float(q[2] * g), w=float(w)))
    for cur in path[1:]:
        if cur[0] != run[-1][0]:
            flush(run); vs.append(dict(net=net, x=float(cur[1] * g), y=float(cur[2] * g))); run = [cur]
        else: run.append(cur)
    flush(run)
    return segs, vs

def touch(a, b):
    """deux objets cuivre du même net se touchent-ils (même couche) ?"""
    if not set(a['layers']) & set(b['layers']): return False
    def pts(o):
        if o['t'] == 'seg': return [(o['x1'] + (o['x2'] - o['x1']) * k / 8, o['y1'] + (o['y2'] - o['y1']) * k / 8) for k in range(9)]
        return [(o['x'], o['y'])]
    for p in pts(a):
        if dist_obj(b, np.array(p[0]), np.array(p[1])) <= (a['w'] / 2 if a['t'] == 'seg' else (VIA_D / 2 if a['t'] == 'via' else 0)) + 1e-6: return True
    for p in pts(b):
        if dist_obj(a, np.array(p[0]), np.array(p[1])) <= (b['w'] / 2 if b['t'] == 'seg' else (VIA_D / 2 if b['t'] == 'via' else 0)) + 1e-6: return True
    return False

def net_objs(net):
    return [dict(p, t='pad') for p in pads if p['net'] == net] + [dict(t, t='seg', layers=(t['layer'],)) for t in tracks if t['net'] == net] + \
           [dict(v, t='via', layers=(0, 1)) for v in vias if v['net'] == net]

def tree_of(objs, seed):
    comp = {seed}; changed = True
    while changed:
        changed = False
        for k, o in enumerate(objs):
            if k in comp: continue
            if any(touch(o, objs[c]) for c in comp): comp.add(k); changed = True
    return comp

def raster(o):
    d = dist_obj(o, X, Y)
    out = np.zeros((2, NX, NY), bool)
    for L in o['layers']: out[L] |= d <= 0
    return out

def route_net(net):
    w = POWER.get(net, 0.3)
    while True:
        objs = net_objs(net)
        padidx = [k for k, o in enumerate(objs) if o['t'] == 'pad']
        if len(padidx) < 2: return True
        tree = tree_of(objs, padidx[0])
        outside = [k for k in padidx if k not in tree]
        if not outside: return True
        # pad hors arbre le plus proche de l'arbre
        tp = [objs[k] for k in tree if objs[k]['t'] == 'pad']
        b = min((objs[k] for k in outside), key=lambda p: min(math.hypot(p['x'] - q['x'], p['y'] - q['y']) for q in tp))
        a = min(tp, key=lambda q: math.hypot(b['x'] - q['x'], b['y'] - q['y']))
        for ww in (w, 0.3, 0.25):
            blocked, viablk, own = grids(net, ww)
            dst = np.zeros((2, NX, NY), bool)
            for k in tree: dst |= raster(objs[k])
            srcm = raster(b)
            src = [tuple(c) for c in np.argwhere(srcm)]
            for c in src: blocked[c] = False
            dst &= ~srcm
            path = astar(src, dst, blocked, viablk, (a['x'], a['y']))
            if path:
                sg, v = path_to_copper(path, net, ww)
                # raccord : prolonger jusqu'au centre du pad source et de la cible si utile
                tracks.extend(sg); vias.extend(v); break
        else:
            print("ÉCHEC", net, a['ref'], a['num'], '->', b['ref'], b['num']); return False

order = sys.argv[1].split(',') if len(sys.argv) > 1 else None
nets = sorted({p['net'] for p in pads if p['net']}, key=lambda n: (n == 'GND', len([p for p in pads if p['net'] == n])))
if order: nets = order + [n for n in nets if n not in order]
fails = []
for n in nets:
    ok = route_net(n); print(n, 'OK' if ok else 'ÉCHEC', flush=True)
    if not ok: fails.append(n)
json.dump(dict(tracks=tracks, vias=vias, fails=fails, order=nets), open('/home/claude/route/result.json', 'w'))
print('pistes', len(tracks), 'vias', len(vias), 'échecs', fails)
