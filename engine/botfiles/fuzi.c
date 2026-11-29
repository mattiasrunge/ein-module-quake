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
// fuzi.c -- how much a bot wants each item of Quake's, by the class the
// server gives it (items.c), after OpenArena's: health the less it has,
// armor that takes more than the bot's own, a weapon it lacks by the
// weight its bot's file gives it (SSGW, NGW, SNGW, GLW, RLW, LGW) and one
// it has for the ammo in it, ammo for a weapon it has, a backpack, and the
// powerups (QW, INW, IVW). Health and armor weigh twice as much the more
// the bot's file says so (FPH, FPA). botlib weighs each against how long it
// takes to get there.

//health: rotten health and the 25 stop at 100, a megahealth at 250

weight "item_health_small"
{
	switch(INVENTORY_HEALTH)
	{
		case 30: return $evalint(FPH*30);
		case 60: return $evalint(FPH*15);
		case 100: return $evalint(FPH*8);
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

weight "item_health_mega"
{
	switch(INVENTORY_HEALTH)
	{
		case 60: return $evalint(FPH*200);
		case 100: return $evalint(FPH*150);
		case 150: return $evalint(FPH*30);
		case 250: return $evalint(FPH*5);
		default: return 0;
	}
}

//armor: Quake takes one only while it would take more than the bot's: green
//30 points, yellow 90, red 160

weight "item_armor1"
{
	switch(INVENTORY_ARMOR)
	{
		case 15: return $evalint(FPA*60);
		case 30: return $evalint(FPA*30);
		default: return 0;
	}
}

weight "item_armor2"
{
	switch(INVENTORY_ARMOR)
	{
		case 30: return $evalint(FPA*100);
		case 60: return $evalint(FPA*60);
		case 90: return $evalint(FPA*30);
		default: return 0;
	}
}

weight "item_armorInv"
{
	switch(INVENTORY_ARMOR)
	{
		case 30: return $evalint(FPA*150);
		case 90: return $evalint(FPA*110);
		case 160: return $evalint(FPA*50);
		default: return 0;
	}
}

//weapons: wanted while the bot lacks them, then for their ammo

weight "weapon_supershotgun"
{
	switch(INVENTORY_SUPERSHOTGUN)
	{
		case 1: return SSGW;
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

weight "weapon_nailgun"
{
	switch(INVENTORY_NAILGUN)
	{
		case 1: return NGW;
		default:
		{
			switch(INVENTORY_NAILS)
			{
				case 50: return 15;
				default: return 2;
			}
		}
	}
}

weight "weapon_supernailgun"
{
	switch(INVENTORY_SUPERNAILGUN)
	{
		case 1: return SNGW;
		default:
		{
			switch(INVENTORY_NAILS)
			{
				case 50: return 15;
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
			switch(INVENTORY_ROCKETS)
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
				case 10: return 15;
				default: return 2;
			}
		}
	}
}

weight "weapon_lightning"
{
	switch(INVENTORY_LIGHTNING)
	{
		case 1: return LGW;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 20: return 15;
				default: return 2;
			}
		}
	}
}

//ammo: for a weapon the bot has, the more the less it carries; a little
//for none, as the axe and the shotgun need shells

weight "item_shells"
{
	switch(INVENTORY_SUPERSHOTGUN)
	{
		case 1:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 15;
				case 50: return 5;
				default: return 0;
			}
		}
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 40;
				case 50: return 20;
				case 100: return 4;
				default: return 0;
			}
		}
	}
}

weight "item_shells_large"
{
	switch(INVENTORY_SUPERSHOTGUN)
	{
		case 1:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 15;
				case 50: return 5;
				default: return 0;
			}
		}
		default:
		{
			switch(INVENTORY_SHELLS)
			{
				case 20: return 50;
				case 50: return 30;
				case 100: return 6;
				default: return 0;
			}
		}
	}
}

weight "item_spikes"
{
	switch(INVENTORY_NAILGUN)
	{
		case 1:
		{
			switch(INVENTORY_SUPERNAILGUN)
			{
				case 1: return 2;
				default:
				{
					switch(INVENTORY_NAILS)
					{
						case 50: return 40;
						case 100: return 20;
						case 200: return 4;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_NAILS)
			{
				case 50: return 40;
				case 100: return 20;
				case 200: return 4;
				default: return 0;
			}
		}
	}
}

weight "item_spikes_large"
{
	switch(INVENTORY_NAILGUN)
	{
		case 1:
		{
			switch(INVENTORY_SUPERNAILGUN)
			{
				case 1: return 2;
				default:
				{
					switch(INVENTORY_NAILS)
					{
						case 50: return 50;
						case 100: return 30;
						case 200: return 6;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_NAILS)
			{
				case 50: return 50;
				case 100: return 30;
				case 200: return 6;
				default: return 0;
			}
		}
	}
}

weight "item_rockets"
{
	switch(INVENTORY_GRENADELAUNCHER)
	{
		case 1:
		{
			switch(INVENTORY_ROCKETLAUNCHER)
			{
				case 1: return 2;
				default:
				{
					switch(INVENTORY_ROCKETS)
					{
						case 10: return 60;
						case 30: return 25;
						case 100: return 5;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_ROCKETS)
			{
				case 10: return 60;
				case 30: return 25;
				case 100: return 5;
				default: return 0;
			}
		}
	}
}

weight "item_rockets_large"
{
	switch(INVENTORY_GRENADELAUNCHER)
	{
		case 1:
		{
			switch(INVENTORY_ROCKETLAUNCHER)
			{
				case 1: return 2;
				default:
				{
					switch(INVENTORY_ROCKETS)
					{
						case 10: return 70;
						case 30: return 35;
						case 100: return 6;
						default: return 0;
					}
				}
			}
		}
		default:
		{
			switch(INVENTORY_ROCKETS)
			{
				case 10: return 70;
				case 30: return 35;
				case 100: return 6;
				default: return 0;
			}
		}
	}
}

weight "item_cells"
{
	switch(INVENTORY_LIGHTNING)
	{
		case 1: return 2;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 20: return 60;
				case 50: return 25;
				case 100: return 5;
				default: return 0;
			}
		}
	}
}

weight "item_cells_large"
{
	switch(INVENTORY_LIGHTNING)
	{
		case 1: return 2;
		default:
		{
			switch(INVENTORY_CELLS)
			{
				case 20: return 70;
				case 50: return 35;
				case 100: return 6;
				default: return 0;
			}
		}
	}
}

//a backpack a player dropped, with whatever they carried

weight "item_backpack"
{
	return 40;
}

//powerups; the biosuit is for slime and lava, which bots keep out of

weight "item_artifact_super_damage"
{
	return QW;
}

weight "item_artifact_invulnerability"
{
	return INW;
}

weight "item_artifact_invisibility"
{
	return IVW;
}

weight "item_artifact_envirosuit"
{
	return 10;
}
