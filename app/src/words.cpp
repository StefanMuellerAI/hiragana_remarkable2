#include "words.h"

#include <cstdint>

namespace kana {
namespace {

struct WordDef {
  const char* text;
  const char* romaji;
  const char* meaning;
  const char* origin;
  const char* tip;
  const char* trap;
  uint8_t theme;
  const char* groups; // "a,b"
  const char* units;  // "ビ:bi|ー:ー|ル:ru"
  const char* traps;  // "biru:ー:|pīru:ビ:ピ"
};

#include "word_data.inc"

std::vector<std::string>
split(const std::string& s, char sep) {
  std::vector<std::string> out;
  if (s.empty()) {
    return out;
  }
  size_t from = 0;
  while (true) {
    const size_t to = s.find(sep, from);
    out.push_back(s.substr(from, to - from));
    if (to == std::string::npos) {
      return out;
    }
    from = to + 1;
  }
}

std::vector<Word>
loadWords() {
  std::vector<Word> out;
  for (const auto& def : kWordDefs) {
    Word w;
    w.index = static_cast<int>(out.size());
    w.text = def.text;
    w.romaji = def.romaji;
    w.meaning = def.meaning;
    w.origin = def.origin;
    w.tip = def.tip;
    w.trap = def.trap;
    w.theme = def.theme;
    w.groups = split(def.groups, ',');
    for (const auto& u : split(def.units, '|')) {
      const auto f = split(u, ':');
      w.units.emplace_back(f[0], f[1]);
    }
    for (const auto& t : split(def.traps, '|')) {
      const auto f = split(t, ':');
      w.traps.push_back({ f[0], f[1], f[2] });
    }
    out.push_back(std::move(w));
  }
  return out;
}

} // namespace

const std::vector<Word>&
words() {
  static const std::vector<Word> all = loadWords();
  return all;
}

const std::vector<std::string>&
wordThemes() {
  // Same order as THEMES in tools/gen_word_data.py.
  static const std::vector<std::string> names = {
    "Supermarkt", "Café & Restaurant", "Stadt & Bahn", "Drogerie & Haushalt", "Mode & Technik"
  };
  return names;
}

std::vector<std::string>
splitChars(const std::string& s) {
  std::vector<std::string> out;
  for (char c : s) {
    if ((static_cast<unsigned char>(c) & 0xC0) != 0x80 || out.empty()) {
      out.emplace_back();
    }
    out.back() += c;
  }
  return out;
}

} // namespace kana
