#!/usr/bin/env python3
"""The letters of the line on the driver display (src/letters.h): every one is a letter of its own. A font file that lacks some draws the
same empty box for each of them, as a car showed with Polish ("Skr[][] w lewo").  python tests/letters_test.py"""
import collections, os, re, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
s = open(os.path.join(HERE, "src", "letters.h")).read()
bad = 0
def check(what, ok, more=""):
    global bad
    print("%s  %s%s" % ("ok   " if ok else "FAIL ", what, "" if ok else "  -> %s" % (more,))); bad |= not ok
for name, high in (("small", 32), ("large", 40)):
    table = [tuple(map(int, t)) for t in re.findall(r"\{ (\d+), (\d+), (\d+) \}", re.search(r"static const letter %s\[\w+\] = \{(.*?)\n\};" % name, s, re.S).group(1))]
    data = [int(x) for x in re.search(r"%s_shade\[\d+\] = \{(.*?)\};" % name, s, re.S).group(1).replace("\n", "").split(",") if x]
    seen = collections.defaultdict(list)
    for code, step, at in table: seen[(step, bytes(data[at:at + ((step + 2) * high + 1) // 2]))].append(code)
    boxes = sorted(c for v in seen.values() if len(v) > 6 for c in v)      # A, the Greek and the Cyrillic one look alike, rightly; a box is shared by all that lack
    check("%s: none of its %d letters is an empty box" % (name, len(table)), not boxes, " ".join("U+%04X" % c for c in boxes)[:300])
    have = {t[0] for t in table}
    check("%s: all of it lies within its table" % name, all(at + ((step + 2) * high + 1) // 2 <= len(data) for _, step, at in table))
    if name == "small":
        for what, text in (("Polish", "Skręć w lewo, Łódź, Żółć"), ("Czech and Hungarian", "Příští, Šířka, Győr, Ő"), ("Turkish and Romanian", "İstanbul, Şişli, Ştefan, Țară"), ("Ukrainian", "вул. Хрещатик, Її, Ґ"), ("Greek", "Αθήνα, Οδός")):
            check("%s can be written" % what, all(ord(c) in have for c in text), [c for c in text if ord(c) not in have])
        check("it has the three dots and a question mark for the rest", {0x2026, ord("?")} <= have)
sys.exit(bad)
