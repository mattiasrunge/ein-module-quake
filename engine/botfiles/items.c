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
// items.c -- the items of Quake's deathmatch the bots go for, by the class
// the server gives each (bot_main.c): a map's own, but health and ammo by
// their size too (item_health_small for rotten health, item_health_mega,
// item_shells_large and the like for big boxes), and item_backpack for one
// a player dropped. What botlib knows each by, how long it takes to come
// back once taken, and its box, which starts at a corner for health and
// ammo, as Quake's do.

#include "inv.h"

#define NOITEM		0
#define AMMOI		1
#define WEAPONI		2
#define HEALTHI		3
#define ARMORI		4
#define POWERI		5
#define FLAGI		6
#define ROAMI		7

iteminfo "item_armor1"
{
name		"Green Armor"
model		"progs/armor.mdl"
modelindex	MODELINDEX_ARMOR1
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "item_armor2"
{
name		"Yellow Armor"
model		"progs/armor.mdl"
modelindex	MODELINDEX_ARMOR2
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "item_armorInv"
{
name		"Red Armor"
model		"progs/armor.mdl"
modelindex	MODELINDEX_ARMORINV
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "weapon_supershotgun"
{
name		"Double-barrelled Shotgun"
model		"progs/g_shot.mdl"
modelindex	MODELINDEX_SUPERSHOTGUN
type		WEAPONI
index		INVENTORY_SUPERSHOTGUN
respawntime	30
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "weapon_nailgun"
{
name		"Nailgun"
model		"progs/g_nail.mdl"
modelindex	MODELINDEX_NAILGUN
type		WEAPONI
index		INVENTORY_NAILGUN
respawntime	30
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "weapon_supernailgun"
{
name		"Super Nailgun"
model		"progs/g_nail2.mdl"
modelindex	MODELINDEX_SUPERNAILGUN
type		WEAPONI
index		INVENTORY_SUPERNAILGUN
respawntime	30
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "weapon_grenadelauncher"
{
name		"Grenade Launcher"
model		"progs/g_rock.mdl"
modelindex	MODELINDEX_GRENADELAUNCHER
type		WEAPONI
index		INVENTORY_GRENADELAUNCHER
respawntime	30
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "weapon_rocketlauncher"
{
name		"Rocket Launcher"
model		"progs/g_rock2.mdl"
modelindex	MODELINDEX_ROCKETLAUNCHER
type		WEAPONI
index		INVENTORY_ROCKETLAUNCHER
respawntime	30
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "weapon_lightning"
{
name		"Thunderbolt"
model		"progs/g_light.mdl"
modelindex	MODELINDEX_LIGHTNING
type		WEAPONI
index		INVENTORY_LIGHTNING
respawntime	30
mins		{-16,-16,0}
maxs		{16,16,56}
}

iteminfo "item_shells"
{
name		"Shells"
model		"maps/b_shell0.bsp"
modelindex	MODELINDEX_SHELLS
type		AMMOI
index		INVENTORY_SHELLS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_shells_large"
{
name		"Shells"
model		"maps/b_shell1.bsp"
modelindex	MODELINDEX_SHELLS_LARGE
type		AMMOI
index		INVENTORY_SHELLS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_spikes"
{
name		"Nails"
model		"maps/b_nail0.bsp"
modelindex	MODELINDEX_NAILS
type		AMMOI
index		INVENTORY_NAILS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_spikes_large"
{
name		"Nails"
model		"maps/b_nail1.bsp"
modelindex	MODELINDEX_NAILS_LARGE
type		AMMOI
index		INVENTORY_NAILS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_rockets"
{
name		"Rockets"
model		"maps/b_rock0.bsp"
modelindex	MODELINDEX_ROCKETS
type		AMMOI
index		INVENTORY_ROCKETS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_rockets_large"
{
name		"Rockets"
model		"maps/b_rock1.bsp"
modelindex	MODELINDEX_ROCKETS_LARGE
type		AMMOI
index		INVENTORY_ROCKETS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_cells"
{
name		"Cells"
model		"maps/b_batt0.bsp"
modelindex	MODELINDEX_CELLS
type		AMMOI
index		INVENTORY_CELLS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_cells_large"
{
name		"Cells"
model		"maps/b_batt1.bsp"
modelindex	MODELINDEX_CELLS_LARGE
type		AMMOI
index		INVENTORY_CELLS
respawntime	30
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_health_small"
{
name		"15 health"
model		"maps/b_bh10.bsp"
modelindex	MODELINDEX_HEALTH_SMALL
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	20
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_health"
{
name		"25 health"
model		"maps/b_bh25.bsp"
modelindex	MODELINDEX_HEALTH
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	20
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_health_mega"
{
name		"Megahealth"
model		"maps/b_bh100.bsp"
modelindex	MODELINDEX_HEALTH_MEGA
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	60
mins		{0,0,0}
maxs		{32,32,56}
}

iteminfo "item_artifact_super_damage"
{
name		"Quad Damage"
model		"progs/quaddama.mdl"
modelindex	MODELINDEX_QUAD
type		POWERI
index		INVENTORY_QUAD
respawntime	60
mins		{-16,-16,-24}
maxs		{16,16,32}
}

iteminfo "item_artifact_invulnerability"
{
name		"Pentagram of Protection"
model		"progs/invulner.mdl"
modelindex	MODELINDEX_INVULNERABILITY
type		POWERI
index		INVENTORY_INVULNERABILITY
respawntime	300
mins		{-16,-16,-24}
maxs		{16,16,32}
}

iteminfo "item_artifact_invisibility"
{
name		"Ring of Shadows"
model		"progs/invisibl.mdl"
modelindex	MODELINDEX_INVISIBILITY
type		POWERI
index		INVENTORY_INVISIBILITY
respawntime	300
mins		{-16,-16,-24}
maxs		{16,16,32}
}

iteminfo "item_artifact_envirosuit"
{
name		"Biosuit"
model		"progs/suit.mdl"
modelindex	MODELINDEX_ENVIRONMENTSUIT
type		POWERI
index		INVENTORY_ENVIRONMENTSUIT
respawntime	60
mins		{-16,-16,-24}
maxs		{16,16,32}
}

iteminfo "item_backpack"
{
name		"Backpack"
model		"progs/backpack.mdl"
modelindex	MODELINDEX_BACKPACK
type		AMMOI
index		INVENTORY_NONE
respawntime	0
mins		{-16,-16,0}
maxs		{16,16,56}
}
