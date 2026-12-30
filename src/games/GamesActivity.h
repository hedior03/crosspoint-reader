#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include "activities/UiListActivity.h"

class GamesActivity final : public UiListActivity {
 public:
  GamesActivity(GfxRenderer& renderer, MappedInputManager& input) : UiListActivity("Games", renderer, input) {}

 private:
  int listCount() const override { return 4; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override { onGoHome(HomeMenuItem::GAMES); }
#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
  bool handleCustomInput() override;
#endif
  freeink::ui::ListProps list;
};
#endif
