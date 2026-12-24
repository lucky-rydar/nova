# Ownership, building, service NPCs (agreed 2026-12-24)

No owner-set prices or commissions, no goods trading, no dungeon loot, no conquest, no quest log filtering.

## Ownership
- Deed = one item entry per plot slot (slot = quest_id - 30000), ids in deed-item-ids.txt (index = slot).
  Name "Deed: <plot name>". Unbound, not stackable, no sell price.
- Only the item instance recorded for the plot is valid. Copies and old deeds are void.
- Bought for gold (LandPlots.Price*) at the Land Registry Clerk, with a confirmation. Money, item and record are
  saved in one transaction. The Builder's Hammer is given with it; the clerk hands out a new one if lost.
- Holder = the character with the deed in bags or bank. In mail, auction or guild bank the plot is frozen.
- Deed destroyed (its item_instance is gone and no online player has it) -> plot is for sale again.
  Never release a deed that may merely be unsaved.
- `.plot deed <id>` (GM): gives a fresh deed for free, voiding the old one. `.plot delete <id>` refuses for an
  owned or built-on plot unless `.plot delete <id> force`.

## Building
- Objects belong to the plot, not to a character; they pass with the deed and survive restarts.
- Only the deed holder places, moves, rotates and picks up (GM in GM mode may too).
- Placing removes the item and inserts the record in one transaction; picking up is the reverse. No dupes.
- The whole footprint (radius per object) must lie inside the plot. Object limit per plot in config.
- Right click the deed: menu with the placed objects (paged), each with move, rotate left/right, pick up.
  "Move" selects the object; then the Builder's Hammer shows the circle and the click moves it.
- Items: tent, house, smith, innkeeper, porter and a set of furniture. GMs add them with `.additem`;
  `.plot items` (GM) lists ids.

## Service NPCs
- Smith (creature 900200): normal repair. Innkeeper (900201): a long free buff. Porter (900202): free teleport
  to the faction capital.
- Anyone may use them; while the plot is frozen they refuse. Their menu also offers "Pack up" to the deed holder.

## Status (2026-12-24)
Built. Checked in the client: purchase with deed and hammer, placing, deed menu, rotate, move, persistence over a
restart, all furniture, innkeeper, porter, pick up, release of a destroyed deed. Not checked: deed transfer by trade,
mail or auction, placement refusal at the border, smith repair, `.plot delete ... force`.
