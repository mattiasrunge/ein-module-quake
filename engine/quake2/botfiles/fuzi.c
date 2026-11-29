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
// fuzi.c -- how much a bot wants each item of Quake II's, by its class
// (items.c), after OpenArena's: health the less it has, armor the less it
// wears, a weapon it lacks by the weight its bot's file gives it (SGW, SSGW,
// MGW, CGW, GLW, RLW, HBW, RGW, BFW) and one it has for the ammo in it,
// ammo for a weapon it has, and the powerups (QW, INW, PSW). Health and
// armor weigh twice as much the more the bot's file says so (FPH, FPA).
// botlib weighs each against how long it takes to get there.

//health: Quake II's health and large health stop at 100, a stimpack and a
//mega health do not
weight "item_health_small"
{
	switch(INVENTORY_HEALTH)
	{
		case 30: return $evalint(FPH*40);
		case 60: return $evalint(FPH*20);
		case 100: return $evalint(FPH*12);
		case 200: return $evalint(FPH*4);
		default: return 0;
	}
}

weight "item_health"
{
	switch(INVENTORY_HEALTH)
	{
		case 30: return $evalint(FPH*90);
		case 60: return $evalint(FPH*60);
		case 90: return $evalint(FPH*30);
		case 100: return $evalint(FPH*10);
		default: return 0;
	}
}

weight "item_health_large"
{
	switch(INVENTORY_HEALTH)
	{
		case 30: return $evalint(FPH*120);
		case 60: return $evalint(FPH*90);
		case 90: return $evalint(FPH*40);
		case 100: return $evalint(FPH*15);
		default: return 0;
	}
}

weight "item_health_mega"
{
	switch(INVENTORY_HEALTH)
	{
		case 60: return $evalint(FPH*200);
		case 100: return $evalint(FPH*150);
		case 150: return $evalint(FPH*80);
		default: return 0;
	}
}

weight "item_adrenaline"
{
	switch(INVENTORY_HEALTH)
	{
		case 60: return $evalint(FPH*80);
		default: return $evalint(FPH*40);
	}
}

weight "item_ancient_head"
{
	return $evalint(FPH*20);
}

//armor
weight "item_armor_body"
{
	switch(INVENTORY_ARMOR)
	{
		case 50: return $evalint(FPA*150);
		case 100: return $evalint(FPA*100);
		case 150: return $evalint(FPA*50);
		case 200: return $evalint(FPA*15);
		default: return 0;
	}
}

weight "item_armor_combat"
{
	switch(INVENTORY_ARMOR)
	{
		case 30: return $evalint(FPA*100);
		case 60: return $evalint(FPA*60);
		case 100: return $evalint(FPA*20);
		default: return 0;
	}
}

weight "item_armor_jacket"
{
	switch(INVENTORY_ARMOR)
	{
		case 25: return $evalint(FPA*60);
		case 50: return $evalint(FPA*25);
		default: return 0;
	}
}

weight "item_armor_shard"
{
	switch(INVENTORY_ARMOR)
	{
		case 50: return $evalint(FPA*15);
		case 200: return $evalint(FPA*6);
		default: return 0;
	}
}

weight "item_power_screen"
{
	switch(INVENTORY_POWERSCREEN)
	{
		case 1:
		{
			switch(INVENTORY_POWERSHIELD)
			{
				case 1: return $evalint(PSW*0.5);
				default: return 0;
			}
		}
		default: return 0;
	}
}

weight "item_power_shield"
{
	switch(INVENTORY_POWERSHIELD)
	{
		case 1: return PSW;
		default: return 0;
	}
}

//weapons: wanted while the bot lacks them, then for their ammo
weight "weapon_shotgun"
{
	switch(INVENTORY_SHOTGUN)
	{
		case 1: return SGW;
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 15;
				default: return 2;
			}
		}
	}
}

weight "weapon_supershotgun"
{
	switch(INVENTORY_SUPERSHOTGUN)
	{
		case 1: return SSGW;
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 20;
				default: return 2;
			}
		}
	}
}

weight "weapon_machinegun"
{
	switch(INVENTORY_MACHINEGUN)
	{
		case 1: return MGW;
		default:
		{
			switch(INVENTORY_BULLETS)
			{
				case 50: return 15;
				default: return 2;
			}
		}
	}
}

