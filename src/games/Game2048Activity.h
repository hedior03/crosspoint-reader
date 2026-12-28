#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include "GameIdleRefresh.h"
#include "GameStore.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"

class Game2048Activity final : public Activity, private UiAppHost {
 public:
  Game2048Activity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("2048", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  GameIdleRefresh idleRefresh;
  game2048::Game game;
  game2048::GameStore store;
  bool dirty = false;
  bool checkpointPending = false;
  bool saveFailed = false;
  uint32_t changedAt = 0;

  // Both props embed full style sets. Reuse them across renders off the task stack.
  freeink::ui::ButtonProps button;
  freeink::ui::OptionDialogProps popup;
  void buildScreen(UiScreen& screen);
  void drawDialog(UiScreen& screen, freeink::ui::Rect area);
  void drawBoard(int x, int y, int size);
  void save();
  void changed(bool persist);
  bool move(game2048::Direction direction);
  bool act(freeink::ui::ActionId action);
#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
  bool handleDemo();
#endif
};
#endif
