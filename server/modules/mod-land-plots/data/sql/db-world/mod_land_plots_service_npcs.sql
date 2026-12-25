-- Placeable service NPCs besides the smith (900200).
DELETE FROM `creature_template` WHERE `entry` IN (900201, 900202);
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `unit_class`,
  `unit_flags`, `flags_extra`, `ScriptName`) VALUES
(900201, 'Hired Innkeeper', 'Drinks', 60, 60, 35, 1, 1, 2, 2, 'npc_placeable_innkeeper'),
(900202, 'Hired Porter', 'Travel', 60, 60, 35, 1, 1, 2, 2, 'npc_placeable_porter');
-- Models of Innkeeper Farley (295) and portal trainer Larimaine Purdue (2485), with her staff.
DELETE FROM `creature_template_model` WHERE `CreatureID` IN (900201, 900202);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
SELECT 900201, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 295 AND `Idx` = 0;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
SELECT 900202, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 2485 AND `Idx` = 0;
DELETE FROM `creature_equip_template` WHERE `CreatureID` IN (900201, 900202);
INSERT INTO `creature_equip_template` (`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`)
SELECT 900202, 1, `ItemID1`, `ItemID2`, `ItemID3` FROM `creature_equip_template` WHERE `CreatureID` = 2485 AND `ID` = 1;
