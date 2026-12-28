#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <I18n.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <array>
#include <atomic>

#include "activities/UiListActivity.h"
#include "toolkit/StickyRecording.h"

class ToolkitActivity final : public UiListActivity {
 public:
  ToolkitActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("Toolkit", renderer, mappedInput) {}

 private:
  int listCount() const override { return 1; }
  void onBackButton() override { onGoHome(HomeMenuItem::TOOLKIT); }
  const char* headerTitle() const override { return tr(STR_TOOLKIT); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
};

// A single action row; recording owns its worker until WAV finalization finishes.
class QuickNoteActivity final : public UiListActivity {
 public:
  QuickNoteActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("QuickNote", renderer, mappedInput) {}
  void loop() override;
  void onExit() override;
  void prepareForSleep() override;
  bool preventAutoSleep() override { return worker != nullptr; }

 private:
  int listCount() const override { return 1; }
  const char* headerTitle() const override { return tr(STR_TOOLKIT_NOTE); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
  bool handleHomeGesture() override;
  void startRecording();
  void requestStop();
  void joinWorker();
  void collectResult();
  static void captureTask(void* context);
  static bool stopRequested(void* context);

  enum class State { Idle, Recording, Stopping, Saved, Failed };
  State state = State::Idle;  // Main loop writes under RenderLock; render task reads.
  bool waitForRelease = false;
  TaskHandle_t worker = nullptr;
  std::atomic<bool> stop{false};
  std::atomic<bool> done{false};
  toolkit::recording::CaptureResult result = toolkit::recording::CaptureResult::InvalidRequest;
  char finalPath[48]{};
  char partialPath[48]{};
  char elapsedLabel[32]{};
  const char* failure = nullptr;
  unsigned long startedMs = 0;
  unsigned long lastRepaintMs = 0;
};
#endif
