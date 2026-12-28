#include "Puzzle15Activity.h"

#if FREEINK_DEVICE_STICKY
#include <HalDisplay.h>
#include <I18n.h>
#include <esp_random.h>

#include <cstdio>

#include "components/HeaderBackTapTarget.h"
#include "fontIds.h"

namespace fui = freeink::ui;
namespace {
enum Action : fui::ActionId { TILE = 1, UNDO, NEW_PUZZLE, KEEP_BOARD, RESTART, EXIT_GAMES };
constexpr uint32_t SAVE_DELAY_MS = 1500;
uint32_t randomBelow(uint32_t limit) { return (static_cast<uint64_t>(esp_random()) * limit) >> 32; }
void label(const GfxRenderer& r, int x, int y, int width, const char* text, int font, bool black = true) {
  constexpr auto style = EpdFontFamily::BOLD;
  if (r.getTextWidth(font, text, style) > width) font = UI_10_FONT_ID;
  if (r.getTextWidth(font, text, style) > width) font = SMALL_FONT_ID;
  r.drawText(font, x - r.getTextWidth(font, text, style) / 2, y - r.getLineHeight(font) / 2, text, black, style);
}
void duration(char* out, size_t size, uint32_t seconds) {
  const unsigned long mins = seconds / 60;
  snprintf(out, size, "%02lu:%02lu", mins, static_cast<unsigned long>(seconds % 60));
}
}  // namespace

void Puzzle15Activity::onEnter() {
  Activity::onEnter();
  resetUi();
  popup.buttonStyles = fui::defaultButtonStyles();
  popup.buttonStyles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.buttonStyles.normal.borderWidth = 2;
  popup.styles = fui::defaultPopupStyles();
  popup.styles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.styles.normal.borderWidth = 4;
  popup.styles.normal.radius = 10;
  app.setScreen([](UiScreen& screen, void* owner) { static_cast<Puzzle15Activity*>(owner)->buildScreen(screen); },
                this);
  const bool resumed = store.load(game);
  if (!resumed) game.shuffle(randomBelow);
  savedMs = game.elapsedMs;
  changed(!resumed, millis());
}

void Puzzle15Activity::save() {
  checkpointPending = false;
  if (!dirty && savedMs == game.elapsedMs) return;
  dirty = !store.save(game);
  if (dirty) {
    LOG_ERR("P15", "Could not save puzzle");
  } else {
    savedMs = game.elapsedMs;
  }
}

void Puzzle15Activity::prepareForSleep() {
  idleRefresh.stop();
  clock.sample(game, millis(), activityManager.visit(), false);
  save();
}

void Puzzle15Activity::onExit() {
  prepareForSleep();
  Activity::onExit();
}

void Puzzle15Activity::changed(bool persist, uint32_t now) {
  clock.sample(game, now, activityManager.visit(), playing());
  shownSeconds = game.elapsedMs / 1000;
  if (persist) {
    dirty = checkpointPending = true;
    changedAt = now;
  }
  idleRefresh.cancel();
  app.clearTapFlash();
  closeRouting();
  requestUpdate();
}

void Puzzle15Activity::loop() {
  const uint32_t now = millis();
  clock.sample(game, now, activityManager.visit(), playing());
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (checkpointPending && now - changedAt >= SAVE_DELAY_MS) {
    save();
    if (saveFailed != dirty) {
      RenderLock lock(*this);
      saveFailed = dirty;
      idleRefresh.cancel();
      requestUpdate();
    }
  }
  if (!routingReady()) return;
  const auto touch = routeTouch(mappedInput);
  if (touch.snap.touchHeld || touch.routed) idleRefresh.contact();
  if (touch) {
    act(touch, now);
    return;
  }
#if TOOLKIT_IDLE_REFRESH_MS > 0
  if (!touch.snap.touchHeld && !touch.routed) {
    RenderLock lock(RenderLock::Mode::Try);
    if (lock.ownsLock() && idleRefresh.poll(millis())) requestUpdate();
  }
#endif
}

void Puzzle15Activity::act(const TouchRoute& touch, uint32_t now) {
  const auto action = touch.event.action;
  if (action == EXIT_GAMES && game.won() && !confirming) {
    finish();
    return;
  }
  RenderLock lock(*this);
  switch (action) {
    case TILE:
      if (!playing() || !game.move(touch.event.value)) return;
      break;
    case UNDO:
      if (!playing() || !game.undo()) return;
      break;
    case NEW_PUZZLE:
      if (confirming) return;
      confirming = true;
      changed(false, now);
      return;
    case KEEP_BOARD:
      if (!confirming) return;
      confirming = false;
      changed(false, now);
      return;
    case RESTART:
      if (!confirming) return;
      confirming = false;
      game.shuffle(randomBelow);
      break;
    default:
      return;
  }
  changed(true, now);
}

