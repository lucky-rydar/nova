-- Everything that can be built on a plot. To remove one, delete its rows here and apply.
-- Items are unused ids the client already knows from Item.dbc (the icon comes from there).
-- 42321 (Toss Bucket) gives the ground circle; the server never casts it.
CREATE TABLE IF NOT EXISTS `mod_land_placeable` (
  `item_id` INT UNSIGNED NOT NULL,
  `creature` TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `entry` INT UNSIGNED NOT NULL,
  `radius` FLOAT NOT NULL,
  `name` VARCHAR(64) NOT NULL,
  PRIMARY KEY (`item_id`)
);
DELETE FROM `mod_land_placeable`;
INSERT INTO `mod_land_placeable` (`item_id`, `creature`, `entry`, `radius`, `name`) VALUES
(4486, 1, 900200, 1.0, 'smith'),
(42590, 1, 900201, 1.0, 'innkeeper'),
(32618, 1, 900202, 1.0, 'porter'),
(4579, 0, 900200, 4.5, 'tent'),
(3503, 0, 900201, 10.0, 'farmhouse'),
(32551, 0, 900202, 2.0, 'table'),
(32553, 0, 900203, 1.0, 'chair'),
(45029, 0, 900204, 2.0, 'bench'),
(32554, 0, 900205, 3.0, 'bed'),
(32555, 0, 900206, 1.5, 'bookshelf'),
(32552, 0, 900207, 1.0, 'crate'),
(5438, 0, 900208, 0.5, 'barrel'),
(23418, 0, 900209, 1.5, 'campfire'),
(23364, 0, 900210, 1.5, 'lamp post'),
(41749, 0, 900211, 1.5, 'banner'),
(16076, 0, 900212, 9.6, 'Duskwood Farmhouse'),
(16078, 0, 900213, 9.6, 'Redridge Farmhouse'),
(16080, 0, 900214, 9.6, 'Old Farmhouse'),
(16173, 0, 900215, 23.8, 'Two-Story House'),
(16174, 0, 900216, 19.0, 'Northern Townhouse'),
(16177, 0, 900219, 14.0, 'Tauren Smoke Hut'),
(16178, 0, 900220, 18.6, 'Barn'),
(16179, 0, 900221, 18.6, 'Redridge Barn'),
(16180, 0, 900222, 12.8, 'Stable'),
(16181, 0, 900223, 12.8, 'Redridge Stable'),
(16184, 0, 900224, 28.1, 'Blacksmith Shop'),
(16185, 0, 900225, 32.8, 'Lumber Mill'),
(16186, 0, 900226, 32.8, 'Old Lumber Mill'),
(16187, 0, 900227, 31.2, 'Redridge Chapel'),
(17910, 0, 900228, 31.2, 'Duskwood Chapel'),
(21274, 0, 900230, 29.2, 'Orc Zeppelin House'),
(21636, 0, 900231, 53.8, 'Orc Barracks'),
(21637, 0, 900232, 31.7, 'Orc Great Hall'),
(21638, 0, 900233, 16.8, 'Orc Forge Hall'),
(21643, 0, 900234, 19.9, 'Orc Kennel'),
(21644, 0, 900235, 15.8, 'Orc Tower'),
(21649, 0, 900236, 41.5, 'Guard Tower'),
(21655, 0, 900237, 21.9, 'Northern Keep Tower'),
(21656, 0, 900238, 52.1, 'Druid Tower'),
(21658, 0, 900239, 10.8, 'Moonwell'),
(21660, 0, 900240, 17.0, 'Titan Spire'),
(21661, 0, 900241, 24.6, 'Titan Tower'),
(21662, 0, 900242, 14.2, 'Stone Wall'),
(22045, 0, 900243, 14.9, 'Stone Gate'),
(16102, 0, 900244, 42.2, 'Fortress Tower'),
(16103, 0, 900245, 10.5, 'Wall End'),
(17889, 0, 900246, 17.6, 'Town Wall'),
(17890, 0, 900247, 37.4, 'Town Gate'),
(22026, 0, 900248, 22.6, 'Orc Gate'),
(22027, 0, 900249, 27.7, 'Dark Portal'),
(823, 0, 900250, 5.5, 'Sandstone Tower'),
(900, 0, 900251, 42.9, 'Small Dock'),
(902, 0, 900252, 11.0, 'Landing Pad'),
(903, 0, 900253, 58.6, 'Passenger Ship'),
(842, 0, 900254, 50.6, 'Pirate Ship'),
(1042, 0, 900255, 46.5, 'Zeppelin'),
(1043, 0, 900256, 61.4, 'Druid Great Tent'),
(1690, 0, 900259, 38.3, 'Giant Totem'),
(2412, 0, 900260, 6.9, 'Festival Food Tent'),
(1693, 0, 900261, 4.6, 'Hunting Tent'),
(1694, 0, 900262, 4.9, 'Open Festival Tent'),
(1695, 0, 900263, 5.1, 'Orc Tent'),
(956, 0, 900264, 7.8, 'Large Orc Tent'),
(958, 0, 900265, 6.1, 'Durotar Tent'),
(960, 0, 900266, 3.2, 'Goblin Tent'),
(5450, 0, 900267, 3.3, 'Excavation Tent'),
(5453, 0, 900268, 0.9, 'Armchair'),
(5454, 0, 900269, 0.8, 'High-Backed Chair'),
(1940, 0, 900270, 1.3, 'Dwarven Chair'),
(2071, 0, 900271, 1.5, 'Stormwind Bench'),
(3773, 0, 900272, 2.5, 'Elven Bench'),
(898, 0, 900273, 0.8, 'Dalaran Chair'),
(1692, 0, 900274, 3.8, 'Warchief Throne'),
(1014, 0, 900275, 3.8, 'Iron Throne'),
(1915, 0, 900276, 1.1, 'Small Inn Table'),
(3746, 0, 900277, 2.1, 'Duskwood Table'),
(4573, 0, 900278, 2.1, 'Ornate Dwarven Table'),
(5228, 0, 900279, 2.3, 'Grand Table'),
(5407, 0, 900280, 1.2, 'Round Table'),
(3504, 0, 900281, 3.4, 'War Map Table'),
(4427, 0, 900282, 0.5, 'Treasure Chest'),
(4452, 0, 900283, 0.8, 'Golden Chest'),
(5171, 0, 900284, 0.6, 'Iron Chest'),
(2322, 0, 900285, 2.6, 'Bunk Bed'),
(2323, 0, 900286, 2.5, 'Duskwood Bed'),
(3624, 0, 900287, 1.1, 'Wardrobe'),
(3881, 0, 900288, 0.9, 'Elven Dresser'),
(27774, 0, 900289, 1.4, 'Tall Bookshelf'),
(27811, 0, 900290, 1.2, 'Dwarven Wardrobe'),
(807, 0, 900291, 1.5, 'Blue Rug'),
(1654, 0, 900292, 1.3, 'Tauren Rug'),
(741, 0, 900293, 8.2, 'Long Rug'),
(786, 0, 900294, 1.4, 'Small Brazier'),
(8589, 0, 900295, 1.2, 'Iron Brazier'),
(8590, 0, 900296, 1.4, 'Tall Brazier'),
(41605, 0, 900297, 1.3, 'Stormwind Brazier'),
(41606, 0, 900298, 0.5, 'Standing Torch'),
(1078, 0, 900299, 2.6, 'Scarlet Brazier'),
(3507, 0, 900300, 1.1, 'Alliance Lantern'),
(8164, 0, 900302, 0.5, 'Wall Lamp'),
(2793, 0, 900303, 2.1, 'Tauren Lamp Post'),
(1128, 0, 900304, 0.8, 'Anvil'),
(761, 0, 900305, 2.4, 'Great Forge'),
(3878, 0, 900306, 5.7, 'Smelting Forge'),
(3519, 0, 900308, 2.8, 'Runeforge'),
(784, 0, 900309, 1.0, 'Cauldron'),
(1527, 0, 900310, 0.8, 'Cooking Pot'),
(1649, 0, 900311, 0.5, 'Alchemy Cauldron'),
(1995, 0, 900312, 0.8, 'Beer Keg'),
(1698, 0, 900313, 0.7, 'Weapon Rack'),
(1704, 0, 900314, 0.6, 'Haystack'),
(2060, 0, 900315, 2.7, 'Hay Bale'),
(2462, 0, 900316, 1.0, 'Weapon Crate'),
(1268, 0, 900317, 0.5, 'Fireworks Barrel'),
(11443, 0, 900318, 0.7, 'Mailbox'),
(4889, 0, 900319, 0.9, 'Elven Fountain'),
(1924, 0, 900320, 8.1, 'Grand Fountain'),
(3441, 0, 900321, 3.2, 'Stone Well'),
(6213, 0, 900322, 5.2, 'Lion Statue'),
(28117, 0, 900323, 1.3, 'Eagle Statue'),
(3705, 0, 900324, 2.3, 'Serpent Statue'),
(1321, 0, 900325, 3.0, 'Uther Statue'),
(4418, 0, 900326, 8.2, 'Owl Statue'),
(1533, 0, 900327, 3.8, 'Dwarven Statue'),
(1691, 0, 900329, 6.9, 'Gypsy Wagon'),
(1269, 0, 900330, 5.4, 'Westfall Wagon'),
(1165, 0, 900331, 14.4, 'Festival Wagon'),
(5041, 0, 900332, 14.4, 'Loaded Wagon'),
(1125, 0, 900333, 17.9, 'Carnival Wagon'),
(1016, 0, 900334, 4.3, 'Hay Cart'),
(1638, 0, 900335, 8.6, 'Siege Wagon'),
(4578, 0, 900336, 0.5, 'Fence Post'),
(894, 0, 900337, 3.8, 'Orc Fence'),
(3501, 0, 900338, 0.5, 'Gate Post'),
(4475, 0, 900339, 7.5, 'Ancient Gate'),
(3513, 0, 900341, 2.2, 'Silverleaf Bush'),
(2191, 0, 900342, 1.2, 'Peacebloom'),
(883, 0, 900343, 1.5, 'Mushrooms'),
(3410, 0, 900344, 1.1, 'Rose Bush'),
(527, 0, 900345, 1.5, 'Tiger Lily'),
(734, 0, 900346, 1.8, 'Berry Bush'),
(3338, 0, 900347, 0.5, 'Holiday Tree'),
(1672, 0, 900348, 1.4, 'Summer Banner'),
(1115, 0, 900349, 0.5, 'Alliance Banner'),
(4523, 0, 900350, 0.5, 'Horde Banner'),
(877, 0, 900351, 1.1, 'Elven Banner'),
(5531, 0, 900352, 0.5, 'Ebon Banner'),
(4885, 0, 900353, 0.5, 'Festive Alliance Standard'),
(28122, 0, 900354, 1.2, 'Pumpkin'),
(4884, 0, 900355, 2.2, 'Pumpkin Patch'),
(4451, 0, 900356, 1.6, 'Scarecrow'),
(1963, 0, 900357, 2.1, 'Archery Target'),
(1950, 0, 900358, 0.5, 'Gift Box'),
(808, 0, 900359, 3.6, 'Wreath'),
(1689, 0, 900360, 1.0, 'Flaming Pumpkin');

