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
// weapons.c -- Quake's weapons in deathmatch as the bots aim and shoot
// them: each one's projectile, its speed (0 for those that hit at once),
// its spread in degrees and where it leaves the player, below the eye,
// from id's game code (weapons.qc): a shot leaves at 16 above the player's
// origin, its eye 22. The axe reaches 64, the Thunderbolt 600, which the
// weights say (fuzw.c).

#include "inv.h"

#define IMPACT_DAMAGE			1		//straight impact damage
#define SPLASH_DAMAGE			2		//splash damage

projectileinfo
{
name				"axeblow"
damage				20
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Axe"
number				WEAPONINDEX_AXE
projectile			"axeblow"
numprojectiles		1
speed				0
offset				{0, 0, -6}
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
numprojectiles		6
hspread				2.3
vspread				2.3
speed				0
offset				{0, 0, -6}
}

projectileinfo
{
name				"supershotgunpellet"
damage				4
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Double-barrelled Shotgun"
number				WEAPONINDEX_SUPERSHOTGUN
projectile			"supershotgunpellet"
numprojectiles		14
hspread				8
vspread				4.6
speed				0
offset				{0, 0, -6}
}

projectileinfo
{
name				"nail"
damage				9
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Nailgun"
number				WEAPONINDEX_NAILGUN
projectile			"nail"
numprojectiles		1
speed				1000
offset				{8, 0, -6}
}

projectileinfo
{
name				"supernail"
damage				18
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Super Nailgun"
number				WEAPONINDEX_SUPERNAILGUN
projectile			"supernail"
numprojectiles		1
speed				1000
offset				{8, 0, -6}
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
offset				{8, 0, -6}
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
speed				1000
offset				{8, 0, -6}
}

projectileinfo
{
name				"bolt"
damage				30
damagetype			IMPACT_DAMAGE
}

weaponinfo
{
name				"Thunderbolt"
number				WEAPONINDEX_LIGHTNING
projectile			"bolt"
numprojectiles		1
speed				0
offset				{0, 0, -6}
}
