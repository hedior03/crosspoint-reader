# Solitaire on Seeed Sticky

Open **Games → Solitaire**. This downstream prototype uses portrait, draw-one Klondike and unlimited redeals. It shares the existing Games list with 2048.

- The four foundations at the upper left are hearts, diamonds, spades and clubs. Outlined suits are red. Solid suits are black. Start with an Ace and build up to King in the same suit.
- Tap the striped stock at the upper right to turn one card onto the waste beside it. The number shows how many remain. Tap **Redeal** when the stock runs out. Only the top waste card is available.
- Tap a visible face-up card to select it and the run below it. To start from the waste or a foundation, tap its top card. Thick borders show what will move. Card backs and spaces around the cards cannot start a move.
- A short black bar marks each legal destination. Tap anywhere in a marked column, including below the last card, to place your selection on the next higher rank of the opposite color. Only Kings can fill empty columns. For a single card that can go up, tap anywhere across the four foundations or their label. The card goes to its own suit.
- A newly uncovered card turns up automatically. Striped backs show each hidden card. Very long columns compress the backs and switch to a count when necessary. Empty slots have dashed outlines.
- Double tap the same card or the same starting rank of a run within 450 ms to move it once. The interval is measured between releases. Builds can set `SOLITAIRE_DOUBLE_TAP_MS` from 200 to 800. A legal foundation takes priority, even for high ranks. Otherwise the first legal column from the left wins. Moving a whole King column to another empty slot is skipped. The shortcut cannot predict future moves. Use Undo if a card was still useful.
- Tap the exact source again after the double-tap interval to cancel. An invalid tap, including a different rank in the same column, keeps the selection and move count but cancels the double-tap shortcut. The next tap on the selected source deselects it even within 450 ms. You can return a foundation top to a legal tableau column.
- When all tableau cards are face up and the stock is empty, Solitaire tries finishing on a copy of the deal. If every remaining card can go directly to a foundation, it moves one card at a time, at least 400 ms apart, checking columns from left to right and then the top of the waste. A blocked waste leaves the deal in your hands.
- Touch anywhere to stop. A tap on an active control also performs its usual action. **Undo** stops the finish and reverses just the last move. Another legal move or reopening the deal starts a fresh check. Back and sleep save the current board.
- **Undo** reverses one move, including a draw, redeal or automatic flip. **New** asks before replacing a deal. Completing all four suits offers **Undo** or **New Game**.
- **« Games** saves and returns. Reopening restores the deal and one undo. A selection or pending confirmation is temporary.

**No legal card moves** means no exposed run, foundation top or reachable draw-one waste card can move. **No obvious moves** is a hint when only returns from foundations or moving whole King columns between empty slots remain. Neither message declares the game unsolvable. Tap **View board** to dismiss and keep the deal and Undo. **New Game** still asks for confirmation.

The activity checkpoints a changed deal after 1.5 seconds, on exit and before sleep. It alternates two 168-byte records in `/.crosspoint/solitaire-a.bin` and `/.crosspoint/solitaire-b.bin` on microSD. Resume checks the version, CRC, pile bounds, all 52 cards and exposed runs. It falls back to the older valid record or deals again if neither is usable. A read error disables writes for the visit. A failed checkpoint shows a save warning. Power loss can discard changes since the last successful save.

## Verification

Run `bash test/sticky_games/run_host_tests.sh` on the host. A human should also check the following on Sticky.

1. Try both Home layouts and all three Games rows. Return to Games and then Home. Check the selected row, the Games icon and the Home gesture. Check Toolkit still opens separately.
2. After using the reader in portrait, inverted portrait and both landscape orientations, open Solitaire. Check portrait alignment, night mode, touch at both screen edges and the bottom card of a tall column. Check that the status line and count badges stay readable.
3. Move part of a run such as 6♦, 5♣, 4♥ onto 7♠. Try an illegal target first and expect no repaint or change to the selection. Then tap below the 7♠ or on its hidden cards. Try a second tap on the same rank near the double-tap threshold. Check a legal Ace moves to its own suit even if you tap the opposite end of the foundations. Undo the move and check any newly exposed card turns back over.
4. With all cards exposed and the stock empty, watch each remaining card move once. Try Undo during the finish and on the win dialog. Check the board stays put until your next move. Leave and reopen mid-finish to check resume.
5. Draw through a stock, redeal, undo and cancel a new deal. Check resume after Back, Home and sleep. Monitor internal and PSRAM free bytes and largest blocks over repeated visits. Watch for clipped cards, duplicate taps, failing saves or declining memory.
