-- Static world data of mod-land-plots. Plots themselves are in the characters database
-- (mod_land_plot); the server derives their world markers from it.

-- Rows of the earlier generated version of this file.
DELETE FROM `gameobject` WHERE `guid` BETWEEN 6000000 AND 6000999 AND `id` BETWEEN 900100 AND 900199;
DELETE FROM `creature` WHERE `guid` BETWEEN 6000000 AND 6000999 AND `id` IN (900000, 900002);
DELETE FROM `gameobject_template` WHERE `entry` IN (900100, 900101, 900102);
DROP TABLE IF EXISTS `land_plot`;
DROP TABLE IF EXISTS `land_plot_beacon`;

-- The preview quests of earlier versions; the Nova addon draws plots on the world map now.
DELETE FROM `quest_template` WHERE `ID` BETWEEN 30000 AND 30099;
DELETE FROM `quest_template_addon` WHERE `ID` BETWEEN 30000 AND 30099;
DELETE FROM `quest_poi` WHERE `QuestID` BETWEEN 30000 AND 30099;
DELETE FROM `quest_poi_points` WHERE `QuestID` BETWEEN 30000 AND 30099;

-- The beacon's unit_flags: not attackable | not selectable.
DELETE FROM `creature_template` WHERE `entry` IN (900000, 900001, 900002);
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`,
  `unit_class`, `unit_flags`, `flags_extra`, `ScriptName`) VALUES
(900000, 'Land Registry Clerk', 'Land Registry', 60, 60, 35, 1, 1, 2, 2, 'npc_land_registry'),
(900002, 'Plot Beacon', '', 1, 1, 35, 0, 1, 33554434, 0, 'npc_land_beacon');

-- 11686 is the stock invisible model; the clerk borrows the look of a Stormwind auctioneer.
DELETE FROM `creature_template_model` WHERE `CreatureID` IN (900000, 900001, 900002);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
VALUES (900002, 0, 11686, 1, 1);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
SELECT 900000, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 8670 AND `Idx` = 0;

-- The sign of every plot; the server knows which plot each spawned sign belongs to.
DELETE FROM `gameobject_template` WHERE `entry` = 900100;
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `size`, `ScriptName`) VALUES
(900100, 10, 6134, 'Land Sign', 1, 'go_land_plot_sign');

-- The clerk inside Stormwind City.
INSERT INTO `creature` (`guid`, `id`, `map`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`)
VALUES (6000000, 900000, 0, -8925.247, 605.193, 99.52, 1.478, 120);

DELETE FROM `npc_text` WHERE `ID` IN (900000, 900001, 900002);

DELETE FROM `command` WHERE `name` IN ('plot where', 'plot list', 'plot show', 'plot hide', 'plot create',
  'plot point', 'plot undo', 'plot cancel', 'plot save', 'plot delete',
  'plot deed');
INSERT INTO `command` (`name`, `security`, `help`) VALUES
('plot where', 0, 'Syntax: .plot where. Shows your position and the plot you stand in.'),
('plot list', 0, 'Syntax: .plot list. Lists all plots.'),
('plot delete', 2, 'Syntax: .plot delete #id [force]. Removes a plot; force if it is owned or built on.');
