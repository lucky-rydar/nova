#include "LandDeedRules.h"
#include "check.h"
#include <set>

using namespace LandPlots;

int main()
{
    std::set<std::uint32_t> const unique(DEED_ITEMS.begin(), DEED_ITEMS.end());
    CHECK(unique.size() == DEED_SLOTS);
    CHECK(unique.count(0) == 0);

    CHECK(DeedSlot(DEED_ITEMS[0]) == 0);
    CHECK(DeedSlot(DEED_ITEMS[DEED_SLOTS - 1]) == static_cast<int>(DEED_SLOTS) - 1);
    CHECK(DeedSlot(5378) == static_cast<int>(DEED_SLOTS) - 1);
    CHECK(DeedSlot(0) == -1);
    // Items of the placeable pool are not deeds.
    CHECK(DeedSlot(4579) == -1);

    return Report("deed");
}
