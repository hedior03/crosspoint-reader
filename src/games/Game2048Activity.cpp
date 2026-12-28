#include "Game2048Activity.h"

#if FREEINK_DEVICE_STICKY
#include <HalDisplay.h>
#include <I18n.h>
#include <esp_random.h>

#include <algorithm>
#include <cstdio>

#include "GameDemo.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;
using game2048::Dialog;
using game2048::Direction;

namespace {
constexpr fui::ActionId UNDO = 1;
constexpr fui::ActionId NEW_GAME = 2;
constexpr fui::ActionId KEEP = 3;
constexpr fui::ActionId RESTART = 4;
constexpr uint32_t SAVE_DELAY_MS = 1500;

uint32_t randomBelow(uint32_t limit) { return (static_cast<uint64_t>(esp_random()) * limit) >> 32; }

fui::Rect box(int x, int y, int width, int height) {
  return {fui::clampI16(x), fui::clampI16(y), fui::clampI16(width), fui::clampI16(height)};
}

fui::Rect boardBounds(const Rect& area) {
  const int size = std::min(area.width - 48, area.height - 300) / 4 * 4;
  return box(area.x + (area.width - size) / 2, area.y + (area.height - size) / 2, size, size);
}

void centered(const GfxRenderer& renderer, int cx, int cy, int width, const char* label, int font, bool black = true) {
  constexpr auto style = EpdFontFamily::BOLD;
  int measured = renderer.getTextWidth(font, label, style);
  if (measured > width) {
    font = UI_10_FONT_ID;
    measured = renderer.getTextWidth(font, label, style);
  }
  if (measured > width) {
    font = SMALL_FONT_ID;
    measured = renderer.getTextWidth(font, label, style);
  }
  const int x = cx - measured / 2;
  renderer.drawText(font, x, cy - renderer.getLineHeight(font) / 2, label, black, style);
}
}  // namespace

void Game2048Activity::onEnter() {
  Activity::onEnter();
  resetUi();
  button.styles = fui::defaultButtonStyles();
  button.styles.normal.border = fui::Paint::solid(fui::Color::Black);
  button.styles.normal.borderWidth = 2;
  button.styles.disabled.border = fui::Paint::dither(fui::Color::LightGray);
  button.styles.disabled.borderWidth = 2;
  fui::setStyleRadius(button.styles, 8);
  popup.buttonStyles = button.styles;
  popup.styles = fui::defaultPopupStyles();
  popup.styles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.styles.normal.borderWidth = 4;
  popup.styles.normal.radius = 10;
  app.setScreen([](UiScreen& screen, void* owner) { static_cast<Game2048Activity*>(owner)->buildScreen(screen); },
                this);
  if (!store.load(game)) {
    game.start(randomBelow);
    changed(true);
    return;
  }
  requestUpdate();
}

void Game2048Activity::save() {
  if (!dirty) return;
  checkpointPending = false;
  dirty = !store.save(game);
  if (dirty) LOG_ERR("2048", "Could not save game");
}

void Game2048Activity::prepareForSleep() {
  idleRefresh.stop();
  save();
}

void Game2048Activity::onExit() {
  idleRefresh.stop();
  save();
  Activity::onExit();
}

void Game2048Activity::changed(bool persist) {
  idleRefresh.cancel();
  if (persist) {
    checkpointPending = dirty = true;
    changedAt = millis();
  }
  app.clearTapFlash();
  closeRouting();
  requestUpdate();
}

bool Game2048Activity::move(Direction direction) {
  RenderLock lock(*this);
  if (!game.move(direction, randomBelow)) return false;
  changed(true);
  return true;
}

bool Game2048Activity::act(fui::ActionId action) {
  RenderLock lock(*this);
  const auto dialog = game.dialog();
  switch (action) {
    case UNDO:
      if (dialog == Dialog::Won || !game.undo()) return false;
      break;
    case NEW_GAME:
      if (!game.requestRestart()) return false;
      break;
    case KEEP:
      if (!game.keepPlaying()) return false;
      break;
    case RESTART:
      if (!game.confirmRestart(randomBelow)) return false;
      break;
    default:
      return false;
  }
  changed(action != NEW_GAME && !(action == KEEP && dialog == Dialog::Restart));
  return true;
}

