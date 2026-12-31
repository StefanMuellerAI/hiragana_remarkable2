#pragma once

#include "checker.h"
#include "gfx.h"
#include "kana.h"
#include "progress.h"
#include "words.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace app {

enum class Refresh {
  Ink,  // fast black/white pen update
  Ui,   // greyscale partial update without flashing
  Full, // full flash, clears ghosting
};

// Everything the app needs from the device (or from the test harness).
struct Platform {
  virtual ~Platform() = default;
  virtual int64_t nowMs() = 0;
  virtual int today() = 0;
  virtual int batteryPercent() = 0; // -1 if unknown
  virtual void push(const gfx::Canvas& canvas, gfx::Rect r, Refresh mode) = 0;
  virtual void suspend() = 0; // returns after wake-up
  virtual void powerOff() = 0;
  virtual void reboot() = 0;
  virtual void startOriginalSoftware() = 0;
};

class App {
public:
  App(Platform& platform, const gfx::Fonts& fonts, kana::Progress& progress);

  void start();

  void penDown(float x, float y);
  void penMove(float x, float y);
  void penUp(float x, float y);
  void touchTap(int x, int y);
  // Finger moved by (dx, dy) between touch-down and lift-off.
  void touchSwipe(int dx, int dy);
  void powerButton();
  void tick();

  // Milliseconds until the next timer wants tick(), or -1.
  int64_t msUntilTimer() const;

  // Sends all pending screen changes to the platform.
  void flush();

  const gfx::Canvas& canvas() const { return canvas_; }
  std::string screenName() const;

  // For the test harness.
  const std::string& message() const { return message_; }
  int sheetCorrect() const;
  int sheetTop() const { return sheetTop_; }
  int sheetCurrentLine() const; // first line that isn't full yet
  bool quizKanaShown() const { return quizShowKana_; }
  int quizCorrectOption() const { return quizCorrect_; }
  std::vector<std::string> quizOptionLabels() const;
  std::string quizTargetLabel() const;
  int quizRight() const { return quizRight_; }
  int quizWrong() const { return quizWrong_; }
  bool quizFinished() const { return quizEnd_; }
  std::string readWord() const; // "" outside a round
  std::string readStepName() const;
  std::vector<std::string> readOptionLabels() const;
  int readCorrectOption() const;
  const kana::WordTrap& readOptionTrap(int i) const { return readOptions_[i].trap; }
  int readQueueLength() const { return static_cast<int>(readQueue_.size()); }
  // The character asked on the Lernen/Üben/Test screen, "" elsewhere.
  std::string practiceGlyph() const {
    return screen_ == Screen::Practice && pos_ < queue_.size()
             ? kana::all()[queue_[pos_]].glyph
             : std::string();
  }

private:
  enum class Screen {
    Home,
    Practice,
    Summary,
    Progress,
    System,
    Sheet,
    Quiz,
    ReadSetup,
    Read
  };
  enum class Mode { Learn, Practice, Test };

  struct Button {
    gfx::Rect r;
    std::function<void()> action;
  };

  struct Result {
    int kana;
    int mistakes;
    float quality;
  };

  // Navigation
  void show(Screen s);
  void redraw();
  void startSession(Mode mode, std::vector<int> queue);
  void startMode(Mode mode);
  void loadKana();
  void nextKana();
  void finishKana();
  void sleep();

  // Drawing
  void drawHome();
  void drawPractice();
  void drawPrompt();
  void drawBox();
  void drawFeedback(const std::string& msg, bool bold);
  void drawSummary();
  void drawProgress();
  void drawSystem();
  void drawHeader(const std::string& title, const std::string& right);
  void drawButton(gfx::Rect r, const std::string& label, bool primary,
                  std::function<void()> action, const std::string& sub = "");
  void drawKanaStrokes(const kana::Kana& k, gfx::Rect box, int upto,
                       int highlight, float width, uint8_t done, uint8_t cur);
  void drawRefStroke(const kana::Line& ref, float width, uint8_t v, bool arrow);
  void drawRefStrokeIn(const kana::Line& ref, gfx::Rect box, float width, uint8_t v,
                       bool arrow);
  void drawCheckMark(int cx, int cy, int size, uint8_t v);
  void invalidate(gfx::Rect r, Refresh mode);

  // Practice helpers
  bool inBox(float x, float y) const;
  kana::Pt toRef(float x, float y) const;
  std::pair<float, float> toScreen(kana::Pt p) const;
  void clearHint();
  void handleStroke();
  std::string promptLabel(const kana::Kana& k) const;
  std::vector<int> scriptKana() const;
  int dueCount() const;

  // Writing sheet ("Schreibblatt"): one line per kana, the model on the
  // left and empty cells to write it again and again. Only correctly
  // written kana stay; nothing is saved when the sheet is left.
  struct SheetCell {
    std::vector<std::vector<std::pair<float, float>>> ink; // screen coords
    std::unique_ptr<kana::Checker> checker;
    bool done = false;
  };
  struct SheetLine {
    int kana = 0;
    std::vector<SheetCell> cells; // [0] is the model
  };
  void openSheet();
  void drawSheet();
  gfx::Rect drawSheetLine(int line);
  gfx::Rect sheetCellRect(int line, int cell) const;
  gfx::Rect sheetBand(int line) const;
  gfx::Rect sheetGrid() const;
  bool sheetHit(float x, float y, int& line, int& cell) const;
  bool sheetVisible(int line) const;
  void sheetPage(int delta);
  void eraseSheetCell(int line, int cell);
  void handleSheetStroke();
  void sheetMessage(const std::string& msg, bool bold);
  bool sheetLineFull(int line) const;
  std::string kanaName(const kana::Kana& k) const;

