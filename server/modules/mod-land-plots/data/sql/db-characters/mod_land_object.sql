-- Objects built on land plots. Players create them, so this file must never drop or
-- overwrite anything.
CREATE TABLE IF NOT EXISTS `mod_land_object` (
  `id` INT UNSIGNED NOT NULL,
  `plot_id` INT UNSIGNED NOT NULL,
  `item_id` INT UNSIGNED NOT NULL COMMENT 'item returned when picked up',
  `map` SMALLINT UNSIGNED NOT NULL,
  `x` FLOAT NOT NULL,
  `y` FLOAT NOT NULL,
  `z` FLOAT NOT NULL,
  `o` FLOAT NOT NULL,
  PRIMARY KEY (`id`),
  KEY `plot_id` (`plot_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
