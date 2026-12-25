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
