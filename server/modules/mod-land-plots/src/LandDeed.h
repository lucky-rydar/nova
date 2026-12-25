#ifndef MOD_LAND_PLOTS_DEED_H
#define MOD_LAND_PLOTS_DEED_H

#include "Define.h"
#include <set>
#include <string>

class Item;
class Player;

namespace LandPlots
{
    struct Plot;

    struct DeedResult
    {
        bool ok;
        std::string message;    // for the player
    };

    // True for every item entry of the deed pool, valid deed or not.
    [[nodiscard]] bool IsDeedItem(uint32 itemEntry);
    // The plot this very item instance owns, or 0 for a void deed (copy, old, plot deleted).
    [[nodiscard]] uint32 GetDeedPlotId(Item const* item);
    // The player has the valid deed of the plot in bags or bank.
    [[nodiscard]] bool HoldsDeed(Player* player, uint32 plotId);
    // Nobody holds the deed: unsold, in mail, on the auction house, in a guild bank.
    [[nodiscard]] bool IsPlotFrozen(uint32 plotId);
    // Sold plots whose deed somebody holds, read with one query. IsPlotFrozen for many plots.
    [[nodiscard]] std::set<uint32> GetCarriedDeedPlots();
    // Forgets the deed of a deleted plot. Call while the plot still exists.
    void ForgetDeed(uint32 plotId);

    // The plot has a valid deed somewhere, so it is not for sale.
    [[nodiscard]] bool IsPlotSold(uint32 plotId);
    // Reads the deed records and names the deed items, once the plots are loaded.
    void LoadDeeds();
    // Shows the plot's name on its deed item.
    void NameDeed(Plot const& plot);

    // The following change the world and must be called from the world thread (addon requests).
    DeedResult BuyPlot(Player* player, Plot const& plot);
    // A new deed for free, the old one becomes void.
    DeedResult GrantDeed(Player* player, Plot const& plot);
}

#endif