-- Every object is pure decoration: it cannot be clicked and is managed from the deed.
DELETE FROM `gameobject_template` WHERE `entry` BETWEEN 900200 AND 900999;
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `size`, `Data0`, `Data1`) VALUES
(900200, 5, 7211, 'Folded Tent', 1, 0, 0),
(900201, 14, 7465, 'Farmhouse Blueprint', 1, 0, 0),
(900202, 5, 221, 'Crated Table', 1, 0, 0),
(900203, 5, 39, 'Crated Chair', 1, 0, 0),
(900204, 5, 603, 'Crated Bench', 1, 0, 0),
(900205, 5, 392, 'Crated Bed', 0.86, 0, 0),
(900206, 5, 188, 'Crated Bookshelf', 1, 0, 0),
(900207, 5, 31, 'Storage Crate', 1, 0, 0),
(900208, 5, 32, 'Small Barrel', 1, 0, 0),
(900209, 8, 192, 'Campfire Kit', 1, 4, 10),
(900210, 5, 8091, 'Lamp Post', 1, 0, 0),
(900211, 5, 6091, 'Festive Banner', 1, 0, 0),
(900212, 14, 7432, 'Duskwood Farmhouse', 1, 0, 0),
(900213, 14, 8010, 'Redridge Farmhouse', 1, 0, 0),
(900214, 14, 7847, 'Old Farmhouse', 1, 0, 0),
(900215, 14, 7463, 'Two-Story House', 1, 0, 0),
(900216, 14, 7832, 'Northern Townhouse', 1, 0, 0),
(900219, 14, 7807, 'Tauren Smoke Hut', 1, 0, 0),
(900220, 14, 8014, 'Barn', 1, 0, 0),
(900221, 14, 8013, 'Redridge Barn', 1, 0, 0),
(900222, 14, 8016, 'Stable', 1, 0, 0),
(900223, 14, 8011, 'Redridge Stable', 1, 0, 0),
(900224, 14, 7668, 'Blacksmith Shop', 1, 0, 0),
(900225, 14, 8015, 'Lumber Mill', 1, 0, 0),
(900226, 14, 7434, 'Old Lumber Mill', 1, 0, 0),
(900227, 14, 7428, 'Redridge Chapel', 1, 0, 0),
(900228, 14, 7449, 'Duskwood Chapel', 1, 0, 0),
(900230, 14, 7466, 'Orc Zeppelin House', 1, 0, 0),
(900231, 14, 7165, 'Orc Barracks', 1, 0, 0),
(900232, 14, 7670, 'Orc Great Hall', 1, 0, 0),
(900233, 14, 7676, 'Orc Forge Hall', 1, 0, 0),
(900234, 14, 7677, 'Orc Kennel', 1, 0, 0),
(900235, 14, 629, 'Orc Tower', 1, 0, 0),
(900236, 14, 628, 'Guard Tower', 1, 0, 0),
(900237, 14, 8335, 'Northern Keep Tower', 1, 0, 0),
(900238, 14, 7458, 'Druid Tower', 1, 0, 0),
(900239, 14, 4691, 'Moonwell', 1, 0, 0),
(900240, 14, 8593, 'Titan Spire', 1, 0, 0),
(900241, 14, 8590, 'Titan Tower', 1, 0, 0),
(900242, 14, 7877, 'Stone Wall', 1, 0, 0),
(900243, 14, 7906, 'Stone Gate', 1, 0, 0),
(900244, 14, 7878, 'Fortress Tower', 1, 0, 0),
(900245, 14, 7915, 'Wall End', 1, 0, 0),
(900246, 14, 7914, 'Town Wall', 1, 0, 0),
(900247, 14, 8997, 'Town Gate', 1, 0, 0),
(900248, 14, 8996, 'Orc Gate', 1, 0, 0),
(900249, 14, 7402, 'Dark Portal', 1, 0, 0),
(900250, 14, 7630, 'Sandstone Tower', 1, 0, 0),
(900251, 14, 7708, 'Small Dock', 1, 0, 0),
(900252, 14, 2410, 'Landing Pad', 1, 0, 0),
(900253, 14, 3015, 'Passenger Ship', 1, 0, 0),
(900254, 14, 7552, 'Pirate Ship', 1, 0, 0),
(900255, 14, 3031, 'Zeppelin', 1, 0, 0),
(900256, 14, 9127, 'Druid Great Tent', 1, 0, 0),
(900259, 14, 7474, 'Giant Totem', 1, 0, 0),
(900260, 5, 7499, 'Festival Food Tent', 1, 0, 0),
(900261, 5, 8360, 'Hunting Tent', 1, 0, 0),
(900262, 5, 7498, 'Open Festival Tent', 1, 0, 0),
(900263, 5, 8397, 'Orc Tent', 1, 0, 0),
(900264, 5, 8184, 'Large Orc Tent', 1, 0, 0),
(900265, 5, 8421, 'Durotar Tent', 1, 0, 0),
(900266, 5, 7021, 'Goblin Tent', 1, 0, 0),
(900267, 5, 8001, 'Excavation Tent', 1, 0, 0),
(900268, 5, 91, 'Armchair', 1, 0, 0),
(900269, 5, 92, 'High-Backed Chair', 1, 0, 0),
(900270, 5, 648, 'Dwarven Chair', 1, 0, 0),
(900271, 5, 622, 'Stormwind Bench', 1, 0, 0),
(900272, 5, 6979, 'Elven Bench', 1, 0, 0),
(900273, 5, 8204, 'Dalaran Chair', 1, 0, 0),
(900274, 5, 7744, 'Warchief Throne', 1, 0, 0),
(900275, 5, 2810, 'Iron Throne', 1, 0, 0),
(900276, 5, 6508, 'Small Inn Table', 1, 0, 0),
(900277, 5, 234, 'Duskwood Table', 1, 0, 0),
(900278, 5, 6356, 'Ornate Dwarven Table', 1, 0, 0),
(900279, 5, 7867, 'Grand Table', 1, 0, 0),
(900280, 5, 7209, 'Round Table', 1, 0, 0),
(900281, 5, 6743, 'War Map Table', 1, 0, 0),
(900282, 5, 1, 'Treasure Chest', 1, 0, 0),
(900283, 5, 259, 'Golden Chest', 1, 0, 0),
(900284, 5, 41, 'Iron Chest', 1, 0, 0),
(900285, 5, 463, 'Bunk Bed', 1, 0, 0),
(900286, 5, 3471, 'Duskwood Bed', 1, 0, 0),
(900287, 5, 4, 'Wardrobe', 1, 0, 0),
(900288, 5, 1568, 'Elven Dresser', 1, 0, 0),
(900289, 5, 137, 'Tall Bookshelf', 1, 0, 0),
(900290, 5, 4031, 'Dwarven Wardrobe', 1, 0, 0),
(900291, 5, 6360, 'Blue Rug', 1, 0, 0),
(900292, 5, 6942, 'Tauren Rug', 1, 0, 0),
(900293, 5, 7542, 'Long Rug', 1, 0, 0),
(900294, 5, 201, 'Small Brazier', 1, 0, 0),
(900295, 5, 373, 'Iron Brazier', 1, 0, 0),
(900296, 5, 655, 'Tall Brazier', 1, 0, 0),
(900297, 5, 602, 'Stormwind Brazier', 1, 0, 0),
(900298, 5, 4094, 'Standing Torch', 1, 0, 0),
(900299, 5, 7858, 'Scarlet Brazier', 1, 0, 0),
(900300, 5, 6538, 'Alliance Lantern', 1, 0, 0),
(900302, 5, 8092, 'Wall Lamp', 1, 0, 0),
(900303, 5, 731, 'Tauren Lamp Post', 1, 0, 0),
(900304, 5, 166, 'Anvil', 1, 0, 0),
(900305, 5, 233, 'Great Forge', 1, 0, 0),
(900306, 5, 305, 'Smelting Forge', 1, 0, 0),
(900308, 5, 8176, 'Runeforge', 1, 0, 0),
(900309, 5, 216, 'Cauldron', 1, 0, 0),
(900310, 5, 6849, 'Cooking Pot', 1, 0, 0),
(900311, 5, 7408, 'Alchemy Cauldron', 1, 0, 0),
(900312, 5, 1727, 'Beer Keg', 1, 0, 0),
(900313, 5, 130, 'Weapon Rack', 1, 0, 0),
(900314, 5, 251, 'Haystack', 1, 0, 0),
(900315, 5, 6145, 'Hay Bale', 1, 0, 0),
(900316, 5, 6959, 'Weapon Crate', 1, 0, 0),
(900317, 5, 6607, 'Fireworks Barrel', 1, 0, 0),
(900318, 5, 7610, 'Mailbox', 1, 0, 0),
(900319, 5, 439, 'Elven Fountain', 1, 0, 0),
(900320, 5, 8097, 'Grand Fountain', 1, 0, 0),
(900321, 5, 8503, 'Stone Well', 1, 0, 0),
(900322, 5, 6, 'Lion Statue', 1, 0, 0),
(900323, 5, 6925, 'Eagle Statue', 1, 0, 0),
(900324, 5, 212, 'Serpent Statue', 1, 0, 0),
(900325, 5, 6815, 'Uther Statue', 1, 0, 0),
(900326, 5, 7351, 'Owl Statue', 1, 0, 0),
(900327, 5, 2932, 'Dwarven Statue', 1, 0, 0),
(900329, 5, 5392, 'Gypsy Wagon', 1, 0, 0),
(900330, 5, 3678, 'Westfall Wagon', 1, 0, 0),
(900331, 5, 7501, 'Festival Wagon', 1, 0, 0),
(900332, 5, 7516, 'Loaded Wagon', 1, 0, 0),
(900333, 5, 6131, 'Carnival Wagon', 1, 0, 0),
(900334, 5, 8029, 'Hay Cart', 1, 0, 0),
(900335, 5, 6907, 'Siege Wagon', 1, 0, 0),
(900336, 5, 8024, 'Fence Post', 1, 0, 0),
(900337, 5, 9423, 'Orc Fence', 1, 0, 0),
(900338, 5, 8380, 'Gate Post', 1, 0, 0),
(900339, 5, 4751, 'Ancient Gate', 1, 0, 0),
(900341, 5, 270, 'Silverleaf Bush', 1, 0, 0),
(900342, 5, 269, 'Peacebloom', 1, 0, 0),
(900343, 5, 389, 'Mushrooms', 1, 0, 0),
(900344, 5, 7865, 'Rose Bush', 1, 0, 0),
(900345, 5, 7864, 'Tiger Lily', 1, 0, 0),
(900346, 5, 28, 'Berry Bush', 1, 0, 0),
(900347, 5, 5251, 'Holiday Tree', 1, 0, 0),
(900348, 5, 7682, 'Summer Banner', 1, 0, 0),
(900349, 5, 5651, 'Alliance Banner', 1, 0, 0),
(900350, 5, 5652, 'Horde Banner', 1, 0, 0),
(900351, 5, 6796, 'Elven Banner', 1, 0, 0),
(900352, 5, 8225, 'Ebon Banner', 1, 0, 0),
(900353, 5, 6549, 'Festive Alliance Standard', 1, 0, 0),
(900354, 5, 6351, 'Pumpkin', 1, 0, 0),
(900355, 5, 6325, 'Pumpkin Patch', 1, 0, 0),
(900356, 5, 8038, 'Scarecrow', 1, 0, 0),
(900357, 5, 232, 'Archery Target', 1, 0, 0),
(900358, 5, 5255, 'Gift Box', 1, 0, 0),
(900359, 5, 5263, 'Wreath', 1, 0, 0),
(900360, 5, 7447, 'Flaming Pumpkin', 1, 0, 0);

