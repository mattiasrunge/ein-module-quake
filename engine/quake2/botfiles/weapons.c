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
// weapons.c -- Quake II's weapons in deathmatch as the bots aim and shoot
// them: each one's projectile, its speed (0 for those that hit at once),
// its spread in degrees and where it leaves the player, from the game's
// own numbers (player/weapon.c). Hand grenades are left out: one is held
// before it is thrown.

#include "inv.h"

#define IMPACT_DAMAGE			1		//straight impact damage
#define SPLASH_DAMAGE			2		//splash damage

projectileinfo
{
name				"blasterbolt"
damage				15
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Blaster"
number				WEAPONINDEX_BLASTER
projectile			"blasterbolt"
numprojectiles		1
speed				1000
offset				{24, 0, -8}
}

projectileinfo
{
name				"shotgunpellet"
damage				4
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Shotgun"
number				WEAPONINDEX_SHOTGUN
projectile			"shotgunpellet"
numprojectiles		12
hspread				3.5
vspread				3.5
speed				0
}

projectileinfo
{
name				"supershotgunpellet"
damage				6
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Super Shotgun"
number				WEAPONINDEX_SUPERSHOTGUN
projectile			"supershotgunpellet"
numprojectiles		20
hspread				7
vspread				3.5
speed				0
}

projectileinfo
{
name				"machinegunbullet"
damage				8
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Machinegun"
number				WEAPONINDEX_MACHINEGUN
projectile			"machinegunbullet"
numprojectiles		1
hspread				2
vspread				3.5
speed				0
}

projectileinfo
{
name				"chaingunbullet"
damage				6
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Chaingun"
number				WEAPONINDEX_CHAINGUN
projectile			"chaingunbullet"
numprojectiles		2
hspread				2
vspread				3.5
speed				0
spinup				0.5
}

projectileinfo
{
name				"grenade"
damage				120
radius				160
gravity				1
damagetype			$evalint(IMPACT_DAMAGE|SPLASH_DAMAGE)
}

weaponinfo
{
name				"Grenade Launcher"
number				WEAPONINDEX_GRENADE_LAUNCHER
projectile			"grenade"
numprojectiles		1
speed				600
offset				{8, 0, -8}
}

projectileinfo
{
name				"rocket"
damage				110
radius				120
damagetype			$evalint(IMPACT_DAMAGE|SPLASH_DAMAGE)
}

weaponinfo
{
name				"Rocket Launcher"
number				WEAPONINDEX_ROCKET_LAUNCHER
projectile			"rocket"
numprojectiles		1
speed				650
offset				{8, 0, -8}
}

projectileinfo
{
name				"hyperblasterbolt"
damage				15
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"HyperBlaster"
number				WEAPONINDEX_HYPERBLASTER
projectile			"hyperblasterbolt"
numprojectiles		1
speed				1000
offset				{24, 0, -8}
}

projectileinfo
{
name				"slug"
damage				100
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Railgun"
number				WEAPONINDEX_RAILGUN
projectile			"slug"
numprojectiles		1
speed				0
}

projectileinfo
{
name				"bfgblast"
damage				200
radius				1000
damagetype			$evalint(IMPACT_DAMAGE|SPLASH_DAMAGE)
}

weaponinfo
{
name				"BFG10K"
number				WEAPONINDEX_BFG
projectile			"bfgblast"
numprojectiles		1
speed				400
offset				{8, 0, -8}
spinup				1
}
