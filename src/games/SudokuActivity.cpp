#include "SudokuActivity.h"

#if FREEINK_DEVICE_STICKY
#include <HalDisplay.h>
#include <I18n.h>
#include <esp_random.h>

#include <cstdio>

#include "components/HeaderBackTapTarget.h"
#include "fontIds.h"

namespace fui = freeink::ui;
using sudoku::Difficulty;

namespace {
enum Action : fui::ActionId { CELL = 1, DIGIT, UNDO, NOTES, CHECK, NEW_PUZZLE, PAUSE, RESUME, START, EXIT_GAMES };
constexpr uint32_t SAVE_DELAY_MS = 1500;
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr auto REGULAR = EpdFontFamily::REGULAR;
#ifndef OMIT_FONTS
constexpr int DIGIT_FONT = NOTOSANS_18_FONT_ID;
#else
constexpr int DIGIT_FONT = NOTOSANS_14_FONT_ID;
#endif

constexpr int CELL_SIZE = 50;
constexpr int NOTE_SIZE = 16;
constexpr int BOARD_SIZE = 9 * CELL_SIZE;
constexpr int LEFT = (480 - BOARD_SIZE) / 2;
constexpr int BOARD_TOP = 113;
constexpr int KEYPAD_TOP = 577;
constexpr int KEY_WIDTH = 82;
constexpr int KEY_HEIGHT = 64;
constexpr int KEY_PITCH = 92;
constexpr int KEY_ROW_PITCH = 72;
constexpr int TOOLS_TOP = 725;
constexpr int TOOL_WIDTH = 108;
constexpr int TOOL_HEIGHT = 58;
constexpr int TOOL_PITCH = 114;
constexpr fui::Rect BOARD{LEFT, BOARD_TOP, BOARD_SIZE, BOARD_SIZE};
constexpr fui::Rect PAUSE_KEY{353, 12, 112, 48};
static_assert(BOARD_TOP + BOARD_SIZE < KEYPAD_TOP && KEYPAD_TOP + KEY_ROW_PITCH + KEY_HEIGHT < TOOLS_TOP);
static_assert(TOOLS_TOP + TOOL_HEIGHT < 800);
static_assert(4 * KEY_PITCH + KEY_WIDTH == BOARD_SIZE && 3 * TOOL_PITCH + TOOL_WIDTH == BOARD_SIZE);

uint32_t randomBelow(uint32_t limit) { return (static_cast<uint64_t>(esp_random()) * limit) >> 32; }

const char* difficultyName(Difficulty level) {
  switch (level) {
    case Difficulty::Easy:
      return tr(STR_GAME_EASY);
    case Difficulty::Medium:
      return tr(STR_GAME_MEDIUM);
    case Difficulty::Hard:
      return tr(STR_GAME_HARD);
  }
  return "";
}

void centered(const GfxRenderer& r, int cx, int cy, const char* text, int font, EpdFontFamily::Style style,
              bool black = true) {
  r.drawText(font, cx - r.getTextWidth(font, text, style) / 2, cy - r.getLineHeight(font) / 2, text, black, style);
}

void label(const GfxRenderer& r, int cx, int cy, int width, const char* text, int font, bool black = true) {
  if (r.getTextWidth(font, text, BOLD) > width) font = UI_10_FONT_ID;
  if (r.getTextWidth(font, text, BOLD) > width) font = SMALL_FONT_ID;
  centered(r, cx, cy, text, font, BOLD, black);
}

void key(const GfxRenderer& r, const fui::Rect& box, const char* text, int font, bool on = false, int border = 2) {
  if (on) {
    r.fillRoundedRect(box.x, box.y, box.width, box.height, 8, Color::Black);
  } else {
    r.drawRoundedRect(box.x, box.y, box.width, box.height, border, 8, true);
  }
  label(r, box.x + box.width / 2, box.y + box.height / 2, box.width - 8, text, font, !on);
}

void duration(char* out, size_t size, uint32_t seconds) {
  snprintf(out, size, "%02lu:%02lu", static_cast<unsigned long>(seconds / 60),
           static_cast<unsigned long>(seconds % 60));
}
}  // namespace

void SudokuActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  popup.buttonStyles = fui::defaultButtonStyles();
  popup.buttonStyles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.buttonStyles.normal.borderWidth = 2;
  popup.styles = fui::defaultPopupStyles();
  popup.styles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.styles.normal.borderWidth = 4;
  popup.styles.normal.radius = 10;
  app.setScreen([](UiScreen& screen, void* owner) { static_cast<SudokuActivity*>(owner)->buildScreen(screen); }, this);
  started = store.load(game);
  savedMs = game.elapsedMs;
  checked = game.full();
  if (!started) {
    show(Dialog::New);
  } else {
    show(game.won() ? Dialog::Won : Dialog::None);
  }
  changed(false, millis());
}

