# Lizenzen der verwendeten Bestandteile

| Bestandteil | Quelle | Lizenz |
|---|---|---|
| Kana-Dojo (App, Skripte) | dieses Repo | noch keine Lizenz festgelegt |
| Strichdaten `app/src/kana_data.inc` und `app/src/kanji_data.inc` (aus KanjiVG erzeugt) | [KanjiVG](https://kanjivg.tagaini.net/) von Ulrich Apel, Release r20250816 | CC BY-SA 3.0 |
| Kanji-Liste mit Bedeutungen und Lesungen `tools/kanji_n5.tsv` | dieses Repo (Auswahl nach der verbreiteten JLPT-N5-Liste, Bedeutungen selbst formuliert) | wie die App |
| Schrift für Kana und Kanji | [Klee One](https://fonts.google.com/specimen/Klee+One) (Fontworks) | SIL Open Font License 1.1 |
| Wortliste `tools/katakana_words.tsv` | dieses Repo (Auswahl und Texte selbst geschrieben, Bedeutung und Herkunft mit dem Wörterbuch [JMdict](https://www.edrdg.org/jmdict/j_jmdict.html) abgeglichen) | wie die App |
| Schilder-Schriften im Modus „Lesen“ | [Dela Gothic One](https://fonts.google.com/specimen/Dela+Gothic+One), [Zen Maru Gothic](https://fonts.google.com/specimen/Zen+Maru+Gothic), [Shippori Mincho](https://fonts.google.com/specimen/Shippori+Mincho), [Yusei Magic](https://fonts.google.com/specimen/Yusei+Magic), [Reggae One](https://fonts.google.com/specimen/Reggae+One), [DotGothic16](https://fonts.google.com/specimen/DotGothic16), [RocknRoll One](https://fonts.google.com/specimen/RocknRoll+One) | SIL Open Font License 1.1 |
| Schrift für Text | [Noto Sans](https://notofonts.github.io/) (Google) | SIL Open Font License 1.1 |
| Bildschirm-Dienst `rm2fb_server_swtcon` | [rM2-stuff](https://github.com/timower/rM2-stuff) von timower, Commit `451577081b9e`, mit den Patches in `patches/` | GPL-3.0 |

Der Bildschirm-Dienst ist als Git-Submodul unter `third_party/rM2-stuff` eingebunden
(Original-Commit); `build.sh` wendet beim Bauen die beiden kleinen Patches aus `patches/` an.
Die Schriften lädt `fetch-deps.sh` samt Lizenztext herunter.
