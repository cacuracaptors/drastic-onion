#!/usr/bin/env python3
"""sched_a7.py objdump in.o out.o: puts the instructions of hand-written NEON in another order, inside each block without jumps, so that
none waits for the result of another (the Cortex-A7 runs them in order, one NEON instruction at a time, and a result takes about 4
cycles). Nothing is added or taken away, and whoever depends on another still comes after it. Costs measured on a Miyoo Mini Plus.
What it takes for granted (true in f3d_rows.S): two addresses with different base registers are never the same place, unless one
of the two was changed in between."""
import re, struct, subprocess, sys

def regs(tok):
    """the 32-bit pieces of a register: r/sp/lr as names, NEON as s numbers 0-63"""
    t = tok.strip()
    m = re.match(r'^([qds])(\d+)', t)
    if m:
        k, n = m.group(1), int(m.group(2))
        if k == 'q': return ['v%d' % (4 * n + i) for i in range(4)]
        if k == 'd':
            return ['v%d' % (2 * n), 'v%d' % (2 * n + 1)]
        return ['v%d' % n]
    t = {'sl': 'r10', 'fp': 'r11', 'ip': 'r12', 'sp': 'r13', 'lr': 'r14', 'pc': 'r15'}.get(t, t)
    if re.match(r'^r\d+$', t): return [t]
    return None

def reglist(t):
    out = []
    for p in t.strip('{} ').split(','):
        p = p.strip()
        m = re.match(r'^([dqs]|r)(\d+)-([dqs]|r)(\d+)$', p)
        if m:
            for i in range(int(m.group(2)), int(m.group(4)) + 1): out += regs(m.group(1) + str(i))
        else:
            r = regs(re.sub(r'\[.*?\]$', '', p))
            if r is None: return None
            out += r
    return out

def split_ops(s):
    out, d, c = [], 0, ''
    for ch in s:
        if ch in '[{': d += 1
        if ch in ']}': d -= 1
        if ch == ',' and d == 0: out.append(c.strip()); c = ''
        else: c += ch
    if c.strip(): out.append(c.strip())
    return out

COND = '(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)'
class I: pass

