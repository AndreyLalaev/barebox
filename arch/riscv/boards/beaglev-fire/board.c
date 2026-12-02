// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Andrei Lalaev
 */

#include <common.h>
#include <driver.h>
#include <bbu.h>
#include <envfs.h>

static int beaglev_fire_probe(struct device *dev)
{
	barebox_set_hostname("beaglev-fire");

	defaultenv_append_directory(defaultenv_fire);

	return 0;
}

static const struct of_device_id beaglev_fire_of_match[] = {
	{ .compatible = "beagle,beaglev-fire" },
	{ /* sentinel */ },
};
MODULE_DEVICE_TABLE(of, beaglev_of_match);

static struct driver beaglev_fire_board_driver = {
	.name = "board-beaglev-fire",
	.probe = beaglev_fire_probe,
	.of_compatible = beaglev_fire_of_match,
};
device_platform_driver(beaglev_fire_board_driver);
