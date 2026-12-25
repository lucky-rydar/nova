-- Land deeds, one item per plot slot (docs/deed-item-ids.txt). The ids are unused items that the client
-- already knows from Item.dbc, so class, subclass, displayid and InventoryType are left as they are.
-- The server sets each name from the plot at runtime. 18282 (Dummy Spell, self target) only makes the
-- client send the use request on right click; the server never casts it.
UPDATE `item_template` SET `name` = 'Land Deed', `description` = 'Right-click to manage your land.',
  `Quality` = 4, `Flags` = 0, `FlagsExtra` = 0, `flagsCustom` = 0, `BuyCount` = 1, `BuyPrice` = 0,
  `SellPrice` = 0, `AllowableClass` = -1, `AllowableRace` = -1, `RequiredLevel` = 0, `RequiredSkill` = 0,
  `RequiredSkillRank` = 0, `requiredspell` = 0, `maxcount` = 0, `stackable` = 1, `bonding` = 0,
  `startquest` = 0, `PageText` = 0, `lockid` = 0, `duration` = 0, `area` = 0, `Map` = 0, `HolidayId` = 0,
  `spellid_1` = 18282, `spelltrigger_1` = 0, `spellcharges_1` = 0, `spellcooldown_1` = -1,
  `spellcategory_1` = 0, `spellcategorycooldown_1` = -1, `spellid_2` = 0, `ScriptName` = ''
WHERE `entry` IN (
  2638, 3677, 4620, 18593, 1612, 2461, 3584, 3686, 3768, 4431, 4839, 4927, 5365, 5372, 32550, 5417, 5436,
  5449, 5559, 5564, 5896, 6437, 6639, 6683, 13647, 13648, 13650, 13651, 13652, 13653, 13655, 13657, 13658,
  13659, 13660, 13661, 13683, 16024, 16068, 16069, 16070, 16071, 16074, 16075, 16077, 16079, 16081, 16086,
  16105, 16106, 16107, 16108, 16109, 16182, 16183, 16188, 17122, 17163, 17824, 17825, 17832, 17836, 17837,
  17838, 17845, 17847, 17854, 17859, 17861, 18106, 20364, 20739, 20740, 21628, 21629, 21630, 21631, 21632,
  21633, 21634, 21641, 21642, 21646, 21653, 21657, 21659, 21811, 21930, 21962, 21964, 22933, 23086, 23325,
  32543, 32544, 32545, 32546, 32547, 32549, 5378);

-- Otherwise non-English clients show the old "Deprecated" names.
DELETE FROM `item_template_locale` WHERE `ID` IN (
  2638, 3677, 4620, 18593, 1612, 2461, 3584, 3686, 3768, 4431, 4839, 4927, 5365, 5372, 32550, 5417, 5436,
  5449, 5559, 5564, 5896, 6437, 6639, 6683, 13647, 13648, 13650, 13651, 13652, 13653, 13655, 13657, 13658,
  13659, 13660, 13661, 13683, 16024, 16068, 16069, 16070, 16071, 16074, 16075, 16077, 16079, 16081, 16086,
  16105, 16106, 16107, 16108, 16109, 16182, 16183, 16188, 17122, 17163, 17824, 17825, 17832, 17836, 17837,
  17838, 17845, 17847, 17854, 17859, 17861, 18106, 20364, 20739, 20740, 21628, 21629, 21630, 21631, 21632,
  21633, 21634, 21641, 21642, 21646, 21653, 21657, 21659, 21811, 21930, 21962, 21964, 22933, 23086, 23325,
  32543, 32544, 32545, 32546, 32547, 32549, 5378);
