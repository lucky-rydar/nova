-- Plot definitions. Admins create and delete them in game, so this file must never
-- drop or overwrite anything. It can be applied again whenever its content changes.
CREATE TABLE IF NOT EXISTS `mod_land_plot` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `name` VARCHAR(60) NOT NULL,
  `map` SMALLINT UNSIGNED NOT NULL,
  `zone` INT UNSIGNED NOT NULL COMMENT 'area id of the zone, selects the world map',
  `quest_id` INT UNSIGNED NOT NULL COMMENT 'preview quest drawing the plot, 30000-30099',
  `corners` TEXT NOT NULL COMMENT 'x y,x y,... in whole yards',
  `sign_x` FLOAT NOT NULL,
  `sign_y` FLOAT NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `quest_id` (`quest_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `mod_land_plot_seed` (
  `id` TINYINT UNSIGNED NOT NULL COMMENT 'data already inserted once',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- The two plots of the prototype, once: deleted plots must not come back.
INSERT IGNORE INTO `mod_land_plot` (`id`, `name`, `map`, `zone`, `quest_id`, `corners`, `sign_x`, `sign_y`)
SELECT * FROM (
  SELECT 1 AS `id`, 'Stormwind Road Plot' AS `name`, 0 AS `map`, 12 AS `zone`, 30000 AS `quest_id`,
    '-9465 165,-9305 175,-9330 320,-9440 320' AS `corners`, -9312 AS `sign_x`, 182 AS `sign_y`
  UNION ALL
  SELECT 2, 'North Meadow Plot', 0, 12, 30001, '-9450 335,-9300 335,-9300 415,-9375 415,-9375 495,-9450 495',
    -9306, 341
) AS `prototype`
WHERE NOT EXISTS (SELECT 1 FROM `mod_land_plot_seed` WHERE `id` = 1);

INSERT IGNORE INTO `mod_land_plot_seed` (`id`) VALUES (1);