void SudokuActivity::save() {
  checkpointPending = false;
  if (!started || (!dirty && savedMs == game.elapsedMs)) return;
  dirty = !store.save(game);
  if (dirty) {
    LOG_ERR("SUDOKU", "Could not save puzzle");
  } else {
    savedMs = game.elapsedMs;
  }
}

// The activity manager already holds the render lock here and in onExit().
void SudokuActivity::prepareForSleep() {
  const uint32_t now = millis();
  applyTaps(now);
  idleRefresh.stop();
  clock.sample(game, now, activityManager.visit(), false);
  save();
}

void SudokuActivity::onExit() {
  prepareForSleep();
  Activity::onExit();
}

void SudokuActivity::show(Dialog next) {
  dialog = next;
  closeRouting();
}

void SudokuActivity::changed(bool persist, uint32_t now) {
  clock.sample(game, now, activityManager.visit(), dialog == Dialog::None);
  shownSeconds = game.elapsedMs / 1000;
  if (persist) {
    dirty = checkpointPending = true;
    changedAt = now;
  }
  idleRefresh.cancel();
  app.clearTapFlash();
  requestUpdate();
}

void SudokuActivity::loop() {
  const uint32_t now = millis();
  clock.sample(game, now, activityManager.visit(), dialog == Dialog::None);
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  bool contact = false;
  if (routingReady()) {
    const auto touch = routeTouch(mappedInput);
    contact = touch.snap.touchHeld || touch.routed;
    if (contact) idleRefresh.contact();
    if (touch && touch.event.action == EXIT_GAMES) {
      finish();
      return;
    }
    if (touch) queueTap(touch);
  }
  // The render task keeps this lock for a whole panel update. Never wait for it, or later taps are missed.
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  if (tapCount) {
    applyTaps(now);
    return;
  }
  if (checkpointPending && now - changedAt >= SAVE_DELAY_MS) {
    save();
    if (saveFailed != dirty) {
      saveFailed = dirty;
      idleRefresh.cancel();
      requestUpdate();
      return;
    }
  }
#if TOOLKIT_IDLE_REFRESH_MS > 0
  if (!contact && idleRefresh.poll(millis())) requestUpdate();
#endif
}

void SudokuActivity::queueTap(const TouchRoute& touch) {
  if (tapCount == taps.size()) return;
  int value = touch.event.value;
  if (touch.event.action == CELL)
    value = (touch.snap.touchY - BOARD_TOP) / CELL_SIZE * 9 + (touch.snap.touchX - LEFT) / CELL_SIZE;
  taps[tapCount++] = {touch.event.action, static_cast<uint8_t>(value)};
}

void SudokuActivity::applyTaps(uint32_t now) {
  for (int i = 0; i < tapCount; ++i) act(taps[i], now);
  tapCount = 0;
}

// A queued tap may belong to a screen that an earlier tap already replaced.
void SudokuActivity::act(Tap tap, uint32_t now) {
  switch (dialog) {
    case Dialog::None:
      play(tap, now);
      return;
    case Dialog::New:
      if (tap.action == RESUME) {
        show(game.won() ? Dialog::Won : Dialog::None);
        changed(false, now);
      } else if (tap.action == START) {
        game.start(static_cast<Difficulty>(tap.value), randomBelow);
        started = true;
        selected = sudoku::NONE;
        notesMode = checked = false;
        show(Dialog::None);
        changed(true, now);
      }
      return;
    case Dialog::Paused:
      if (tap.action != RESUME) return;
      show(Dialog::None);
      changed(false, now);
      return;
    case Dialog::Won:
      if (tap.action != NEW_PUZZLE) return;
      show(Dialog::New);
      changed(false, now);
      return;
  }
}

void SudokuActivity::play(Tap tap, uint32_t now) {
  switch (tap.action) {
    case CELL:
      if (tap.value == selected) return;
      selected = tap.value;
      changed(false, now);
      return;
    case NOTES:
      notesMode = !notesMode;
      changed(false, now);
      return;
    case CHECK:
      if (checked) return;
      checked = true;
      changed(false, now);
      return;
    case NEW_PUZZLE:
    case PAUSE:
      show(tap.action == PAUSE ? Dialog::Paused : Dialog::New);
      changed(false, now);
      return;
    case DIGIT:
      if (!(notesMode && tap.value ? game.toggleNote(selected, tap.value) : game.enter(selected, tap.value))) return;
      break;
    case UNDO: {
      const uint8_t cell = game.undo();
      if (cell == sudoku::NONE) return;
      selected = cell;
      break;
    }
    default:
      return;
  }
  checked = game.full();
  if (game.won()) show(Dialog::Won);
  changed(true, now);
}

