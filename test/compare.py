# wave4all: compare two folders of WAVs from test/patches.sh. Prints the biggest sample
# difference per file in dB below full scale. 16-bit WAVs: -90 dB or lower = the same sound.
# Usage: python3 -I test/compare.py old_dir new_dir
import sys, os, struct, math
a, b = sys.argv[1], sys.argv[2]
worst = -200.0
for name in sorted(os.listdir(a)):
    if not name.endswith('.wav'): continue
    x = open(os.path.join(a, name), 'rb').read()[44:]
    y = open(os.path.join(b, name), 'rb').read()[44:]
    n = min(len(x), len(y)) // 2
    sx = struct.unpack('<%dh' % n, x[:2 * n]); sy = struct.unpack('<%dh' % n, y[:2 * n])
    d = max(abs(p - q) for p, q in zip(sx, sy)) if n else 0
    peak = max(1, max(abs(p) for p in sx))
    db = 20 * math.log10(d / 32768.0) if d else -200.0
    worst = max(worst, db)
    print('%-12s max diff %7.1f dB  (peak %5.1f dB)%s' % (name[:-4], db, 20 * math.log10(peak / 32768.0), '' if db < -60 else '   <-- CHECK'))
print('worst: %.1f dB' % worst)