#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
bool Game2048Activity::handleDemo() {
  using gameDemo::Command;
  bool applied = false;
  switch (gameDemo::command()) {
    case Command::None:
    case Command::Open:
      return false;
    case Command::Back:
      finish();
      gameDemo::reply("OK GAMES");
      return true;
    case Command::State:
      gameDemo::report(game);
      return true;
    case Command::Start:
      act(NEW_GAME);
      gameDemo::reply("CONFIRM START");
      return true;
    case Command::Confirm:
      applied = game.confirming && act(RESTART);
      break;
    case Command::Left:
      applied = move(Direction::Left);
      break;
    case Command::Right:
      applied = move(Direction::Right);
      break;
    case Command::Up:
      applied = move(Direction::Up);
      break;
    case Command::Down:
      applied = move(Direction::Down);
      break;
    case Command::Undo:
      applied = act(UNDO);
      break;
  }
  gameDemo::reply(applied ? "OK" : "NOOP");
  return true;
}
#endif

void Game2048Activity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }

  if (checkpointPending && millis() - changedAt >= SAVE_DELAY_MS) {
    save();
    if (saveFailed != dirty) {
      RenderLock lock(*this);
      saveFailed = dirty;
      idleRefresh.cancel();
      requestUpdate();
    }
  }
  if (!routingReady()) return;
#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
  if (handleDemo()) return;
#endif

  // Route the release even on swipe-end to clear any latched button.
  const auto touch = routeTouch(mappedInput);
  if (touch.snap.touchHeld || touch.routed) idleRefresh.contact();
  if (touch) {
    act(touch.event.action);
    return;
  }
  int x = 0, y = 0;
  const auto swipe = mappedInput.wasSwipe(&x, &y);
  using Swipe = MappedInputManager::SwipeDir;
  if (swipe == Swipe::None) {
#if TOOLKIT_IDLE_REFRESH_MS > 0
    if (!touch.snap.touchHeld && !touch.routed) {
      RenderLock lock(RenderLock::Mode::Try);
      if (lock.ownsLock() && idleRefresh.poll(millis())) requestUpdate();
    }
#endif
    return;
  }
  idleRefresh.contact();
  if (game.dialog() != Dialog::None || !boardBounds(UITheme::getContentArea(renderer)).contains(x, y)) return;
  switch (swipe) {
    case Swipe::Left:
      move(Direction::Left);
      break;
    case Swipe::Right:
      move(Direction::Right);
      break;
    case Swipe::Up:
      move(Direction::Up);
      break;
    case Swipe::Down:
      move(Direction::Down);
      break;
    case Swipe::None:
      break;
  }
}

void Game2048Activity::drawBoard(int x, int y, int size) {
  const int step = size / 4;
  const int gap = step >= 80 ? 4 : 2;
  renderer.fillRoundedRect(x, y, size, size, 10, Color::Black);
  for (int i = 0; i < 16; ++i) {
    const int left = x + (i % 4) * step;
    const int top = y + (i / 4) * step;
    const int side = step - 2 * gap;
    const uint8_t tile = game.current.tiles[i];
    renderer.fillRoundedRect(left + gap, top + gap, side, side, 6, Color::White);
    if (!tile) continue;
    const bool dark = tile >= 3;
    if (dark) {
      renderer.fillRoundedRect(left + gap + 2, top + gap + 2, side - 4, side - 4, 5, Color::Black);
    } else {
      renderer.drawRoundedRect(left + gap + 3, top + gap + 3, side - 6, side - 6, tile, 5, true);
    }
    char label[12];
    snprintf(label, sizeof(label), "%lu", static_cast<unsigned long>(game2048::value(tile)));
#ifndef OMIT_FONTS
    const int font = step >= 80 ? NOTOSANS_18_FONT_ID : UI_12_FONT_ID;
#else
    const int font = NOTOSANS_14_FONT_ID;
#endif
    centered(renderer, left + step / 2, top + step / 2, side - 12, label, font, !dark);
  }
}