void SudokuActivity::buildScreen(UiScreen& screen) {
  HeaderBackTapTarget::set(8, 10, 142, 50);
  label(renderer, 78, 35, 136, tr(STR_GAME_BACK), UI_12_FONT_ID);
  label(renderer, 240, 35, 170, tr(STR_GAME_SUDOKU), NOTOSANS_14_FONT_ID);
  key(renderer, PAUSE_KEY, tr(STR_GAME_PAUSE), UI_10_FONT_ID);
  renderer.drawLine(LEFT, 72, LEFT + BOARD_SIZE, 72, 2, true);

  char text[48], time[16];
  if (started) {
    duration(time, sizeof(time), shownSeconds);
    snprintf(text, sizeof(text), "%s  %s", difficultyName(game.difficulty), time);
    renderer.drawText(UI_10_FONT_ID, LEFT, 92 - renderer.getLineHeight(UI_10_FONT_ID) / 2, text, true, BOLD);
  }
  const char* status = dialog == Dialog::None && selected == sudoku::NONE ? tr(STR_GAME_PICK_CELL) : "";
  if (saveFailed) {
    status = tr(STR_GAME_UNSAVED);
  } else if (checked) {
    const int conflicts = game.conflictingEntries();
    snprintf(text, sizeof(text), "%s  %d", tr(STR_GAME_CONFLICTS), conflicts);
    status = conflicts ? text : tr(STR_GAME_NO_CONFLICTS);
  }
  renderer.drawText(UI_10_FONT_ID, LEFT + BOARD_SIZE - renderer.getTextWidth(UI_10_FONT_ID, status, BOLD),
                    92 - renderer.getLineHeight(UI_10_FONT_ID) / 2, status, true, BOLD);
  drawBoard();
  drawControls(screen);
  if (dialog != Dialog::None) drawDialog(screen);
}

void SudokuActivity::drawDigit(int cell, EpdFontFamily::Style style) {
  const char text[] = {static_cast<char>('0' + sudoku::digitOf(game.cells[cell])), 0};
  centered(renderer, LEFT + CELL_SIZE * (cell % 9) + CELL_SIZE / 2, BOARD_TOP + CELL_SIZE * (cell / 9) + CELL_SIZE / 2,
           text, DIGIT_FONT, style);
}

void SudokuActivity::drawBoard() {
  const bool hidden = dialog == Dialog::Paused;
  for (int i = 0; i < sudoku::CELLS && !hidden; ++i) {
    const int x = LEFT + CELL_SIZE * (i % 9);
    const int y = BOARD_TOP + CELL_SIZE * (i / 9);
    const auto cell = game.cells[i];
    if (selected != sudoku::NONE && i != selected && (i / 9 == selected / 9 || i % 9 == selected % 9)) {
      renderer.fillRectDither(x, y, CELL_SIZE, CELL_SIZE, Color::LightGray);
      // Small notes are hard to read on the pattern, so only the edge of their cell is shaded.
      if (cell && !sudoku::digitOf(cell)) renderer.fillRect(x + 4, y + 4, CELL_SIZE - 7, CELL_SIZE - 7, false);
    }
    if (sudoku::isGiven(cell)) continue;
    if (sudoku::digitOf(cell)) {
      drawDigit(i, REGULAR);
      if (checked && game.conflicts(i)) renderer.drawLine(x + 8, y + 40, x + 40, y + 8, 3, true);
      continue;
    }
    for (int note = 1; note <= 9; ++note) {
      if (!sudoku::hasNote(cell, note)) continue;
      const char text[] = {static_cast<char>('0' + note), 0};
      centered(renderer, x + 9 + NOTE_SIZE * ((note - 1) % 3), y + 9 + NOTE_SIZE * ((note - 1) / 3), text,
               SMALL_FONT_ID, REGULAR);
    }
  }
  // Givens come last. Every switch between the two compressed digit fonts unpacks a font group again.
  for (int i = 0; i < sudoku::CELLS && !hidden; ++i) {
    if (sudoku::isGiven(game.cells[i])) drawDigit(i, BOLD);
  }
  for (int i = 0; i <= 9; ++i) {
    const int width = i % 3 ? 1 : 3;
    const int at = CELL_SIZE * i - width / 2;
    renderer.fillRect(LEFT + at, BOARD_TOP - 1, width, BOARD_SIZE + 3);
    renderer.fillRect(LEFT - 1, BOARD_TOP + at, BOARD_SIZE + 3, width);
  }
  if (selected != sudoku::NONE && !hidden)
    renderer.drawRect(LEFT + CELL_SIZE * (selected % 9), BOARD_TOP + CELL_SIZE * (selected / 9), CELL_SIZE + 1,
                      CELL_SIZE + 1, 4, true);
}

