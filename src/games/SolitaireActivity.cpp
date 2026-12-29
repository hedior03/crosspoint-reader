#include "SolitaireActivity.h"

#if FREEINK_DEVICE_STICKY
#include <HalDisplay.h>
#include <I18n.h>
#include <esp_random.h>

#include <cstdio>

#include "SolitaireLayout.h"
#include "components/HeaderBackTapTarget.h"
#include "fontIds.h"

namespace fui = freeink::ui;
namespace layout = solitaire::layout;
using solitaire::Pile;
using solitaire::Result;

namespace {
enum Action : fui::ActionId { UNDO = 1, NEW_GAME, CANCEL_DEAL, DEAL, FOUNDATION, WASTE, STOCK, TABLEAU };
constexpr uint32_t SAVE_DELAY_MS = 1500;
constexpr uint32_t FINISH_STEP_MS = 400;
constexpr auto BOLD = EpdFontFamily::BOLD;

uint32_t randomBelow(uint32_t limit) { return (static_cast<uint64_t>(esp_random()) * limit) >> 32; }

fui::Rect box(int x, int y, int width, int height) {
  return {fui::clampI16(x), fui::clampI16(y), fui::clampI16(width), fui::clampI16(height)};
}

fui::Rect pileZone(int column, int top, int bottom) {
  const int left = layout::left(column);
  return box(left, top, layout::left(column + 1) - left, bottom - top);
}

void label(const GfxRenderer& r, int cx, int cy, int width, const char* text, int font, bool black = true) {
  if (r.getTextWidth(font, text, BOLD) > width) font = SMALL_FONT_ID;
  const int x = cx - r.getTextWidth(font, text, BOLD) / 2;
  r.drawText(font, x, cy - r.getLineHeight(font) / 2, text, black, BOLD);
}

// Eleven rows, MSB at the left. Outlines identify red suits on a monochrome panel.
constexpr uint16_t SUITS[4][11] = {{0x18c, 0x252, 0x421, 0x401, 0x401, 0x202, 0x104, 0x088, 0x050, 0x020, 0},
                                   {0x020, 0x050, 0x088, 0x104, 0x202, 0x401, 0x202, 0x104, 0x088, 0x050, 0x020},
                                   {0x020, 0x070, 0x0f8, 0x1fc, 0x3fe, 0x7ff, 0x7ff, 0x7ff, 0x3ae, 0x020, 0x0f8},
                                   {0x070, 0x0f8, 0x0f8, 0x070, 0x3ae, 0x7ff, 0x7ff, 0x7ff, 0x3ae, 0x020, 0x0f8}};

void drawSuit(const GfxRenderer& r, int x, int y, int suit, int scale) {
  for (int row = 0; row < 11; ++row) {
    for (int col = 0; col < 11; ++col) {
      if (SUITS[suit][row] & (0x400 >> col)) r.fillRect(x + col * scale, y + row * scale, scale, scale, true);
    }
  }
}

void frame(const GfxRenderer& r, int x, int y, bool selected = false) {
  r.fillRoundedRect(x, y, layout::WIDTH, layout::HEIGHT, 4, Color::White);
  r.drawRoundedRect(x, y, layout::WIDTH, layout::HEIGHT, selected ? 3 : 1, 4, true);
}

void drawCard(const GfxRenderer& r, int x, int y, solitaire::Card card, bool selected, bool top) {
  static constexpr const char* ranks[] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
  const auto* rank = ranks[solitaire::rank(card) - 1];
  frame(r, x, y, selected);
  r.drawText(UI_10_FONT_ID, x + 5, y + 2, rank, true, BOLD);
  drawSuit(r, x + 10 + r.getTextWidth(UI_10_FONT_ID, rank, BOLD), y + 9, solitaire::suit(card), 1);
  if (top) drawSuit(r, x + 18, y + 36, solitaire::suit(card), 2);
}

void markTarget(const GfxRenderer& r, int x, int y) { r.fillRect(x + 15, y + layout::HEIGHT - 10, 28, 4, true); }

void drawStock(const GfxRenderer& r, int remaining, bool canRecycle) {
  const int x = layout::x(6);
  const int y = layout::TOP;
  frame(r, x, y);
  if (!remaining) {
    if (canRecycle) label(r, x + 29, y + 41, 54, tr(STR_GAME_REDEAL), SMALL_FONT_ID);
    return;
  }
  for (int line = 6; line < 80; line += 6) r.drawLine(x + 5, y + line, x + 52, y + line, 1, true);
  r.fillRoundedRect(x + 11, y + 26, 36, 30, 3, Color::White);
  r.drawRoundedRect(x + 11, y + 26, 36, 30, 2, 3, true);
  char count[4];
  snprintf(count, sizeof(count), "%d", remaining);
  label(r, x + 29, y + 41, 32, count, UI_10_FONT_ID);
}

void drawEmpty(const GfxRenderer& r, int x, int y) {
  for (int i = 7; i < 53; i += 10) {
    r.drawLine(x + i, y, x + i + 4, y, 1, true);
    r.drawLine(x + i, y + 81, x + i + 4, y + 81, 1, true);
  }
  for (int i = 8; i < 75; i += 10) {
    r.drawLine(x, y + i, x, y + i + 5, 1, true);
    r.drawLine(x + 57, y + i, x + 57, y + i + 5, 1, true);
  }
  for (int dx : {-1, 1})
    for (int dy : {-1, 1}) {
      const int cx = x + (dx < 0 ? 0 : 57), cy = y + (dy < 0 ? 0 : 81);
      r.drawLine(cx - 3 * dx, cy, cx, cy - 3 * dy, 1, true);
    }
}

void drawBacks(const GfxRenderer& r, int x, int hidden, int pitch) {
  for (int i = 0; i < hidden; ++i) {
    const int y = layout::BOARD + i * pitch;
    r.fillRoundedRect(x, y, layout::WIDTH, pitch + 5, 4, Color::White);
    r.drawRoundedRect(x, y, layout::WIDTH, pitch + 5, 1, 4, true);
    for (int j = 4; j < layout::WIDTH - 7; j += 6) r.drawLine(x + j, y + 3, x + j + 4, y + pitch - 3, 1, true);
  }
}

void drawHidden(const GfxRenderer& r, int x, int hidden) {
  const int y = layout::BOARD;
  r.drawRoundedRect(x, y, layout::WIDTH, layout::BADGE + 4, 1, 3, true);
  for (int i = 3; i <= 15; i += 4) {
    r.drawLine(x + i, y + 3, x + i + 7, y + 11, 1, true);
    r.drawLine(x + 35 + i, y + 3, x + 42 + i, y + 11, 1, true);
  }
  char count[] = {static_cast<char>('0' + hidden), 0};
  label(r, x + 29, y + 7, 14, count, SMALL_FONT_ID);
}
}  // namespace

void SolitaireActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  popup.buttonStyles = fui::defaultButtonStyles();
  popup.buttonStyles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.buttonStyles.normal.borderWidth = 2;
  popup.styles = fui::defaultPopupStyles();
  popup.styles.normal.border = fui::Paint::solid(fui::Color::Black);
  popup.styles.normal.borderWidth = 4;
  popup.styles.normal.radius = 10;
  app.setScreen([](UiScreen& screen, void* owner) { static_cast<SolitaireActivity*>(owner)->buildScreen(screen); },
                this);
  if (!store.load(game)) {
    game.deal(randomBelow);
    changed(true);
    return;
  }
  checkProgress();
  tapVisit = activityManager.visit();
  changedAt = millis();
  finishRemaining = game.finishCount();
  requestUpdate();
}

void SolitaireActivity::checkProgress() {
  switch (game.progress()) {
    case solitaire::Progress::Won:
      dialog = Dialog::Won;
      break;
    case solitaire::Progress::Playing:
      noticeDismissed = false;
      dialog = Dialog::None;
      break;
    case solitaire::Progress::NoMoves:
      dialog = noticeDismissed ? Dialog::None : Dialog::NoMoves;
      break;
    case solitaire::Progress::NoObviousMoves:
      dialog = noticeDismissed ? Dialog::None : Dialog::NoObvious;
      break;
  }
}

