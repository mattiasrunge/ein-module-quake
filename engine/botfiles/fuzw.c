/*
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2006 Dmn_clown (aka: Bob Isaac (rjisaac@gmail.com))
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
// fuzw.c -- how much a bot wants to fight with each weapon of Quake's,
// after OpenArena's: nothing without the weapon or its ammo, else the
// weight its bot's file gives it (AXW, SGW, SSGW, NGW, SNGW, GLW, RLW,
// LGW), more or less by how far away the enemy is: the axe up close, the
// Thunderbolt within its 600, explosives not at the bot's own feet. A
// switch's case weighs what is below it, and botlib blends one case into
// the next.

weight "Axe"
{
	switch(INVENTORY_AXE)
	{
		case 1: return 0;
		default:
		{
			switch(ENEMY_HORIZONTAL_DIST)
			{
				case 80: return AXW;
				default: return 1;
			}
		}
	}
}

weight "Shotgun"
{
	switch(INVENTORY_SHOTGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 1: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 500: return SGW;
						case 1000: return $evalint(SGW*0.5);
						default: return $evalint(SGW*0.2);
					}
				}
			}
		}
	}
}

weight "Double-barrelled Shotgun"
{
	switch(INVENTORY_SUPERSHOTGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 2: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 250: return SSGW;
						case 600: return $evalint(SSGW*0.4);
						default: return $evalint(SSGW*0.1);
					}
				}
			}
		}
	}
}

weight "Nailgun"
{
	switch(INVENTORY_NAILGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_NAILS)
			{
				case 1: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 800: return NGW;
						default: return $evalint(NGW*0.5);
					}
				}
			}
		}
	}
}

weight "Super Nailgun"
{
	switch(INVENTORY_SUPERNAILGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_NAILS)
			{
				case 2: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 800: return SNGW;
						default: return $evalint(SNGW*0.5);
					}
				}
			}
		}
	}
}

weight "Grenade Launcher"
{
	switch(INVENTORY_GRENADELAUNCHER)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_ROCKETS)
			{
				case 1: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 150: return $evalint(GLW*0.2);
						case 700: return GLW;
						default: return $evalint(GLW*0.3);
					}
				}
			}
		}
	}
}

weight "Rocket Launcher"
{
	switch(INVENTORY_ROCKETLAUNCHER)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_ROCKETS)
			{
				case 1: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 120: return $evalint(RLW*0.3);
						case 1200: return RLW;
						default: return $evalint(RLW*0.6);
					}
				}
			}
		}
	}
}

weight "Thunderbolt"
{
	switch(INVENTORY_LIGHTNING)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 1: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 600: return LGW;
						default: return 0;
					}
				}
			}
		}
	}
}
