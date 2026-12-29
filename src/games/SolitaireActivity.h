#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include "GameIdleRefresh.h"
#include "SolitaireStore.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"

class SolitaireActivity final : public Activity, private UiAppHost {
 public:
  SolitaireActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Solitaire", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  GameIdleRefresh idleRefresh;
  solitaire::Game game;
  solitaire::Store store;
  enum class Dialog : uint8_t { None, New, Won, NoMoves, NoObvious };
  Dialog dialog = Dialog::None;
  bool noticeDismissed = false;
  uint32_t tapVisit = 0;
  uint8_t finishRemaining = 0;
  void checkProgress();
  bool dirty = false;
  bool checkpointPending = false;
  bool saveFailed = false;
  uint32_t changedAt = 0;
  freeink::ui::OptionDialogProps popup;

  void save();
  void changed(bool persist);
  void act(const TouchRoute& touch);
  void buildScreen(UiScreen& screen);
  void drawDialog(UiScreen& screen);
  void drawHeader(UiScreen& screen, bool playing);
  void drawPiles(UiScreen& screen, bool playing);
};
#endif