void SolitaireActivity::save() {
  if (!dirty) return;
  checkpointPending = false;
  dirty = !store.save(game);
  if (dirty) LOG_ERR("SOL", "Could not save game");
}

void SolitaireActivity::prepareForSleep() {
  finishRemaining = 0;
  game.forgetTap();
  idleRefresh.stop();
  save();
}

void SolitaireActivity::onExit() {
  finishRemaining = 0;
  game.forgetTap();
  idleRefresh.stop();
  save();
  Activity::onExit();
}

void SolitaireActivity::changed(bool persist) {
  idleRefresh.cancel();
  if (persist) {
    checkProgress();
    checkpointPending = dirty = true;
    changedAt = millis();
  }
  app.clearTapFlash();
  if (persist || dialog != Dialog::None || game.selection.pile == Pile::None) closeRouting();
  requestUpdate();
}

void SolitaireActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finishRemaining = 0;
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
  if (!routingReady()) {
    // A tap between paints can interrupt the finish even without a published target.
    int x, y;
    if (finishRemaining && (mappedInput.isScreenTouchHeld(x, y) || mappedInput.wasScreenTouchReleased()))
      finishRemaining = 0;
    return;
  }
  const auto touch = routeTouch(mappedInput);
  if (touch.snap.touchHeld || touch.routed) {
    finishRemaining = 0;
    idleRefresh.contact();
  }
  if (touch) {
    act(touch);
    return;
  }
  if (touch.snap.touchReleased) game.forgetTap();
  if (tapVisit != activityManager.visit()) finishRemaining = 0;
  if (finishRemaining) {
    if (millis() - changedAt < FINISH_STEP_MS) return;
    RenderLock lock(RenderLock::Mode::Try);
    if (!lock.ownsLock()) return;
    if (!game.finishOne()) {
      finishRemaining = 0;
      return;
    }
    --finishRemaining;
    changed(true);
    return;
  }
#if TOOLKIT_IDLE_REFRESH_MS > 0
  if (!touch.snap.touchHeld && !touch.routed) {
    RenderLock lock(RenderLock::Mode::Try);
    if (lock.ownsLock() && idleRefresh.poll(millis())) requestUpdate();
  }
#endif
}

void SolitaireActivity::act(const TouchRoute& touch) {
  const uint32_t now = millis();
  RenderLock lock(*this);
  if (tapVisit != activityManager.visit()) game.forgetTap();
  tapVisit = activityManager.visit();
  const auto action = touch.event.action;
  if (dialog != Dialog::None) {
    game.forgetTap();
    if (action == DEAL && (dialog == Dialog::New || dialog == Dialog::Won)) {
      noticeDismissed = false;
      game.deal(randomBelow);
      changed(true);
    } else if (action == CANCEL_DEAL && dialog != Dialog::Won) {
      if (dialog != Dialog::New) noticeDismissed = true;
      dialog = Dialog::None;
      changed(false);
    } else if (action == UNDO && dialog == Dialog::Won && game.undo()) {
      changed(true);
    } else if (action == NEW_GAME && (dialog == Dialog::NoMoves || dialog == Dialog::NoObvious)) {
      dialog = Dialog::New;
      changed(false);
    }
    return;
  }

  const auto c = static_cast<uint8_t>(touch.event.value);
  const auto pick = game.selection;
  Result result;
  switch (action) {
    case NEW_GAME:
      game.forgetTap();
      dialog = Dialog::New;
      changed(false);
      return;
    case UNDO:
      if (game.undo()) changed(true);
      return;
    case FOUNDATION:
      if ((pick.pile == Pile::None || pick.pile == Pile::Foundation) &&
          (!layout::faceX(c, touch.snap.touchX) || touch.snap.touchY >= layout::TOP + layout::HEIGHT)) {
        game.forgetTap();
        return;
      }
      result = game.tapAt({Pile::Foundation, c}, now);
      break;
    case WASTE:
      result = game.tapAt({Pile::Waste}, now);
      break;
    case STOCK:
      result = game.tapAt({Pile::Stock}, now);
      break;
    case TABLEAU: {
      if (c >= 7) return;
      solitaire::Pick target{Pile::Tableau, c};
      if (pick.pile == Pile::None || (pick.pile == Pile::Tableau && pick.column == c)) {
        const auto& p = game.current;
        const int row = layout::rowAt(touch.snap.touchY, p.hidden[c], p.visible(c));
        if (row < 0 || !layout::faceX(c, touch.snap.touchX)) {
          game.forgetTap();
          return;
        }
        target.row = static_cast<uint8_t>(row);
      }
      result = game.tapAt(target, now);
      break;
    }
    default:
      return;
  }
  // Only a new player move can restart a cancelled finish during this visit.
  if (result == Result::Changed) finishRemaining = game.finishCount();
  if (result != Result::Ignored) changed(result == Result::Changed);
}