UPDATE `item_template` SET `Quality` = 2, `Flags` = 0, `FlagsExtra` = 0, `BuyPrice` = 0, `SellPrice` = 0,
  `AllowableClass` = -1, `AllowableRace` = -1, `RequiredLevel` = 0, `RequiredSkill` = 0, `RequiredSkillRank` = 0,
  `requiredspell` = 0, `RequiredReputationFaction` = 0, `maxcount` = 0, `stackable` = 1, `bonding` = 0,
  `startquest` = 0, `area` = 0, `Map` = 0, `duration` = 0, `HolidayId` = 0, `ScriptName` = '', `BagFamily` = 0,
  `spellid_1` = 42321, `spelltrigger_1` = 0, `spellcharges_1` = 0, `spellcooldown_1` = -1,
  `spellcategory_1` = 0, `spellcategorycooldown_1` = -1, `spellid_2` = 0, `spellid_3` = 0, `spellid_4` = 0,
  `spellid_5` = 0, `description` = 'Set it up on your land.'
WHERE `entry` IN (16076, 16078, 16080, 16173, 16174, 16177, 16178, 16179, 16180, 16181, 16184, 16185, 16186, 16187, 17910, 21274, 21636, 21637, 21638, 21643, 21644, 21649, 21655, 21656, 21658, 21660, 21661, 21662, 22045, 16102, 16103, 17889, 17890, 22026, 22027, 823, 900, 902, 903, 842, 1042, 1043, 1690, 2412, 1693, 1694, 1695, 956, 958, 960, 5450, 5453, 5454, 1940, 2071, 3773, 898, 1692, 1014, 1915, 3746, 4573, 5228, 5407, 3504, 4427, 4452, 5171, 2322, 2323, 3624, 3881, 27774, 27811, 807, 1654, 741, 786, 8589, 8590, 41605, 41606, 1078, 3507, 8164, 2793, 1128, 761, 3878, 3519, 784, 1527, 1649, 1995, 1698, 1704, 2060, 2462, 1268, 11443, 4889, 1924, 3441, 6213, 28117, 3705, 1321, 4418, 1533, 1691, 1269, 1165, 5041, 1125, 1016, 1638, 4578, 894, 3501, 4475, 3513, 2191, 883, 3410, 527, 734, 3338, 1672, 1115, 4523, 877, 5531, 4885, 28122, 4884, 4451, 1963, 1950, 808, 1689);
UPDATE `item_template` SET `name` = CASE `entry`
  WHEN 16076 THEN 'Duskwood Farmhouse'
  WHEN 16078 THEN 'Redridge Farmhouse'
  WHEN 16080 THEN 'Old Farmhouse'
  WHEN 16173 THEN 'Two-Story House'
  WHEN 16174 THEN 'Northern Townhouse'
  WHEN 16177 THEN 'Tauren Smoke Hut'
  WHEN 16178 THEN 'Barn'
  WHEN 16179 THEN 'Redridge Barn'
  WHEN 16180 THEN 'Stable'
  WHEN 16181 THEN 'Redridge Stable'
  WHEN 16184 THEN 'Blacksmith Shop'
  WHEN 16185 THEN 'Lumber Mill'
  WHEN 16186 THEN 'Old Lumber Mill'
  WHEN 16187 THEN 'Redridge Chapel'
  WHEN 17910 THEN 'Duskwood Chapel'
  WHEN 21274 THEN 'Orc Zeppelin House'
  WHEN 21636 THEN 'Orc Barracks'
  WHEN 21637 THEN 'Orc Great Hall'
  WHEN 21638 THEN 'Orc Forge Hall'
  WHEN 21643 THEN 'Orc Kennel'
  WHEN 21644 THEN 'Orc Tower'
  WHEN 21649 THEN 'Guard Tower'
  WHEN 21655 THEN 'Northern Keep Tower'
  WHEN 21656 THEN 'Druid Tower'
  WHEN 21658 THEN 'Moonwell'
  WHEN 21660 THEN 'Titan Spire'
  WHEN 21661 THEN 'Titan Tower'
  WHEN 21662 THEN 'Stone Wall'
  WHEN 22045 THEN 'Stone Gate'
  WHEN 16102 THEN 'Fortress Tower'
  WHEN 16103 THEN 'Wall End'
  WHEN 17889 THEN 'Town Wall'
  WHEN 17890 THEN 'Town Gate'
  WHEN 22026 THEN 'Orc Gate'
  WHEN 22027 THEN 'Dark Portal'
  WHEN 823 THEN 'Sandstone Tower'
  WHEN 900 THEN 'Small Dock'
  WHEN 902 THEN 'Landing Pad'
  WHEN 903 THEN 'Passenger Ship'
  WHEN 842 THEN 'Pirate Ship'
  WHEN 1042 THEN 'Zeppelin'
  WHEN 1043 THEN 'Druid Great Tent'
  WHEN 1690 THEN 'Giant Totem'
  WHEN 2412 THEN 'Festival Food Tent'
  WHEN 1693 THEN 'Hunting Tent'
  WHEN 1694 THEN 'Open Festival Tent'
  WHEN 1695 THEN 'Orc Tent'
  WHEN 956 THEN 'Large Orc Tent'
  WHEN 958 THEN 'Durotar Tent'
  WHEN 960 THEN 'Goblin Tent'
  WHEN 5450 THEN 'Excavation Tent'
  WHEN 5453 THEN 'Armchair'
  WHEN 5454 THEN 'High-Backed Chair'
  WHEN 1940 THEN 'Dwarven Chair'
  WHEN 2071 THEN 'Stormwind Bench'
  WHEN 3773 THEN 'Elven Bench'
  WHEN 898 THEN 'Dalaran Chair'
  WHEN 1692 THEN 'Warchief Throne'
  WHEN 1014 THEN 'Iron Throne'
  WHEN 1915 THEN 'Small Inn Table'
  WHEN 3746 THEN 'Duskwood Table'
  WHEN 4573 THEN 'Ornate Dwarven Table'
  WHEN 5228 THEN 'Grand Table'
  WHEN 5407 THEN 'Round Table'
  WHEN 3504 THEN 'War Map Table'
  WHEN 4427 THEN 'Treasure Chest'
  WHEN 4452 THEN 'Golden Chest'
  WHEN 5171 THEN 'Iron Chest'
  WHEN 2322 THEN 'Bunk Bed'
  WHEN 2323 THEN 'Duskwood Bed'
  WHEN 3624 THEN 'Wardrobe'
  WHEN 3881 THEN 'Elven Dresser'
  WHEN 27774 THEN 'Tall Bookshelf'
  WHEN 27811 THEN 'Dwarven Wardrobe'
  WHEN 807 THEN 'Blue Rug'
  WHEN 1654 THEN 'Tauren Rug'
  WHEN 741 THEN 'Long Rug'
  WHEN 786 THEN 'Small Brazier'
  WHEN 8589 THEN 'Iron Brazier'
  WHEN 8590 THEN 'Tall Brazier'
  WHEN 41605 THEN 'Stormwind Brazier'
  WHEN 41606 THEN 'Standing Torch'
  WHEN 1078 THEN 'Scarlet Brazier'
  WHEN 3507 THEN 'Alliance Lantern'
  WHEN 8164 THEN 'Wall Lamp'
  WHEN 2793 THEN 'Tauren Lamp Post'
  WHEN 1128 THEN 'Anvil'
  WHEN 761 THEN 'Great Forge'
  WHEN 3878 THEN 'Smelting Forge'
  WHEN 3519 THEN 'Runeforge'
  WHEN 784 THEN 'Cauldron'
  WHEN 1527 THEN 'Cooking Pot'
  WHEN 1649 THEN 'Alchemy Cauldron'
  WHEN 1995 THEN 'Beer Keg'
  WHEN 1698 THEN 'Weapon Rack'
  WHEN 1704 THEN 'Haystack'
  WHEN 2060 THEN 'Hay Bale'
  WHEN 2462 THEN 'Weapon Crate'
  WHEN 1268 THEN 'Fireworks Barrel'
  WHEN 11443 THEN 'Mailbox'
  WHEN 4889 THEN 'Elven Fountain'
  WHEN 1924 THEN 'Grand Fountain'
  WHEN 3441 THEN 'Stone Well'
  WHEN 6213 THEN 'Lion Statue'
  WHEN 28117 THEN 'Eagle Statue'
  WHEN 3705 THEN 'Serpent Statue'
  WHEN 1321 THEN 'Uther Statue'
  WHEN 4418 THEN 'Owl Statue'
  WHEN 1533 THEN 'Dwarven Statue'
  WHEN 1691 THEN 'Gypsy Wagon'
  WHEN 1269 THEN 'Westfall Wagon'
  WHEN 1165 THEN 'Festival Wagon'
  WHEN 5041 THEN 'Loaded Wagon'
  WHEN 1125 THEN 'Carnival Wagon'
  WHEN 1016 THEN 'Hay Cart'
  WHEN 1638 THEN 'Siege Wagon'
  WHEN 4578 THEN 'Fence Post'
  WHEN 894 THEN 'Orc Fence'
  WHEN 3501 THEN 'Gate Post'
  WHEN 4475 THEN 'Ancient Gate'
  WHEN 3513 THEN 'Silverleaf Bush'
  WHEN 2191 THEN 'Peacebloom'
  WHEN 883 THEN 'Mushrooms'
  WHEN 3410 THEN 'Rose Bush'
  WHEN 527 THEN 'Tiger Lily'
  WHEN 734 THEN 'Berry Bush'
  WHEN 3338 THEN 'Holiday Tree'
  WHEN 1672 THEN 'Summer Banner'
  WHEN 1115 THEN 'Alliance Banner'
  WHEN 4523 THEN 'Horde Banner'
  WHEN 877 THEN 'Elven Banner'
  WHEN 5531 THEN 'Ebon Banner'
  WHEN 4885 THEN 'Festive Alliance Standard'
  WHEN 28122 THEN 'Pumpkin'
  WHEN 4884 THEN 'Pumpkin Patch'
  WHEN 4451 THEN 'Scarecrow'
  WHEN 1963 THEN 'Archery Target'
  WHEN 1950 THEN 'Gift Box'
  WHEN 808 THEN 'Wreath'
  WHEN 1689 THEN 'Flaming Pumpkin'
