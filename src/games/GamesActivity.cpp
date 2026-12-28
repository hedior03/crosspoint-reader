#include "GamesActivity.h"

#if FREEINK_DEVICE_STICKY
#include <I18n.h>
#include <Memory.h>

#include "Game2048Activity.h"
#include "GameDemo.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

const char* GamesActivity::headerTitle() const { return tr(STR_GAMES); }

void GamesActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(
      {fui::clampI16(metrics.topPadding + metrics.headerHeight), 0, fui::clampI16(metrics.buttonHintsHeight), 0});
  screen.spacer(fui::clampI16(metrics.verticalSpacing));
  fui::ListItem row{};
  row.label = tr(STR_GAME_2048);
  list.items = &row;
  list.count = 1;
  list.action = ACTION_ROW;
  list.inputMask = fui::InputTouch;
  syncListViewport(screen, list);
  screen.list(list);
  list.items = nullptr;
}

void GamesActivity::activateIndex(int index) {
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