void Puzzle15Activity::buildScreen(UiScreen& screen) {
  const bool active = playing();
  HeaderBackTapTarget::set(8, 10, 142, 50);
  label(renderer, 78, 35, 136, tr(STR_GAME_BACK), UI_12_FONT_ID);
  label(renderer, 240, 35, 170, tr(STR_GAME_PUZZLE), NOTOSANS_14_FONT_ID);
  renderer.drawLine(24, 72, 455, 72, 2, true);
  char text[40], time[16];
  duration(time, sizeof(time), shownSeconds);
  snprintf(text, sizeof(text), "%s  %lu", tr(STR_GAME_MOVES), static_cast<unsigned long>(game.moves));
  label(renderer, 132, 117, 210, text, UI_12_FONT_ID);
  snprintf(text, sizeof(text), "%s  %s", tr(STR_GAME_TIME), time);
  label(renderer, 348, 117, 210, text, UI_12_FONT_ID);
  renderer.drawLine(240, 100, 240, 134, 2, true);
  renderer.drawRoundedRect(24, 164, 432, 432, 2, 12, true);
  for (int i = 0; i < 16; ++i) {
    const int x = 32 + 106 * (i % 4);
    const int y = 172 + 106 * (i / 4);
    const auto tile = game.board[i];
    if (!tile) continue;
    renderer.drawRoundedRect(x, y, 98, 98, 3, 8, true);
    snprintf(text, sizeof(text), "%u", static_cast<unsigned>(tile));
#ifndef OMIT_FONTS
    constexpr int font = NOTOSANS_18_FONT_ID;
#else
    constexpr int font = NOTOSANS_14_FONT_ID;
#endif
    label(renderer, x + 49, y + 49, 90, text, font);
    if (active && game.canMove(i))
      screen.frame().hit({fui::clampI16(x), fui::clampI16(y), 98, 98}, TILE, i, fui::InputTouch);
  }
  if (active || saveFailed)
    label(renderer, 240, 648, 442, saveFailed ? tr(STR_GAME_UNSAVED) : tr(STR_GAME_SLIDE), UI_10_FONT_ID);
  const bool undo = game.undoCell != puzzle15::NONE;
  renderer.drawRoundedRect(24, 708, 208, 68, undo ? 3 : 1, 8, true);
  label(renderer, 128, 742, 196, tr(STR_GAME_UNDO), UI_12_FONT_ID);
  renderer.fillRoundedRect(248, 708, 208, 68, 8, Color::Black);
  label(renderer, 352, 742, 196, tr(STR_GAME_SHORT_NEW), UI_12_FONT_ID, false);
  if (active) {
    if (undo) screen.frame().hit({24, 708, 208, 68}, UNDO, 0, fui::InputTouch);
    screen.frame().hit({248, 708, 208, 68}, NEW_PUZZLE, 0, fui::InputTouch);
  } else
    drawDialog(screen);
}

void Puzzle15Activity::drawDialog(UiScreen& screen) {
  fui::DialogOption options[2]{};
  char result[80], time[16];
  if (confirming) {
    popup.title = tr(STR_GAME_PUZZLE_NEW);
    options[0] = {tr(STR_CANCEL), KEEP_BOARD};
    options[1] = {tr(STR_GAME_SHORT_NEW), RESTART};
  } else {
    popup.title = tr(STR_GAME_PUZZLE_SOLVED);
    duration(time, sizeof(time), shownSeconds);
    snprintf(result, sizeof(result), "%s %lu     %s %s", tr(STR_GAME_MOVES), static_cast<unsigned long>(game.moves),
             tr(STR_GAME_TIME), time);
    popup.headline = result;
    options[0] = {tr(STR_GAMES), EXIT_GAMES};
    options[1] = {tr(STR_GAME_SHORT_NEW), NEW_PUZZLE};
  }
  popup.options = options;
  popup.optionCount = 2;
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

void Puzzle15Activity::render(RenderLock&&) {
  renderer.clearScreen();
  renderUi();
  if (!idleRefresh.present(activityManager.visit())) return;
  renderer.displayBuffer(idleRefresh.full() ? HalDisplay::FULL_REFRESH : HalDisplay::FAST_REFRESH);
  idleRefresh.rendered(millis());
}
#endif
