-- Placeable items and the Builder's Hammer. The ids are unused items that the client already
-- knows from Item.dbc, so class, subclass, displayid (the icon) and InventoryType are left as
-- they are. 42321 (Toss Bucket) gives the ground circle; the server never casts it.
UPDATE `item_template` SET `Quality` = 3, `Flags` = 0, `FlagsExtra` = 0, `BuyPrice` = 0, `SellPrice` = 0,
  `AllowableClass` = -1, `AllowableRace` = -1, `RequiredLevel` = 0, `RequiredSkill` = 0, `RequiredSkillRank` = 0,
  `requiredspell` = 0, `RequiredReputationFaction` = 0, `maxcount` = 0, `stackable` = 1, `bonding` = 0,
  `startquest` = 0, `area` = 0, `Map` = 0, `duration` = 0, `HolidayId` = 0, `ScriptName` = '',
  `spellid_1` = 42321, `spelltrigger_1` = 0, `spellcharges_1` = 0, `spellcooldown_1` = -1,
  `spellcategory_1` = 0, `spellcategorycooldown_1` = -1, `spellid_2` = 0, `spellid_3` = 0, `spellid_4` = 0,
  `spellid_5` = 0
WHERE `entry` IN (4579, 3503, 4486, 42590, 32618, 32551, 32553, 45029,
  32554, 32555, 32552, 5438, 23418, 23364, 41749, 4618);
UPDATE `item_template` SET `maxcount` = 1 WHERE `entry` = 4618;

UPDATE `item_template` SET `name` = 'Folded Tent', `description` = 'Pitch it on your land.'
WHERE `entry` = 4579;
UPDATE `item_template` SET `name` = 'Farmhouse Blueprint', `description` = 'Build a house on your land.'
WHERE `entry` = 3503;
UPDATE `item_template` SET `name` = 'Smith''s Contract', `description` = 'Hire a smith to work on your land.'
WHERE `entry` = 4486;
UPDATE `item_template` SET `name` = 'Innkeeper''s Contract', `description` = 'Invite an innkeeper to your land.'
WHERE `entry` = 42590;
UPDATE `item_template` SET `name` = 'Porter''s Contract', `description` = 'Station a porter on your land.'
WHERE `entry` = 32618;
UPDATE `item_template` SET `name` = 'Crated Table', `description` = 'Set it up on your land.'
WHERE `entry` = 32551;
UPDATE `item_template` SET `name` = 'Crated Chair', `description` = 'Set it up on your land.'
WHERE `entry` = 32553;
UPDATE `item_template` SET `name` = 'Crated Bench', `description` = 'Set it up on your land.'
WHERE `entry` = 45029;
UPDATE `item_template` SET `name` = 'Crated Bed', `description` = 'Set it up on your land.'
WHERE `entry` = 32554;
UPDATE `item_template` SET `name` = 'Crated Bookshelf', `description` = 'Set it up on your land.'
WHERE `entry` = 32555;
UPDATE `item_template` SET `name` = 'Storage Crate', `description` = 'Set it up on your land.'
WHERE `entry` = 32552;
UPDATE `item_template` SET `name` = 'Small Barrel', `description` = 'Set it up on your land.'
WHERE `entry` = 5438;
UPDATE `item_template` SET `name` = 'Campfire Kit', `description` = 'A fire to cook at, on your land.'
WHERE `entry` = 23418;
UPDATE `item_template` SET `name` = 'Lamp Post', `description` = 'Light up your land.'
WHERE `entry` = 23364;
UPDATE `item_template` SET `name` = 'Festive Banner', `description` = 'Fly it on your land.'
WHERE `entry` = 41749;
UPDATE `item_template` SET `name` = 'Builder''s Hammer', `description` = 'Moves what you chose in the deed menu.'
WHERE `entry` = 4618;
-- Otherwise non-English clients show the old names.
DELETE FROM `item_template_locale` WHERE `ID` IN (4579, 3503, 4486, 42590, 32618, 32551, 32553, 45029,
  32554, 32555, 32552, 5438, 23418, 23364, 41749, 4618);

DELETE FROM `npc_text` WHERE `ID` = 900210;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `Probability0`) VALUES
(900210, 'What is built on this land:', 'What is built on this land:', 1);

-- Displays that stock data spawns. Chairs and benches (type 7): Data0 seats, Data1 height.
-- Campfire (type 8): spell focus 4 (cooking fire) within 10 yards.
DELETE FROM `gameobject_template` WHERE `entry` BETWEEN 900200 AND 900211;
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `size`, `Data0`, `Data1`, `ScriptName`) VALUES
(900200, 10, 7211, 'Tent', 1, 0, 0, 'go_placeable_object'),
(900201, 14, 7465, 'Farmhouse', 1, 0, 0, ''),
(900202, 5, 221, 'Table', 1, 0, 0, ''),
(900203, 7, 39, 'Chair', 1, 1, 1, ''),
(900204, 7, 603, 'Bench', 1, 4, 2, ''),
(900205, 5, 392, 'Bed', 0.86, 0, 0, ''),
(900206, 5, 188, 'Bookshelf', 1, 0, 0, ''),
(900207, 5, 31, 'Crate', 1, 0, 0, ''),
(900208, 5, 32, 'Barrel', 1, 0, 0, ''),
(900209, 8, 192, 'Campfire', 1, 4, 10, ''),
(900210, 5, 8091, 'Lamp Post', 1, 0, 0, ''),
(900211, 5, 6091, 'Banner', 1, 0, 0, '');

DELETE FROM `creature_template` WHERE `entry` = 900200;
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `unit_class`,
  `unit_flags`, `flags_extra`, `ScriptName`) VALUES
(900200, 'Hired Smith', 'Repairs', 60, 60, 35, 1, 1, 2, 2, 'npc_placeable_smith');
-- Model and hammer of Smith Argus in Goldshire.
DELETE FROM `creature_template_model` WHERE `CreatureID` = 900200;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
SELECT 900200, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 514 AND `Idx` = 0;
DELETE FROM `creature_equip_template` WHERE `CreatureID` = 900200;
INSERT INTO `creature_equip_template` (`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`)
SELECT 900200, 1, `ItemID1`, `ItemID2`, `ItemID3` FROM `creature_equip_template` WHERE `CreatureID` = 514 AND `ID` = 1;

DELETE FROM `command` WHERE `name` IN ('placed pickup', 'plot items');
INSERT INTO `command` (`name`, `security`, `help`) VALUES
('placed pickup', 0, 'Syntax: .placed pickup\nTakes back the nearest object built on your plot.'),
('plot items', 2, 'Syntax: .plot items\nLists the ids of the items that can be built on a plot.');

-- Some old ids are currency tokens or profession goods; ours must stay in ordinary bags.
UPDATE `item_template` SET `BagFamily` = 0
WHERE `entry` IN (4579, 3503, 4486, 42590, 32618, 32551, 32553, 45029, 32554, 32555, 32552, 5438, 23418, 23364, 41749,
  4618);
