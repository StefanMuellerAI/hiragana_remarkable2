// Mode "Lesen": reading whole katakana words the way they look in shops and
// streets. See app.h for the overview.
#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

using gfx::FontId;
using gfx::Rect;

namespace app {
namespace {

constexpr int W = gfx::kWidth;
constexpr int H = gfx::kHeight;

constexpr size_t kRoundWords = 10;
constexpr size_t kExtraWords = 2; // per round, for signs that get mixed up
constexpr int kTroubleShown = 3;  // score from which a sign counts as mixed up often
constexpr int kCalmLength = 5;    // longest new word on the calm stage
constexpr int kReadFlashEvery = 5;

const Rect kSignArea = Rect::xywh(60, 140, 1284, 640);
constexpr int kOptionY = 960, kOptionH = 142, kOptionPitch = 160;

struct SignStyle {
  FontId font;
  uint8_t bg, fg;
  int radius;
  enum Frame { None, Thin, Thick, Double } frame;
  int verticalPercent; // how often the word is set from top to bottom
};

// [0] is the calm stage, the others are drawn at random.
const SignStyle kStyles[] = {
  { FontId::Kana, gfx::kWhite, gfx::kBlack, 24, SignStyle::Thin, 0 },
  { FontId::SignHeavy, gfx::kBlack, gfx::kWhite, 24, SignStyle::None, 25 },
  { FontId::SignHeavy, gfx::kWhite, gfx::kBlack, 0, SignStyle::Thick, 25 },
  { FontId::SignRound, gfx::kFaint, gfx::kBlack, 70, SignStyle::Thin, 15 },
  { FontId::SignMincho, gfx::kWhite, gfx::kBlack, 0, SignStyle::Double, 60 },
  { FontId::SignMarker, gfx::kWhite, gfx::kBlack, 24, SignStyle::Thick, 20 },
  { FontId::SignComic, gfx::kBlack, gfx::kWhite, 0, SignStyle::None, 20 },
  { FontId::SignLed, gfx::kBlack, gfx::kWhite, 12, SignStyle::Double, 0 },
  { FontId::SignDots, gfx::kWhite, gfx::kBlack, 60, SignStyle::Double, 25 },
};
constexpr int kStyleCount = sizeof(kStyles) / sizeof(kStyles[0]);
constexpr size_t kMaxVertical = 6; // more signs would get too small

const char* const kStageNames[] = { "Ruhig", "Schilder", "Blitz" };

Rect
readOptionRect(int i) {
  return Rect::xywh(60, kOptionY + i * kOptionPitch, 1284, kOptionH);
}

bool
shareGroup(const kana::Word& a, const kana::Word& b) {
  return std::any_of(a.groups.begin(), a.groups.end(), [&](const std::string& g) {
    return std::find(b.groups.begin(), b.groups.end(), g) != b.groups.end();
  });
}

} // namespace

// ------------------------------------------------------------- mixed text --

int
App::mixedWidth(int size, const std::string& text) const {
  int w = 0;
  for (uint32_t cp : gfx::decodeUtf8(text)) {
    const auto* g = fonts_.glyph(FontId::Regular, size, cp);
    if (g == nullptr) {
      g = fonts_.glyph(FontId::Kana, size, cp);
    }
    w += g ? g->advance : 0;
  }
  return w;
}

void
App::drawMixed(int size, const std::string& text, int x, int y, uint8_t v) {
  for (const auto& ch : kana::splitChars(text)) {
    const uint32_t cp = gfx::decodeUtf8(ch).front();
    const FontId font =
      fonts_.glyph(FontId::Regular, size, cp) != nullptr ? FontId::Regular : FontId::Kana;
    canvas_.text(fonts_, font, size, ch, x, y, v);
    x += fonts_.textWidth(font, size, ch);
  }
}

int
App::drawMixedBlock(int size, const std::string& text, int cx, int y, int maxWidth,
                    int lineHeight, uint8_t v) {
  // Even out the lines, so there's no single word left on the last one.
  const int total = mixedWidth(size, text);
  const int lines = (total + maxWidth - 1) / maxWidth;
  if (lines > 1) {
    maxWidth = std::min(maxWidth, total / lines + maxWidth / 7);
  }
  std::string line, word;
  const auto emit = [&] {
    if (!line.empty()) {
      drawMixed(size, line, cx - mixedWidth(size, line) / 2, y, v);
      y += lineHeight;
      line.clear();
    }
  };
  const auto place = [&] {
    if (word.empty()) {
      return;
    }
    const std::string longer = line.empty() ? word : line + " " + word;
    if (mixedWidth(size, longer) > maxWidth) {
      emit();
      line = word;
    } else {
      line = longer;
    }
    word.clear();
  };
  for (char c : text) {
    if (c == ' ') {
      place();
    } else {
      word += c;
    }
  }
  place();
  emit();
  return y;
}

// ------------------------------------------------------------------ setup --

std::vector<int>
App::themeWords(int theme) const {
  std::vector<int> out;
  for (const auto& w : kana::words()) {
    if (theme < 0 || w.theme == theme) {
      out.push_back(w.index);
    }
  }
  return out;
}

void
App::openReadSetup() {
  readStage_ = static_cast<ReadStage>(
    std::max(0, std::min(2, std::atoi(progress_.setting("read.stage", "0").c_str()))));
  readTheme_ = std::max(-1, std::min(static_cast<int>(kana::wordThemes().size()) - 1,
                                     std::atoi(progress_.setting("read.theme", "-1").c_str())));
  show(Screen::ReadSetup);
}

void
App::drawReadSetup() {
  drawHeader("Lesen · Katakana-Wörter", "");
  drawMixedBlock(40,
                 "Ganze Wörter lesen, wie sie auf Packungen und Schildern stehen: "
                 "erst die Aussprache, dann die Bedeutung.",
                 W / 2, 184, 1240, 54, gfx::kDark);

  canvas_.text(fonts_, FontId::Bold, 32, "Stufe", 60, 330, gfx::kBlack);
  const char* const desc[] = { "Lehrbuchschrift", "wechselnde Schriften", "nur kurz sichtbar" };
  const int sample[] = { 0, 1, 7 };
  for (int i = 0; i < 3; i++) {
    const Rect r = Rect::xywh(60 + i * 436, 352, 412, 380);
    const bool sel = static_cast<int>(readStage_) == i;
    canvas_.roundRect(r, 18, gfx::kWhite, sel ? 12 : 3, sel ? gfx::kBlack : gfx::kMid);
    drawReadSign({ r.x0 + 30, r.y0 + 30, r.x1 - 30, r.y0 + 220 }, "カフェ", sample[i], false);
    canvas_.textCentered(fonts_, FontId::Bold, 52, kStageNames[i], r.cx(), r.y0 + 290, gfx::kBlack);
    canvas_.textCentered(fonts_, FontId::Regular, 32, desc[i], r.cx(), r.y0 + 340, gfx::kDark);
    buttons_.push_back({ r, [this, i] {
                          readStage_ = static_cast<ReadStage>(i);
                          progress_.setSetting("read.stage", std::to_string(i));
                          progress_.save();
                          redraw();
                          invalidate(canvas_.rect(), Refresh::Ui);
                        } });
  }

  canvas_.text(fonts_, FontId::Bold, 32, "Thema", 60, 806, gfx::kBlack);
  for (int i = 0; i < 6; i++) {
    const int theme = i - 1;
    const Rect r = Rect::xywh(60 + (i % 2) * 654, 828 + (i / 2) * 124, 630, 108);
    const bool sel = readTheme_ == theme;
    canvas_.roundRect(r, 18, sel ? gfx::kBlack : gfx::kWhite, 3, gfx::kBlack);
    const uint8_t fg = sel ? gfx::kWhite : gfx::kBlack;
    const std::string name = theme < 0 ? "Alle Themen" : kana::wordThemes()[theme];
    canvas_.text(fonts_, FontId::Bold, 40, name, r.x0 + 30, r.cy() + 14, fg);
    const std::string count = std::to_string(themeWords(theme).size());
    canvas_.text(fonts_, FontId::Regular, 32, count,
                 r.x1 - 30 - fonts_.textWidth(FontId::Regular, 32, count), r.cy() + 12, fg);
    buttons_.push_back({ r, [this, theme] {
                          readTheme_ = theme;
                          progress_.setSetting("read.theme", std::to_string(theme));
                          progress_.save();
                          redraw();
                          invalidate(canvas_.rect(), Refresh::Ui);
                        } });
  }

  const int today = platform_.today();
  int seen = 0, solid = 0, due = 0;
  const auto words = themeWords(readTheme_);
  for (int i : words) {
    const auto c = progress_.get(wordKey(kana::words()[i]));
    seen += c.box > 0;
    solid += c.box >= 4;
    due += c.box > 0 && c.dueDay <= today;
  }
  canvas_.textCentered(fonts_, FontId::Regular, 40,
                       std::to_string(seen) + " von " + std::to_string(words.size()) +
                         " Wörtern gesehen · " + std::to_string(solid) + " sicher · " +
                         std::to_string(due) + " heute fällig",
                       W / 2, 1284, gfx::kBlack);

  auto mixed = progress_.troubleSigns(kTroubleShown);
  if (!mixed.empty()) {
    mixed.resize(std::min<size_t>(mixed.size(), 8));
    canvas_.textCentered(fonts_, FontId::Bold, 32, "Das verwechselst du oft:", W / 2, 1370,
                         gfx::kBlack);
    const int cell = 130;
    for (size_t i = 0; i < mixed.size(); i++) {
      const int x = W / 2 - int(mixed.size()) * cell / 2 + int(i) * cell + cell / 2;
      canvas_.textCentered(fonts_, FontId::Kana, 96, mixed[i], x, 1480, gfx::kBlack);
    }
  }
  drawButton(Rect::xywh(60, 1640, 1284, 170), "Runde starten", true, [this] { startReading(); },
             std::to_string(std::min(kRoundWords, words.size())) +
               " Wörter – fällige zuerst, dann neue");
}

// ------------------------------------------------------------------ round --

std::vector<int>
App::pickReadWords() {
  std::mt19937 rng(readSeed_);
  const int today = platform_.today();
  std::vector<int> all = themeWords(readTheme_);
  std::shuffle(all.begin(), all.end(), rng);

  const auto box = [this](int i) { return progress_.get(wordKey(kana::words()[i])).box; };
  const auto mixups = [this](int i) {
    int worst = 0;
    for (const auto& c : kana::splitChars(kana::words()[i].text)) {
      worst = std::max(worst, progress_.trouble(c));
    }
    return worst;
  };
  std::vector<int> due, fresh, later;
  for (int i : all) {
    const auto c = progress_.get(wordKey(kana::words()[i]));
    (c.box == 0 ? fresh : c.dueDay <= today ? due : later).push_back(i);
  }
  std::vector<int> out;
  const auto take = [&](const std::vector<int>& from, size_t upTo) {
    for (int i : from) {
      if (out.size() >= upTo) {
        return;
      }
      if (std::find(out.begin(), out.end(), i) == out.end()) {
        out.push_back(i);
      }
    }
  };

  // A few known words with signs that keep getting mixed up.
  std::vector<int> extra;
  for (int i : later) {
    if (mixups(i) >= kTroubleShown) {
      extra.push_back(i);
    }
  }
  std::stable_sort(extra.begin(), extra.end(), [&](int a, int b) { return mixups(a) > mixups(b); });
  take(extra, kExtraWords);

  std::stable_sort(due.begin(), due.end(), [&](int a, int b) { return box(a) < box(b); });
  take(due, kRoundWords);

  // New words: short ones first, earlier if they contain mixed-up signs. The
  // steps of two keep some variety between the rounds.
  const auto weight = [&](int i) {
    const int length = static_cast<int>(kana::splitChars(kana::words()[i].text).size());
    const bool tooLong = readStage_ == ReadStage::Calm && length > kCalmLength;
    return length / 2 + (tooLong ? 10 : 0) - (mixups(i) >= kTroubleShown ? 1 : 0);
  };
  std::stable_sort(fresh.begin(), fresh.end(), [&](int a, int b) { return weight(a) < weight(b); });
  take(fresh, kRoundWords);

  std::stable_sort(later.begin(), later.end(), [&](int a, int b) { return box(a) < box(b); });
  take(later, kRoundWords);
  std::shuffle(out.begin(), out.end(), rng);
  return out;
}

void
App::startReading() {
  readSeed_ = readSeed_ * 2654435761u + static_cast<uint32_t>(platform_.nowMs());
  readQueue_.clear();
  for (int i : pickReadWords()) {
    readQueue_.push_back({ i, false });
  }
  if (readQueue_.empty()) {
    return;
  }
  readPos_ = 0;
  readMissed_.clear();
  readClean_ = 0;
  readSinceFlash_ = 0;
  loadReadWord();
  if (readStage_ == ReadStage::Flash) {
    readStep_ = ReadStep::Ready; // the first word waits for a tap
  }
  show(Screen::Read);
}

// Picks the lettering and the wrong readings, then shows the word.
void
App::loadReadWord() {
  const auto& w = kana::words()[readQueue_[readPos_].word];
  std::mt19937 rng(readSeed_ + static_cast<uint32_t>(readPos_) * 7919u);
  if (readStage_ == ReadStage::Calm) {
    readStyle_ = 0;
    readVertical_ = false;
  } else {
    int style = 1 + static_cast<int>(rng() % (kStyleCount - 1));
    if (style == readStyle_) {
      style = 1 + style % (kStyleCount - 1); // never the same sign twice in a row
    }
    readStyle_ = style;
    readVertical_ = static_cast<int>(rng() % 100) < kStyles[style].verticalPercent &&
                    kana::splitChars(w.text).size() <= kMaxVertical;
  }

  // Wrong readings: the first in the list are the classic traps; signs this
  // person mixes up come before everything else.
  std::vector<std::pair<int, const kana::WordTrap*>> ranked;
  for (size_t i = 0; i < w.traps.size(); i++) {
    const auto& t = w.traps[i];
    const int trouble = std::max(progress_.trouble(t.written), progress_.trouble(t.misread));
    ranked.emplace_back(static_cast<int>(i) + static_cast<int>(rng() % 3) - 4 * trouble, &t);
  }
  std::stable_sort(ranked.begin(), ranked.end(),
                   [](const auto& a, const auto& b) { return a.first < b.first; });
  readOptions_ = { { w.romaji, true, {} } };
  for (const auto& [rank, t] : ranked) {
    // Two traps about different signs, so the odd one out doesn't give the
    // answer away.
    const bool sameSign =
      readOptions_.size() == 2 && readOptions_[1].trap.written == t->written &&
      readOptions_[1].trap.misread == t->misread;
    if (!sameSign) {
      readOptions_.push_back({ t->romaji, false, *t });
    }
    if (readOptions_.size() == 3) {
      break;
    }
  }
  std::shuffle(readOptions_.begin(), readOptions_.end(), rng);
  readChosen_ = -1;
  readReadingOk_ = readMeaningOk_ = false;
  readWrongMeaning_.clear();
  readHideAt_ = -1;
  message_.clear();
  showReadWord();
}

void
App::showReadWord() {
  if (readStage_ != ReadStage::Flash) {
    readStep_ = ReadStep::Reading;
    return;
  }
  const auto& w = kana::words()[readQueue_[readPos_].word];
  readStep_ = ReadStep::Look;
  readHideAt_ = platform_.nowMs() + 1500 + 400 * static_cast<int64_t>(w.units.size());
}

void
App::askReading() {
  readStep_ = ReadStep::Reading;
  readRefresh(true); // a full refresh, or the word would shine through
}

void
App::askMeaning() {
  const auto& w = kana::words()[readQueue_[readPos_].word];
  std::mt19937 rng(readSeed_ + static_cast<uint32_t>(readPos_) * 104729u + 13u);
  readOptions_ = { { w.meaning, true, {} } };
  if (!w.trap.empty()) {
    readOptions_.push_back({ w.trap, false, {} });
  }
  std::vector<int> others = themeWords(w.theme);
  std::shuffle(others.begin(), others.end(), rng);
  for (int i : others) {
    if (readOptions_.size() == 3) {
      break;
    }
    const auto& o = kana::words()[i];
    if (o.index != w.index && !shareGroup(w, o) && o.meaning != w.trap) {
      readOptions_.push_back({ o.meaning, false, {} });
    }
  }
  std::shuffle(readOptions_.begin(), readOptions_.end(), rng);
  readChosen_ = -1;
  readStep_ = ReadStep::Meaning;
}

void
App::answerRead(int option) {
  if (readStep_ != ReadStep::Reading && readStep_ != ReadStep::Meaning) {
    return;
  }
  const auto& w = kana::words()[readQueue_[readPos_].word];
  const bool ok = option >= 0 && readOptions_[option].right;
  std::fprintf(stderr, "lesen %s (%s): %s -> %s\n", w.text.c_str(),
               readStep_ == ReadStep::Reading ? "Aussprache" : "Bedeutung",
               option >= 0 ? readOptions_[option].label.c_str() : "?", ok ? "richtig" : "falsch");
  if (readStep_ == ReadStep::Meaning) {
    readMeaningOk_ = ok;
    readWrongMeaning_ = ok || option < 0 ? "" : readOptions_[option].label;
    finishReadWord();
    return;
  }

  readReadingOk_ = ok;
  if (ok) {
    for (const auto& c : kana::splitChars(w.text)) {
      progress_.addTrouble(c, -1);
    }
    message_.clear();
    askMeaning();
    readRefresh(false);
    return;
  }
  readChosen_ = option;
  readStep_ = ReadStep::ReadingWrong;
  if (option < 0) {
    message_ = "So liest man es: " + w.romaji + ".";
  } else {
    const auto& t = readOptions_[option].trap;
    progress_.addTrouble(t.written, 2);
    progress_.addTrouble(t.misread, 2);
    const auto reading = [](const std::string& sign) {
      for (const auto& k : kana::all()) {
        if (k.glyph == sign) {
          return (kana::groups()[k.group].name == "klein" ? "kleines " : "") + k.romaji;
        }
      }
      return std::string();
    };
    if (t.written == "ー") {
      message_ = "Du hast den Strich ー übersehen: Er macht den Vokal lang.";
    } else if (t.written == "ッ") {
      message_ = "Du hast das kleine ッ übersehen: eine kurze Pause vor dem nächsten Laut.";
    } else if (t.misread == "ー") {
      message_ = "An der Stelle steht kein Strich ー: Der Vokal bleibt kurz.";
    } else if (t.misread == "ッ") {
      message_ = "An der Stelle steht kein kleines ッ, also auch keine Pause.";
    } else {
      message_ = "Da steht " + t.written + " (" + reading(t.written) + "), nicht " + t.misread +
                 " (" + reading(t.misread) + ").";
    }
  }
  readRefresh(false);
}

void
App::finishReadWord() {
  auto& item = readQueue_[readPos_];
  const auto& w = kana::words()[item.word];
  const bool clean = readReadingOk_ && readMeaningOk_;
  readStep_ = ReadStep::Solution;
  if (!item.repeat) {
    const int today = platform_.today();
    if (clean) {
      readClean_++;
      // Known at first sight: come back tomorrow, not in the next round.
      progress_.markLearnt(wordKey(w), today);
    } else {
      readMissed_.push_back(w.index);
      readQueue_.push_back({ w.index, true });
    }
    progress_.recordTest(wordKey(w), clean, today);
  }
  progress_.save();
  if (!clean) {
    message_ = readQueue_[readPos_].repeat ? "Das Wort kommt in der nächsten Runde wieder."
                                           : "Das Wort kommt am Ende der Runde noch einmal.";
  } else if (readQueue_[readPos_].repeat) {
    message_ = "Jetzt sitzt es!";
  } else {
    message_ = "Beides richtig!";
  }
  readRefresh(false);
}

void
App::nextReadWord() {
  readPos_++;
  if (readPos_ >= readQueue_.size()) {
    readStep_ = ReadStep::End;
    readRefresh(true);
    return;
  }
  loadReadWord();
  const bool flash = ++readSinceFlash_ >= kReadFlashEvery;
  if (flash) {
    readSinceFlash_ = 0;
  }
  readRefresh(flash);
}

void
App::readRefresh(bool flash) {
  redraw();
  invalidate(canvas_.rect(), flash ? Refresh::Full : Refresh::Ui);
}

// ---------------------------------------------------------------- drawing --

void
App::drawReadSign(Rect area, const std::string& word, int style, bool vertical) {
  const SignStyle& s = kStyles[style];
  const int n = static_cast<int>(kana::splitChars(word).size());
  const int pad = std::max(24, area.h() / 9);
  const float along = float((vertical ? area.h() : area.w()) - 2 * pad);
  const float across = float(vertical ? area.w() : area.h()) - 2.f * float(pad);
  const float biggest = float(fonts_.storedSize(s.font, 1000));
  const float size = std::min({ biggest, along / float(n), across });

  const int length = int(size * float(n)) + 2 * pad, depth = int(size) + 2 * pad;
  const int w = vertical ? depth : length, h = vertical ? length : depth;
  const Rect panel = Rect::xywh(area.cx() - w / 2, area.cy() - h / 2, w, h);
  const int radius = std::min(s.radius, depth / 2);
  const auto filled = [&](Rect r, int corner, uint8_t v) {
    canvas_.roundRect(r, std::max(1, corner), v, 0, v);
  };
  const int border = s.frame == SignStyle::Thick ? 12 : s.frame == SignStyle::None ? 0 : 4;
  filled(panel, radius, border ? gfx::kBlack : s.bg);
  filled(panel.inset(border), radius - border, s.bg);
  if (s.frame == SignStyle::Double) {
    const int gap = pad / 3;
    filled(panel.inset(gap), radius - gap, s.bg == gfx::kBlack ? gfx::kMid : gfx::kBlack);
    filled(panel.inset(gap + 3), radius - gap - 3, s.bg);
  }
  canvas_.signText(fonts_, s.font, size, word, panel.cx(), panel.cy(), vertical, s.fg);
}

void
App::drawRead() {
  if (readStep_ == ReadStep::End) {
    drawReadEnd();
    return;
  }
  drawHeader("Lesen · " + std::string(kStageNames[static_cast<int>(readStage_)]),
             std::to_string(readPos_ + 1) + " / " + std::to_string(readQueue_.size()));
  const auto& w = kana::words()[readQueue_[readPos_].word];
  if (readStep_ == ReadStep::Ready) {
    canvas_.roundRect(kSignArea, 24, gfx::kFaint, 3, gfx::kMid);
    canvas_.textCentered(fonts_, FontId::Bold, 72, "Bereit?", W / 2, kSignArea.cy() - 10,
                         gfx::kBlack);
    canvas_.textCentered(fonts_, FontId::Regular, 40,
                         "Das Wort erscheint nur für ein paar Sekunden.", W / 2,
                         kSignArea.cy() + 70, gfx::kDark);
    drawButton(Rect::xywh(60, 1100, 1284, 200), "Wort zeigen", true, [this] {
      showReadWord();
      readRefresh(true);
    });
    return;
  }
  const bool hidden = readStage_ == ReadStage::Flash && readStep_ == ReadStep::Reading;
  if (hidden) {
    canvas_.roundRect(kSignArea, 24, gfx::kFaint, 3, gfx::kMid);
    canvas_.textCentered(fonts_, FontId::Bold, 110, "?", W / 2, kSignArea.cy() + 40, gfx::kMid);
  } else {
    drawReadSign(kSignArea, w.text, readStyle_, readVertical_);
  }
  if (readStep_ == ReadStep::Look) {
    canvas_.textCentered(fonts_, FontId::Regular, 40, "Lies das Wort, gleich ist es weg …", W / 2,
                         900, gfx::kDark);
  } else if (readStep_ == ReadStep::Solution) {
    drawReadSolution();
  } else {
    drawReadQuestion();
  }
}

void
App::drawReadQuestion() {
  const auto& w = kana::words()[readQueue_[readPos_].word];
  const bool meaning = readStep_ == ReadStep::Meaning;
  const bool answered = readStep_ == ReadStep::ReadingWrong;
  if (meaning) {
    canvas_.textCentered(fonts_, FontId::Bold, 52, w.romaji, W / 2, 846, gfx::kBlack);
  }
  canvas_.textCentered(fonts_, FontId::Regular, 40,
                       meaning ? "Was bedeutet das?" : "Wie liest man das?", W / 2,
                       meaning ? 918 : 890, gfx::kDark);

  for (int i = 0; i < static_cast<int>(readOptions_.size()); i++) {
    const auto& o = readOptions_[i];
    const Rect r = readOptionRect(i);
    const bool right = answered && o.right;
    const bool chosen = answered && i == readChosen_;
    canvas_.roundRect(r, 24, right ? gfx::kBlack : chosen ? gfx::kFaint : gfx::kWhite, 4,
                      answered && !right ? gfx::kMid : gfx::kBlack);
    const uint8_t fg = right ? gfx::kWhite : answered ? gfx::kMid : gfx::kBlack;
    canvas_.textCentered(fonts_, FontId::Bold, 52, o.label, r.cx(), r.cy() + 18, fg);
    if (right) {
      drawCheckMark(r.x1 - 80, r.cy() - 4, 52, gfx::kWhite);
    }
    if (chosen) {
      canvas_.text(fonts_, FontId::Regular, 26, "deine Wahl",
                   r.x1 - 30 - fonts_.textWidth(FontId::Regular, 26, "deine Wahl"), r.cy() + 9,
                   gfx::kDark);
    }
    if (!answered) {
      buttons_.push_back({ r, [this, i] { answerRead(i); } });
    }
  }
  if (answered) {
    drawMixedBlock(40, message_, W / 2, 1530, 1240, 56, gfx::kBlack);
    drawButton(Rect::xywh(952, 1722, 400, 120), "Weiter ›", true, [this] {
      message_.clear();
      askMeaning();
      readRefresh(false);
    });
  } else {
    drawButton(Rect::xywh(452, 1500, 500, 110), "Weiß ich nicht", false,
               [this] { answerRead(-1); });
  }
}

void
App::drawReadSolution() {
  const auto& w = kana::words()[readQueue_[readPos_].word];

  // Syllable by syllable.
  const int n = static_cast<int>(w.units.size());
  const int cell = std::min(170, 1284 / n);
  const int kanaSize = cell >= 110 ? 96 : 64;
  const int x0 = W / 2 - n * cell / 2;
  for (int i = 0; i < n; i++) {
    const auto& [kana, romaji] = w.units[i];
    const int cx = x0 + i * cell + cell / 2;
    // Two signs in one syllable (シャ) share a cell.
    const bool two = kana::splitChars(kana).size() > 1;
    canvas_.textCentered(fonts_, FontId::Kana, two ? 64 : kanaSize, kana, cx, 890, gfx::kBlack);
    const std::string label = kana == "ー" ? "lang" : kana == "ッ" ? "Pause" : romaji;
    const bool sound = label == romaji;
    canvas_.textCentered(fonts_, sound ? FontId::Bold : FontId::Regular, sound ? 40 : 32, label,
                         cx, 950, sound ? gfx::kBlack : gfx::kDark);
    if (i > 0) {
      canvas_.fill({ cx - cell / 2 - 1, 820, cx - cell / 2 + 1, 956 }, gfx::kLight);
    }
  }
  canvas_.fill({ 60, 990, W - 60, 993 }, gfx::kLight);

  int size = 72;
  if (fonts_.textWidth(FontId::Bold, size, w.meaning) > 1240) {
    size = 52;
  }
  canvas_.textCentered(fonts_, FontId::Bold, size, w.meaning, W / 2, 1090, gfx::kBlack);
  canvas_.textCentered(fonts_, FontId::Regular, 40, w.romaji + ", " + w.origin, W / 2, 1164,
                       gfx::kDark);
  int y = 1262;
  if (!w.tip.empty()) {
    y = drawMixedBlock(40, w.tip, W / 2, y, 1180, 58, gfx::kBlack);
  }
  if (!readWrongMeaning_.empty()) {
    canvas_.textCentered(fonts_, FontId::Regular, 40, "Deine Antwort war: " + readWrongMeaning_,
                         W / 2, y + 40, gfx::kDark);
  }
  canvas_.textCentered(fonts_, FontId::Bold, 40, message_, W / 2, 1610, gfx::kBlack);
  drawButton(Rect::xywh(952, 1722, 400, 120), "Weiter ›", true, [this] { nextReadWord(); });
}

void
App::drawReadEnd() {
  drawHeader("Lesen · " + std::string(kStageNames[static_cast<int>(readStage_)]), "");
  const int n = readClean_ + static_cast<int>(readMissed_.size());
  drawCheckMark(W / 2, 250, 140, gfx::kBlack);
  canvas_.textCentered(fonts_, FontId::Bold, 72, "Runde beendet", W / 2, 430, gfx::kBlack);
  canvas_.textCentered(fonts_, FontId::Regular, 40,
                       std::to_string(readClean_) + " von " + std::to_string(n) +
                         " Wörtern auf Anhieb gelesen und verstanden",
                       W / 2, 510, gfx::kBlack);
  if (readMissed_.empty()) {
    canvas_.textCentered(fonts_, FontId::Bold, 52, "Alles richtig – sehr gut!", W / 2, 680,
                         gfx::kBlack);
  } else {
    canvas_.textCentered(fonts_, FontId::Bold, 40, "Diese Wörter kommen bald wieder:", W / 2, 630,
                         gfx::kBlack);
    for (size_t i = 0; i < readMissed_.size(); i++) {
      const auto& w = kana::words()[readMissed_[i]];
      const int y = 730 + int(i) * 84;
      canvas_.text(fonts_, FontId::Kana, 64, w.text, 60, y, gfx::kBlack);
      const std::string right = w.romaji + " – " + w.meaning;
      const int space = W - 120 - fonts_.textWidth(FontId::Kana, 64, w.text) - 40;
      const int size = fonts_.textWidth(FontId::Regular, 40, right) <= space ? 40 : 32;
      canvas_.text(fonts_, FontId::Regular, size, right,
                   W - 60 - fonts_.textWidth(FontId::Regular, size, right), y - 6, gfx::kDark);
      canvas_.fill({ 60, y + 22, W - 60, y + 24 }, gfx::kFaint);
    }
  }
  drawButton(Rect::xywh(60, 1700, 630, 130), "Nächste Runde", true, [this] { startReading(); });
  drawButton(Rect::xywh(714, 1700, 630, 130), "Stufe und Thema", false,
             [this] { openReadSetup(); });
}

// ------------------------------------------------------------ test harness --

std::string
App::readWord() const {
  return screen_ == Screen::Read && readStep_ != ReadStep::End && readPos_ < readQueue_.size()
           ? kana::words()[readQueue_[readPos_].word].text
           : std::string();
}

std::string
App::readStepName() const {
  static const char* const names[] = { "ready",   "look",     "reading", "reading-wrong",
                                       "meaning", "solution", "end" };
  return names[static_cast<int>(readStep_)];
}

std::vector<std::string>
App::readOptionLabels() const {
  std::vector<std::string> out;
  for (const auto& o : readOptions_) {
    out.push_back(o.label);
  }
  return out;
}

int
App::readCorrectOption() const {
  for (size_t i = 0; i < readOptions_.size(); i++) {
    if (readOptions_[i].right) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

} // namespace app