END WHERE `entry` IN (16076, 16078, 16080, 16173, 16174, 16177, 16178, 16179, 16180, 16181, 16184, 16185, 16186, 16187, 17910, 21274, 21636, 21637, 21638, 21643, 21644, 21649, 21655, 21656, 21658, 21660, 21661, 21662, 22045, 16102, 16103, 17889, 17890, 22026, 22027, 823, 900, 902, 903, 842, 1042, 1043, 1690, 2412, 1693, 1694, 1695, 956, 958, 960, 5450, 5453, 5454, 1940, 2071, 3773, 898, 1692, 1014, 1915, 3746, 4573, 5228, 5407, 3504, 4427, 4452, 5171, 2322, 2323, 3624, 3881, 27774, 27811, 807, 1654, 741, 786, 8589, 8590, 41605, 41606, 1078, 3507, 8164, 2793, 1128, 761, 3878, 3519, 784, 1527, 1649, 1995, 1698, 1704, 2060, 2462, 1268, 11443, 4889, 1924, 3441, 6213, 28117, 3705, 1321, 4418, 1533, 1691, 1269, 1165, 5041, 1125, 1016, 1638, 4578, 894, 3501, 4475, 3513, 2191, 883, 3410, 527, 734, 3338, 1672, 1115, 4523, 877, 5531, 4885, 28122, 4884, 4451, 1963, 1950, 808, 1689);
DELETE FROM `item_template_locale` WHERE `ID` IN (16076, 16078, 16080, 16173, 16174, 16177, 16178, 16179, 16180, 16181, 16184, 16185, 16186, 16187, 17910, 21274, 21636, 21637, 21638, 21643, 21644, 21649, 21655, 21656, 21658, 21660, 21661, 21662, 22045, 16102, 16103, 17889, 17890, 22026, 22027, 823, 900, 902, 903, 842, 1042, 1043, 1690, 2412, 1693, 1694, 1695, 956, 958, 960, 5450, 5453, 5454, 1940, 2071, 3773, 898, 1692, 1014, 1915, 3746, 4573, 5228, 5407, 3504, 4427, 4452, 5171, 2322, 2323, 3624, 3881, 27774, 27811, 807, 1654, 741, 786, 8589, 8590, 41605, 41606, 1078, 3507, 8164, 2793, 1128, 761, 3878, 3519, 784, 1527, 1649, 1995, 1698, 1704, 2060, 2462, 1268, 11443, 4889, 1924, 3441, 6213, 28117, 3705, 1321, 4418, 1533, 1691, 1269, 1165, 5041, 1125, 1016, 1638, 4578, 894, 3501, 4475, 3513, 2191, 883, 3410, 527, 734, 3338, 1672, 1115, 4523, 877, 5531, 4885, 28122, 4884, 4451, 1963, 1950, 808, 1689);
