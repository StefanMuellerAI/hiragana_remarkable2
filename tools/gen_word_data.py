#!/usr/bin/env python3
"""Generates app/src/word_data.inc (mode "Lesen") from tools/katakana_words.tsv.

Works out the reading, the syllables, wrong readings that a learner would
plausibly fall for (シ/ツ, ソ/ン, a missed ー or ッ ...) and, where the list
has none, a hint about how the word was turned into Japanese.

  gen_word_data.py [out]     write the C++ tables
  gen_word_data.py --list    print words, readings and traps for review
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TSV = ROOT / "tools/katakana_words.tsv"

ROWS = {
    "": "アイウエオ", "k": "カキクケコ", "s": "サシスセソ", "t": "タチツテト", "n": "ナニヌネノ",
    "h": "ハヒフヘホ", "m": "マミムメモ", "r": "ラリルレロ", "g": "ガギグゲゴ", "z": "ザジズゼゾ",
    "d": "ダヂヅデド", "b": "バビブベボ", "p": "パピプペポ",
}
BASE = {k: c + v for c, row in ROWS.items() for k, v in zip(row, "aiueo")}
BASE.update({"シ": "shi", "チ": "chi", "ツ": "tsu", "フ": "fu", "ジ": "ji", "ヤ": "ya", "ユ": "yu",
             "ヨ": "yo", "ワ": "wa", "ン": "n"})
del BASE["ヂ"], BASE["ヅ"]  # sound like ジ/ズ, so they'd make a second right answer
COMBO = {}
for k, c in {"キ": "ky", "シ": "sh", "チ": "ch", "ニ": "ny", "ヒ": "hy", "ミ": "my", "リ": "ry",
             "ギ": "gy", "ジ": "j", "ビ": "by", "ピ": "py"}.items():
    for small, v in zip("ャュョ", "auo"):
        COMBO[k + small] = c + v
COMBO.update({"シェ": "she", "チェ": "che", "ジェ": "je", "ティ": "ti", "ディ": "di", "ファ": "fa",
              "フィ": "fi", "フェ": "fe", "フォ": "fo", "ウィ": "wi", "ウェ": "we", "ウォ": "wo"})
LONG = dict(zip("aiueo", "āīūēō"))

# Look-alikes, the most confusable pairs first. The app prefers what comes
# first in a word's list of traps.
CLASSIC = ["シツ", "ソン", "クワ", "クケ", "ルレ", "チテ", "ウワ", "コユ", "スヌ", "ナメ", "アマ",
           "フワ", "クタ", "ノメ", "ラフ", "マム", "コロ", "ャュ", "ュョ"]
REMOTE = ["ウフ", "カヤ", "ヨコ", "セサ", "ノソ", "リソ", "ニミ", "オホ", "モキ", "エユ", "イト", "ネホ",
          "ヒセ"]
VOICED = ["カガ", "キギ", "クグ", "ケゲ", "コゴ", "サザ", "シジ", "スズ", "セゼ", "ソゾ", "タダ", "テデ",
          "トド", "ハバ", "ハパ", "バパ", "ヒビ", "ヒピ", "ビピ", "フブ", "フプ", "ブプ", "ヘベ", "ヘペ",
          "ベペ", "ホボ", "ホポ", "ボポ"]

THEMES = "SCBDM"
LANGS = {"en": "englisch", "de": "deutsch", "nl": "niederländisch", "fr": "französisch",
         "it": "italienisch", "pt": "portugiesisch", "zh": "chinesisch"}
NATURE = "イチゴ リンゴ エビ マグロ イカ タコ ニンニク".split()


def units(word):
    """Splits into [(kana, romaji)]; None if it can't be read as Japanese."""
    out, i = [], 0
    while i < len(word):
        two, one = word[i:i + 2], word[i]
        prev = out[-1][0] if out else ""
        if two in COMBO:
            out.append((two, COMBO[two]))
            i += 2
            continue
        if one == "ー":
            if prev in ("", "ー", "ッ", "ン"):
                return None
            out.append((one, "ー"))
        elif one == "ッ":
            if prev in ("", "ッ", "ン", "ー"):
                return None
            out.append((one, "ッ"))
        elif one in BASE:
            if one == "ン" and prev in ("", "ッ", "ン"):
                return None
            if prev == "ッ" and BASE[one][0] in "aiueonmrwyh":
                return None
            out.append((one, BASE[one]))
        else:
            return None
        i += 1
    return None if out and out[-1][0] == "ッ" else out


def romaji(word):
    us = units(word)
    if us is None:
        return None
    s, double = "", False
    for kana, r in us:
        if kana == "ー":
            s = s[:-1] + LONG[s[-1]]
        elif kana == "ッ":
            double = True
        else:
            if double:
                s += "t" if r.startswith("ch") else r[0]
                double = False
            if s.endswith("n") and r[0] in "aiueoy" and prev == "ン":
                s += "'"
            s += r
        prev = kana
    return s


