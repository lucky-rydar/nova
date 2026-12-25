-- Plot definitions. Admins create and delete them in game, so this file must never
-- drop or overwrite anything. It can be applied again whenever its content changes.
CREATE TABLE IF NOT EXISTS `mod_land_plot` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `name` VARCHAR(60) NOT NULL,
  `map` SMALLINT UNSIGNED NOT NULL,
  `zone` INT UNSIGNED NOT NULL COMMENT 'area id of the zone, selects the world map',
  `quest_id` INT UNSIGNED NOT NULL COMMENT 'preview quest drawing the plot, 30000-30099',
  `corners` TEXT NOT NULL COMMENT 'x y,x y,... in whole yards',
  PRIMARY KEY (`id`),
  UNIQUE KEY `quest_id` (`quest_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Earlier versions had a sign on every plot. Drops its two columns where they still exist.
SET @has_sign := (SELECT COUNT(*) FROM `information_schema`.`columns` WHERE `table_schema` = DATABASE()
  AND `table_name` = 'mod_land_plot' AND `column_name` = 'sign_x');
SET @drop_sign := IF(@has_sign, 'ALTER TABLE `mod_land_plot` DROP COLUMN `sign_x`, DROP COLUMN `sign_y`', 'DO 0');
PREPARE `stmt` FROM @drop_sign;
EXECUTE `stmt`;
DEALLOCATE PREPARE `stmt`;