void SolitaireActivity::drawHeader(UiScreen& screen, bool playing) {
  HeaderBackTapTarget::set(8, 2, 96, 30);
  label(renderer, 55, 19, 100, tr(STR_GAME_BACK), UI_10_FONT_ID);
  label(renderer, 228, 19, 208, tr(STR_GAME_SOLITAIRE_TITLE), UI_12_FONT_ID);
  renderer.drawRoundedRect(342, 3, 59, 32, 1, 4, true);
  renderer.drawRoundedRect(407, 3, 60, 32, 1, 4, true);
  label(renderer, 371, 19, 54, tr(STR_GAME_UNDO), UI_10_FONT_ID);
  label(renderer, 437, 19, 54, tr(STR_GAME_SHORT_NEW), UI_10_FONT_ID);
  renderer.drawLine(13, 39, 466, 39, 1, true);
  if (!playing) return;
  if (game.canUndo) screen.frame().hit({338, 0, 66, 44}, UNDO, 0, fui::InputTouch);
  screen.frame().hit({404, 0, 66, 44}, NEW_GAME, 0, fui::InputTouch);
}

void SolitaireActivity::drawPiles(UiScreen& screen, bool playing) {
  const auto& p = game.current;
  const auto pick = game.selection;
  for (int c = 0; c < 4; ++c) {
    const int x = layout::x(c);
    if (p.foundation[c]) {
      drawCard(renderer, x, layout::TOP, solitaire::cardOf(c, p.foundation[c]),
               pick.pile == Pile::Foundation && pick.column == c, true);
    } else {
      frame(renderer, x, layout::TOP);
      drawSuit(renderer, x + 18, layout::TOP + 30, c, 2);
    }
    if (!playing) continue;
    if (game.canPlace({Pile::Foundation, static_cast<uint8_t>(c)})) markTarget(renderer, x, layout::TOP);
    screen.frame().hit(pileZone(c, layout::TOP, layout::BOARD - 4), FOUNDATION, c, fui::InputTouch);
  }
  if (p.waste) {
    drawCard(renderer, layout::x(5), layout::TOP, p.cards[p.waste - 1], pick.pile == Pile::Waste, true);
    if (playing)
      screen.frame().hit(box(layout::x(5), layout::TOP, layout::WIDTH, layout::HEIGHT), WASTE, 0, fui::InputTouch);
  } else {
    frame(renderer, layout::x(5), layout::TOP);
  }
  drawStock(renderer, p.hand - p.waste, p.hand > 0);
  if (playing && p.hand)
    screen.frame().hit(box(layout::x(6), layout::TOP, layout::WIDTH, layout::HEIGHT), STOCK, 0, fui::InputTouch);
  label(renderer, 141, 140, 250, tr(STR_GAME_FOUNDATIONS), SMALL_FONT_ID);
  label(renderer, 372, 140, 60, tr(STR_GAME_WASTE), SMALL_FONT_ID);
  label(renderer, 438, 140, 60, tr(STR_GAME_DRAW), SMALL_FONT_ID);
  renderer.drawLine(13, 151, 466, 151, 1, true);

  // Stable hit regions also accept the next tap before the selection repaint is published.
  for (int c = 0; c < 7; ++c) {
    const int x = layout::x(c);
    const int n = p.visible(c);
    const int y = layout::first(p.hidden[c], n);
    const int pitch = layout::backPitch(p.hidden[c], n);
    if (pitch)
      drawBacks(renderer, x, p.hidden[c], pitch);
    else if (p.hidden[c])
      drawHidden(renderer, x, p.hidden[c]);
    if (!n) drawEmpty(renderer, x, y);
    for (int i = 0; i < n; ++i) {
      const bool selected = pick.pile == Pile::Tableau && pick.column == c && i >= pick.row;
      drawCard(renderer, x, y + i * layout::PITCH, p.face(c, i), selected, i == n - 1);
    }
    if (!playing) continue;
    if (game.canPlace({Pile::Tableau, static_cast<uint8_t>(c)}))
      markTarget(renderer, x, y + layout::height(n) - layout::HEIGHT);
    screen.frame().hit(pileZone(c, layout::BOARD, layout::FOOTER), TABLEAU, c, fui::InputTouch);
  }
}

