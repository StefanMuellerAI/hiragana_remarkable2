#pragma once

#include <string>
#include <utility>
#include <vector>

namespace kana {

// A plausible misreading of a word: `written` is the sign that is there,
// `misread` the one it was taken for. One of them is empty when a sign was
// overlooked or imagined (ー, ッ).
struct WordTrap {
  std::string romaji, written, misread;
};

struct Word {
  int index = 0;
  std::string text;    // katakana
  std::string romaji;  // Hepburn with macrons
  std::string meaning; // German
  std::string origin;  // "von englisch „beer“"
  std::string tip;     // hint for the solution, may be empty
  std::string trap;    // wrong meaning that is always offered, may be empty
  int theme = 0;
  std::vector<std::string> groups; // words sharing one are never offered together
  std::vector<std::pair<std::string, std::string>> units; // syllables: kana, romaji
  std::vector<WordTrap> traps;
};

const std::vector<Word>& words();
const std::vector<std::string>& wordThemes();

// UTF-8 text split into its characters.
std::vector<std::string> splitChars(const std::string& s);

} // namespace kana