weight "weapon_chaingun"
{
	switch(INVENTORY_CHAINGUN)
	{
		case 1: return CGW;
		default:
		{
			switch(INVENTORY_BULLETS)
			{
				case 50: return 20;
				default: return 2;
			}
		}
	}
}

weight "weapon_grenadelauncher"
{
	switch(INVENTORY_GRENADELAUNCHER)
	{
		case 1: return GLW;
		default:
		{
			switch(INVENTORY_GRENADES)
			{
				case 10: return 15;
				default: return 2;
			}
		}
	}
}

weight "weapon_rocketlauncher"
{
	switch(INVENTORY_ROCKETLAUNCHER)
	{
		case 1: return RLW;
		default:
		{
			switch(INVENTORY_ROCKETS)
			{
				case 10: return 30;
				default: return 3;
			}
		}
	}
}

weight "weapon_hyperblaster"
{
	switch(INVENTORY_HYPERBLASTER)
	{
		case 1: return HBW;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 50: return 20;
				default: return 2;
			}
		}
	}
}

weight "weapon_railgun"
{
	switch(INVENTORY_RAILGUN)
	{
		case 1: return RGW;
		default:
		{
			switch(INVENTORY_SLUGS)
			{
				case 10: return 30;
				default: return 3;
			}
		}
	}
}

weight "weapon_bfg"
{
	switch(INVENTORY_BFG10K)
	{
		case 1: return BFW;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 100: return 30;
				default: return 3;
			}
		}
	}
}

//ammo: wanted for a weapon the bot has, the more the less it has
weight "ammo_shells"
{
	switch(INVENTORY_SHOTGUN)
	{
		case 1:
		{
			switch(INVENTORY_SUPERSHOTGUN)
			{
				case 1: return 5;
				default:
				{
					switch(INVENTORY_SHELLS)
					{
						case 20: return 40;
						case 60: return 20;
						case 100: return 5;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 40;
				case 60: return 20;
				case 100: return 5;
				default: return 0;
			}
		}
	}
}

weight "ammo_bullets"
{
	switch(INVENTORY_MACHINEGUN)
	{
		case 1:
		{
			switch(INVENTORY_CHAINGUN)
			{
				case 1: return 5;
				default:
				{
					switch(INVENTORY_BULLETS)
					{
						case 50: return 40;
						case 150: return 20;
						case 200: return 5;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_BULLETS)
			{
				case 50: return 40;
				case 150: return 20;
				case 200: return 5;
				default: return 0;
			}
		}
	}
}

weight "ammo_grenades"
{
	switch(INVENTORY_GRENADELAUNCHER)
	{
		case 1: return 5;
		default:
		{
			switch(INVENTORY_GRENADES)
			{
				case 10: return 40;
				case 30: return 15;
				case 50: return 5;
				default: return 0;
			}
		}
	}
}

weight "ammo_cells"
{
	switch(INVENTORY_HYPERBLASTER)
	{
		case 1:
		{
			switch(INVENTORY_BFG10K)
			{
				case 1: return 5;
				default:
				{
					switch(INVENTORY_CELLS)
					{
						case 50: return 50;
						case 150: return 20;
						case 200: return 5;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 50: return 50;
				case 150: return 20;
				case 200: return 5;
				default: return 0;
			}
		}
	}
}

weight "ammo_rockets"
{
	switch(INVENTORY_ROCKETLAUNCHER)
	{
		case 1: return 5;
		default:
		{
			switch(INVENTORY_ROCKETS)
			{
				case 10: return 60;
				case 30: return 25;
				case 50: return 5;
				default: return 0;
			}
		}
	}
}

weight "ammo_slugs"
{
	switch(INVENTORY_RAILGUN)
	{
		case 1: return 5;
		default:
		{
			switch(INVENTORY_SLUGS)
			{
				case 10: return 60;
				case 30: return 25;
				case 50: return 5;
				default: return 0;
			}
		}
	}
}

//powerups
weight "item_quad"
{
	return QW;
}

weight "item_invulnerability"
{
	return INW;
}

weight "item_silencer"
{
	return 5;
}

weight "item_breather"
{
	return 5;
}

weight "item_enviro"
{
	return 10;
}

weight "item_bandolier"
{
	switch(INVENTORY_BANDOLIER)
	{
		case 1: return 40;
		default: return 5;
	}
}

weight "item_pack"
{
	switch(INVENTORY_AMMOPACK)
	{
		case 1: return 60;
		default: return 10;
	}
}
