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
// items.c -- the items of Quake II's deathmatch the bots go for, by the
// class a map places them with: what botlib knows each by, how long it
// takes to come back once taken, and its size.

#include "inv.h"

#define NOITEM		0
#define AMMOI		1
#define WEAPONI		2
#define HEALTHI		3
#define ARMORI		4
#define POWERI		5
#define FLAGI		6
#define ROAMI		7

iteminfo "item_armor_body"
{
name		"Body Armor"
model		"models/items/armor/body/tris.md2"
modelindex	MODELINDEX_ARMORBODY
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_armor_combat"
{
name		"Combat Armor"
model		"models/items/armor/combat/tris.md2"
modelindex	MODELINDEX_ARMORCOMBAT
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_armor_jacket"
{
name		"Jacket Armor"
model		"models/items/armor/jacket/tris.md2"
modelindex	MODELINDEX_ARMORJACKET
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_armor_shard"
{
name		"Armor Shard"
model		"models/items/armor/shard/tris.md2"
modelindex	MODELINDEX_ARMORSHARD
type		ARMORI
index		INVENTORY_ARMOR
respawntime	20
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_power_screen"
{
name		"Power Screen"
model		"models/items/armor/screen/tris.md2"
modelindex	MODELINDEX_POWERSCREEN
type		POWERI
index		INVENTORY_POWERSCREEN
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_power_shield"
{
name		"Power Shield"
model		"models/items/armor/shield/tris.md2"
modelindex	MODELINDEX_POWERSHIELD
type		POWERI
index		INVENTORY_POWERSHIELD
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_shotgun"
{
name		"Shotgun"
model		"models/weapons/g_shotg/tris.md2"
modelindex	MODELINDEX_SHOTGUN
type		WEAPONI
index		INVENTORY_SHOTGUN
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_supershotgun"
{
name		"Super Shotgun"
model		"models/weapons/g_shotg2/tris.md2"
modelindex	MODELINDEX_SUPERSHOTGUN
type		WEAPONI
index		INVENTORY_SUPERSHOTGUN
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_machinegun"
{
name		"Machinegun"
model		"models/weapons/g_machn/tris.md2"
modelindex	MODELINDEX_MACHINEGUN
type		WEAPONI
index		INVENTORY_MACHINEGUN
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_chaingun"
{
name		"Chaingun"
model		"models/weapons/g_chain/tris.md2"
modelindex	MODELINDEX_CHAINGUN
type		WEAPONI
index		INVENTORY_CHAINGUN
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_grenadelauncher"
{
name		"Grenade Launcher"
model		"models/weapons/g_launch/tris.md2"
modelindex	MODELINDEX_GRENADELAUNCHER
type		WEAPONI
index		INVENTORY_GRENADELAUNCHER
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_rocketlauncher"
{
name		"Rocket Launcher"
model		"models/weapons/g_rocket/tris.md2"
modelindex	MODELINDEX_ROCKETLAUNCHER
type		WEAPONI
index		INVENTORY_ROCKETLAUNCHER
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_hyperblaster"
{
name		"HyperBlaster"
model		"models/weapons/g_hyperb/tris.md2"
modelindex	MODELINDEX_HYPERBLASTER
type		WEAPONI
index		INVENTORY_HYPERBLASTER
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_railgun"
{
name		"Railgun"
model		"models/weapons/g_rail/tris.md2"
modelindex	MODELINDEX_RAILGUN
type		WEAPONI
index		INVENTORY_RAILGUN
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "weapon_bfg"
{
name		"BFG10K"
model		"models/weapons/g_bfg/tris.md2"
modelindex	MODELINDEX_BFG10K
type		WEAPONI
index		INVENTORY_BFG10K
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "ammo_shells"
{
name		"Shells"
model		"models/items/ammo/shells/medium/tris.md2"
modelindex	MODELINDEX_SHELLS
type		AMMOI
index		INVENTORY_SHELLS
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "ammo_bullets"
{
name		"Bullets"
model		"models/items/ammo/bullets/medium/tris.md2"
modelindex	MODELINDEX_BULLETS
type		AMMOI
index		INVENTORY_BULLETS
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "ammo_grenades"
{
name		"Grenades"
model		"models/items/ammo/grenades/medium/tris.md2"
modelindex	MODELINDEX_GRENADES
type		AMMOI
index		INVENTORY_GRENADES
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "ammo_cells"
{
name		"Cells"
model		"models/items/ammo/cells/medium/tris.md2"
modelindex	MODELINDEX_CELLS
type		AMMOI
index		INVENTORY_CELLS
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "ammo_rockets"
{
name		"Rockets"
model		"models/items/ammo/rockets/medium/tris.md2"
modelindex	MODELINDEX_ROCKETS
type		AMMOI
index		INVENTORY_ROCKETS
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "ammo_slugs"
{
name		"Slugs"
model		"models/items/ammo/slugs/medium/tris.md2"
modelindex	MODELINDEX_SLUGS
type		AMMOI
index		INVENTORY_SLUGS
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_health_small"
{
name		"Stimpack"
model		"models/items/healing/stimpack/tris.md2"
modelindex	MODELINDEX_STIMPACK
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_health"
{
name		"Health"
model		"models/items/healing/medium/tris.md2"
modelindex	MODELINDEX_HEALTH
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_health_large"
{
name		"Large Health"
model		"models/items/healing/large/tris.md2"
modelindex	MODELINDEX_HEALTHLARGE
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_health_mega"
{
name		"Mega Health"
model		"models/items/mega_h/tris.md2"
modelindex	MODELINDEX_HEALTHMEGA
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	30
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_adrenaline"
{
name		"Adrenaline"
model		"models/items/adrenal/tris.md2"
modelindex	MODELINDEX_ADRENALINE
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_ancient_head"
{
name		"Ancient Head"
model		"models/items/c_head/tris.md2"
modelindex	MODELINDEX_ANCIENTHEAD
type		HEALTHI
index		INVENTORY_HEALTH
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_quad"
{
name		"Quad Damage"
model		"models/items/quaddama/tris.md2"
modelindex	MODELINDEX_QUAD
type		POWERI
index		INVENTORY_QUAD
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_invulnerability"
{
name		"Invulnerability"
model		"models/items/invulner/tris.md2"
modelindex	MODELINDEX_INVULNERABILITY
type		POWERI
index		INVENTORY_INVULNERABILITY
respawntime	300
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_silencer"
{
name		"Silencer"
model		"models/items/silencer/tris.md2"
modelindex	MODELINDEX_SILENCER
type		POWERI
index		INVENTORY_SILENCER
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_breather"
{
name		"Rebreather"
model		"models/items/breather/tris.md2"
modelindex	MODELINDEX_REBREATHER
type		POWERI
index		INVENTORY_REBREATHER
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_enviro"
{
name		"Environment Suit"
model		"models/items/enviro/tris.md2"
modelindex	MODELINDEX_ENVIRONMENTSUIT
type		POWERI
index		INVENTORY_ENVIRONMENTSUIT
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_bandolier"
{
name		"Bandolier"
model		"models/items/band/tris.md2"
modelindex	MODELINDEX_BANDOLIER
type		POWERI
index		INVENTORY_BANDOLIER
respawntime	60
mins		{-15,-15,-15}
maxs		{15,15,15}
}

iteminfo "item_pack"
{
name		"Ammo Pack"
model		"models/items/pack/tris.md2"
modelindex	MODELINDEX_AMMOPACK
type		POWERI
index		INVENTORY_AMMOPACK
respawntime	180
mins		{-15,-15,-15}
maxs		{15,15,15}
}
