# 15 Puzzle on Seeed Sticky

Open **Games → 15 Puzzle**. Look for the grid with a missing tile. Arrange 1 through 15 in reading order with the gap at bottom right.

Tap any tile in the same row or column as the gap. The tapped tile and every tile between it and the gap slide one space toward the gap. For example, tapping **3** in `_ 1 2 3` gives `1 2 3 _`. Each tap that slides tiles counts as one move. Tapping the gap or a tile in a different row and column does nothing.

**Undo** reverses the whole move. **New** asks before replacing the board. A win shows your moves and time. Return to Games or confirm a new puzzle.

The clock counts active play. The displayed time in minutes and seconds updates on entry and actions to avoid a screen refresh every second. Time spent away, asleep, in a new-puzzle confirmation or after a win is excluded. Undo keeps elapsed time. The [game idle refresh](sticky-2048.md#idle-display-refresh) is separate from timekeeping.

The game shuffles with legal moves, so every deal can be solved. The shuffle length says nothing about difficulty. Two alternating 44-byte records in `/.crosspoint/puzzle15-a.bin` and `/.crosspoint/puzzle15-b.bin` keep a single session on microSD. They include the board, moves, elapsed time and undo cell. The loader checks format, checksum, tile uniqueness, solvability and undo legality. If a read fails or the game cannot safely create a missing save file, it disables writes for that visit. After play, changes are saved after 1.5 seconds of quiet, on exit and before sleep. Sudden power loss can lose recent moves or time.

The version 1 record still stores the previous gap. Saves from the adjacent-only build resume with Undo intact. That older firmware rejects a save whose previous gap is two or three spaces away. It may load an earlier board or start over. On an active board, you can prepare for rollback by making a one-tile move or undoing the long slide, then returning to Games to save. The win screen has no Undo. If a long slide solved the puzzle, the older firmware cannot resume that win.

## Device checks

Try both Home layouts and each Games row after reading in each orientation. Check portrait and night mode, gap edges and the bottom row. Tap the gap and a diagonal tile. Expect no move or repaint. Try one, two and three tiles in both directions along a row and a column. Expect one immediate repaint and one move per legal tap. Leave, reopen, tap Undo and check that the entire line and move count return to their previous state. Check that time excludes the break. Repeat across sleep. Check the five-second idle repeat during a held touch and just before Back. Watch for lost or duplicated taps, negative flashes and recurring repaints. Check free internal and PSRAM bytes and largest blocks over repeated visits.
