#include "toolkit/ToolkitActivity.h"

#if FREEINK_DEVICE_STICKY
#include <FreeInkUIIcon.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Memory.h>
#include <esp_random.h>

#include <cstdio>

#include "components/UITheme.h"
#include "components/icons/stickyListIcons.h"
#include "toolkit/RecordingWav.h"

namespace fui = freeink::ui;
namespace {
constexpr auto kNotesDir = "/QuickNotes";
constexpr uint32_t kRepaintIntervalMs = 5000;  // Avoid continuous e-ink refresh.
// One 1 KiB PCM buffer plus the SD, I2S, and logging call chains. Measure on device before tuning.
constexpr uint32_t kCaptureStackBytes = 8192;
template <typename Screen>
void setListMargins(Screen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
}
}  // namespace

void ToolkitActivity::buildScreen(UiScreen& screen) {
  setListMargins(screen);
  fui::ListItem rows[1]{};
  rows[0].label = tr(STR_TOOLKIT_NOTE);
  rows[0].icon = fui::bitmapFromIcon(stickyIcons::microphone);
  rows[0].subtitle = tr(STR_TOOLKIT_RECORD_TO_SD);
  fui::ListProps props;
  props.items = rows;
  props.count = 1;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

void ToolkitActivity::activateIndex(const int index) {
  app.clearTapFlash();
  if (index == 0) {
    if (auto activity = makeUniqueNoThrow<QuickNoteActivity>(renderer, mappedInput)) {
      startActivityForResult(std::move(activity), nullptr);
    }
  }
}

void QuickNoteActivity::buildScreen(UiScreen& screen) {
  setListMargins(screen);
  fui::ListItem row{};
  row.icon = fui::bitmapFromIcon(state == State::Recording ? stickyIcons::stop : stickyIcons::microphone);
  switch (state) {
    case State::Idle:
      row.label = tr(STR_TOOLKIT_RECORD);
      row.subtitle = tr(STR_TOOLKIT_LIMIT);
      break;
    case State::Recording:
      row.label = tr(STR_TOOLKIT_STOP);
      row.subtitle = elapsedLabel;
      break;
    case State::Stopping:
      row.label = tr(STR_TOOLKIT_SAVING);
      row.enabled = false;
      break;
    case State::Saved:
      row.label = tr(STR_TOOLKIT_SAVED);
      row.subtitle = finalPath;
      break;
    case State::Failed:
      row.label = tr(STR_TOOLKIT_RETRY);
      row.subtitle = failure;
      break;
  }
  fui::ListProps props;
  props.items = &row;
  props.count = 1;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

void QuickNoteActivity::activateIndex(const int index) {
  if (index != 0) return;
  app.clearTapFlash();
  if (state == State::Recording) {
    requestStop();
  } else if (state != State::Stopping) {
    startRecording();
  }
}

void QuickNoteActivity::startRecording() {
  if (worker) return;
  if (!Storage.exists(kNotesDir) && !Storage.mkdir(kNotesDir)) {
    {
      RenderLock lock(*this);
      failure = tr(STR_TOOLKIT_DIRECTORY_ERROR);
      state = State::Failed;
    }
    requestUpdate();
    return;
  }
  {
    RenderLock lock(*this);
    const unsigned long id = esp_random();
    snprintf(finalPath, sizeof(finalPath), "%s/note-%08lx.wav", kNotesDir, id);
    snprintf(partialPath, sizeof(partialPath), "%s/note-%08lx.part", kNotesDir, id);
    snprintf(elapsedLabel, sizeof(elapsedLabel), "%s 0:00", tr(STR_TOOLKIT_RECORDING));
    startedMs = lastRepaintMs = millis();
    state = State::Recording;
  }
  stop.store(false, std::memory_order_relaxed);
  done.store(false, std::memory_order_relaxed);
  if (xTaskCreate(captureTask, "quick-note", kCaptureStackBytes, this, 2, &worker) != pdPASS) {
    worker = nullptr;
    RenderLock lock(*this);
    failure = tr(STR_TOOLKIT_MEMORY_ERROR);
    state = State::Failed;
  }
  requestUpdate();
}

void QuickNoteActivity::captureTask(void* context) {
  auto* self = static_cast<QuickNoteActivity*>(context);
  {
    HalPowerManager::Lock powerLock;
    self->result = toolkit::recording::captureStickyNote(self->partialPath, self->finalPath,
                                                         toolkit::recording::kMaxDurationSeconds, stopRequested, self);
  }
  // No file or microphone remains open after publication. Owner deletes task before destruction.
  self->done.store(true, std::memory_order_release);
  vTaskSuspend(nullptr);
}

bool QuickNoteActivity::stopRequested(void* context) {
  return static_cast<QuickNoteActivity*>(context)->stop.load(std::memory_order_relaxed);
}

void QuickNoteActivity::requestStop() {
  if (!worker) return;
  stop.store(true, std::memory_order_relaxed);
  {
    RenderLock lock(*this);
    state = State::Stopping;
  }
  requestUpdate();
}

void QuickNoteActivity::joinWorker() {
  if (!worker) return;
  stop.store(true, std::memory_order_relaxed);
  while (!done.load(std::memory_order_acquire)) vTaskDelay(1);
  vTaskDelete(worker);
  worker = nullptr;
}

void QuickNoteActivity::collectResult() {
  joinWorker();
  {
    RenderLock lock(*this);
    switch (result) {
      case toolkit::recording::CaptureResult::Saved:
        state = State::Saved;
        break;
      case toolkit::recording::CaptureResult::MicError:
        failure = tr(STR_TOOLKIT_MIC_ERROR);
        state = State::Failed;
        break;
      case toolkit::recording::CaptureResult::NoAudio:
        failure = tr(STR_TOOLKIT_NO_AUDIO);
        state = State::Failed;
        break;
      default:
        failure = tr(STR_TOOLKIT_SAVE_ERROR);
        state = State::Failed;
        break;
    }
  }
  requestUpdate();
}

void QuickNoteActivity::loop() {
  const bool finished = worker && done.load(std::memory_order_acquire);
  if (finished || waitForRelease) {
    // A Stop press can outlast the worker. Its release must not start another note.
    int x, y;
    waitForRelease = mappedInput.isScreenTouchHeld(x, y) || mappedInput.isPowerHeld() ||
                     mappedInput.isPressed(MappedInputManager::Button::Confirm);
    if (finished) collectResult();
    return;
  }
  if (state == State::Recording && millis() - lastRepaintMs >= kRepaintIntervalMs) {
    lastRepaintMs = millis();
    const unsigned long seconds = (lastRepaintMs - startedMs) / 1000;
    {
      RenderLock lock(*this);
      snprintf(elapsedLabel, sizeof(elapsedLabel), "%s %lu:%02lu", tr(STR_TOOLKIT_RECORDING), seconds / 60,
               seconds % 60);
    }
    requestUpdate();
  }
  UiListActivity::loop();
}

void QuickNoteActivity::onBackButton() {
  if (worker) {
    requestStop();
  } else {
    finish();
  }
}

bool QuickNoteActivity::handleHomeGesture() {
  if (!worker) return false;
  requestStop();
  return true;
}

// Sleep and global replacement can bypass Back. Finish before freeing the activity or powering down.
void QuickNoteActivity::prepareForSleep() { joinWorker(); }
void QuickNoteActivity::onExit() {
  joinWorker();
  UiListActivity::onExit();
}
#endif
