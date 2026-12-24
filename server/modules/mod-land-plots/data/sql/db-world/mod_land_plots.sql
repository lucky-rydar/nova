-- Static world data of mod-land-plots. Plots themselves are in the characters database
-- (mod_land_plot); the server derives their quest POI and world markers from it.

-- Rows of the earlier generated version of this file.
DELETE FROM `gameobject` WHERE `guid` BETWEEN 6000000 AND 6000999 AND `id` BETWEEN 900100 AND 900199;
DELETE FROM `creature` WHERE `guid` BETWEEN 6000000 AND 6000999 AND `id` IN (900000, 900002);
DELETE FROM `gameobject_template` WHERE `entry` IN (900100, 900101, 900102);
DELETE FROM `quest_poi` WHERE `QuestID` BETWEEN 30000 AND 30099;
DELETE FROM `quest_poi_points` WHERE `QuestID` BETWEEN 30000 AND 30099;
DROP TABLE IF EXISTS `land_plot`;
DROP TABLE IF EXISTS `land_plot_beacon`;

-- One preview quest per plot slot. The 3.3.5 client draws an area only for a quest with a
-- countable objective, hence the kill requirement for a creature that is never spawned.
-- QuestSortID -284 is the "Special" quest log header, as plots can be in any zone.
DELETE FROM `quest_template` WHERE `ID` BETWEEN 30000 AND 30099;
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `Flags`, `AllowableRaces`,
  `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`,
  `RequiredNpcOrGoCount1`, `ObjectiveText1`)
SELECT 30000 + `tens`.`n` * 10 + `ones`.`n`, 2, 1, 1, -284, 0, 0,
  CONCAT('Land Map #', `tens`.`n` * 10 + `ones`.`n` + 1), 'View this land on your world map.',
  'This is a land registry map, not a real quest. Abandon it when you are done looking.', '', '', 900001, 1,
  'Plot marked on your map'
FROM (SELECT 0 AS `n` UNION ALL SELECT 1 UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4
  UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8 UNION ALL SELECT 9) AS `tens`
CROSS JOIN (SELECT 0 AS `n` UNION ALL SELECT 1 UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4
  UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8 UNION ALL SELECT 9) AS `ones`;

-- SpecialFlags 2 (exploration/event) keeps the quest from completing by itself.
DELETE FROM `quest_template_addon` WHERE `ID` BETWEEN 30000 AND 30099;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`)
SELECT `ID`, 2 FROM `quest_template` WHERE `ID` BETWEEN 30000 AND 30099;

-- The beacon's unit_flags: not attackable | not selectable.
DELETE FROM `creature_template` WHERE `entry` IN (900000, 900001, 900002);
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`,
  `unit_class`, `unit_flags`, `flags_extra`, `ScriptName`) VALUES
(900000, 'Land Registry Clerk', 'Land Registry', 60, 60, 35, 1, 1, 2, 2, 'npc_land_registry'),
(900001, 'Land Map Marker', '', 1, 1, 35, 0, 1, 2, 0, ''),
(900002, 'Plot Beacon', '', 1, 1, 35, 0, 1, 33554434, 0, 'npc_land_beacon');

-- 11686 is the stock invisible model; the others borrow the look of a Stormwind auctioneer.
DELETE FROM `creature_template_model` WHERE `CreatureID` IN (900000, 900001, 900002);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
VALUES (900002, 0, 11686, 1, 1);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
SELECT 900000, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 8670 AND `Idx` = 0;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`)
SELECT 900001, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 8670 AND `Idx` = 0;

-- The sign of every plot; the server knows which plot each spawned sign belongs to.
DELETE FROM `gameobject_template` WHERE `entry` = 900100;
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `size`, `ScriptName`) VALUES
(900100, 10, 6134, 'Land Sign', 1, 'go_land_plot_sign');

-- The clerk inside Stormwind City.
INSERT INTO `creature` (`guid`, `id`, `map`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`)
VALUES (6000000, 900000, 0, -8925.247, 605.193, 99.52, 1.478, 120);

DELETE FROM `npc_text` WHERE `ID` IN (900000, 900001, 900002);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `Probability0`) VALUES
(900000, 'Welcome to the Land Registry. Which plot interests you?',
  'Welcome to the Land Registry. Which plot interests you?', 1),
(900001, 'This land is for sale.', 'This land is for sale.', 1),
(900002, 'This land has an owner.', 'This land has an owner.', 1);

DELETE FROM `command` WHERE `name` IN ('plot where', 'plot list', 'plot show', 'plot hide', 'plot create',
  'plot point', 'plot undo', 'plot cancel', 'plot save', 'plot delete',
  'plot deed');
INSERT INTO `command` (`name`, `security`, `help`) VALUES
('plot where', 0, 'Syntax: .plot where. Shows your position and the plot you stand in.'),
('plot list', 0, 'Syntax: .plot list. Lists all plots.'),
('plot show', 0, 'Syntax: .plot show #id. Marks a plot on your world map.'),
('plot hide', 0, 'Syntax: .plot hide. Removes all land maps from your quest log.'),
('plot create', 2, 'Syntax: .plot create $name. Starts a new plot draft.'),
('plot point', 2, 'Syntax: .plot point. Adds a corner of the draft where you stand.'),
('plot undo', 2, 'Syntax: .plot undo. Removes the last corner of the draft.'),
('plot cancel', 2, 'Syntax: .plot cancel. Discards the draft.'),
('plot save', 2, 'Syntax: .plot save. Checks the draft and makes it a plot.'),
('plot delete', 2, 'Syntax: .plot delete #id [force]. Removes a plot; force if it is owned or built on.'),
('plot deed', 2, 'Syntax: .plot deed #id. Gives the selected player a new deed, voiding the old one.');
