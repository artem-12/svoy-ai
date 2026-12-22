import sys
alpha = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"

def chk(k):
    body = k.replace("-", "").upper()
    if not body.startswith("SVOY") or len(body) != 19:
        return False
    b = body[4:19]
    h = 0
    for c in b[:14]:
        h = (h * 31 + alpha.index(c)) & 0xFFFFFFFF
    h ^= 0x5BD1E995
    h = (h * 0x27D4EB2D) & 0xFFFFFFFF
    h ^= h >> 15
    return alpha[h & 31] == b[14]

for k in sys.argv[1:]:
    print(k, chk(k))