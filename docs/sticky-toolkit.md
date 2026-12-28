# Sticky Toolkit

Open **Home → Toolkit → Quick Note**. Tap **Record** to save a local voice note
on the microSD card. The timer updates every five seconds. Recording stops at
five minutes or when you tap **Stop recording**. During recording, Back or
the Home gesture requests a stop. Wait for **Saved** before leaving the screen
or starting another note. A press held across completion must be released
before recording again.

Quick Note writes a temporary file in `/QuickNotes/` and renames it to
`note-XXXXXXXX.wav` after finalizing and closing the file. The eight characters
are hexadecimal digits. Files contain mono 16 kHz signed 16-bit PCM audio.
Audio stays on the card. If saving fails, check the card and available space
before trying again.

Quick Note prevents automatic sleep during recording and finalization while
the screen is in front. Idle, Saved and error screens can time out normally.
Sleep or leaving Quick Note stops recording and waits for the worker to finish.
Leaving Control Center open can let the normal sleep timeout end a note early.

## Hardware checks

Use a backed-up card. Record ten seconds of speech and tap Stop. Check that
Saved shows the filename, then check the duration and listen for gaps, clipping
or silence. Repeat with Back. Try holding Stop across the five-minute limit.
Releasing it should leave Saved on screen with only one new WAV.
Also try holding the shared OK/Power key briefly across the limit. A fresh
tap should start the next recording. Check for an error message with no writable
card. Host tests cannot verify the microphone, panel or physical storage.
