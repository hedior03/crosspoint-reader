#pragma once

#include <cstdint>

namespace toolkit::recording {

enum class CaptureResult { Saved, InvalidRequest, StorageError, MicError, NoAudio };
using StopRequested = bool (*)(void* context);

// Runs on the caller's worker; do not call this from the UI/render loop.
// The caller supplies distinct, unused SD paths in an existing directory.
// Publishes finalPath only after a successful WAV finalize and close.
CaptureResult captureStickyNote(const char* partialPath, const char* finalPath, uint32_t maxSeconds,
                                StopRequested stopRequested, void* context);

}  // namespace toolkit::recording
