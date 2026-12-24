# Plan (agreed 2026-12-24)

## Decisions
- A plot is owned through a deed item: whoever has it in bags or bank owns the land.
  While the deed is in mail or on the auction house the plot is frozen. A destroyed
  deed returns the plot to the registry.
- Everything built on a plot passes to the new owner with the deed.
- Buildings, furniture and NPCs are items: right click, aim with the ground circle,
  place. Picking one up returns the item. The deed's menu lists placed objects with
  move / rotate / pick up.
- Items reuse unobtainable ("deprecated", test) item ids, because the client only
  has icons for ids it already knows.
- Service NPCs (owner sets a fee, part of it is burned): smith (repair), innkeeper
  (timed buff), porter (teleport to a city). No player vendors for goods for now.
- Admins create plots in game with GM commands.
- Conquest: only separate frontier territories in dangerous zones, without deeds.
- Dungeon loot for these items comes later; for now GMs add them by command.

## Order
1. Spike: renamed item, ground circle, placed tent/house and NPC.   <- now
2. In-game plot editor.                                             <- now
3. Deed, purchase, auction, management menu.
4. Objects as items.
5. Service NPCs.
6. Dungeon loot, conquest.
