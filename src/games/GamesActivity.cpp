#include "GamesActivity.h"

#if FREEINK_DEVICE_STICKY
#include <FreeInkUIIcon.h>
#include <I18n.h>
#include <Memory.h>

#include "Game2048Activity.h"
#include "GameDemo.h"
#include "Puzzle15Activity.h"
#include "SolitaireActivity.h"
#include "SudokuActivity.h"
#include "components/UITheme.h"
#include "components/icons/stickyListIcons.h"

namespace fui = freeink::ui;

const char* GamesActivity::headerTitle() const { return tr(STR_GAMES); }

void GamesActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(
      {fui::clampI16(metrics.topPadding + metrics.headerHeight), 0, fui::clampI16(metrics.buttonHintsHeight), 0});
  screen.spacer(fui::clampI16(metrics.verticalSpacing));
  fui::ListItem rows[4]{};
  rows[0].label = tr(STR_GAME_2048);
  rows[0].icon = fui::bitmapFromIcon(stickyIcons::tile2048);
  rows[1].label = tr(STR_GAME_SOLITAIRE);
  rows[1].icon = fui::bitmapFromIcon(stickyIcons::solitaire);
  rows[1].actionValue = 1;
  rows[2].label = tr(STR_GAME_PUZZLE);
  rows[2].icon = fui::bitmapFromIcon(stickyIcons::puzzle15);
  rows[2].actionValue = 2;
  rows[3].label = tr(STR_GAME_SUDOKU);
  rows[3].icon = fui::bitmapFromIcon(stickyIcons::sudoku);
  rows[3].actionValue = 3;
  list.items = rows;
  list.count = listCount();
  list.action = ACTION_ROW;
  list.inputMask = fui::InputTouch;
  syncListViewport(screen, list);
  screen.list(list);
  list.items = nullptr;
}

void GamesActivity::activateIndex(int index) {
  if (index == 3) {
    app.clearTapFlash();
    auto activity = makeUniqueNoThrow<SudokuActivity>(renderer, mappedInput);
    if (!activity) {
      LOG_ERR("GAMES", "OOM: SudokuActivity (%u bytes)", static_cast<unsigned>(sizeof(SudokuActivity)));
      return;
    }
    startActivityForResult(std::move(activity), nullptr);
    return;
  }
  if (index == 2) {
    app.clearTapFlash();
    auto activity = makeUniqueNoThrow<Puzzle15Activity>(renderer, mappedInput);
    if (!activity) {
      LOG_ERR("GAMES", "OOM: Puzzle15Activity (%u bytes)", static_cast<unsigned>(sizeof(Puzzle15Activity)));
      return;
    }
    startActivityForResult(std::move(activity), nullptr);
    return;
  }
  if (index == 1) {
    app.clearTapFlash();
    auto activity = makeUniqueNoThrow<SolitaireActivity>(renderer, mappedInput);
    if (!activity) {
      LOG_ERR("GAMES", "OOM: SolitaireActivity (%u bytes)", static_cast<unsigned>(sizeof(SolitaireActivity)));
      return;
    }
    startActivityForResult(std::move(activity), nullptr);
    return;
  }
  if (index != 0) return;
  app.clearTapFlash();
  auto activity = makeUniqueNoThrow<Game2048Activity>(renderer, mappedInput);
  if (!activity) {
    LOG_ERR("GAMES", "OOM: Game2048Activity (%u bytes)", static_cast<unsigned>(sizeof(Game2048Activity)));
    return;
  }
  startActivityForResult(std::move(activity), nullptr);
#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
  if (gameDemo::command() == gameDemo::Command::Start) gameDemo::reply("OK 2048");
#endif
}

#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
bool GamesActivity::handleCustomInput() {
  if (gameDemo::command() == gameDemo::Command::Start) {
    activateIndex(0);
    return true;
  }
  if (gameDemo::command() == gameDemo::Command::Back) {
    onBackButton();
    gameDemo::reply("OK HOME");
    return true;
  }
  return false;
}
#endif
#endif