void SolitaireActivity::buildScreen(UiScreen& screen) {
  const bool playing = dialog == Dialog::None;
  drawHeader(screen, playing);
  drawPiles(screen, playing);
  renderer.drawLine(13, layout::FOOTER, 466, layout::FOOTER, 1, true);
  const char* hint = game.selection.pile == Pile::None ? tr(STR_GAME_PICK) : tr(STR_GAME_TARGET);
  renderer.drawText(SMALL_FONT_ID, 13, 780, saveFailed ? tr(STR_GAME_UNSAVED) : hint, true, BOLD);
  char count[40];
  snprintf(count, sizeof(count), "%s %lu", tr(STR_GAME_MOVES), static_cast<unsigned long>(game.current.moves));
  renderer.drawText(SMALL_FONT_ID, 467 - renderer.getTextWidth(SMALL_FONT_ID, count, BOLD), 780, count, true, BOLD);
  if (!playing) drawDialog(screen);
}

void SolitaireActivity::drawDialog(UiScreen& screen) {
  fui::DialogOption options[2]{};
  if (dialog == Dialog::New) {
    popup.title = tr(STR_GAME_RESTART);
    options[0] = {tr(STR_CANCEL), CANCEL_DEAL};
    options[1] = {tr(STR_GAME_NEW), DEAL};
  } else if (dialog == Dialog::Won) {
    popup.title = tr(STR_GAME_COMPLETE);
    options[0] = {tr(STR_GAME_UNDO), UNDO};
    options[0].enabled = game.canUndo;
    options[1] = {tr(STR_GAME_NEW), DEAL};
  } else {
    popup.title = dialog == Dialog::NoMoves ? tr(STR_GAME_NO_MOVES) : tr(STR_GAME_NO_OBVIOUS);
    options[0] = {tr(STR_GAME_VIEW), CANCEL_DEAL};
    options[1] = {tr(STR_GAME_NEW), NEW_GAME};
  }
  popup.options = options;
  popup.optionCount = 2;
  popup.inputMask = fui::InputTouch;
  popup.verticalOptions = true;
  popup.titleText = screen.theme().titleText;
  popup.titleText.maxLines = 2;
  popup.titleText.align = fui::TextAlign::Center;
  popup.buttonText = screen.theme().bodyText;
  popup.buttonHeight = 64;
  popup.padding = {24, 24, 24, 24};
  popup.gap = 16;
  const int16_t height = fui::optionDialogHeight(screen.target(), popup, 400);
  fui::optionDialog(screen.frame(), fui::centeredRect({0, 0, 480, 800}, {400, height}), popup);
  popup.options = nullptr;
}

void SolitaireActivity::render(RenderLock&&) {
  renderer.clearScreen();
  renderUi();
  if (!idleRefresh.present(activityManager.visit())) return;
  renderer.displayBuffer(idleRefresh.full() ? HalDisplay::FULL_REFRESH : HalDisplay::FAST_REFRESH);
  idleRefresh.rendered(millis());
}
#endif
