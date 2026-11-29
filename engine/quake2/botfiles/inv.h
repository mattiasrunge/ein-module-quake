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
// inv.h -- Quake II's items as the bots know them, read by their weights
// (fuzi.c, fuzw.c), their items and weapons (items.c, weapons.c) and the
// bots' code alike (bot_local.h): the inventory a bot's weights weigh, the
// number each item goes by, and the number each weapon goes by.

#define INVENTORY_NONE				0
//armor, the bot's whichever kind it wears
#define INVENTORY_ARMOR				1
#define INVENTORY_POWERSCREEN		2
#define INVENTORY_POWERSHIELD		3
//weapons
#define INVENTORY_BLASTER			4
#define INVENTORY_SHOTGUN			5
#define INVENTORY_SUPERSHOTGUN		6
#define INVENTORY_MACHINEGUN		7
#define INVENTORY_CHAINGUN			8
#define INVENTORY_GRENADELAUNCHER	9
#define INVENTORY_ROCKETLAUNCHER	10
#define INVENTORY_HYPERBLASTER		11
#define INVENTORY_RAILGUN			12
#define INVENTORY_BFG10K			13
//ammo
#define INVENTORY_SHELLS			18
#define INVENTORY_BULLETS			19
#define INVENTORY_GRENADES			20
#define INVENTORY_CELLS				21
#define INVENTORY_ROCKETS			22
#define INVENTORY_SLUGS				23
//health and powerups, one while it lasts
#define INVENTORY_HEALTH			29
#define INVENTORY_QUAD				30
#define INVENTORY_INVULNERABILITY	31
#define INVENTORY_SILENCER			32
#define INVENTORY_REBREATHER		33
#define INVENTORY_ENVIRONMENTSUIT	34
#define INVENTORY_BANDOLIER			35
#define INVENTORY_AMMOPACK			36

//enemy stuff
#define ENEMY_HORIZONTAL_DIST		200
#define ENEMY_HEIGHT				201
#define NUM_VISIBLE_ENEMIES			202
#define NUM_VISIBLE_TEAMMATES		203

//the number each item goes by: the model number of its entity as the bots
//see it, which the game sets by the item's class (bot_main.c)
#define MODELINDEX_ARMORBODY		1
#define MODELINDEX_ARMORCOMBAT		2
#define MODELINDEX_ARMORJACKET		3
#define MODELINDEX_ARMORSHARD		4
#define MODELINDEX_POWERSCREEN		5
#define MODELINDEX_POWERSHIELD		6

#define MODELINDEX_SHOTGUN			7
#define MODELINDEX_SUPERSHOTGUN		8
#define MODELINDEX_MACHINEGUN		9
#define MODELINDEX_CHAINGUN			10
#define MODELINDEX_GRENADELAUNCHER	11
#define MODELINDEX_ROCKETLAUNCHER	12
#define MODELINDEX_HYPERBLASTER		13
#define MODELINDEX_RAILGUN			14
#define MODELINDEX_BFG10K			15

#define MODELINDEX_SHELLS			16
#define MODELINDEX_BULLETS			17
#define MODELINDEX_GRENADES			18
#define MODELINDEX_CELLS			19
#define MODELINDEX_ROCKETS			20
#define MODELINDEX_SLUGS			21

#define MODELINDEX_STIMPACK			22
#define MODELINDEX_HEALTH			23
#define MODELINDEX_HEALTHLARGE		24
#define MODELINDEX_HEALTHMEGA		25
#define MODELINDEX_ADRENALINE		26
#define MODELINDEX_ANCIENTHEAD		27

#define MODELINDEX_QUAD				28
#define MODELINDEX_INVULNERABILITY	29
#define MODELINDEX_SILENCER			30
#define MODELINDEX_REBREATHER		31
#define MODELINDEX_ENVIRONMENTSUIT	32
#define MODELINDEX_BANDOLIER		33
#define MODELINDEX_AMMOPACK			34

//the number each weapon goes by, as weapons.c lists them
#define WEAPONINDEX_BLASTER				1
#define WEAPONINDEX_SHOTGUN				2
#define WEAPONINDEX_SUPERSHOTGUN		3
#define WEAPONINDEX_MACHINEGUN			4
#define WEAPONINDEX_CHAINGUN			5
#define WEAPONINDEX_GRENADE_LAUNCHER	6
#define WEAPONINDEX_ROCKET_LAUNCHER		7
#define WEAPONINDEX_HYPERBLASTER		8
#define WEAPONINDEX_RAILGUN				9
#define WEAPONINDEX_BFG					10