  // Matching game ("Zuordnen"): a kana with three readings to choose from,
  // or a reading with three kana. Every kana of the script comes up once
  // per round; nothing is saved.
  void startQuiz(std::vector<int> queue);
  void makeQuizQuestion();
  void answerQuiz(int option);
  void nextQuizQuestion();
  void drawQuiz();
  void drawQuizEnd();
  void drawQuizOption(int i, gfx::Rect r);
  std::string quizLabel(const kana::Kana& k) const;

  // Reading mode ("Lesen", reading.cpp): whole katakana words in the kind of
  // lettering found on packages and signs. First the reading is asked, then
  // the meaning; words go into the same card box as the kana.
  enum class ReadStage { Calm, Signs, Flash };
  enum class ReadStep { Ready, Look, Reading, ReadingWrong, Meaning, Solution, End };
  struct ReadItem {
    int word;
    bool repeat; // asked again after a mistake, no longer recorded
  };
  struct ReadOption {
    std::string label;
    bool right;
    kana::WordTrap trap; // what was mixed up, for wrong readings
  };
  void openReadSetup();
  void drawReadSetup();
  void startReading();
  std::vector<int> pickReadWords();
  void loadReadWord();
  void showReadWord();
  void askReading();
  void askMeaning();
  void answerRead(int option); // -1: "Weiß ich nicht"
  void finishReadWord();
  void nextReadWord();
  void readRefresh(bool flash);
  void drawRead();
  void drawReadQuestion();
  void drawReadSolution();
  void drawReadEnd();
  void drawReadSign(gfx::Rect area, const std::string& word, int style, bool vertical);
  std::vector<int> themeWords(int theme) const;
  static std::string wordKey(const kana::Word& w) { return "w:" + w.text; }

  // German text with single Japanese words in it.
  int mixedWidth(int size, const std::string& text) const;
  void drawMixed(int size, const std::string& text, int x, int y, uint8_t v);
  int drawMixedBlock(int size, const std::string& text, int cx, int y, int maxWidth,
                     int lineHeight, uint8_t v); // returns the y after the last line

  Platform& platform_;
  const gfx::Fonts& fonts_;
  kana::Progress& progress_;
  gfx::Canvas canvas_;

  Screen screen_ = Screen::Home;
  std::vector<Button> buttons_;
  int pressedButton_ = -1;

  struct Pending {
    gfx::Rect r;
    Refresh mode;
  };
  std::vector<Pending> pending_;

  // Script chosen on the home screen; every mode uses all of its kana.
  kana::Script script_ = kana::Script::Hiragana;

  // Practice session
  Mode mode_ = Mode::Learn;
  std::vector<int> queue_;
  size_t pos_ = 0;
  std::unique_ptr<kana::Checker> checker_;
  std::vector<std::vector<std::pair<float, float>>> inked_; // screen coords
  std::vector<std::pair<float, float>> current_;
  bool penInBox_ = false;
  std::vector<std::pair<float, float>> wrongStroke_;
  int hintStroke_ = -1;
  bool hintUsed_ = false;
  bool kanaDone_ = false;
  std::vector<Result> results_;
  std::vector<int> requeued_;
  int64_t autoAdvanceAt_ = -1;
  int kanaSinceFlash_ = 0;

  int64_t lastInputMs_ = 0;
  std::string homeNotice_;
  Mode summaryMode_ = Mode::Learn;
  std::string message_; // last feedback line

  // Writing sheet
  std::vector<SheetLine> sheet_;
  int sheetTop_ = 0;             // first visible line
  bool sheetPen_ = false;        // a stroke is being written on the sheet
  int sheetPenLine_ = -1, sheetPenCell_ = -1;
  int activeLine_ = -1, activeCell_ = -1; // cell with an unfinished kana
  int sheetHintLine_ = -1, sheetHintStroke_ = -1;
  bool sheetMessageShown_ = false; // an error message is on screen
  int sheetPagesSinceFlash_ = 0;

  // Matching game
  std::vector<int> quizQueue_;
  size_t quizPos_ = 0;
  bool quizShowKana_ = true;     // true: kana shown, readings to choose
  std::vector<int> quizOptions_; // kana indices
  int quizCorrect_ = -1;         // index into quizOptions_
  int quizChosen_ = -1;          // -1 until answered
  int quizRight_ = 0, quizWrong_ = 0;
  std::vector<int> quizMistakes_;
  bool quizEnd_ = false;
  int64_t quizAdvanceAt_ = -1;
  int quizSinceFlash_ = 0;
  uint32_t quizSeed_ = 1;

  // Reading mode
  ReadStage readStage_ = ReadStage::Calm;
  int readTheme_ = -1; // -1: all
  std::vector<ReadItem> readQueue_;
  size_t readPos_ = 0;
  ReadStep readStep_ = ReadStep::Ready;
  std::vector<ReadOption> readOptions_;
  int readChosen_ = -1;
  bool readReadingOk_ = false, readMeaningOk_ = false;
  std::string readWrongMeaning_; // the answer given, for the solution
  int readStyle_ = 0;            // sign style of the current word
  bool readVertical_ = false;
  int64_t readHideAt_ = -1;
  std::vector<int> readMissed_;
  int readClean_ = 0;
  int readSinceFlash_ = 0;
  uint32_t readSeed_ = 1;
};

} // namespace app
