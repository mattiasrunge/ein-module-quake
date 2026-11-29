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
// fuzw.c -- how much a bot wants to fight with each weapon of Quake II's,
// after OpenArena's: nothing without the weapon or its ammo, else the
// weight its bot's file gives it (BLW, SGW, SSGW, MGW, CGW, GLW, RLW, HBW,
// RGW, BFW), more or less by how far away the enemy is. A switch's case
// weighs what is below it, and botlib blends one case into the next.

weight "Blaster"
{
	switch(INVENTORY_BLASTER)
	{
		case 1: return 0;
		default: return BLW;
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
						case 400: return SGW;
						case 900: return $evalint(SGW*0.5);
						default: return $evalint(SGW*0.2);
					}
				}
			}
		}
	}
}

weight "Super Shotgun"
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

weight "Machinegun"
{
	switch(INVENTORY_MACHINEGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_BULLETS)
			{
				case 1: return 0;
				default: return MGW;
			}
		}
	}
}

weight "Chaingun"
{
	switch(INVENTORY_CHAINGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_BULLETS)
			{
				case 10: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 800: return CGW;
						default: return $evalint(CGW*0.4);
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
			switch(INVENTORY_GRENADES)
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
						case 100: return $evalint(RLW*0.4);
						case 1000: return RLW;
						default: return $evalint(RLW*0.6);
					}
				}
			}
		}
	}
}

weight "HyperBlaster"
{
	switch(INVENTORY_HYPERBLASTER)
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
						case 800: return HBW;
						default: return $evalint(HBW*0.5);
					}
				}
			}
		}
	}
}

weight "Railgun"
{
	switch(INVENTORY_RAILGUN)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_SLUGS)
			{
				case 1: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 200: return $evalint(RGW*0.5);
						default: return RGW;
					}
				}
			}
		}
	}
}

weight "BFG10K"
{
	switch(INVENTORY_BFG10K)
	{
		case 1: return 0;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 50: return 0;
				default:
				{
					switch(ENEMY_HORIZONTAL_DIST)
					{
						case 200: return $evalint(BFW*0.3);
						default: return BFW;
					}
				}
			}
		}
	}
}
