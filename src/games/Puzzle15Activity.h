#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include "GameIdleRefresh.h"
#include "Puzzle15.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"

class Puzzle15Activity final : public Activity, private UiAppHost {
 public:
  Puzzle15Activity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Puzzle15", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  puzzle15::Game game;
  puzzle15::Clock clock;
  puzzle15::Store store;
  GameIdleRefresh idleRefresh;
  freeink::ui::OptionDialogProps popup;
  bool confirming = false;
  bool dirty = false;
  bool checkpointPending = false;
  bool saveFailed = false;
  uint32_t changedAt = 0;
  uint32_t shownSeconds = 0;
  uint64_t savedMs = 0;

  bool playing() const { return !confirming && !game.won(); }
  void changed(bool persist, uint32_t now);
  void save();
  void act(const TouchRoute& touch, uint32_t now);
  void buildScreen(UiScreen& screen);
  void drawDialog(UiScreen& screen);
};
#endif
