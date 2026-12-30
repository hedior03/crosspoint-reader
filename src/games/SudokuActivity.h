#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include "GameIdleRefresh.h"
#include "Sudoku.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"

class SudokuActivity final : public Activity, private UiAppHost {
 public:
  SudokuActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Sudoku", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Dialog : uint8_t { None, New, Paused, Won };
  struct Tap {
    freeink::ui::ActionId action;
    uint8_t value;
  };

  sudoku::Game game;
  sudoku::Clock clock;
  sudoku::Store store;
  GameIdleRefresh idleRefresh;
  freeink::ui::OptionDialogProps popup;
  std::array<Tap, 4> taps{};  // Waiting for the render task to release the board.
  uint8_t tapCount = 0;
  Dialog dialog = Dialog::None;
  uint8_t selected = sudoku::NONE;
  bool started = false;
  bool notesMode = false;
  bool checked = false;
  bool dirty = false;
  bool checkpointPending = false;
  bool saveFailed = false;
  uint32_t changedAt = 0;
  uint32_t shownSeconds = 0;
  uint32_t savedMs = 0;

  void save();
  void show(Dialog next);
  void changed(bool persist, uint32_t now);
  void queueTap(const TouchRoute& touch);
  void applyTaps(uint32_t now);
  void act(Tap tap, uint32_t now);
  void play(Tap tap, uint32_t now);
  void buildScreen(UiScreen& screen);
  void drawDigit(int cell, EpdFontFamily::Style style);
  void drawBoard();
  void drawControls(UiScreen& screen);
  void drawDialog(UiScreen& screen);
};
#endif
