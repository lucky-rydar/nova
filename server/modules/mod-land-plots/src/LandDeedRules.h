/*
 * The fixed pool of deed items, one per plot slot. Free of any AzerothCore
 * dependency, see tests/test_deed.cxx.
 */
#ifndef MOD_LAND_PLOTS_DEED_RULES_H
#define MOD_LAND_PLOTS_DEED_RULES_H

#include <array>
#include <cstdint>

namespace LandPlots
{
    constexpr std::uint32_t DEED_SLOTS = 100;
    // The plot slot is stored in mod_land_plot.quest_id as this plus the slot.
    constexpr std::uint32_t SLOT_COLUMN_BASE = 30000;

    // docs/deed-item-ids.txt, the index is the plot slot. The last id is the only one the client
    // considers wearable (Item.dbc), so it is used only when all other slots are taken.
    constexpr std::array<std::uint32_t, DEED_SLOTS> DEED_ITEMS =
    {
        2638, 3677, 4620, 18593, 1612, 2461, 3584, 3686, 3768, 4431,
        4839, 4927, 5365, 5372, 32550, 5417, 5436, 5449, 5559, 5564,
        5896, 6437, 6639, 6683, 13647, 13648, 13650, 13651, 13652, 13653,
        13655, 13657, 13658, 13659, 13660, 13661, 13683, 16024, 16068, 16069,
        16070, 16071, 16074, 16075, 16077, 16079, 16081, 16086, 16105, 16106,
        16107, 16108, 16109, 16182, 16183, 16188, 17122, 17163, 17824, 17825,
        17832, 17836, 17837, 17838, 17845, 17847, 17854, 17859, 17861, 18106,
        20364, 20739, 20740, 21628, 21629, 21630, 21631, 21632, 21633, 21634,
        21641, 21642, 21646, 21653, 21657, 21659, 21811, 21930, 21962, 21964,
        22933, 23086, 23325, 32543, 32544, 32545, 32546, 32547, 32549, 5378
    };

    // Slot of a deed item, or -1.
    constexpr int DeedSlot(std::uint32_t itemEntry)
    {
        for (std::uint32_t slot = 0; slot < DEED_SLOTS; ++slot)
            if (DEED_ITEMS[slot] == itemEntry)
                return static_cast<int>(slot);

        return -1;
    }
}

#endif
