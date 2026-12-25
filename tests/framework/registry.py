"""The Land Registry Clerk in Stormwind, where plots are bought."""
CLERK_ENTRY = 900000
CLERK_SPOT = (0, -8925.0, 607.0, 99.52)    # map, x, y, z next to the clerk


def open_registry(player):
    """Puts the player next to the clerk and right clicks him."""
    player.teleport(*CLERK_SPOT)
    player.nova("HELLO")
    player.talk_to(CLERK_ENTRY)
    assert player.wait_push("OPEN")[2] == "registry"
