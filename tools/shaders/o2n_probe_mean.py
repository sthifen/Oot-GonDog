"""The mean of eight equal probes (after o2n_probe.py one_probe): N * (x*w1 + ... + x*w8), N = 1 / (w1 + ... + w8),
is x. The shaders keep working it out, some 20 values of 8 multiply-adds each; here x takes its place. It differs
by the rounding of those sums alone; where all the weights are 0 it is x and not NaN."""
import re

_NORM = re.compile(r"^ *(temp_\d+) = 1\.0 / \(([temp_\d+ ()]+)\);$", re.M)
_ATOM = re.compile(r"(?:intBitsToFloat\(|uintBitsToFloat\()?temp_\d+\)?")


def _args(s, i):
    """The arguments of the call whose bracket opens at i, and where it ends."""
    d, a, o = 0, i + 1, []
    for j in range(i, len(s)):
        c = s[j]
        if c == "(":
            d += 1
        elif c == ")":
            d -= 1
            if not d:
                return o + [s[a:j].strip()], j + 1
        elif c == "," and d == 1:
            o.append(s[a:j].strip())
            a = j + 1
    raise ValueError("no end")


def _chain(e):
    """[(a, b), ...] of fma(a, b, fma(...)) down to a product, or None."""
    o = []
    while e.startswith("fma("):
        a, end = _args(e, 3)
        if end != len(e) or len(a) != 3:
            return None
        o.append((a[0], a[1]))
        e = a[2]
    m = re.fullmatch(r"(%s) \* (%s)" % (_ATOM.pattern, _ATOM.pattern), e)
    return o + [(m[1], m[2])] if m else None


def equal_means(text):
    """text without the means of equal probes, and how many there were."""
    n = 0
    for m in list(_NORM.finditer(text)):
        w = re.findall(r"temp_\d+", m[2])
        if len(w) != 8 or len(set(w)) != 8:
            continue
        head, at = m[1] + " * fma(", 0
        while True:
            i = text.find(head, at)
            if i < 0:
                break
            at = i + 1
            if i and (text[i - 1].isalnum() or text[i - 1] == "_"):
                continue
            _, end = _args(text, i + len(head) - 1)
            c = _chain(text[i + len(head) - 4:end])
            if not c or len(c) != 8:
                continue
            for x in set(c[0]) - set(w):
                rest = [b if a == x else a if b == x else None for a, b in c]
                if set(rest) == set(w):
                    text = text[:i] + x + text[end:]
                    n += 1
                    break
    return text, n