void Game2048Activity::buildScreen(UiScreen& screen) {
  const auto area = UITheme::getContentArea(renderer);
  const auto board = boardBounds(area);
  const int mid = area.x + area.width / 2;
  const int bottom = area.y + area.height;
  const int margin = 24;
  const int headerY = area.y + 40;
  const int backWidth = area.width / 3;
  HeaderBackTapTarget::set(area.x + 8, headerY - 28, backWidth, 56);
  centered(renderer, area.x + 8 + backWidth / 2, headerY, backWidth, tr(STR_GAME_BACK), UI_12_FONT_ID);
  centered(renderer, mid, headerY, area.width / 3 - 16, tr(STR_GAME_2048), NOTOSANS_14_FONT_ID);
  renderer.drawLine(area.x + margin, headerY + 34, area.x + area.width - margin, headerY + 34, 2, true);

  const int scoreY = (headerY + 34 + board.y) / 2;
  const int half = area.width / 2 - margin;
  char text[48];
  snprintf(text, sizeof(text), "%s  %lu", tr(STR_GAME_SCORE), static_cast<unsigned long>(game.current.score));
  centered(renderer, mid - half / 2, scoreY, half - 8, text, UI_12_FONT_ID);
  snprintf(text, sizeof(text), "%s  %lu", tr(STR_GAME_BEST), static_cast<unsigned long>(game.best));
  centered(renderer, mid + half / 2, scoreY, half - 8, text, UI_12_FONT_ID);
  renderer.drawLine(mid, scoreY - 18, mid, scoreY + 18, 2, true);
  drawBoard(board.x, board.y, board.width);
  const int controlsY = bottom - 92;
  centered(renderer, mid, (board.bottom() + controlsY) / 2, area.width - 48,
           saveFailed ? tr(STR_GAME_UNSAVED) : tr(STR_GAME_SWIPE), UI_10_FONT_ID);

  const bool playing = game.dialog() == Dialog::None;
  button.text = screen.theme().bodyText;
  button.text.bold = true;
  button.inputMask = fui::InputTouch;
  button.state = fui::StateNormal;
  button.action = UNDO;
  button.label = tr(STR_GAME_UNDO);
  button.enabled = playing && game.canUndo;
  screen.button(button, box(mid - half, controlsY, half - 8, 68));
  button.state = playing ? fui::StateSelected : fui::StateNormal;
  button.action = NEW_GAME;
  button.label = tr(STR_GAME_NEW);
  button.enabled = playing;
  screen.button(button, box(mid + 8, controlsY, half - 8, 68));
  if (!playing) drawDialog(screen, box(area.x, area.y, area.width, area.height));
}

void Game2048Activity::drawDialog(UiScreen& screen, fui::Rect area) {
  fui::DialogOption options[2]{};
  char finalScore[48];
  popup.headline = nullptr;
  switch (game.dialog()) {
    case Dialog::Restart:
      popup.title = tr(STR_GAME_RESTART);
      options[0] = {tr(STR_CANCEL), KEEP};
      options[1] = {tr(STR_GAME_NEW), RESTART};
      break;
    case Dialog::Won:
      popup.title = tr(STR_GAME_WON);
      options[0] = {tr(STR_GAME_CONTINUE), KEEP};
      options[1] = {tr(STR_GAME_NEW), NEW_GAME};
      break;
    case Dialog::Over:
      popup.title = tr(STR_GAME_OVER);
      snprintf(finalScore, sizeof(finalScore), "%s  %lu", tr(STR_GAME_FINAL),
               static_cast<unsigned long>(game.current.score));
      popup.headline = finalScore;
      options[0] = {tr(STR_GAME_UNDO), UNDO};
      options[0].enabled = game.canUndo;
      options[1] = {tr(STR_GAME_RETRY), RESTART};
      break;
    case Dialog::None:
      return;
  }
  popup.options = options;
  popup.optionCount = 2;
  popup.inputMask = fui::InputTouch;
  popup.verticalOptions = true;
  popup.titleText = screen.theme().titleText;
  popup.headlineText = popup.buttonText = screen.theme().bodyText;
  popup.titleText.align = popup.headlineText.align = fui::TextAlign::Center;
  popup.buttonHeight = 64;
  popup.padding = {24, 24, 24, 24};
  popup.gap = 16;
  const int16_t width = std::min<int>(400, area.width - 48);
  const int16_t height = fui::optionDialogHeight(screen.target(), popup, width);
  fui::optionDialog(screen.frame(), fui::centeredRect(area, {width, height}), popup);
  popup.options = nullptr;
  popup.headline = nullptr;
}

void Game2048Activity::render(RenderLock&&) {
  renderer.clearScreen();
  renderUi();
  if (!idleRefresh.present(activityManager.visit())) return;
  renderer.displayBuffer(idleRefresh.full() ? HalDisplay::FULL_REFRESH : HalDisplay::FAST_REFRESH);
  idleRefresh.rendered(millis());
}
#endif
