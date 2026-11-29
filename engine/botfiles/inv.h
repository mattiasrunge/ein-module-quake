/*
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2026 The ein-module-quake authors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

*/
// inv.h -- Quake's items as the bots know them, read by their weights
// (fuzi.c, fuzw.c), their items and weapons (items.c, weapons.c) and the
// bots' code alike (bot_local.h): the inventory a bot's weights weigh, the
// number each item goes by, and the number each weapon goes by.

#define INVENTORY_NONE				0
//armor: how many points the bot's armor takes, its kind's share of its
//value (0.3 for green, 0.6 for yellow, 0.8 for red), as Quake weighs one
//armor against another
#define INVENTORY_ARMOR				1
//weapons
#define INVENTORY_AXE				4
#define INVENTORY_SHOTGUN			5
#define INVENTORY_SUPERSHOTGUN		6
#define INVENTORY_NAILGUN			7
#define INVENTORY_SUPERNAILGUN		8
#define INVENTORY_GRENADELAUNCHER	9
#define INVENTORY_ROCKETLAUNCHER	10
#define INVENTORY_LIGHTNING			11
//ammo
#define INVENTORY_SHELLS			18
#define INVENTORY_NAILS				19
#define INVENTORY_ROCKETS			20
#define INVENTORY_CELLS				21
//health and powerups, one while it lasts
#define INVENTORY_HEALTH			29
#define INVENTORY_QUAD				30
#define INVENTORY_INVULNERABILITY	31
#define INVENTORY_INVISIBILITY		32
#define INVENTORY_ENVIRONMENTSUIT	33

//enemy stuff
#define ENEMY_HORIZONTAL_DIST		200
#define ENEMY_HEIGHT				201
#define NUM_VISIBLE_ENEMIES			202
#define NUM_VISIBLE_TEAMMATES		203

//the number each item goes by: the model number of its entity as the bots
//see it, which the server sets by the item's class and size (bot_main.c)
#define MODELINDEX_ARMOR1			1
#define MODELINDEX_ARMOR2			2
#define MODELINDEX_ARMORINV			3

#define MODELINDEX_SUPERSHOTGUN		4
#define MODELINDEX_NAILGUN			5
#define MODELINDEX_SUPERNAILGUN		6
#define MODELINDEX_GRENADELAUNCHER	7
#define MODELINDEX_ROCKETLAUNCHER	8
#define MODELINDEX_LIGHTNING		9

#define MODELINDEX_SHELLS			10
#define MODELINDEX_SHELLS_LARGE		11
#define MODELINDEX_NAILS			12
#define MODELINDEX_NAILS_LARGE		13
#define MODELINDEX_ROCKETS			14
#define MODELINDEX_ROCKETS_LARGE	15
#define MODELINDEX_CELLS			16
#define MODELINDEX_CELLS_LARGE		17

#define MODELINDEX_HEALTH_SMALL		18
#define MODELINDEX_HEALTH			19
#define MODELINDEX_HEALTH_MEGA		20

#define MODELINDEX_QUAD				21
#define MODELINDEX_INVULNERABILITY	22
#define MODELINDEX_INVISIBILITY		23
#define MODELINDEX_ENVIRONMENTSUIT	24

#define MODELINDEX_BACKPACK			25

//the number each weapon goes by, as weapons.c lists them: the impulse that
//chooses it in the game
#define WEAPONINDEX_AXE					1
#define WEAPONINDEX_SHOTGUN				2
#define WEAPONINDEX_SUPERSHOTGUN		3
#define WEAPONINDEX_NAILGUN				4
#define WEAPONINDEX_SUPERNAILGUN		5
#define WEAPONINDEX_GRENADE_LAUNCHER	6
#define WEAPONINDEX_ROCKET_LAUNCHER		7
#define WEAPONINDEX_LIGHTNING			8