def traps(word):
    """[(romaji, written, misread)] – what a misreading of one sign gives."""
    right, out = romaji(word), {}

    def add(variant, written, misread):
        r = romaji(variant)
        if r and r != right and r not in out:
            out[r] = (written, misread)

    def swap(table):
        for pair in table:
            for i, c in enumerate(word):
                if c in pair:
                    o = pair[1] if c == pair[0] else pair[0]
                    add(word[:i] + o + word[i + 1:], c, o)

    for i, c in enumerate(word):  # overlooked ー or ッ
        if c in "ーッ":
            add(word[:i] + word[i + 1:], c, "")
    swap(CLASSIC)
    swap(VOICED)
    for i in range(1, len(word) + 1):  # imagined ー or ッ
        for extra in "ーッ":
            add(word[:i] + extra + word[i:], "", extra)
    swap(REMOTE)
    return [(r, a, b) for r, (a, b) in out.items()]


def origin_text(herkunft):
    lang, src = herkunft.split(":", 1)
    if lang == "ja":
        return "japanisches Wort, oft in Katakana geschrieben"
    if lang == "en*":
        return "in Japan gebildet aus " + " + ".join(f"„{p.strip()}“" for p in src.split("+"))
    return f"von {LANGS[lang]} „{src}“"


def auto_tip(word, herkunft):
    lang, src = herkunft.split(":", 1)
    if lang == "ja":
        return ("Namen von Tieren und Pflanzen stehen auf Packungen oft in Katakana."
                if word in NATURE else "Kein Lehnwort: Katakana dient hier nur zum Hervorheben.")
    s, r = src.lower(), romaji(word)
    has = lambda chars: any(c in word for c in chars)
    if "v" in s and has("バビブベボ"):
        return "Ein v gibt es im Japanischen kaum: Daraus wird b."
    if "l" in s and "r" not in s and has("ラリルレロ"):
        return "Ein l gibt es im Japanischen nicht: Daraus wird r."
    if s.endswith(("er", "or", "ar", "re", "a")) is False and "ッ" in word:
        return "Das kleine ッ ist eine kurze Pause vor dem nächsten Laut."
    if s.endswith(("er", "or", "ar")) and r.endswith("ā"):
        return "Das -er am Ende wird zu einem langen a, geschrieben mit ー."
    if s[-1] in "td" and word[-1] in "トド":
        return f"Japanisch hängt an t und d ein o an: Denk es dir am Ende weg."
    if s[-1] not in "aeiouyãéè" and r[-1] == "u":
        return "Japanisch hängt an den letzten Konsonanten ein u an: Denk es dir weg."
    if "ー" in word:
        return "Der Strich ー macht den Vokal davor lang."
    if "ッ" in word:
        return "Das kleine ッ ist eine kurze Pause vor dem nächsten Laut."
    return ""


def load():
    words = []
    for n, line in enumerate(TSV.read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("#"):
            continue
        f = line.split("\t")
        if len(f) != 7:
            raise SystemExit(f"{TSV.name}:{n}: 7 Spalten erwartet, {len(f)} gefunden")
        w = dict(zip(("word", "meaning", "origin", "theme", "groups", "trap", "tip"), f))
        w["units"], w["romaji"], w["traps"] = units(w["word"]), romaji(w["word"]), None
        if w["units"] is None:
            raise SystemExit(f"{TSV.name}:{n}: {w['word']} lässt sich nicht lesen")
        w["traps"] = traps(w["word"])
        if len(w["traps"]) < 4:
            raise SystemExit(f"{TSV.name}:{n}: {w['word']} hat zu wenige Lesefallen")
        if w["theme"] not in THEMES:
            raise SystemExit(f"{TSV.name}:{n}: unbekanntes Thema {w['theme']}")
        w["origin_text"] = origin_text(w["origin"])
        w["tip"] = w["tip"] or auto_tip(w["word"], w["origin"])
        words.append(w)
    names = [w["word"] for w in words]
    if len(set(names)) != len(names):
        raise SystemExit("doppelte Wörter")
    meanings = {w["meaning"]: w for w in words}
    if len(meanings) != len(words):
        raise SystemExit("doppelte Bedeutungen")
    return words


def texts():
    """Every character the mode shows outside the sign, for gen_glyphs.py."""
    return "".join(w["word"] + w["meaning"] + w["origin_text"] + w["tip"] + w["trap"] + w["romaji"]
                   + "".join(t[0] for t in w["traps"]) for w in load())


def main():
    words = load()
    if "--list" in sys.argv:
        for w in words:
            print(w["word"], w["romaji"], "|", w["meaning"], "|", w["origin_text"], "|", w["tip"], "|",
                  " ".join(f"{r}({a or '+'}→{b or '-'})" for r, a, b in w["traps"][:6]))
        return
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "app/src/word_data.inc"
    q = lambda s: '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
    lines = ["// Generated by tools/gen_word_data.py from tools/katakana_words.tsv.",
             "// Do not edit by hand.", "", "static const WordDef kWordDefs[] = {"]
    for w in words:
        us = "|".join(f"{k}:{r}" for k, r in w["units"])
        ts = "|".join(f"{r}:{a}:{b}" for r, a, b in w["traps"])
        lines.append("  {" + ", ".join([q(w["word"]), q(w["romaji"]), q(w["meaning"]), q(w["origin_text"]),
                     q(w["tip"]), q(w["trap"]), str(THEMES.index(w["theme"])), q(w["groups"]), q(us),
                     q(ts)]) + "},")
    lines += ["};", ""]
    out.write_text("\n".join(lines), encoding="utf-8")
    print(f"{len(words)} words, {sum(len(w['traps']) for w in words)} traps")


if __name__ == "__main__":
    main()