void SudokuActivity::drawControls(UiScreen& screen) {
  // Targets stay fixed while playing, so a tap made during a repaint still finds its control.
  const bool playing = dialog == Dialog::None;
  if (playing) {
    screen.frame().hit(BOARD, CELL, 0, fui::InputTouch);
    screen.frame().hit(PAUSE_KEY, PAUSE, 0, fui::InputTouch);
  }
  for (int i = 0; i < 10; ++i) {
    const int digit = (i + 1) % 10;
    const fui::Rect box{fui::clampI16(LEFT + KEY_PITCH * (i % 5)), fui::clampI16(KEYPAD_TOP + KEY_ROW_PITCH * (i / 5)),
                        KEY_WIDTH, KEY_HEIGHT};
    const char text[] = {static_cast<char>('0' + digit), 0};
    key(renderer, box, digit ? text : tr(STR_GAME_ERASE),
        !digit      ? UI_10_FONT_ID
        : notesMode ? UI_12_FONT_ID
                    : DIGIT_FONT);
    if (playing) screen.frame().hit(box, DIGIT, digit, fui::InputTouch);
  }
  const struct {
    const char* text;
    Action action;
  } tools[] = {{tr(STR_GAME_UNDO), UNDO},
               {tr(STR_GAME_NOTES), NOTES},
               {tr(STR_GAME_CHECK), CHECK},
               {tr(STR_GAME_SHORT_NEW), NEW_PUZZLE}};
  fui::Rect box{LEFT, TOOLS_TOP, TOOL_WIDTH, TOOL_HEIGHT};
  for (const auto& tool : tools) {
    key(renderer, box, tool.text, UI_12_FONT_ID, tool.action == NOTES && notesMode,
        tool.action == UNDO && !game.undoCount ? 1 : 2);
    if (playing) screen.frame().hit(box, tool.action, 0, fui::InputTouch);
    box.x += TOOL_PITCH;
  }
}

void SudokuActivity::drawDialog(UiScreen& screen) {
  fui::DialogOption options[4]{};
  char result[64], time[16];
  popup.headline = result;
  popup.optionCount = 2;
  duration(time, sizeof(time), shownSeconds);
  snprintf(result, sizeof(result), "%s     %s %s", difficultyName(game.difficulty), tr(STR_GAME_TIME), time);
  switch (dialog) {
    case Dialog::None:
      return;
    case Dialog::New:
      popup.title = tr(STR_GAME_PUZZLE_NEW);
      popup.headline = tr(STR_GAME_DIFFICULTY);
      for (int i = 0; i < 3; ++i) options[i] = {difficultyName(static_cast<Difficulty>(i)), START, fui::clampI16(i)};
      options[3] = {tr(STR_CANCEL), RESUME};
      popup.optionCount = started ? 4 : 3;
      break;
    case Dialog::Paused:
      popup.title = tr(STR_GAME_PAUSED);
      options[0] = {tr(STR_GAME_RESUME), RESUME};
      popup.optionCount = 1;
      break;
    case Dialog::Won:
      popup.title = tr(STR_GAME_PUZZLE_SOLVED);
      options[0] = {tr(STR_GAMES), EXIT_GAMES};
      options[1] = {tr(STR_GAME_SHORT_NEW), NEW_PUZZLE};
      break;
  }
  popup.options = options;
  popup.inputMask = fui::InputTouch;
  popup.verticalOptions = true;
  popup.titleText = screen.theme().titleText;
  popup.headlineText = popup.buttonText = screen.theme().bodyText;
  popup.titleText.align = popup.headlineText.align = fui::TextAlign::Center;
  popup.headlineText.maxLines = 2;
  popup.buttonHeight = 64;
  popup.padding = {24, 24, 24, 24};
  popup.gap = 16;
  const int16_t height = fui::optionDialogHeight(screen.target(), popup, 410);
  fui::optionDialog(screen.frame(), fui::centeredRect({0, 0, 480, 800}, {410, height}), popup);
  popup.options = nullptr;
  popup.headline = nullptr;
}

void SudokuActivity::render(RenderLock&&) {
  renderer.clearScreen();
  renderUi();
  if (!idleRefresh.present(activityManager.visit())) return;
  renderer.displayBuffer(idleRefresh.full() ? HalDisplay::FULL_REFRESH : HalDisplay::FAST_REFRESH);
  idleRefresh.rendered(millis());
}
#endif
