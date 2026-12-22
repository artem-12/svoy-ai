# Генератор лицензионных ключей Pro для «Свой ИИ» (Python-версия, алгоритм = src/gui.cpp).
#
#   python keygen.py                 — один ключ
#   python keygen.py -Count 50       — 50 ключей
#   python keygen.py -Count 50 -OutFile sold-keys.txt   — плюс дописать в файл проданных
import sys
import random

ALPHA = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
PREFIX = "SVOY"

def key_check(body14: str) -> str:
    h = 0
    for c in body14:
        h = (h * 31 + ALPHA.index(c)) & 0xFFFFFFFF
    h ^= 0x5BD1E995
    h = (h * 0x27D4EB2D) & 0xFFFFFFFF
    h ^= h >> 15
    return ALPHA[h & 31]

def new_key() -> str:
    body = "".join(random.choice(ALPHA) for _ in range(14))
    return PREFIX + body + key_check(body)

def fmt(k: str) -> str:
    return "SVOY-{0}-{1}-{2}-{3}".format(k[4:8], k[8:12], k[12:16], k[16:19])

def main(argv):
    count = 1
    outfile = ""
    i = 0
    while i < len(argv):
        if argv[i] == "-Count" and i + 1 < len(argv):
            count = int(argv[i + 1]); i += 2
        elif argv[i] == "-OutFile" and i + 1 < len(argv):
            outfile = argv[i + 1]; i += 2
        else:
            i += 1
    keys = [fmt(new_key()) for _ in range(count)]
    for k in keys:
        print(k)
    if outfile:
        with open(outfile, "a", encoding="utf-8") as f:
            f.write("\r\n".join(keys) + "\r\n")
        print("written: %s (%d keys total in file)" % (outfile, sum(1 for _ in open(outfile, encoding="utf-8"))))

if __name__ == "__main__":
    main(sys.argv[1:])