"""Compare two Wifi.elf builds symbol by symbol: embedded IRX modules, every
function and every data object (14.11.2026, #3860). Shows exactly which code
differs between a working and a failing build.
Usage: elf_compare.py OLD.elf NEW.elf"""
import hashlib, subprocess, sys

NM = r'C:\ps2dev\ee\bin\mips64r5900el-ps2-elf-nm.exe'
RE = r'C:\ps2dev\ee\bin\mips64r5900el-ps2-elf-readelf.exe'
ENV = {'PATH': r'C:\msys64\usr\bin;C:\msys64\mingw32\bin;C:\ps2dev\ee\bin'}


def load(path):
    data = open(path, 'rb').read()
    out = subprocess.run([RE, '-lW', path], capture_output=True, text=True, env=ENV).stdout
    segs = []
    for line in out.splitlines():
        p = line.split()
        if p and p[0] == 'LOAD':
            segs.append((int(p[2], 16), int(p[1], 16), int(p[4], 16)))   # vaddr, offset, filesz
    syms = {}
    for line in subprocess.run([NM, '-S', '--size-sort', path], capture_output=True, text=True, env=ENV).stdout.splitlines():
        p = line.split()
        if len(p) == 4:
            addr, size, kind, name = int(p[0], 16), int(p[1], 16), p[2], p[3]
            blob = b''
            for v, o, n in segs:
                if v <= addr < v + n:
                    blob = data[o + addr - v:o + addr - v + size]
            syms[name] = (kind, size, hashlib.sha1(blob).hexdigest() if blob else 'bss')
    return syms


a, b = load(sys.argv[1]), load(sys.argv[2])
irx = [n for n in sorted(set(a) | set(b)) if n.endswith('_irx') or n.startswith('size_')]
print('== embedded modules')
for n in irx:
    x, y = a.get(n), b.get(n)
    print('%-28s %s' % (n, 'same' if x == y else 'DIFFERENT %s -> %s' % (x and x[1], y and y[1])))
print('== code/data that differ (excluding camera/new symbols)')
for n in sorted(set(a) & set(b)):
    if a[n] != b[n] and a[n][2] != 'bss' and not n.startswith('cam_') and n not in irx:
        print('%-40s %s %d -> %d' % (n, a[n][0], a[n][1], b[n][1]))
print('== only in new:', ', '.join(sorted(set(b) - set(a)))[:2000])
print('== only in old:', ', '.join(sorted(set(a) - set(b)))[:2000])
