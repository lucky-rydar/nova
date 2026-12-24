-- The one valid deed of every sold plot. A plot without a row is for sale. Never drop this table.
CREATE TABLE IF NOT EXISTS `mod_land_deed` (
  `plot_id` INT UNSIGNED NOT NULL COMMENT 'mod_land_plot.id',
  `item_guid` INT UNSIGNED NOT NULL COMMENT 'item_instance.guid of the deed',
  PRIMARY KEY (`plot_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
