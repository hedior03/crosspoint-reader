# Solitaire on Seeed Sticky

Open **Games → Solitaire**. This downstream prototype uses portrait, draw-one Klondike and unlimited redeals. It shares the existing Games list with 2048.

- The four foundations at the upper left are hearts, diamonds, spades and clubs. Outlined suits are red. Solid suits are black. Start with an Ace and build up to King in the same suit.
- Tap the striped stock at the upper right to turn one card onto the waste beside it. The number shows how many remain. Tap **Redeal** when the stock runs out. Only the top waste card is available.
- Tap an exposed rank to select it and every card below it. The thick borders show exactly what will move. Tap a different column to place the run on the next higher rank of the opposite color. Only Kings can fill empty columns. A newly uncovered card turns up automatically. Striped backs show each hidden card. Very long columns compress the backs and switch to a count when necessary. Empty slots have dashed outlines.
- Double tap the same card or run within 300 ms to move it once. A legal foundation takes priority, even for high ranks. Otherwise the first legal column from the left wins. Moving a whole King column to another empty slot is skipped. The shortcut cannot predict future moves. Use Undo if a card was still useful.
- A slow tap on the selected pile deselects it. An illegal destination leaves the selection and move count unchanged. You can return a foundation top to a legal tableau column.
- **Undo** reverses one move, including a draw, redeal or automatic flip. **New** asks before replacing a deal. Completing all four suits offers **Undo** or **New Game**.
- **« Games** saves and returns. Reopening restores the deal and one undo. A selection or pending confirmation is temporary.

**No legal card moves** means no exposed run, foundation top or reachable draw-one waste card can move. **No obvious moves** is a hint when only returns from foundations or moving whole King columns between empty slots remain. Neither message declares the game unsolvable. Tap **View board** to dismiss and keep the deal and Undo. **New Game** still asks for confirmation.

The activity checkpoints a changed deal after 1.5 seconds, on exit and before sleep. It alternates two 168-byte records in `/.crosspoint/solitaire-a.bin` and `/.crosspoint/solitaire-b.bin` on microSD. Resume checks the version, CRC, pile bounds, all 52 cards and exposed runs. It falls back to the older valid record or deals again if neither is usable. A read error disables writes for the visit. A failed checkpoint shows a save warning. Power loss can discard changes since the last successful save.

## Verification

Run `bash test/sticky_games/run_host_tests.sh` on the host. A human should also check the following on Sticky.

1. Try both Home layouts and all three Games rows. Return to Games and then Home. Check the selected row, the Games icon and the Home gesture. Check Toolkit still opens separately.
2. After using the reader in portrait, inverted portrait and both landscape orientations, open Solitaire. Check portrait alignment, night mode, touch at both screen edges and the bottom card of a tall column. Check that the status line and count badges stay readable.
3. Move part of a run such as 6♦, 5♣, 4♥ onto 7♠. Try an illegal target first. Expect no repaint or state change from the illegal tap. Undo the move and check any newly exposed card turns back over.
4. Draw through a stock, redeal, undo and cancel a new deal. Check resume after Back, Home and sleep. Monitor internal and PSRAM free bytes and largest blocks over repeated visits. Watch for clipped cards, duplicate taps, failing saves or declining memory.
