-- Placeable items (spike). The ids are unused "Deprecated" items that the client already knows
-- from Item.dbc, so class, subclass, displayid and InventoryType are left as they are.
-- 42321 (Toss Bucket) gives the ground circle; the server never casts it.
UPDATE `item_template` SET `Quality` = 3, `Flags` = 0, `FlagsExtra` = 0, `BuyPrice` = 0, `SellPrice` = 0,
  `AllowableClass` = -1, `AllowableRace` = -1, `RequiredLevel` = 0, `maxcount` = 0, `stackable` = 1,
  `bonding` = 0, `spellid_1` = 42321, `spelltrigger_1` = 0, `spellcharges_1` = 0, `spellcooldown_1` = -1,
  `spellcategory_1` = 0, `spellcategorycooldown_1` = -1
WHERE `entry` IN (4579, 3503, 4486);
UPDATE `item_template` SET `name` = 'Folded Tent', `description` = 'Pitch it on your land.'
WHERE `entry` = 4579;
UPDATE `item_template` SET `name` = 'Farmhouse Blueprint', `description` = 'Build a house on your land.'
WHERE `entry` = 3503;
UPDATE `item_template` SET `name` = 'Smith''s Contract', `description` = 'Hire a smith to work on your land.'
WHERE `entry` = 4486;
-- Otherwise non-English clients show the old "Deprecated" names.
DELETE FROM `item_template_locale` WHERE `ID` IN (4579, 3503, 4486);

DELETE FROM `gameobject_template` WHERE `entry` IN (900200, 900201);
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `size`, `ScriptName`) VALUES
(900200, 10, 7211, 'Tent', 1, 'go_placeable_object'),
(900201, 14, 7465, 'Farmhouse', 1, '');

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
