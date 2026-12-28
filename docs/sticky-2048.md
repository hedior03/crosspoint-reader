# 2048 on Seeed Sticky

This downstream prototype adds **Games** between **Toolkit** and **Settings** in the Home menu and cover-grid tabs. Look for the die. Choose **Games → 2048** to start or resume. The game uses the shared display, activity stack and touch input.

Swipe from inside the board. Start rightward moves near the middle because the left edge belongs to Back. The bottom Home gesture and top control-center gesture keep their usual actions. Tap **« Games** or use Back to save and return to the list. Back again returns to Home with Games selected.

- Matching tiles merge once per move. A moved board gets one new tile. A blocked move leaves the display and Undo unchanged.
- **Undo** restores the last board and score once. Best keeps the highest score.
- **New Game** asks before replacing an active board. Reaching 2048 offers **Keep Playing** or **New Game**. With no moves left, check the final score and choose **Undo** or **Try Again**.
- After 1.5 seconds without a change, on exit, or before sleep, a dirty game saves to the microSD card. Two alternating 60-byte records in `/.crosspoint/2048-a.bin` and `/.crosspoint/2048-b.bin` include the previous turn and best score. Resume uses the newest valid version and checksum. A sudden power loss can lose moves since the last save. If a save fails, check the card and available space. A read error disables writes for that visit.

## Idle display refresh

On Sticky, 2048, Solitaire and 15 Puzzle request one extra **FAST** repaint five seconds after the latest gameplay repaint finishes. A successful action replaces the deadline. Contact defers a pending repeat until five seconds of quiet. Invalid input cannot arm a new repeat. Leaving the game or entering sleep cancels the timer. The extra repaint never starts another timer or saves the game. Touch input can cancel a queued repeat until display submission. A panel update already in progress must finish before a new board can be painted. Ordinary gameplay always requests FAST.

This is a panel experiment. Both Sticky controllers use the full waveform for HALF. FAST compares against the previous frame in controller RAM on SSD1677 and a retained frame on SSD2677. Repeating the same image may leave unchanged pixels untouched, so fading may persist. The driver can still promote FAST to a full clean, for example after wake or if SSD2677 lacks its previous frame.

| Build flag | Effect in all three games |
| --- | --- |
| `-DTOOLKIT_IDLE_REFRESH_MS=5000` | Default delay in milliseconds. Set to zero to disable. |
| `-DTOOLKIT_IDLE_REFRESH_FULL=0` | Default FAST repeat. There may be no visible flash. |
| `-DTOOLKIT_IDLE_REFRESH_FULL=1` | Restore the earlier FULL repeat, including its visible inversion. |

Compare the same board in each game after a move and after ten seconds idle. Check whether the negative flash disappears and whether contrast holds. Try several moves close together, then Back or sleep before the deadline. Watch for repeated flashes or a game repaint on the next screen. Compare with the earlier FULL build on the same device and in the same light.

## USB demo for development builds

The `sticky` development environment defines `CROSSPOINT_SERIAL_TEST_HOOKS`. The Sticky release and release candidate omit game commands. Use the USB-C bridge at 115200 baud with a development image already running and the serial monitor closed. The script needs pyserial. It opens only the named port, sends one command and waits up to five seconds. Wait for each screen to paint before the next action.

From Home, substitute the actual port for PORT in each command.

```sh
python3 scripts/sticky_2048_demo.py PORT open
python3 scripts/sticky_2048_demo.py PORT start
python3 scripts/sticky_2048_demo.py PORT state
python3 scripts/sticky_2048_demo.py PORT left
python3 scripts/sticky_2048_demo.py PORT state
python3 scripts/sticky_2048_demo.py PORT undo
python3 scripts/sticky_2048_demo.py PORT back
python3 scripts/sticky_2048_demo.py PORT back
```

| Script action | ASCII line ending in LF | Result |
| --- | --- | --- |
| `open` | `CMD:2048 OPEN` | Home opens Games |
| `start` | `CMD:2048 START` | Games opens or resumes 2048. In the game it requests confirmation. |
| `start --confirm-reset` | `CMD:2048 START CONFIRM` | Reset only while the confirmation dialog is open |
| `left`, `right`, `up`, `down` | `CMD:2048 MOVE LEFT` etc. | Same move as a board swipe |
| `undo` | `CMD:2048 UNDO` | Same single Undo as the screen |
| `state` | `CMD:2048 STATE` | Mode, score, best, Undo availability and 16 row-major tile values, zero for empty |
| `back` | `CMD:2048 BACK` | 2048 → Games → Home, one level per command |

Replies start with `2048 `. A blocked action returns `NOOP`. A pending reset returns `CONFIRM START`. Cancel on screen or use Back without confirming. Invalid lines, including lines over 31 bytes before LF, return `ERR COMMAND`. A command for the wrong screen returns `ERR SCREEN`. Commands expire within the current input frame.

## Checks

Run `test/sticky_games/run_host_tests.sh` without a device. This uses fake storage and a fake USB port. The following checks require a human with a Sticky.

1. In both Home layouts try an empty library and recent books, with and without the Plugins or OPDS slot. Check Toolkit, Games and Settings are visible and each opens its own screen. Check Games stays selected on return.
2. Start with two tiles. Swipe each way, including an immovable direction. Expect one immediate repaint per valid move. A blocked swipe requests no repaint. Compare score and tiles after Undo. Check New Game, Cancel, win continuation, final score and game-over Undo.
3. Try the header, edge gestures, a swipe from a button, a held touch, and remapped Back. Check one action per gesture, with no move on leaving. Repeat after reading in portrait, inverted portrait and both landscape orientations. Check night mode and the 432-pixel board at x=24 in portrait.
4. Reopen after Back, Home and sleep. Verify the board, score, Undo and best. Repeat visits while checking internal and PSRAM free bytes and largest blocks separately. Watch for shrinking blocks, crashes, clipped controls or missing saves.
5. Compare the demo's state with the screen. Check a bare confirmation cannot reset a game, then try a requested reset and cancel. Verify the release image has no game command handler.
