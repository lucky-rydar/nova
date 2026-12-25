#ifndef MOD_LAND_PLOTS_BUILD_H
#define MOD_LAND_PLOTS_BUILD_H

#include "Define.h"
#include "ObjectGuid.h"

class Player;

namespace LandPlots
{
    // Plot of a spawned placed object, or 0.
    [[nodiscard]] uint32 GetPlacedPlotId(ObjectGuid guid);
    // Takes a placed object back into the bags of the deed holder (or a GM in GM mode).
    void PickUpPlaced(Player* player, ObjectGuid guid);
    [[nodiscard]] uint32 CountPlotObjects(uint32 plotId);
    // Removes everything built on a deleted plot.
    void RemovePlotObjects(uint32 plotId);
}

#endif