def parse(mn, ops, word):
    i = I(); i.word = word; i.mn = mn; i.ops = ops
    i.r, i.w = set(), set(); i.mem = None; i.fixed = False; i.cost = 1; i.lat = 1
    o = split_ops(ops)
    neon = mn.startswith('v')
    def rd(x):
        r = reglist(x) if x.startswith('{') else regs(re.sub(r'\[\d*\]$', '', x))
        if r is None: return False
        i.r.update(r); return True
    def wr(x):
        r = reglist(x) if x.startswith('{') else regs(re.sub(r'\[\d*\]$', '', x))
        if r is None: return False
        i.w.update(r); return True
    def mem(x, post, store, size):
        m = re.match(r'^\[(\w+)(?: :\d+)?(?:, (.*))?\](!?)$', x)
        if not m: return False
        b = regs(m.group(1))
        if not b or b == ['r15']: return False
        i.r.update(b); off = 0; known = True
        if m.group(2):
            p = m.group(2)
            if p.startswith('#'): off = int(p[1:])
            else:
                for q in re.findall(r'\b(?:r\d+|sl|fp|ip|lr|sp)\b', p): i.r.update(regs(q))
                known = False
        if m.group(3) or post is not None:
            i.w.update(b)
            if post and not post.startswith('#'):
                if not rd(post): return False
            if post is not None and not neon: off = 0
        i.mem = (b[0], off, size, store, known); return True
    if not neon:
        if re.match(r'^(b|bl|bx|blx|bxj)' + COND + r'?$', mn) or mn in ('push', 'pop', 'svc', 'nop', 'udf', 'mcr', 'mrc') or 'pc' in re.findall(r'\b\w+\b', ops) or mn.startswith(('ldmdb', 'stmdb')):
            i.fixed = True; return i
        if mn in ('pld', 'pldw'):
            m = re.findall(r'\b(?:r\d+|sl|fp|ip|lr|sp)\b', ops)
            for q in m: i.r.update(regs(q))
            i.lat = 1; return i
        m = re.match(r'^(ldrd|strd|ldrh|strh|ldrb|strb|ldrsh|ldrsb|ldr|str)' + COND + '?$', mn)
        if m:
            op, cond = m.group(1), m.group(2); st = op.startswith('st')
            two = op in ('ldrd', 'strd')
            size = 8 if two else 4 if op in ('ldr', 'str') else 2 if 'h' in op else 1
            t = [o[0]]
            if two and not o[1].startswith('['): t.append(o[1]); o = o[1:]
            elif two: t.append('r%d' % (int(regs(o[0])[0][1:]) + 1))
            for x in t:
                if not (rd(x) if st else wr(x)): i.fixed = True; return i
            if cond: i.r.add('f'); (None if st else i.r.update(i.w))
            if not mem(o[1], o[2] if len(o) > 2 else None, st, size): i.fixed = True; return i
            i.lat = 1 if st else 3
            if 'lsr' in ops: i.cost = 3
            return i
        m = re.match(r'^(ldm|stm)(ia)?$', mn)
        if m:
            st = m.group(1) == 'stm'; base = o[0].rstrip('!'); l = reglist(o[1])
            if l is None or regs(base) is None or regs(base)[0] in l and not st: i.fixed = True; return i
            (i.r if st else i.w).update(l); i.r.update(regs(base))
            if o[0].endswith('!'): i.w.update(regs(base))
            i.mem = (regs(base)[0], 0, 4 * len(l), st, True); i.cost = (len(l) + 1) // 2; i.lat = i.cost + (0 if st else 2); return i
        base = re.match(r'^(add|sub|rsb|adc|sbc|and|orr|eor|bic|mov|mvn|lsl|lsr|asr|ror|mul|mla|mls|umull|smull|umlal|smlal|cmp|cmn|tst|teq|uxth|uxtb|sxth|sxtb|uxtah|uxtab|ubfx|sbfx|movw|movt|ldrex|clz|rrx|sxtah|bfi)(s?)' + COND + '?$', mn)
        if not base: i.fixed = True; return i
        op, s, cond = base.groups()
        ws = []; rs = []
        for x in o:
            x = re.sub(r'^(lsl|lsr|asr|ror) ', '', x)
            if x.startswith('#'): continue
            r = regs(x)
            if r is None: i.fixed = True; return i
            rs.append(r)
        if op in ('cmp', 'cmn', 'tst', 'teq'):
            i.w.add('f'); [i.r.update(r) for r in rs]
        else:
            k = 2 if op in ('umull', 'smull', 'umlal', 'smlal') else 1
            for r in rs[:k]: i.w.update(r)
            for r in rs[k:]: i.r.update(r)
            if op in ('movt', 'bfi', 'umlal', 'smlal'): i.r.update(i.w)
            if s: i.w.add('f')
            if op in ('adc', 'sbc', 'rrx'): i.r.add('f')
            if op in ('mul', 'mla', 'mls', 'umull', 'smull', 'umlal', 'smlal'): i.lat = 3
        if cond: i.r.add('f'); i.r.update(x for x in i.w if x != 'f')
        return i
    # ---- NEON / VFP
    b = mn.split('.')[0]; ty = mn[len(b) + 1:]
    if b in ('vpush', 'vpop', 'vmrs', 'vmsr', 'vcmp', 'vcmpe'): i.fixed = True; return i
    q = bool(o) and o[0].startswith('q')
    if re.match(r'^v(ld|st)[1234]$', b):
        l = reglist(o[0]); st = b.startswith('vst')
        if l is None: i.fixed = True; return i
        lane = re.search(r'\[\d+\]', o[0]); dup = '[]' in o[0]
        if lane:
            x = re.match(r'\{?(d\d+)\[(\d+)\]', o[0]); esz = int(ty)
            n = int(x.group(1)[1:]); l = ['v%d' % (2 * n + int(x.group(2)) * esz // 32)]
            if esz < 32 and not st: i.r.update(l)
            size = esz // 8 * int(b[-1])
        elif dup: size = int(ty) // 8 * int(b[-1])
        else: size = 4 * len(l)
        (i.r if st else i.w).update(l)
        if not mem(o[1], '' if False else (o[2] if len(o) > 2 else None), st, size): i.fixed = True; return i
        nd = max(1, len(l) // 2)
        i.cost = {'vld4': 7, 'vst4': 16, 'vld2': 5, 'vst2': 4, 'vst3': 12, 'vld3': 6}.get(b, nd) if not (lane or dup) else (1 if lane else max(1, nd))
        i.lat = i.cost + (0 if st else 2); return i
    if b in ('vldr', 'vstr'):
        st = b == 'vstr'
        if not (rd(o[0]) if st else wr(o[0])) or not mem(o[1], None, st, 8 if o[0][0] == 'd' else 4): i.fixed = True; return i
        i.lat = 1 if st else 3; return i
    if b in ('vldmia', 'vstmia', 'vldm', 'vstm'):
        st = 's' == b[1]; base = o[0].rstrip('!'); l = reglist(o[1])
        (i.r if st else i.w).update(l); i.r.update(regs(base))
        if o[0].endswith('!'): i.w.update(regs(base))
        i.mem = (regs(base)[0], 0, 4 * len(l), st, True); i.cost = len(l) // 2; i.lat = i.cost + (0 if st else 2); return i
    if b == 'vmov' and len(o) >= 2 and not o[1].startswith('#'):
        rr = [regs(re.sub(r'\[\d+\]$', '', x)) for x in o]
        if any(x is None for x in rr): i.fixed = True; return i
        core = [x[0][0] == 'r' for x in rr]
        if core[0] and not core[-1]:            # NEON -> core
            n = sum(core)
            for x in rr[:n]: i.w.update(x)
            for x in rr[n:]: i.r.update(x)
            i.lat = 3; return i
        if len(o) == 3: i.w.update(rr[0]); i.r.update(rr[1]); i.r.update(rr[2]); i.lat = 2; return i
        if re.search(r'\[\d+\]', ops): i.fixed = True; return i
        i.w.update(rr[0]); i.r.update(rr[1]); i.cost = 2 if q else 1; i.lat = i.cost + 1; return i
    NO_RD = None
    acc = b in ('vmla', 'vmls', 'vmlal', 'vmlsl', 'vfma', 'vfms', 'vbit', 'vbif', 'vbsl', 'vsra', 'vsri', 'vsli', 'vtbx', 'vaba', 'vabal', 'vqdmlal')
    both = b in ('vzip', 'vuzp', 'vtrn', 'vswp')
    known = ('vand vorr veor vbic vorn vadd vsub vceq vcge vcgt vcle vclt vtst vmull vmul vqdmulh vqrdmulh vaddl vaddw vaddhn vsubl vsubw vsubhn vshr vshl vshll vshrn vmovn vmovl vqshl vqmovn vqmovun vneg vabs vmin vmax vdup vmvn vmov '
             'vrecpe vrecps vcvt vtbl vext vrev32 vrev16 vrev64 vdiv vqadd vqsub vpmax vpmin vrshrn vhadd vrhadd').split()
    if not (acc or both or b in known): i.fixed = True; return i
    if not wr(o[0]): i.fixed = True; return i
    src = o[1:]
    if b in ('vbic', 'vorr') and len(o) == 2: i.r.update(i.w)
    if acc or both: i.r.update(i.w)
    if b == 'vdup' and '[' in o[1]:
        m = re.match(r'^d(\d+)\[(\d+)\]', o[1]); esz = int(ty); i.r.add('v%d' % (2 * int(m.group(1)) + int(m.group(2)) * esz // 32)); src = []
    for x in src:
        if x.startswith('#'): continue
        m = re.match(r'^(d\d+)\[(\d+)\]$', x)
        if m:
            esz = int(re.sub(r'\D', '', ty.split('.')[0]) or 32); i.r.add('v%d' % (2 * int(m.group(1)[1:]) + int(m.group(2)) * esz // 32)); continue
        if not rd(x): i.fixed = True; return i
        if both: wr(x)
    fl = 'f32' in ty and not o[0].startswith('s')
    if o[0].startswith('s'):
        i.cost, i.lat = (16, 17) if b == 'vdiv' else (1, 8 if b in ('vfma', 'vfms') else 4); return i
    if fl or b in ('vrecpe', 'vrecps'): i.cost, i.lat = (4 if q else 2), (5 if q else 4)
    elif b in ('vqdmulh', 'vmla', 'vmls') or b == 'vmul': i.cost, i.lat = (4 if q else 2), (6 if q else 4)
    elif b in ('vmull', 'vmlal', 'vmlsl'): i.cost, i.lat = 2, 4
    elif both: i.cost, i.lat = (6 if q else 5), (7 if q else 6)
    elif b in ('vtbl', 'vtbx'): n = len(reglist(o[1])) // 2; i.cost = 1 if n <= 2 else 2; i.lat = i.cost + 2
    elif b in ('vshrn', 'vmovn', 'vqmovn'): i.cost, i.lat = 1, 3
    elif q or b in ('vaddhn', 'vsubhn'): i.cost, i.lat = 2, 4
    else: i.cost, i.lat = 1, 3
    return i

def cycles(block, seq):
    t, done = 0, {}
    when = {}
    for j in seq:
        x = block[j]; s = t
        for r in x.r: s = max(s, when.get(r, 0))
        for r in x.w: when[r] = s + x.lat
        t = s + x.cost
    return t

def order(block):
    """list scheduling: the longest way to the end first"""
    n = len(block); succ = [dict() for _ in range(n)]; npred = [0] * n
    def dep(a, b, l):
        if b in succ[a]: succ[a][b] = max(succ[a][b], l)
        else: succ[a][b] = l; npred[b] += 1
    lastw, readers, ver, mems = {}, {}, {}, []
    for j, x in enumerate(block):
        for r in x.r:
            if r in lastw: dep(lastw[r], j, block[lastw[r]].lat)
        for r in x.w:
            if r in lastw and lastw[r] != j: dep(lastw[r], j, max(1, block[lastw[r]].lat - x.lat + 1))
            for k in readers.get(r, ()):
                if k != j: dep(k, j, 1)
        if x.mem:
            b, off, size, st, known = x.mem; v = ver.get(b, 0)
            for k, (b2, off2, size2, st2, known2, v2) in mems:
                if not (st or st2) or b2 != b: continue
                if v2 == v and known and known2 and (off + size <= off2 or off2 + size2 <= off): continue
                dep(k, j, 3 if st2 and not st else 1)
            mems.append((j, (b, off, size, st, known, v)))
        for r in x.r: readers.setdefault(r, []).append(j)
        for r in x.w: lastw[r] = j; readers[r] = []; ver[r] = ver.get(r, 0) + 1
    prio = [0] * n
    for j in range(n - 1, -1, -1):
        prio[j] = max([block[j].cost] + [max(l, block[j].cost) + prio[k] for k, l in succ[j].items()])
    at = [0] * n; ready = [j for j in range(n) if not npred[j]]; t, out = 0, []
    while ready:
        can = [j for j in ready if at[j] <= t]
        if not can: t = min(at[j] for j in ready); continue
        j = max(can, key=lambda j: (prio[j], -j)); ready.remove(j); out.append(j)
        for k, l in succ[j].items():
            at[k] = max(at[k], t + l); npred[k] -= 1
            if not npred[k]: ready.append(k)
        t += block[j].cost
    return out

def main():
    dump, src, dst = sys.argv[1:4]
    data = bytearray(open(src, 'rb').read())
    shoff = struct.unpack_from('<I', data, 32)[0]; shent, shnum, shstr = struct.unpack_from('<HHH', data, 46)
    sh = [struct.unpack_from('<10I', data, shoff + i * shent) for i in range(shnum)]
    name = lambda s: data[sh[shstr][4] + s[0]:].split(b'\0', 1)[0].decode()
    text = [s for s in sh if name(s) == '.text'][0]
    txt = subprocess.run([dump, '-d', '-r', '-z', '--section=.text', src], capture_output=True, text=True, check=True).stdout
    ins, targets, reloc = [], set(), set()
    for l in txt.split('\n'):
        m = re.match(r'^([0-9a-f]+) <(.*)>:$', l)
        if m: targets.add(int(m.group(1), 16)); continue
        m = re.match(r'^\s+([0-9a-f]+): R_ARM_', l)
        if m: reloc.add(int(m.group(1), 16)); continue
        m = re.match(r'^\s*([0-9a-f]+):\t([0-9a-f]{8}) ?\t(\S+)\s*([^;<]*)(<.*>)?', l)
        if not m: continue
        a, w, mn, ops = int(m.group(1), 16), int(m.group(2), 16), m.group(3), m.group(4).strip()
        if m.group(5) and re.match(r'^b', mn): targets.add(int(ops.split()[0], 16)); ops = ''
        ins.append((a, w, mn, ops, m.group(5)))
    total0 = total1 = nb = 0
    block, start = [], 0
    unknown = {}
    def flush():
        nonlocal block, total0, total1, nb
        if len(block) > 2:
            seq = order(block); c0, c1 = cycles(block, range(len(block))), cycles(block, seq)
            if c1 < c0:
                for k, j in enumerate(seq): struct.pack_into('<I', data, text[4] + start + 4 * k, block[j].word)
                total0 += c0; total1 += c1; nb += 1
        block = []
    for a, w, mn, ops, lab in ins:
        if a in targets: flush()
        x = parse(mn, ops, w)
        if x.fixed or a in reloc:
            if x.fixed and not re.match(r'^(b|bl|bx|blx)' + COND + '?$|push|pop|vpush|vpop|nop|andeq|[.]word|ldr|adr', mn): unknown[mn] = unknown.get(mn, 0) + 1
            flush(); start = a + 4; continue
        if not block: start = a
        block.append(x)
    flush()
    open(dst, 'wb').write(data)
    print('%d blocks, %d -> %d cycles (by the table)' % (nb, total0, total1), unknown or '')

if __name__ == '__main__': main()
