#ifndef MOD_LAND_PLOTS_API_H
#define MOD_LAND_PLOTS_API_H

#include "Define.h"

class Creature;
class Player;

// The server side of the Nova addon: its requests and the pushes to it.
namespace LandPlots
{
    // Tells every player with the addon to fetch the plots again. World thread only.
    void NotifyPlotsChanged();

    // Open an addon window on the player's client.
    void OpenRegistry(Player* player, Creature* clerk);
    void OpenSign(Player* player, uint32 plotId);
    void OpenDeed(Player* player, uint32 plotId);
}

#endif
