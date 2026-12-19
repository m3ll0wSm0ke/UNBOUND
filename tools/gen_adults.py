# Writes src/unbound/adults.h: the keys of people models that are adults, from Kerosene's list of names (MIT).
# python -I tools/gen_adults.py <peds.txt>
# Taken: staff (s_), gangs (g_), and crowds (a_) that are middle-aged, old or of mixed age, or dressed for the night.
# Left out: every other name, so the young in daytime crowds, story people except the few in NAMED, and whatever is not in the list.
import os, re, sys
M = (1 << 64) - 1
def key(name):  # MurmurHash3_x64_128, seed 0, the low half: the game's model key
    d = name.encode(); n = len(d); h1 = h2 = 0; c1 = 0x87c37b91114253d5; c2 = 0x4cf5ad432745937f
    rot = lambda x, r: ((x << r) | (x >> (64 - r))) & M
    def mix(k):
        k ^= k >> 33; k = k * 0xff51afd7ed558ccd & M; k ^= k >> 33; k = k * 0xc4ceb9fe1a85ec53 & M; return k ^ (k >> 33)
    for i in range(0, n // 16 * 16, 16):
        k1 = int.from_bytes(d[i:i+8], 'little'); k2 = int.from_bytes(d[i+8:i+16], 'little')
        h1 ^= rot(k1 * c1 & M, 31) * c2 & M; h1 = (rot(h1, 27) + h2) & M; h1 = (h1 * 5 + 0x52dce729) & M
        h2 ^= rot(k2 * c2 & M, 33) * c1 & M; h2 = (rot(h2, 31) + h1) & M; h2 = (h2 * 5 + 0x38495ab5) & M
    t = d[n // 16 * 16:]
    h2 ^= rot(int.from_bytes(t[8:], 'little') * c2 & M, 33) * c1 & M
    h1 ^= rot(int.from_bytes(t[:8], 'little') * c1 & M, 31) * c2 & M
    h1 ^= n; h2 ^= n; h1 = (h1 + h2) & M; h2 = (h2 + h1) & M; h1 = mix(h1); h2 = mix(h2); return (h1 + h2) & M
assert key('player_story000_00') == 0x6B13B6B43F959856 and key('player_story000_01') == 0xFBF1DAE41545B75D
# Story people whose job or family role shows it: bar staff, police, doctors, parents and so on. A grown body alone proves nothing.
# Zach: a grown body, 'the man at the windows' in a guide, and the owner, who sees him in game, says he is an adult.
NAMED = ['cs_' + n for n in '''linda danny chester wyman zach anchor_bartender bar_dancer delights_bartender delights_bouncer delights_dj frankie_delight vicki deputy_giordano deputy_preci
dirtycop_01 dirtycop_02 dr_bill dr_merle dr_ray_dangelo fire_marshal hotel_bartender construction_boss cuban_shopkeeper
keys_barber lance_the_dancer lucky_the_dancer mario_the_dancer parole_officer porn_actor president_russo the_president statewide_attorney
senators_assistant rob_car_salesman hitman the_hitman pilot_pete pilot_smuggler lucia_dad lucias_uncle sam_the_bookie
hector_bookie valentinabodyguard boobie_ike brian_heder lori_heder phil_cassidy'''.split()]
def adult(m):
    return m in NAMED or bool(re.match(r'(s_[mf]_[xymo]_|g_[mf]_[xmo]_|a_[mf]_[xmo]_)', m) or (re.match(r'a_[mf]_y_', m) and ('nightlife' in m or 'nightclub' in m)))
def names(path):
    for l in open(path, encoding='utf8'):
        l = l.strip()
        if l and l[0] != '#': yield l.split('|')[1]
if __name__ == '__main__':
    k = sorted({key(m) for m in names(sys.argv[1]) if adult(m)})
    out = '// Made by tools/gen_adults.py from the model names in Kerosene (MIT, see THIRD_PARTY.md). Sorted.\n#pragma once\n#include <cstdint>\nnamespace unbound {\nconstexpr uint64_t kAdults[] = {\n'
    for i in range(0, len(k), 5): out += '    ' + ', '.join('0x%016Xull' % x for x in k[i:i+5]) + ',\n'
    p = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src/unbound/adults.h')
    open(p, 'w', newline='\n').write(out + '};\n}\n'); print(len(k), 'adult models')
