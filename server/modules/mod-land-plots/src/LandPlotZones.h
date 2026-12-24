/*
 * WorldMapArea.dbc row id of every outdoor zone, which quest POI need. The server's
 * DBC store does not keep that id, so it is copied here from the client's 3.3.5a file.
 */
#ifndef MOD_LAND_PLOTS_ZONES_H
#define MOD_LAND_PLOTS_ZONES_H

#include <cstdint>

namespace LandPlots
{
    struct ZoneMapArea
    {
        std::uint32_t mapId;
        std::uint32_t zoneId;
        std::uint32_t worldMapAreaId;
    };

    constexpr ZoneMapArea ZONE_MAP_AREAS[] =
    {
        {   0,    1,  27 },   // DunMorogh
        {   0,    3,  17 },   // Badlands
        {   0,    4,  19 },   // BlastedLands
        {   0,    8,  38 },   // SwampOfSorrows
        {   0,   10,  34 },   // Duskwood
        {   0,   11,  40 },   // Wetlands
        {   0,   12,  30 },   // Elwynn
        {   0,   28,  22 },   // WesternPlaguelands
        {   0,   33,  37 },   // Stranglethorn
        {   0,   36,  15 },   // Alterac
        {   0,   38,  35 },   // LochModan
        {   0,   40,  39 },   // Westfall
        {   0,   41,  32 },   // DeadwindPass
        {   0,   44,  36 },   // Redridge
        {   0,   45,  16 },   // Arathi
        {   0,   46,  29 },   // BurningSteppes
        {   0,   47,  26 },   // Hinterlands
        {   0,   51,  28 },   // SearingGorge
        {   0,   85,  20 },   // Tirisfal
        {   0,  130,  21 },   // Silverpine
        {   0,  139,  23 },   // EasternPlaguelands
        {   0,  267,  24 },   // Hilsbrad
        {   0, 1497, 382 },   // Undercity
        {   0, 1519, 301 },   // Stormwind
        {   0, 1537, 341 },   // Ironforge
        {   1,   14,   4 },   // Durotar
        {   1,   15, 141 },   // Dustwallow
        {   1,   16, 181 },   // Aszhara
        {   1,   17,  11 },   // Barrens
        {   1,  141,  41 },   // Teldrassil
        {   1,  148,  42 },   // Darkshore
        {   1,  215,   9 },   // Mulgore
        {   1,  331,  43 },   // Ashenvale
        {   1,  357, 121 },   // Feralas
        {   1,  361, 182 },   // Felwood
        {   1,  400,  61 },   // ThousandNeedles
        {   1,  405, 101 },   // Desolace
        {   1,  406,  81 },   // StonetalonMountains
        {   1,  440, 161 },   // Tanaris
        {   1,  490, 201 },   // UngoroCrater
        {   1,  493, 241 },   // Moonglade
        {   1,  618, 281 },   // Winterspring
        {   1, 1377, 261 },   // Silithus
        {   1, 1637, 321 },   // Ogrimmar
        {   1, 1638, 362 },   // ThunderBluff
        {   1, 1657, 381 },   // Darnassis
        { 530, 3430, 462 },   // EversongWoods
        { 530, 3433, 463 },   // Ghostlands
        { 530, 3483, 465 },   // Hellfire
        { 530, 3487, 480 },   // SilvermoonCity
        { 530, 3518, 477 },   // Nagrand
        { 530, 3519, 478 },   // TerokkarForest
        { 530, 3520, 473 },   // ShadowmoonValley
        { 530, 3521, 467 },   // Zangarmarsh
        { 530, 3522, 475 },   // BladesEdgeMountains
        { 530, 3523, 479 },   // Netherstorm
        { 530, 3524, 464 },   // AzuremystIsle
        { 530, 3525, 476 },   // BloodmystIsle
        { 530, 3557, 471 },   // TheExodar
        { 530, 3703, 481 },   // ShattrathCity
        { 530, 4080, 499 },   // Sunwell
        { 571,   65, 488 },   // Dragonblight
        { 571,   66, 496 },   // ZulDrak
        { 571,   67, 495 },   // TheStormPeaks
        { 571,  210, 492 },   // IcecrownGlacier
        { 571,  394, 490 },   // GrizzlyHills
        { 571,  495, 491 },   // HowlingFjord
        { 571, 2817, 510 },   // CrystalsongForest
        { 571, 3537, 486 },   // BoreanTundra
        { 571, 3711, 493 },   // SholazarBasin
        { 571, 4197, 501 },   // LakeWintergrasp
        { 571, 4395, 504 },   // Dalaran
        { 571, 4742, 541 },   // HrothgarsLanding
        { 609, 4298, 502 },   // ScarletEnclave
    };

    // 0 if the zone has no world map.
    inline std::uint32_t FindWorldMapArea(std::uint32_t mapId, std::uint32_t zoneId)
    {
        for (ZoneMapArea const& area : ZONE_MAP_AREAS)
            if (area.mapId == mapId && area.zoneId == zoneId)
                return area.worldMapAreaId;

        return 0;
    }
}

#endif
