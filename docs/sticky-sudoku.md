# Sudoku on Seeed Sticky

Open **Games → Sudoku**. Look for the 3×3 grid icon. Fill every row, column and 3×3 box with the digits 1 to 9. On the first visit pick **Easy**, **Medium** or **Hard**. Later visits resume the saved puzzle.

- Tap a cell, then a number. The selected cell has a thick border and its row and column are shaded. Bold digits are given and cannot change. Your digits are lighter.
- **Notes** turns black while it is on. Number keys then add or remove small pencil notes in the selected cell. A digit replaces the notes in its cell. Notes in other cells stay until you remove them. To add notes to a cell that holds your digit, erase the digit first.
- **Erase** clears your digit or all notes in the selected cell.
- **Undo** reverses the last change to a digit or note and selects that cell. It keeps the latest 16 changes. Its border is thin when nothing is left to undo.
- **Check** draws a line through each of your digits that repeats in its row, column or box, and shows how many there are. It never compares with the solution, so a wrong digit can pass until it causes a repeat. The marks clear on the next change. A full board checks itself.
- **Pause** hides the digits and stops the clock until you tap **Resume**. Leaving the game or sleeping also ends a pause. The puzzle then reopens ready to play.
- **New** asks for a difficulty before replacing the board. **Cancel** keeps it.
- A solved board shows the difficulty and time. Return to Games or start a new puzzle.

The clock counts active play. As in [15 Puzzle](sticky-15-puzzle.md), the displayed time updates on entry and actions to avoid a screen refresh every second. Time spent paused, in the difficulty list, under the control center, away, asleep or after a win is excluded. The [game idle refresh](sticky-2048.md#idle-display-refresh) is separate from timekeeping.

Taps made while the panel is updating wait in order, up to four, and appear together in the next repaint. A tap that changes nothing does not repaint.

## Puzzles

The firmware holds 12 puzzles for each level, 3 KB in total. Every deal swaps digits, rows and columns in ways that keep the single solution and the difficulty. The device does not generate or solve puzzles.

| Level | Given digits | Needed to solve |
| --- | --- | --- |
| Easy | 37–38 | Cells with only one possible digit |
| Medium | 30–31 | Also digits with only one place in a row, column or box |
| Hard | 26–28 | Also locked candidates or naked pairs |

No puzzle needs a guess. The host tests solve every stored puzzle and several deals of each. They check for one solution and for the listed level. Run them after any change to `src/games/SudokuPuzzles.h`.

## Saved game

Two alternating 244-byte records in `/.crosspoint/sudoku-a.bin` and `/.crosspoint/sudoku-b.bin` keep one session on microSD. They include the whole board, notes, difficulty, active time and undo history. The selected cell, notes mode, pause and check marks are temporary. A full board is checked again when it opens. A saved game does not depend on the stored puzzle list. The loader checks format, checksum, given digits and undo steps, then uses the newest valid record. If a read fails or the game cannot safely create a missing save file, it disables writes for that visit. Changes are saved after 1.5 seconds of quiet, on exit and before sleep. If a save fails, **Could not save game** replaces the hint or check result. Check the microSD card. The next change, exit or sleep tries again, unless writes are disabled for that visit. Sudden power loss can lose changes or time since the last save.

## Device checks

1. In both Home layouts open each Games row. Repeat after reading in each orientation. Check the Sudoku icon, portrait alignment and night mode.
2. Pick each level once. Check that given and entered digits look different, that shaded rows and columns stay readable, and that notes are legible in and out of the shading.
3. Tap cells at all four corners and along box borders, then every key. Tap a cell and a number quickly, then a second cell and number before the screen settles. Expect all four taps to count once. Select about 20 scattered cells and look for leftover shading.
4. Tap a given digit, wait for the screen to settle, then press a number. Expect the number to change nothing and cause no repaint. Try Notes, Erase, Undo and Check with a repeated digit.
5. Pause for a minute, resume, and open the control center for a minute. Check that the time excludes both.
6. Leave with Back, Home and sleep. Check the board, notes, time and Undo after each. Open New and Cancel, then replace the puzzle.
7. Finish a puzzle. Check the result screen, reopen it and start a new one.
8. With a nearly full board, compare the time from tap to screen with a new board. It should not be noticeably slower. Leave the board alone. Expect at most one quiet repeat after five seconds and no further repaint. Over repeated visits check free internal and PSRAM bytes and largest blocks.
