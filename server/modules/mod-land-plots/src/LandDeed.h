#ifndef MOD_LAND_PLOTS_DEED_H
#define MOD_LAND_PLOTS_DEED_H

#include "Define.h"

class Item;
class Player;

namespace LandPlots
{
    // True for every item entry of the deed pool, valid deed or not.
    [[nodiscard]] bool IsDeedItem(uint32 itemEntry);
    // The plot this very item instance owns, or 0 for a void deed (copy, old, plot deleted).
    [[nodiscard]] uint32 GetDeedPlotId(Item const* item);
    // The player has the valid deed of the plot in bags or bank.
    [[nodiscard]] bool HoldsDeed(Player* player, uint32 plotId);
    // Nobody holds the deed: unsold, in mail, on the auction house, in a guild bank.
    [[nodiscard]] bool IsPlotFrozen(uint32 plotId);
    // Forgets the deed of a deleted plot.
    void ForgetDeed(uint32 plotId);
}

#endif
