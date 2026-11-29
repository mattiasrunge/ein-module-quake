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
// bot_ai.c -- how a bot plays Quake II: Quake III's AI nodes (ai_dmnet.c)
// and what they decide by (ai_dmq3.c), trimmed to a free for all and a
// cooperative game with Quake II's weapons. A bot seeks the items it wants
// most (its long term goal) and those it passes by (nearby goals), fights
// the enemy it sees, chases one it lost sight of while it feels strong,
// retreats while it feels weak, opens the doors on its way with their
// buttons and triggers, and respawns when it dies. In a deathmatch its
// enemies are the other players; in a cooperative game they are the
// monsters, and it follows the nearest person rather than the items,
// shoots past the players and leaves the level's exit to the people. No
// teams, chat, camping or rocket jumps.

#include "bot_local.h"

#define Square(x) ((x) * (x))

static int AINode_Intermission(bot_state_t *bs);
static int AINode_Respawn(bot_state_t *bs);
static int AINode_Seek_LTG(bot_state_t *bs);
static int AINode_Seek_NBG(bot_state_t *bs);
static int AINode_Battle_Fight(bot_state_t *bs);
static int AINode_Battle_Chase(bot_state_t *bs);
static int AINode_Battle_Retreat(bot_state_t *bs);
static int AINode_Battle_NBG(bot_state_t *bs);
static int AINode_Seek_ActivateEntity(bot_state_t *bs);

static float
BotFloat(bot_state_t *bs, int index)
{
	return botlib->ai.Characteristic_BFloat(bs->character, index, 0, 1);
}

static float
AngleDifference(float ang1, float ang2)
{
	float diff;

	diff = ang1 - ang2;

	if (ang1 > ang2)
	{
		if (diff > 180.0)
		{
			diff -= 360.0;
		}
	}
	else if (diff < -180.0)
	{
		diff += 360.0;
	}

	return diff;
}

/*
 * The bot's own state.
 */

static qboolean
BotIsDead(bot_state_t *bs)
{
	return bs->ent->deadflag || (bs->ent->health <= 0);
}

static qboolean
BotIsObserver(bot_state_t *bs)
{
	return bs->ent->client->resp.spectator;
}

static qboolean
BotInLavaOrSlime(bot_state_t *bs)
{
	vec3_t feet;

	VectorCopy(bs->origin, feet);
	feet[2] -= 23;
	return botlib->aas.AAS_PointContents(feet) & (CONTENTS_LAVA | CONTENTS_SLIME);
}

// The weapon the bot holds, by botlib's number for it.
static int
BotHeldWeapon(bot_state_t *bs)
{
	static const char *names[] = {
		NULL, "Blaster", "Shotgun", "Super Shotgun", "Machinegun", "Chaingun",
		"Grenade Launcher", "Rocket Launcher", "HyperBlaster", "Railgun", "BFG10K"
	};
	gitem_t *weapon;
	int i;

	weapon = bs->ent->client->pers.weapon;

	for (i = 1; weapon && i < sizeof(names) / sizeof(names[0]); i++)
	{
		if (!strcmp(weapon->pickup_name, names[i]))
		{
			return i;
		}
	}

	return 0;
}

static void
BotChooseWeapon(bot_state_t *bs)
{
	int weaponnum;

	if ((bs->ent->client->weaponstate == WEAPON_ACTIVATING) ||
		(bs->ent->client->weaponstate == WEAPON_DROPPING))
	{
		botlib->ea.EA_SelectWeapon(bs->client, bs->weaponnum);
		return;
	}

	weaponnum = botlib->ai.BotChooseBestFightWeapon(bs->ws, bs->inventory);

	if (bs->weaponnum != weaponnum)
	{
		bs->weaponchange_time = BotTime();
	}

	bs->weaponnum = weaponnum;
	botlib->ea.EA_SelectWeapon(bs->client, bs->weaponnum);
}

static void
BotSetupForMovement(bot_state_t *bs)
{
	bot_initmove_t initmove;
	pmove_state_t *pm;

	pm = &bs->ent->client->ps.pmove;
	memset(&initmove, 0, sizeof(initmove));
	VectorCopy(bs->origin, initmove.origin);
	VectorCopy(bs->ent->velocity, initmove.velocity);
	initmove.viewoffset[2] = bs->ent->viewheight;
	initmove.entitynum = bs->entitynum;
	initmove.client = bs->client;
	initmove.thinktime = bs->thinktime;

	if (bs->ent->groundentity)
	{
		initmove.or_moveflags |= MFL_ONGROUND;
	}

	if ((pm->pm_flags & PMF_TIME_TELEPORT) && (pm->pm_time > 0))
	{
		initmove.or_moveflags |= MFL_TELEPORTED;
	}

	if ((pm->pm_flags & PMF_TIME_WATERJUMP) && (pm->pm_time > 0))
	{
		initmove.or_moveflags |= MFL_WATERJUMP;
	}

	initmove.presencetype = (pm->pm_flags & PMF_DUCKED) ? PRESENCE_CROUCH : PRESENCE_NORMAL;

	if (bs->walker > 0.5)
	{
		initmove.or_moveflags |= MFL_WALK;
	}

	VectorCopy(bs->viewangles, initmove.viewangles);
	botlib->ai.BotInitMoveState(bs->ms, &initmove);
}

static void
BotUpdateBattleInventory(bot_state_t *bs, int enemy)
{
	vec3_t dir;
	aas_entityinfo_t entinfo;

	BotEntityInfo(enemy, &entinfo);
	VectorSubtract(entinfo.origin, bs->origin, dir);
	bs->inventory[ENEMY_HEIGHT] = (int)dir[2];
	dir[2] = 0;
	bs->inventory[ENEMY_HORIZONTAL_DIST] = (int)VectorLength(dir);
}

static void
BotCheckAir(bot_state_t *bs)
{
	if ((bs->inventory[INVENTORY_ENVIRONMENTSUIT] <= 0) && (bs->inventory[INVENTORY_REBREATHER] <= 0) &&
		(botlib->aas.AAS_PointContents(bs->eye) & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA)))
	{
		return;
	}

	bs->lastair_time = BotTime();
}

// How much the bot wants to fight, from what it carries.
static float
BotAggression(bot_state_t *bs)
{
	int *inv = bs->inventory;

	if (inv[INVENTORY_QUAD] || inv[INVENTORY_INVULNERABILITY])
	{
		return 70;
	}

	// the monsters are fought with whatever the bot has, while it is not
	// nearly dead
	if (coop->value)
	{
		return inv[INVENTORY_HEALTH] < 30 ? 0 : 60;
	}

	if (inv[ENEMY_HEIGHT] > 200)
	{
		return 0;
	}

	if (inv[INVENTORY_HEALTH] < 50)
	{
		return 0;
	}

	if ((inv[INVENTORY_HEALTH] < 80) && (inv[INVENTORY_ARMOR] < 40))
	{
		return 0;
	}

	if (inv[INVENTORY_BFG10K] && (inv[INVENTORY_CELLS] >= 50))
	{
		return 100;
	}

	if (inv[INVENTORY_RAILGUN] && (inv[INVENTORY_SLUGS] > 5))
	{
		return 95;
	}

	if (inv[INVENTORY_ROCKETLAUNCHER] && (inv[INVENTORY_ROCKETS] > 5))
	{
		return 90;
	}

	if (inv[INVENTORY_HYPERBLASTER] && (inv[INVENTORY_CELLS] > 40))
	{
		return 85;
	}

	if (inv[INVENTORY_CHAINGUN] && (inv[INVENTORY_BULLETS] > 50))
	{
		return 85;
	}

	if (inv[INVENTORY_GRENADELAUNCHER] && (inv[INVENTORY_GRENADES] > 10))
	{
		return 80;
	}

	if (inv[INVENTORY_SUPERSHOTGUN] && (inv[INVENTORY_SHELLS] > 10))
	{
		return 70;
	}

	if ((inv[INVENTORY_SHOTGUN] || inv[INVENTORY_MACHINEGUN]) && (inv[INVENTORY_SHELLS] > 10 || inv[INVENTORY_BULLETS] > 50))
	{
		return 50;
	}

	return 0;
}

static int
BotWantsToRetreat(bot_state_t *bs)
{
	return BotAggression(bs) < 50;
}

static int
BotWantsToChase(bot_state_t *bs)
{
	return BotAggression(bs) > 50;
}

/*
 * Goals.
 */

static int
BotGetAirGoal(bot_state_t *bs, bot_goal_t *goal)
{
	trace_t tr;
	vec3_t end, mins = {-15, -15, -2}, maxs = {15, 15, 2};
	int areanum;

	// up until solid, then down until water
	VectorCopy(bs->origin, end);
	end[2] += 1000;
	BotTrace(&tr, bs->origin, mins, maxs, end, bs->entitynum, CONTENTS_SOLID | CONTENTS_PLAYERCLIP);
	VectorCopy(tr.endpos, end);
	BotTrace(&tr, end, mins, maxs, bs->origin, bs->entitynum, CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA);

	if (tr.fraction <= 0)
	{
		return false;
	}

	areanum = BotPointAreaNum(tr.endpos);

	if (!areanum)
	{
		return false;
	}

	memset(goal, 0, sizeof(*goal));
	VectorCopy(tr.endpos, goal->origin);
	goal->origin[2] -= 2;
	goal->areanum = areanum;
	VectorSet(goal->mins, -15, -15, -1);
	VectorSet(goal->maxs, 15, 15, 1);
	goal->flags = GFL_AIR;
	return true;
}

static int
BotGoForAir(bot_state_t *bs, int tfl, bot_goal_t *ltg, float range)
{
	bot_goal_t goal;

	if (bs->lastair_time >= BotTime() - 6)
	{
		return false;
	}

	if (BotGetAirGoal(bs, &goal))
	{
		botlib->ai.BotPushGoal(bs->gs, &goal);
		return true;
	}

	// a nearby goal out of the water
	while (botlib->ai.BotChooseNBGItem(bs->gs, bs->origin, bs->inventory, tfl, ltg, range))
	{
		botlib->ai.BotGetTopGoal(bs->gs, &goal);

		if (!(botlib->aas.AAS_PointContents(goal.origin) & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA)))
		{
			return true;
		}

		botlib->ai.BotPopGoal(bs->gs);
	}

	botlib->ai.BotResetAvoidGoals(bs->gs);
	return false;
}

static int
BotNearbyGoal(bot_state_t *bs, int tfl, bot_goal_t *ltg, float range)
{
	if (BotGoForAir(bs, tfl, ltg, range))
	{
		return true;
	}

	return botlib->ai.BotChooseNBGItem(bs->gs, bs->origin, bs->inventory, tfl, ltg, range);
}

static int
BotReachedGoal(bot_state_t *bs, bot_goal_t *goal)
{
	if (goal->flags & GFL_ITEM)
	{
		if (botlib->ai.BotTouchingGoal(bs->origin, goal))
		{
			if (!(goal->flags & GFL_DROPPED))
			{
				botlib->ai.BotSetAvoidGoalTime(bs->gs, goal->number, -1);
			}

			return true;
		}

		// the item is not there to see
		if (botlib->ai.BotItemGoalInVisButNotVisible(bs->entitynum, bs->eye, bs->viewangles, goal))
		{
			return true;
		}

		// right above or below it, not swimming
		if ((bs->areanum == goal->areanum) &&
			(bs->origin[0] > goal->origin[0] + goal->mins[0]) && (bs->origin[0] < goal->origin[0] + goal->maxs[0]) &&
			(bs->origin[1] > goal->origin[1] + goal->mins[1]) && (bs->origin[1] < goal->origin[1] + goal->maxs[1]) &&
			!botlib->aas.AAS_Swimming(bs->origin))
		{
			return true;
		}

		return false;
	}

	if (goal->flags & GFL_AIR)
	{
		return botlib->ai.BotTouchingGoal(bs->origin, goal) || (bs->lastair_time > BotTime() - 1);
	}

	return botlib->ai.BotTouchingGoal(bs->origin, goal);
}

// The item the bot is after (its long term goal), chosen again when
// reached, or after a while.
static int
BotLongTermGoal(bot_state_t *bs, int tfl, bot_goal_t *goal)
{
	if (!botlib->ai.BotGetTopGoal(bs->gs, goal))
	{
		bs->ltg_time = 0;
	}
	else if (BotReachedGoal(bs, goal))
	{
		BotChooseWeapon(bs);
		bs->ltg_time = 0;
	}

	if (bs->ltg_time >= BotTime())
	{
		return true;
	}

	botlib->ai.BotPopGoal(bs->gs);

	if (botlib->ai.BotChooseLTGItem(bs->gs, bs->origin, bs->inventory, tfl))
	{
		bs->ltg_time = BotTime() + 20;
	}
	else
	{
		// stuck with every goal avoided: start over
		botlib->ai.BotResetAvoidGoals(bs->gs);
		botlib->ai.BotResetAvoidReach(bs->ms);
	}

	return botlib->ai.BotGetTopGoal(bs->gs, goal);
}

// Somewhere to wander to, away from walls and not into lava or slime.
static void
BotRoamGoal(bot_state_t *bs, vec3_t goal)
{
	trace_t tr;
	vec3_t dir, bestorg, belowbestorg;
	float len, rnd;
	int i;

	for (i = 0; i < 10; i++)
	{
		VectorCopy(bs->origin, bestorg);
		rnd = random();

		if (rnd > 0.25)
		{
			bestorg[0] += (random() < 0.5 ? -1 : 1) * (800 * random() + 100);
		}

		if (rnd < 0.75)
		{
			bestorg[1] += (random() < 0.5 ? -1 : 1) * (800 * random() + 100);
		}

		bestorg[2] += 2 * 48 * crandom();
		BotTrace(&tr, bs->origin, NULL, NULL, bestorg, bs->entitynum, MASK_SOLID);
		VectorSubtract(tr.endpos, bs->origin, dir);
		len = VectorNormalize(dir);

		if (len > 200)
		{
			VectorScale(dir, len * tr.fraction - 40, dir);
			VectorAdd(bs->origin, dir, bestorg);
			VectorCopy(bestorg, belowbestorg);
			belowbestorg[2] -= 800;
			BotTrace(&tr, bestorg, NULL, NULL, belowbestorg, bs->entitynum, MASK_SOLID);

			if (!tr.startsolid)
			{
				tr.endpos[2]++;

				if (!(gi.pointcontents(tr.endpos) & (CONTENTS_LAVA | CONTENTS_SLIME)))
				{
					VectorCopy(bestorg, goal);
					return;
				}
			}
		}
	}

	VectorCopy(bestorg, goal);
}

/*
 * Moving.
 */

static void
BotRandomMove(bot_state_t *bs, bot_moveresult_t *moveresult)
{
	vec3_t dir, angles;

	VectorSet(angles, 0, random() * 360, 0);
	AngleVectors(angles, dir, NULL, NULL);
	botlib->ai.BotMoveInDirection(bs->ms, dir, 400, MOVE_WALK);
	moveresult->failure = false;
	VectorCopy(dir, moveresult->movedir);
}

/*
 * Buttons, doors and triggers, as Quake III's activate goals (ai_dmq3.c):
 * a closed door on the bot's route that its own touch does not open, and
 * what opens it, a button to press or shoot or a trigger to walk into,
 * found by the map's targets, through trigger_relays and the trigger_keys
 * of keys the bot holds. Meanwhile its routes go round the door.
 */

// The map's entity with the brush model `model`, or 0.
static int
BotBSPEntityOfModel(const char *model)
{
	char value[MAX_QPATH];
	int ent;

	for (ent = botlib->aas.AAS_NextBSPEntity(0); ent; ent = botlib->aas.AAS_NextBSPEntity(ent))
	{
		if (botlib->aas.AAS_ValueForBSPEpairKey(ent, "model", value, sizeof(value)) && !strcmp(value, model))
		{
			return ent;
		}
	}

	return 0;
}

// The edict of the map's brush entity `bspent`, or none.
static edict_t *
BotEdictOfBSPEntity(int bspent)
{
	char model[MAX_QPATH];

	if (!botlib->aas.AAS_ValueForBSPEpairKey(bspent, "model", model, sizeof(model)) || (model[0] != '*'))
	{
		return NULL;
	}

	return BotModelEdict(atoi(model + 1));
}

// The area with routes from `start` down to `depth` below it, nearest
// first or, with `lowest`, lowest first; `point` where it is met.
static int
BotAreaBelow(vec3_t start, float depth, qboolean lowest, vec3_t point)
{
	int i, numareas, areas[10];
	vec3_t end, points[10];

	VectorCopy(start, end);
	end[2] -= depth;
	numareas = botlib->aas.AAS_TraceAreas(start, end, areas, points, 10);

	for (i = 0; i < numareas; i++)
	{
		if (botlib->aas.AAS_AreaReachability(areas[lowest ? numareas - 1 - i : i]))
		{
			if (point)
			{
				VectorCopy(points[lowest ? numareas - 1 - i : i], point);
			}

			return areas[lowest ? numareas - 1 - i : i];
		}
	}

	return 0;
}

// The goal of a button, func_button: pressed by walking into it, or shot
// from where the bot sees it when it has health.
static qboolean
BotFuncButtonActivateGoal(bot_state_t *bs, int bspent, bot_activategoal_t *activategoal)
{
	vec3_t size, start, angles, movedir, origin, goalorigin, bboxmins, bboxmaxs;
	vec3_t extramins = {1, 1, 1}, extramaxs = {-1, -1, -1};
	float lip, dist, health, angle;
	edict_t *button;
	trace_t tr;
	int i, areanum;

	activategoal->shoot = false;
	VectorClear(activategoal->target);
	button = BotEdictOfBSPEntity(bspent);

	if (!button)
	{
		return false;
	}

	lip = 0;
	botlib->aas.AAS_FloatForBSPEpairKey(bspent, "lip", &lip);
	angle = 0;
	botlib->aas.AAS_FloatForBSPEpairKey(bspent, "angle", &angle);
	VectorSet(angles, 0, angle, 0);
	G_SetMovedir(angles, movedir);
	VectorSubtract(button->absmax, button->absmin, size);
	VectorAdd(button->absmin, button->absmax, origin);
	VectorScale(origin, 0.5, origin);
	// how far in front of its middle it is touched
	dist = 0.5 * (fabs(movedir[0]) * size[0] + fabs(movedir[1]) * size[1] + fabs(movedir[2]) * size[2]);
	health = 0;
	botlib->aas.AAS_FloatForBSPEpairKey(bspent, "health", &health);
	botlib->aas.AAS_PresenceTypeBoundingBox(PRESENCE_CROUCH, bboxmins, bboxmaxs);

	if (health)
	{
		VectorMA(origin, -dist, movedir, goalorigin);
		VectorCopy(goalorigin, activategoal->target);
		activategoal->shoot = true;
		BotTrace(&tr, bs->eye, NULL, NULL, goalorigin, bs->entitynum, MASK_SHOT);

		// seen from where the bot is: shot from there
		if ((tr.fraction >= 1) || (tr.ent == button))
		{
			activategoal->goal.entitynum = button - g_edicts;
			VectorCopy(bs->origin, activategoal->goal.origin);
			activategoal->goal.areanum = bs->areanum;
			VectorSet(activategoal->goal.mins, -8, -8, -8);
			VectorSet(activategoal->goal.maxs, 8, 8, 8);
			return true;
		}

		// else from in front of it
		for (i = 0; i < 3; i++)
		{
			dist += fabs(movedir[i]) * fabs(movedir[i] < 0 ? bboxmaxs[i] : bboxmins[i]);
		}

		VectorMA(origin, -dist, movedir, goalorigin);
		VectorCopy(goalorigin, start);
		start[2] += 24;
		areanum = BotAreaBelow(start, 512, true, activategoal->goal.origin);

		if (!areanum)
		{
			return false;
		}

		activategoal->goal.areanum = areanum;
		VectorSet(activategoal->goal.mins, 8, 8, 8);
		VectorSet(activategoal->goal.maxs, -8, -8, -8);
	}
	else
	{
		for (i = 0; i < 3; i++)
		{
			dist += fabs(movedir[i]) * fabs(movedir[i] < 0 ? bboxmaxs[i] : bboxmins[i]);
		}

		VectorMA(origin, -dist, movedir, goalorigin);
		VectorCopy(goalorigin, start);
		start[2] += 24;
		areanum = BotAreaBelow(start, 100, false, NULL);

		if (!areanum)
		{
			return false;
		}

		VectorCopy(origin, activategoal->goal.origin);
		activategoal->goal.areanum = areanum;
		VectorSubtract(button->absmin, origin, activategoal->goal.mins);
		VectorSubtract(button->absmax, origin, activategoal->goal.maxs);
	}

	for (i = 0; i < 3; i++)
	{
		if (movedir[i] < 0)
		{
			activategoal->goal.maxs[i] += fabs(movedir[i]) * fabs(extramaxs[i]);
		}
		else
		{
			activategoal->goal.mins[i] += fabs(movedir[i]) * fabs(extramins[i]);
		}
	}

	activategoal->goal.entitynum = button - g_edicts;
	return true;
}

// The goal of a door that opens when shot: shot from where the bot is.
static qboolean
BotFuncDoorActivateGoal(bot_state_t *bs, edict_t *door, bot_activategoal_t *activategoal)
{
	VectorAdd(door->absmin, door->absmax, activategoal->target);
	VectorScale(activategoal->target, 0.5, activategoal->target);
	activategoal->shoot = true;
	activategoal->goal.entitynum = door - g_edicts;
	VectorCopy(bs->origin, activategoal->goal.origin);
	activategoal->goal.areanum = bs->areanum;
	VectorSet(activategoal->goal.mins, -8, -8, -8);
	VectorSet(activategoal->goal.maxs, 8, 8, 8);
	return true;
}

// The goal of a trigger, trigger_multiple or trigger_once, a player sets
// off by walking into it: none for one only monsters set off, one that
// waits to be turned on or one used up.
static qboolean
BotTriggerMultipleActivateGoal(bot_state_t *bs, int bspent, bot_activategoal_t *activategoal)
{
	vec3_t origin, start;
	edict_t *trigger;
	int areanum;

	activategoal->shoot = false;
	VectorClear(activategoal->target);
	trigger = BotEdictOfBSPEntity(bspent);

	if (!trigger || !trigger->inuse || !trigger->touch || (trigger->spawnflags & 2) ||
		Bot_KeptOut(trigger, bs->ent))
	{
		return false;
	}

	VectorAdd(trigger->absmin, trigger->absmax, origin);
	VectorScale(origin, 0.5, origin);
	VectorCopy(origin, start);
	start[2] += 24;
	areanum = BotAreaBelow(start, 100 + (trigger->absmax[2] - trigger->absmin[2]) * 0.5, false, NULL);

	if (!areanum)
	{
		return false;
	}

	VectorCopy(origin, activategoal->goal.origin);
	activategoal->goal.areanum = areanum;
	VectorSubtract(trigger->absmin, origin, activategoal->goal.mins);
	VectorSubtract(trigger->absmax, origin, activategoal->goal.maxs);
	activategoal->goal.entitynum = trigger - g_edicts;
	return true;
}

static void
BotEnableActivateGoalAreas(bot_activategoal_t *activategoal, qboolean enable)
{
	int i;

	if (activategoal->areasdisabled == !enable)
	{
		return;
	}

	for (i = 0; i < activategoal->numareas; i++)
	{
		botlib->aas.AAS_EnableRoutingArea(activategoal->areas[i], enable);
	}

	activategoal->areasdisabled = !enable;
}

static qboolean
BotPopFromActivateGoalStack(bot_state_t *bs)
{
	if (!bs->activatestack)
	{
		return false;
	}

	BotEnableActivateGoalAreas(bs->activatestack, true);
	bs->activatestack->inuse = false;
	bs->activatestack->justused_time = BotTime();
	bs->activatestack = bs->activatestack->next;
	return true;
}

static qboolean
BotPushOntoActivateGoalStack(bot_state_t *bs, bot_activategoal_t *activategoal)
{
	float besttime;
	int i, best;

	best = -1;
	besttime = BotTime() + 9999;

	for (i = 0; i < MAX_ACTIVATESTACK; i++)
	{
		if (!bs->activategoalheap[i].inuse && (bs->activategoalheap[i].justused_time < besttime))
		{
			besttime = bs->activategoalheap[i].justused_time;
			best = i;
		}
	}

	if (best < 0)
	{
		return false;
	}

	bs->activategoalheap[best] = *activategoal;
	bs->activategoalheap[best].inuse = true;
	bs->activategoalheap[best].next = bs->activatestack;
	bs->activatestack = &bs->activategoalheap[best];
	return true;
}

static void
BotClearActivateGoalStack(bot_state_t *bs)
{
	while (BotPopFromActivateGoalStack(bs))
	{
	}
}

// Whether the bot goes for `entitynum` already, or did in the last two
// seconds.
static qboolean
BotIsGoingToActivateEntity(bot_state_t *bs, int entitynum)
{
	bot_activategoal_t *a;
	int i;

	for (a = bs->activatestack; a; a = a->next)
	{
		if ((a->time >= BotTime()) && (a->goal.entitynum == entitynum))
		{
			return true;
		}
	}

	for (i = 0; i < MAX_ACTIVATESTACK; i++)
	{
		if (!bs->activategoalheap[i].inuse && (bs->activategoalheap[i].goal.entitynum == entitynum) &&
			(bs->activategoalheap[i].justused_time > BotTime() - 2))
		{
			return true;
		}
	}

	return false;
}

// Whether the bot holds the key a trigger_key, `bspent`, takes.
static qboolean
BotHoldsKey(bot_state_t *bs, int bspent)
{
	char classname[MAX_QPATH];
	gitem_t *item;

	if (!botlib->aas.AAS_ValueForBSPEpairKey(bspent, "item", classname, sizeof(classname)))
	{
		return false;
	}

	item = FindItemByClassname(classname);
	return item && bs->ent->client->pers.inventory[ITEM_INDEX(item)];
}

// What opens the closed door `entitynum`, the edict of a brush model: its
// goal in `activategoal`, and the map's entity of it, or 0 when nothing
// does or the door opens as the bot comes, as most do.
static int
BotGetActivateGoal(bot_state_t *bs, int entitynum, bot_activategoal_t *activategoal)
{
	char target[128], classname[128], targetname[10][128];
	int i, ent, cur_entities[10], spawnflags, areas[MAX_ACTIVATEAREAS * 2], numareas, t;
	aas_areainfo_t areainfo;
	float health;
	edict_t *door;

	memset(activategoal, 0, sizeof(*activategoal));
	door = (entitynum > 0) && (entitynum < globals.num_edicts) ? &g_edicts[entitynum] : NULL;

	if (!door || !door->inuse || !door->model || (door->model[0] != '*'))
	{
		return 0;
	}

	ent = BotBSPEntityOfModel(door->model);

	if (!ent || !botlib->aas.AAS_ValueForBSPEpairKey(ent, "classname", classname, sizeof(classname)))
	{
		return 0;
	}

	if (!strcmp(classname, "func_door"))
	{
		health = 0;
		botlib->aas.AAS_FloatForBSPEpairKey(ent, "health", &health);

		// one that has health opens when shot
		if (health)
		{
			BotFuncDoorActivateGoal(bs, door, activategoal);
			return ent;
		}

		spawnflags = 0;
		botlib->aas.AAS_IntForBSPEpairKey(ent, "spawnflags", &spawnflags);

		// one that starts open comes back by itself (DOOR_START_OPEN),
		// and one that is open or opening is let be
		if ((spawnflags & 1) || !VectorCompare(door->s.origin, door->moveinfo.start_origin))
		{
			return 0;
		}

		// the door's areas, those with routes first
		numareas = botlib->aas.AAS_BBoxAreas(door->absmin, door->absmax, areas, MAX_ACTIVATEAREAS * 2);

		for (t = 0; t < 2; t++)
		{
			for (i = 0; (i < numareas) && (activategoal->numareas < MAX_ACTIVATEAREAS); i++)
			{
				if (!botlib->aas.AAS_AreaReachability(areas[i]) != (t == 1))
				{
					continue;
				}

				botlib->aas.AAS_AreaInfo(areas[i], &areainfo);

				if (areainfo.contents & AREACONTENTS_MOVER)
				{
					activategoal->areas[activategoal->numareas++] = areas[i];
				}
			}
		}
	}

	// blocked by or standing on a button, which is pressed already
	if (!strcmp(classname, "func_button"))
	{
		return 0;
	}

	// what targets it, through relays
	if (!botlib->aas.AAS_ValueForBSPEpairKey(ent, "targetname", targetname[0], sizeof(targetname[0])))
	{
		return 0;
	}

	cur_entities[0] = botlib->aas.AAS_NextBSPEntity(0);

	for (i = 0; (i >= 0) && (i < 10);)
	{
		for (ent = cur_entities[i]; ent; ent = botlib->aas.AAS_NextBSPEntity(ent))
		{
			if (botlib->aas.AAS_ValueForBSPEpairKey(ent, "target", target, sizeof(target)) && !strcmp(targetname[i], target))
			{
				cur_entities[i] = botlib->aas.AAS_NextBSPEntity(ent);
				break;
			}
		}

		if (!ent)
		{
			i--;
			continue;
		}

		if (!botlib->aas.AAS_ValueForBSPEpairKey(ent, "classname", classname, sizeof(classname)))
		{
			continue;
		}

		if (!strcmp(classname, "func_button") || !strcmp(classname, "trigger_multiple") || !strcmp(classname, "trigger_once"))
		{
			if (!strcmp(classname, "func_button"))
			{
				health = 0;
				botlib->aas.AAS_FloatForBSPEpairKey(ent, "health", &health);

				// a button something else presses
				if (!health && botlib->aas.AAS_ValueForBSPEpairKey(ent, "targetname", target, sizeof(target)))
				{
					continue;
				}

				if (!BotFuncButtonActivateGoal(bs, ent, activategoal))
				{
					continue;
				}
			}
			else if (!BotTriggerMultipleActivateGoal(bs, ent, activategoal))
			{
				continue;
			}

			// one the bot has tried a while already
			if (bs->activatestack && bs->activatestack->inuse &&
				(bs->activatestack->goal.entitynum == activategoal->goal.entitynum) &&
				(bs->activatestack->time > BotTime()) && (bs->activatestack->start_time < BotTime() - 2))
			{
				continue;
			}

			if (botlib->aas.AAS_AreaReachability(bs->areanum))
			{
				// round the door meanwhile
				BotEnableActivateGoalAreas(activategoal, false);
				t = botlib->aas.AAS_AreaTravelTimeToGoalArea(bs->areanum, bs->origin, activategoal->goal.areanum, bs->tfl);

				if (!t)
				{
					continue;
				}

				activategoal->time = BotTime() + t * 0.01 + 5;
			}

			return ent;
		}

		// passed through by a relay, or a key's lock once the bot has the key
		if ((!strcmp(classname, "trigger_relay") || (!strcmp(classname, "trigger_key") && BotHoldsKey(bs, ent))) &&
			(i < 9) && botlib->aas.AAS_ValueForBSPEpairKey(ent, "targetname", targetname[i + 1], sizeof(targetname[0])))
		{
			i++;
			cur_entities[i] = botlib->aas.AAS_NextBSPEntity(0);
		}
	}

	return 0;
}

static qboolean
BotGoForActivateGoal(bot_state_t *bs, bot_activategoal_t *activategoal)
{
	activategoal->inuse = true;

	if (!activategoal->time)
	{
		activategoal->time = BotTime() + 10;
	}

	activategoal->start_time = BotTime();
	VectorCopy(g_edicts[activategoal->goal.entitynum].s.origin, activategoal->origin);

	if (!BotPushOntoActivateGoalStack(bs, activategoal))
	{
		BotEnableActivateGoalAreas(activategoal, true);
		return false;
	}

	bs->ainode = AINode_Seek_ActivateEntity;
	return true;
}

// Whether the route to `goal` runs into a closed door the bot opens first:
// it goes for what opens it then. Looked at when the goal changes, and
// every few seconds.
static qboolean
BotAIPredictObstacles(bot_state_t *bs, bot_goal_t *goal)
{
	bot_activategoal_t activategoal;
	aas_predictroute_t route;
	int modelnum;
	edict_t *mover;

	if ((bs->predictobstacles_goalareanum == goal->areanum) && (bs->predictobstacles_time > BotTime() - 6))
	{
		return false;
	}

	bs->predictobstacles_goalareanum = goal->areanum;
	bs->predictobstacles_time = BotTime();

	// at most 100 areas or a second ahead
	botlib->aas.AAS_PredictRoute(&route, bs->areanum, bs->origin, goal->areanum, bs->tfl, 100, 1000,
			RSE_USETRAVELTYPE | RSE_ENTERCONTENTS, AREACONTENTS_MOVER, TFL_BRIDGE, 0);

	if (!(route.stopevent & RSE_ENTERCONTENTS) || !(route.endcontents & AREACONTENTS_MOVER))
	{
		return false;
	}

	modelnum = (route.endcontents & AREACONTENTS_MODELNUM) >> AREACONTENTS_MODELNUMSHIFT;
	mover = modelnum ? BotModelEdict(modelnum) : NULL;

	if (!mover)
	{
		return false;
	}

	if (!BotGetActivateGoal(bs, mover - g_edicts, &activategoal))
	{
		BotEnableActivateGoalAreas(&activategoal, true);
		return false;
	}

	if (bs->activatestack && !bs->activatestack->inuse)
	{
		bs->activatestack = NULL;
	}

	if (BotIsGoingToActivateEntity(bs, activategoal.goal.entitynum))
	{
		BotEnableActivateGoalAreas(&activategoal, true);
		return false;
	}

	return BotGoForActivateGoal(bs, &activategoal);
}

// The weapon a button or door is shot with: the blaster, which never runs
// out, or any other with ammunition.
static int
BotSelectActivateWeapon(bot_state_t *bs)
{
	if (bs->inventory[INVENTORY_BLASTER] > 0)
	{
		return WEAPONINDEX_BLASTER;
	}

	if ((bs->inventory[INVENTORY_MACHINEGUN] > 0) && (bs->inventory[INVENTORY_BULLETS] > 0))
	{
		return WEAPONINDEX_MACHINEGUN;
	}

	if ((bs->inventory[INVENTORY_SHOTGUN] > 0) && (bs->inventory[INVENTORY_SHELLS] > 0))
	{
		return WEAPONINDEX_SHOTGUN;
	}

	return bs->weaponnum;
}

// Around whatever blocks the bot: a closed door opened with what opens it,
// when the bot is to, or sideways, the other way when that fails.
static void
BotAIBlocked(bot_state_t *bs, bot_moveresult_t *moveresult, qboolean activate)
{
	vec3_t hordir, sideward, angles, up = {0, 0, 1};
	bot_activategoal_t activategoal;

	if (!moveresult->blocked)
	{
		bs->notblocked_time = BotTime();
		return;
	}

	if (moveresult->type == RESULTTYPE_INSOLIDAREA)
	{
		BotRandomMove(bs, moveresult);
		return;
	}

	if (activate)
	{
		if (BotGetActivateGoal(bs, moveresult->blockentity, &activategoal))
		{
			if (bs->activatestack && !bs->activatestack->inuse)
			{
				bs->activatestack = NULL;
			}

			if (!BotIsGoingToActivateEntity(bs, activategoal.goal.entitynum))
			{
				BotGoForActivateGoal(bs, &activategoal);
			}

			// still in the way when on top of it, or off the routes
			if (!(moveresult->flags & MOVERESULT_ONTOPOFOBSTACLE) && botlib->aas.AAS_AreaReachability(bs->areanum))
			{
				return;
			}
		}
		else
		{
			BotEnableActivateGoalAreas(&activategoal, true);
		}
	}

	VectorSet(hordir, moveresult->movedir[0], moveresult->movedir[1], 0);

	if (VectorNormalize(hordir) < 0.1)
	{
		VectorSet(angles, 0, 360 * random(), 0);
		AngleVectors(angles, hordir, NULL, NULL);
	}

	CrossProduct(hordir, up, sideward);

	if (bs->flags & BFL_AVOIDRIGHT)
	{
		VectorNegate(sideward, sideward);
	}

	if (!botlib->ai.BotMoveInDirection(bs->ms, sideward, 400, MOVE_WALK))
	{
		bs->flags ^= BFL_AVOIDRIGHT;
		VectorMA(sideward, -1, hordir, sideward);
		botlib->ai.BotMoveInDirection(bs->ms, sideward, 400, MOVE_WALK);
	}

	// blocked a while: perhaps another goal is better
	if (bs->notblocked_time < BotTime() - 0.4)
	{
		if (bs->ainode == AINode_Seek_NBG)
		{
			bs->nbg_time = 0;
		}
		else if (bs->ainode == AINode_Seek_LTG)
		{
			bs->ltg_time = 0;
		}
	}
}

// Where the bot looks while it goes for `goal`: where its movement says,
// where its route leads, or around now and then while it waits.
static void
BotMovementView(bot_state_t *bs, bot_moveresult_t *moveresult, bot_goal_t *goal)
{
	vec3_t target, dir;

	if (moveresult->flags & (MOVERESULT_MOVEMENTVIEWSET | MOVERESULT_MOVEMENTVIEW | MOVERESULT_SWIMVIEW))
	{
		VectorCopy(moveresult->ideal_viewangles, bs->ideal_viewangles);
	}
	else if (moveresult->flags & MOVERESULT_WAITING)
	{
		if (random() < bs->thinktime * 0.8)
		{
			BotRoamGoal(bs, target);
			VectorSubtract(target, bs->origin, dir);
			vectoangles(dir, bs->ideal_viewangles);
			bs->ideal_viewangles[2] *= 0.5;
		}
	}
	else if (!(bs->flags & BFL_IDEALVIEWSET))
	{
		if (botlib->ai.BotMovementViewTarget(bs->ms, goal, bs->tfl, 300, target))
		{
			VectorSubtract(target, bs->origin, dir);
			vectoangles(dir, bs->ideal_viewangles);
		}
		else if (DotProduct(moveresult->movedir, moveresult->movedir))
		{
			vectoangles(moveresult->movedir, bs->ideal_viewangles);
		}
		else if (random() < bs->thinktime * 0.8)
		{
			BotRoamGoal(bs, target);
			VectorSubtract(target, bs->origin, dir);
			vectoangles(dir, bs->ideal_viewangles);
		}

		bs->ideal_viewangles[2] *= 0.5;
	}

	if (moveresult->flags & MOVERESULT_MOVEMENTWEAPON)
	{
		bs->weaponnum = moveresult->weapon;
	}
}

// Goes for `goal`; false when the movement failed.
static int
BotGoForGoal(bot_state_t *bs, bot_goal_t *goal, bot_moveresult_t *moveresult)
{
	BotSetupForMovement(bs);
	botlib->ai.BotMoveToGoal(moveresult, bs->ms, goal, bs->tfl);

	if (moveresult->failure)
	{
		// otherwise the bot stays stuck in its area
		botlib->ai.BotResetAvoidReach(bs->ms);
		return false;
	}

	return true;
}

// Strafes around the enemy at the distance it fights from, jumping and
// crouching as its character says, as Quake III's BotAttackMove.
static bot_moveresult_t
BotAttackMove(bot_state_t *bs, int tfl)
{
	float attack_skill, jumper, croucher, dist, strafechange_time;
	vec3_t forward, backward, sideward, hordir, up = {0, 0, 1};
	aas_entityinfo_t entinfo;
	bot_moveresult_t moveresult;
	bot_goal_t goal;
	int movetype, i;

	if (bs->attackchase_time > BotTime())
	{
		memset(&goal, 0, sizeof(goal));
		goal.entitynum = bs->enemy;
		goal.areanum = bs->lastenemyareanum;
		VectorCopy(bs->lastenemyorigin, goal.origin);
		VectorSet(goal.mins, -8, -8, -8);
		VectorSet(goal.maxs, 8, 8, 8);
		BotGoForGoal(bs, &goal, &moveresult);
		return moveresult;
	}

	memset(&moveresult, 0, sizeof(moveresult));
	attack_skill = BotFloat(bs, CHARACTERISTIC_ATTACK_SKILL);
	jumper = BotFloat(bs, CHARACTERISTIC_JUMPER);
	croucher = BotFloat(bs, CHARACTERISTIC_CROUCHER);

	// a really stupid bot just stands and shoots
	if (attack_skill < 0.2)
	{
		return moveresult;
	}

	BotSetupForMovement(bs);
	BotEntityInfo(bs->enemy, &entinfo);
	VectorSubtract(entinfo.origin, bs->origin, forward);
	dist = VectorNormalize(forward);
	VectorNegate(forward, backward);
	movetype = MOVE_WALK;

	if (bs->attackcrouch_time < BotTime() - 1)
	{
		if (random() < jumper)
		{
			movetype = MOVE_JUMP;
		}
		else if (random() < croucher)
		{
			bs->attackcrouch_time = BotTime() + croucher * 5;
		}
	}

	if (bs->attackcrouch_time > BotTime())
	{
		movetype = MOVE_CROUCH;
	}

	if (movetype == MOVE_JUMP)
	{
		if (bs->attackjump_time > BotTime())
		{
			movetype = MOVE_WALK;
		}
		else
		{
			bs->attackjump_time = BotTime() + 1;
		}
	}

	// a stupid bot just walks to or away from the enemy
	if (attack_skill <= 0.4)
	{
		if (dist > IDEAL_ATTACKDIST + 40)
		{
			botlib->ai.BotMoveInDirection(bs->ms, forward, 400, movetype);
		}
		else if (dist < IDEAL_ATTACKDIST - 40)
		{
			botlib->ai.BotMoveInDirection(bs->ms, backward, 400, movetype);
		}

		return moveresult;
	}

	bs->attackstrafe_time += bs->thinktime;
	strafechange_time = 0.4 + (1 - attack_skill) * 0.2;

	if (attack_skill > 0.7)
	{
		strafechange_time += crandom() * 0.2;
	}

	if ((bs->attackstrafe_time > strafechange_time) && (random() > 0.935))
	{
		bs->flags ^= BFL_STRAFERIGHT;
		bs->attackstrafe_time = 0;
	}

	for (i = 0; i < 2; i++)
	{
		VectorSet(hordir, forward[0], forward[1], 0);
		VectorNormalize(hordir);
		CrossProduct(hordir, up, sideward);

		if (bs->flags & BFL_STRAFERIGHT)
		{
			VectorNegate(sideward, sideward);
		}

		if (random() > 0.9)
		{
			VectorAdd(sideward, backward, sideward);
		}
		else if (dist > IDEAL_ATTACKDIST + 40)
		{
			VectorAdd(sideward, forward, sideward);
		}
		else if (dist < IDEAL_ATTACKDIST - 40)
		{
			VectorAdd(sideward, backward, sideward);
		}

		if (botlib->ai.BotMoveInDirection(bs->ms, sideward, 400, movetype))
		{
			return moveresult;
		}

		// the other way
		bs->flags ^= BFL_STRAFERIGHT;
		bs->attackstrafe_time = 0;
	}

	return moveresult;
}

/*
 * Enemies.
 */

static qboolean
InFieldOfVision(vec3_t viewangles, float fov, vec3_t angles)
{
	float diff, angle;
	int i;

	for (i = 0; i < 2; i++)
	{
		angle = anglemod(viewangles[i]);
		angles[i] = anglemod(angles[i]);
		diff = AngleDifference(angles[i], angle);

		if ((diff > fov * 0.5) || (diff < -fov * 0.5))
		{
			return false;
		}
	}

	return true;
}

// How well the bot at `eye` sees the entity `ent`, from 0 to 1: its middle,
// feet or head, through water at half.
static float
BotEntityVisible(int viewer, vec3_t eye, vec3_t viewangles, float fov, int ent)
{
	aas_entityinfo_t entinfo;
	vec3_t dir, entangles, start, end, middle;
	int i, mask, passent, hitent, inwater;
	float waterfactor, bestvis;
	trace_t tr;

	BotEntityInfo(ent, &entinfo);

	if (!entinfo.valid)
	{
		return 0;
	}

	VectorAdd(entinfo.mins, entinfo.maxs, middle);
	VectorScale(middle, 0.5, middle);
	VectorAdd(entinfo.origin, middle, middle);
	VectorSubtract(middle, eye, dir);
	vectoangles(dir, entangles);

	if (!InFieldOfVision(viewangles, fov, entangles))
	{
		return 0;
	}

	inwater = gi.pointcontents(eye) & MASK_WATER;
	bestvis = 0;

	for (i = 0; i < 3; i++)
	{
		mask = CONTENTS_SOLID;
		passent = viewer;
		hitent = ent;
		VectorCopy(eye, start);
		VectorCopy(middle, end);

		if (gi.pointcontents(middle) & MASK_WATER)
		{
			mask |= MASK_WATER;
		}

		// from in the water, the trace goes from the entity out
		if (inwater)
		{
			if (!(mask & MASK_WATER))
			{
				passent = ent;
				hitent = viewer;
				VectorCopy(middle, start);
				VectorCopy(eye, end);
			}

			mask ^= MASK_WATER;
		}

		BotTrace(&tr, start, NULL, NULL, end, passent, mask);
		waterfactor = 1.0;

		if (tr.contents & MASK_WATER)
		{
			mask &= ~MASK_WATER;
			BotTrace(&tr, tr.endpos, NULL, NULL, end, passent, mask);
			waterfactor = 0.5;
		}

		if ((tr.fraction >= 1) || (tr.ent == &g_edicts[hitent]))
		{
			if (waterfactor > bestvis)
			{
				bestvis = waterfactor;
			}

			if (bestvis >= 0.95)
			{
				return bestvis;
			}
		}

		// the feet and the head too
		middle[2] += i == 0 ? entinfo.mins[2] : entinfo.maxs[2] - entinfo.mins[2];
	}

	return bestvis;
}

// Whether the bot fights the entity `entnum`: another player in a
// deathmatch, a monster in a cooperative game but the insane marines and
// the commander's body, which fight nobody.
static qboolean
BotIsEnemy(bot_state_t *bs, int entnum)
{
	edict_t *other;

	other = &g_edicts[entnum];

	if ((entnum == bs->entitynum) || !other->inuse || (other->flags & FL_NOTARGET) ||
		(other->svflags & SVF_NOCLIENT) || BotEntityDead(entnum))
	{
		return false;
	}

	if (!coop->value)
	{
		return other->client != NULL;
	}

	return (other->svflags & SVF_MONSTER) && other->takedamage && other->classname &&
		strcmp(other->classname, "misc_insane") && strcmp(other->classname, "monster_commander_body");
}

// Whether `other` has seen the bot: a player looks its way, a monster is
// after it.
static qboolean
BotSeenBy(bot_state_t *bs, edict_t *other, aas_entityinfo_t *entinfo)
{
	vec3_t dir, angles;

	if (!other->client)
	{
		return other->enemy == bs->ent;
	}

	VectorSubtract(bs->origin, entinfo->origin, dir);
	vectoangles(dir, angles);
	return InFieldOfVision(other->client->v_angle, 90, angles);
}

// The enemy to fight: one the bot sees, nearer than its current one, whom
// it does not leave alone when it would rather not fight and is not seen.
static int
BotFindEnemy(bot_state_t *bs, int curenemy)
{
	float alertness, squaredist, cursquaredist, f, vis;
	aas_entityinfo_t entinfo, curenemyinfo;
	vec3_t dir;
	int i, first, last, healthdecrease;
	edict_t *other;

	alertness = BotFloat(bs, CHARACTERISTIC_ALERTNESS);
	healthdecrease = bs->lasthealth > bs->inventory[INVENTORY_HEALTH];
	bs->lasthealth = bs->inventory[INVENTORY_HEALTH];
	cursquaredist = 0;

	if (curenemy >= 0)
	{
		BotEntityInfo(curenemy, &curenemyinfo);
		VectorSubtract(curenemyinfo.origin, bs->origin, dir);
		cursquaredist = DotProduct(dir, dir);
	}

	// the players, or the entities after them
	first = coop->value ? game.maxclients + 1 : 1;
	last = coop->value ? globals.num_edicts - 1 : game.maxclients;

	for (i = first; i <= last; i++)
	{
		other = &g_edicts[i];

		if ((i == curenemy) || !BotIsEnemy(bs, i))
		{
			continue;
		}

		BotEntityInfo(i, &entinfo);

		if (!entinfo.valid)
		{
			continue;
		}

		VectorSubtract(entinfo.origin, bs->origin, dir);
		squaredist = DotProduct(dir, dir);

		if ((curenemy >= 0) && (squaredist > cursquaredist))
		{
			continue;
		}

		if (squaredist > Square(900.0 + alertness * 4000.0))
		{
			continue;
		}

		// hurt, the bot looks all around
		if ((curenemy < 0) && healthdecrease)
		{
			f = 360;
		}
		else
		{
			f = 90 + 90 - (90 - (squaredist > Square(810) ? Square(810) : squaredist) / (810 * 9));
		}

		vis = BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, f, i);

		if (vis <= 0)
		{
			continue;
		}

		// a distant enemy who has not seen the bot is left alone by a bot
		// that would rather not fight
		if ((curenemy < 0) && (squaredist > Square(100)) && !healthdecrease)
		{
			if (!BotSeenBy(bs, other, &entinfo))
			{
				BotUpdateBattleInventory(bs, i);

				if (BotWantsToRetreat(bs))
				{
					continue;
				}
			}
		}

		bs->enemy = i;
		bs->enemysight_time = curenemy >= 0 ? BotTime() - 2 : BotTime();
		bs->enemydeath_time = 0;
		bs->enemyvisible_time = BotTime();
		return true;
	}

	return false;
}

// The view that hits the enemy: where it will be when a projectile gets
// there for a skilled bot, at its feet for a weapon that hurts all around,
// off by as much as the bot is inaccurate.
static void
BotAimAtEnemy(bot_state_t *bs)
{
	float dist, f, aim_skill, aim_accuracy, speed, reactiontime;
	vec3_t dir, bestorigin, end, start, groundtarget, cmdmove, enemyvelocity, origin;
	vec3_t mins = {-4, -4, -4}, maxs = {4, 4, 4};
	aas_entityinfo_t entinfo;
	aas_clientmove_t move;
	weaponinfo_t wi;
	bot_goal_t goal;
	trace_t tr;
	int i, enemyvisible, accuracy, skillchar;

	if (bs->enemy < 0)
	{
		return;
	}

	BotEntityInfo(bs->enemy, &entinfo);
	aim_skill = BotFloat(bs, CHARACTERISTIC_AIM_SKILL);
	aim_accuracy = BotFloat(bs, CHARACTERISTIC_AIM_ACCURACY);

	if (aim_skill > 0.95)
	{
		// not too early
		reactiontime = 0.5 * BotFloat(bs, CHARACTERISTIC_REACTIONTIME);

		if ((bs->enemysight_time > BotTime() - reactiontime) || (bs->teleport_time > BotTime() - reactiontime))
		{
			return;
		}
	}

	botlib->ai.BotGetWeaponInfo(bs->ws, bs->weaponnum, &wi);

	// the weapon's own accuracy and skill, by Quake III's nearest
	switch (wi.number)
	{
		case WEAPONINDEX_MACHINEGUN:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_MACHINEGUN;
			skillchar = 0;
			break;
		case WEAPONINDEX_CHAINGUN:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_LIGHTNING;
			skillchar = 0;
			break;
		case WEAPONINDEX_SHOTGUN:
		case WEAPONINDEX_SUPERSHOTGUN:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_SHOTGUN;
			skillchar = 0;
			break;
		case WEAPONINDEX_GRENADE_LAUNCHER:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_GRENADELAUNCHER;
			skillchar = CHARACTERISTIC_AIM_SKILL_GRENADELAUNCHER;
			break;
		case WEAPONINDEX_ROCKET_LAUNCHER:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_ROCKETLAUNCHER;
			skillchar = CHARACTERISTIC_AIM_SKILL_ROCKETLAUNCHER;
			break;
		case WEAPONINDEX_BLASTER:
		case WEAPONINDEX_HYPERBLASTER:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_PLASMAGUN;
			skillchar = CHARACTERISTIC_AIM_SKILL_PLASMAGUN;
			break;
		case WEAPONINDEX_RAILGUN:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_RAILGUN;
			skillchar = 0;
			break;
		case WEAPONINDEX_BFG:
			accuracy = CHARACTERISTIC_AIM_ACCURACY_BFG10K;
			skillchar = CHARACTERISTIC_AIM_SKILL_BFG10K;
			break;
		default:
			accuracy = skillchar = 0;
			break;
	}

	if (accuracy)
	{
		aim_accuracy = BotFloat(bs, accuracy);
	}

	if (skillchar)
	{
		aim_skill = BotFloat(bs, skillchar);
	}

	if (aim_accuracy <= 0)
	{
		aim_accuracy = 0.0001f;
	}

	VectorSubtract(entinfo.origin, entinfo.lastvisorigin, enemyvelocity);
	VectorScale(enemyvelocity, 1 / (entinfo.update_time > 0 ? entinfo.update_time : FRAMETIME), enemyvelocity);

	// remembered every half a second
	if (bs->enemyposition_time < BotTime())
	{
		bs->enemyposition_time = BotTime() + 0.5;
		VectorCopy(enemyvelocity, bs->enemyvelocity);
		VectorCopy(entinfo.origin, bs->enemyorigin);
	}

	// an enemy who changed direction throws a less skilled bot off
	if (aim_skill < 0.9)
	{
		VectorSubtract(entinfo.origin, bs->enemyorigin, dir);

		if ((DotProduct(dir, dir) > Square(48)) && (DotProduct(bs->enemyvelocity, enemyvelocity) < 0))
		{
			aim_accuracy *= 0.7f;
		}
	}

	enemyvisible = BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, 360, bs->enemy) > 0;
	VectorCopy(bs->origin, start);
	start[2] += bs->ent->viewheight + wi.offset[2];

	if (enemyvisible)
	{
		VectorCopy(entinfo.origin, bestorigin);
		bestorigin[2] += 8;
		BotTrace(&tr, start, mins, maxs, bestorigin, bs->entitynum, MASK_SHOT);

		if ((tr.fraction <= 1) && (tr.ent != &g_edicts[bs->enemy]))
		{
			bestorigin[2] += 16;
		}

		// a projectile is aimed where the enemy will be
		if (wi.speed)
		{
			VectorSubtract(bestorigin, bs->origin, dir);
			dist = VectorLength(dir);
			VectorSubtract(entinfo.origin, bs->enemyorigin, dir);

			if (!((dist > 100) && (DotProduct(dir, dir) < Square(32))))
			{
				VectorSubtract(entinfo.origin, bs->origin, dir);
				dist = VectorLength(dir);

				if ((aim_skill > 0.8) && (bs->ent->client->weaponstate == WEAPON_READY))
				{
					VectorCopy(entinfo.origin, origin);
					origin[2] += 1;
					VectorClear(cmdmove);
					botlib->aas.AAS_PredictClientMovement(&move, bs->enemy, origin, PRESENCE_CROUCH, false,
							enemyvelocity, cmdmove, 0, dist * 10 / wi.speed, 0.1f, 0, 0, false);
					VectorCopy(move.endpos, bestorigin);
				}
				else if (aim_skill > 0.4)
				{
					VectorCopy(enemyvelocity, dir);
					dir[2] = 0;
					speed = VectorNormalize(dir);
					VectorMA(entinfo.origin, (dist / wi.speed) * speed, dir, bestorigin);
				}
			}
		}

		// a weapon that hurts all around is aimed at the enemy's feet
		if ((aim_skill > 0.6) && (wi.proj.damagetype & DAMAGETYPE_RADIAL) && (entinfo.origin[2] < bs->origin[2] + 16))
		{
			VectorCopy(entinfo.origin, end);
			end[2] -= 64;
			BotTrace(&tr, entinfo.origin, NULL, NULL, end, bs->enemy, MASK_SHOT);
			VectorCopy(bestorigin, groundtarget);
			groundtarget[2] = tr.startsolid ? entinfo.origin[2] - 16 : tr.endpos[2] - 8;
			BotTrace(&tr, start, NULL, NULL, groundtarget, bs->entitynum, MASK_SHOT);

			if (fabs(tr.endpos[2] - groundtarget[2]) < 50)
			{
				VectorSubtract(tr.endpos, groundtarget, dir);

				if (DotProduct(dir, dir) < Square(60))
				{
					VectorSubtract(tr.endpos, start, dir);

					if (DotProduct(dir, dir) > Square(100))
					{
						tr.endpos[2] += 1;
						BotTrace(&tr, tr.endpos, NULL, NULL, entinfo.origin, bs->enemy, MASK_SHOT);

						if (tr.fraction >= 1)
						{
							VectorCopy(groundtarget, bestorigin);
						}
					}
				}
			}
		}

		bestorigin[0] += 20 * crandom() * (1 - aim_accuracy);
		bestorigin[1] += 20 * crandom() * (1 - aim_accuracy);
		bestorigin[2] += 10 * crandom() * (1 - aim_accuracy);
	}
	else
	{
		VectorCopy(bs->lastenemyorigin, bestorigin);
		bestorigin[2] += 8;

		// a skilled bot shoots explosives round the corner it will come from
		if ((aim_skill > 0.5) && ((wi.number == WEAPONINDEX_BFG) || (wi.number == WEAPONINDEX_ROCKET_LAUNCHER) ||
				(wi.number == WEAPONINDEX_GRENADE_LAUNCHER)))
		{
			memset(&goal, 0, sizeof(goal));
			goal.entitynum = bs->entitynum;
			goal.areanum = bs->areanum;
			VectorCopy(bs->eye, goal.origin);
			VectorSet(goal.mins, -8, -8, -8);
			VectorSet(goal.maxs, 8, 8, 8);

			if (botlib->ai.BotPredictVisiblePosition(bs->lastenemyorigin, bs->lastenemyareanum, &goal, TFL_DEFAULT, end))
			{
				VectorSubtract(end, bs->eye, dir);

				if (DotProduct(dir, dir) > Square(80))
				{
					VectorCopy(end, bestorigin);
					bestorigin[2] -= 20;
				}
			}

			aim_accuracy = 1;
		}
	}

	if (enemyvisible)
	{
		BotTrace(&tr, bs->eye, NULL, NULL, bestorigin, bs->entitynum, MASK_SHOT);
		VectorCopy(tr.endpos, bs->aimtarget);
	}
	else
	{
		VectorCopy(bestorigin, bs->aimtarget);
	}

	VectorSubtract(bestorigin, bs->eye, dir);

	// up close a weapon that hits at once is easier to miss with
	if (!wi.speed)
	{
		dist = VectorLength(dir);
		f = 0.6 + (dist > 150 ? 150 : dist) / 150 * 0.4;
		aim_accuracy *= f;
	}

	if (aim_accuracy < 0.8)
	{
		VectorNormalize(dir);

		for (i = 0; i < 3; i++)
		{
			dir[i] += 0.3 * crandom() * (1 - aim_accuracy);
		}
	}

	vectoangles(dir, bs->ideal_viewangles);
	bs->ideal_viewangles[PITCH] = anglemod(bs->ideal_viewangles[PITCH] + 6 * wi.vspread * crandom() * (1 - aim_accuracy));
	bs->ideal_viewangles[YAW] = anglemod(bs->ideal_viewangles[YAW] + 6 * wi.hspread * crandom() * (1 - aim_accuracy));
}

// Whether the shot `tr` of the weapon `wi` hits a player first, in a
// cooperative game, or explodes beside one.
static qboolean
BotHitsFriend(bot_state_t *bs, trace_t *tr, weaponinfo_t *wi)
{
	edict_t *other;
	vec3_t dir;
	int i;

	if (tr->ent && tr->ent->client && (tr->ent != bs->ent))
	{
		return true;
	}

	if (!(wi->proj.damagetype & DAMAGETYPE_RADIAL))
	{
		return false;
	}

	for (i = 1; i <= game.maxclients; i++)
	{
		other = &g_edicts[i];

		if ((other == bs->ent) || !other->inuse || !other->client || (other->health <= 0))
		{
			continue;
		}

		VectorSubtract(other->s.origin, tr->endpos, dir);

		if (VectorLength(dir) < wi->proj.radius + 32)
		{
			return true;
		}
	}

	return false;
}

// Fires when the enemy is in the bot's sights, once it has seen it for its
// reaction time, as often as its character throttles fire, not with an
// explosive at a wall in its face, nor at a friend in a cooperative game.
static void
BotCheckAttack(bot_state_t *bs)
{
	vec3_t forward, right, start, end, dir, angles;
	vec3_t mins = {-8, -8, -8}, maxs = {8, 8, 8};
	float points, reactiontime, fov, firethrottle;
	weaponinfo_t wi;
	trace_t tr;

	reactiontime = BotFloat(bs, CHARACTERISTIC_REACTIONTIME);

	if ((bs->enemysight_time > BotTime() - reactiontime) || (bs->teleport_time > BotTime() - reactiontime))
	{
		return;
	}

	if (bs->weaponchange_time > BotTime() - 0.1)
	{
		return;
	}

	if (bs->firethrottlewait_time > BotTime())
	{
		return;
	}

	firethrottle = BotFloat(bs, CHARACTERISTIC_FIRETHROTTLE);

	if (bs->firethrottleshoot_time < BotTime())
	{
		if (random() > firethrottle)
		{
			bs->firethrottlewait_time = BotTime() + firethrottle;
			bs->firethrottleshoot_time = 0;
		}
		else
		{
			bs->firethrottleshoot_time = BotTime() + 1 - firethrottle;
			bs->firethrottlewait_time = 0;
		}
	}

	VectorSubtract(bs->aimtarget, bs->eye, dir);
	fov = DotProduct(dir, dir) < Square(100) ? 120 : 50;
	vectoangles(dir, angles);

	if (!InFieldOfVision(bs->viewangles, fov, angles))
	{
		return;
	}

	BotTrace(&tr, bs->eye, NULL, NULL, bs->aimtarget, bs->entitynum, CONTENTS_SOLID | CONTENTS_WINDOW | CONTENTS_PLAYERCLIP);

	if ((tr.fraction < 1) && (tr.ent != &g_edicts[bs->enemy]))
	{
		return;
	}

	botlib->ai.BotGetWeaponInfo(bs->ws, bs->weaponnum, &wi);
	VectorCopy(bs->origin, start);
	start[2] += bs->ent->viewheight;
	AngleVectors(bs->viewangles, forward, right, NULL);
	start[0] += forward[0] * wi.offset[0] + right[0] * wi.offset[1];
	start[1] += forward[1] * wi.offset[0] + right[1] * wi.offset[1];
	start[2] += forward[2] * wi.offset[0] + right[2] * wi.offset[1] + wi.offset[2];
	VectorMA(start, 1000, forward, end);
	VectorMA(start, -12, forward, start);
	BotTrace(&tr, start, mins, maxs, end, bs->entitynum, MASK_SHOT);

	if (coop->value && BotHitsFriend(bs, &tr, &wi))
	{
		return;
	}

	// an explosion that would hurt the bot more than the enemy
	if ((tr.ent != &g_edicts[bs->enemy]) && (wi.proj.damagetype & DAMAGETYPE_RADIAL) && (tr.fraction * 1000 < wi.proj.radius))
	{
		points = (wi.proj.damage - 0.5 * tr.fraction * 1000) * 0.5;

		if (points > 0)
		{
			return;
		}
	}

	botlib->ea.EA_Attack(bs->client);
	bs->flags ^= BFL_ATTACKED;
}

/*
 * Following, in a cooperative game: the bot keeps near the person nearest
 * it, goes to them when they are off or out of sight, and waits beside
 * them looking where they look, picking up what lies near.
 */

// How near its leader a bot stops, and how far off it goes to them again.
#define LEADER_NEAR 128
#define LEADER_FAR 256

// Whether the client `entnum` is a person who plays: alive and in the game.
static qboolean
BotPersonPlays(int entnum)
{
	edict_t *ent;

	ent = &g_edicts[entnum];
	return ent->inuse && ent->client && !BotIsBot(ent) && !ent->client->resp.spectator &&
		(ent->health > 0) && !(ent->svflags & SVF_NOCLIENT);
}

// The person the bot follows: the one it follows while they play, else
// the nearest who does, or -1.
static int
BotFindLeader(bot_state_t *bs)
{
	float dist, bestdist;
	int i, best;
	vec3_t dir;

	if ((bs->leader > 0) && (bs->leader != bs->entitynum) && BotPersonPlays(bs->leader))
	{
		return bs->leader;
	}

	best = -1;
	bestdist = 0;

	for (i = 1; i <= game.maxclients; i++)
	{
		if ((i == bs->entitynum) || !BotPersonPlays(i))
		{
			continue;
		}

		VectorSubtract(g_edicts[i].s.origin, bs->origin, dir);
		dist = VectorLength(dir);

		if ((best < 0) || (dist < bestdist))
		{
			best = i;
			bestdist = dist;
		}
	}

	bs->leaderareanum = 0;
	bs->following = true;
	return best;
}

// The goal of going to the leader: where they are, or where they were
// last on a route, as in the air; false with no leader, or none the bot
// found a route to a moment ago.
static qboolean
BotLeaderGoal(bot_state_t *bs, bot_goal_t *goal)
{
	edict_t *leader;
	int areanum;

	if (!coop->value)
	{
		return false;
	}

	bs->leader = BotFindLeader(bs);

	if ((bs->leader < 0) || (bs->leaderlost_time > BotTime()))
	{
		return false;
	}

	leader = &g_edicts[bs->leader];
	areanum = BotPointAreaNum(leader->s.origin);

	if (areanum && botlib->aas.AAS_AreaReachability(areanum))
	{
		bs->leaderareanum = areanum;
		VectorCopy(leader->s.origin, bs->leaderorigin);
	}

	if (!bs->leaderareanum)
	{
		return false;
	}

	memset(goal, 0, sizeof(*goal));
	goal->entitynum = bs->leader;
	goal->areanum = bs->leaderareanum;
	VectorCopy(bs->leaderorigin, goal->origin);
	VectorSet(goal->mins, -8, -8, -8);
	VectorSet(goal->maxs, 8, 8, 8);
	return true;
}

// Whether the bot is near the leader, who it sees: it stops when it comes
// that near, and goes again when they are further off.
static qboolean
BotNearLeader(bot_state_t *bs)
{
	vec3_t dir;
	float dist;

	VectorSubtract(g_edicts[bs->leader].s.origin, bs->origin, dir);
	dist = VectorLength(dir);
	bs->following = (dist > (bs->following ? LEADER_NEAR : LEADER_FAR)) ||
		!BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, 360, bs->leader);
	return !bs->following;
}

// Beside the leader: the bot looks where they look, and about now and then.
static void
BotStandBy(bot_state_t *bs)
{
	vec3_t target, dir;

	if (random() < bs->thinktime * 0.2)
	{
		BotRoamGoal(bs, target);
		VectorSubtract(target, bs->origin, dir);
		vectoangles(dir, bs->ideal_viewangles);
		bs->ideal_viewangles[PITCH] *= 0.5;
	}
	else if (random() < bs->thinktime)
	{
		VectorSet(bs->ideal_viewangles, 0, g_edicts[bs->leader].client->v_angle[YAW], 0);
	}
}

/*
 * The AI nodes, each run in turn until one keeps the bot in it.
 */

static void
AIEnter_Seek_LTG(bot_state_t *bs)
{
	bs->ainode = AINode_Seek_LTG;
}

static void
AIEnter_Seek_NBG(bot_state_t *bs)
{
	bs->ainode = AINode_Seek_NBG;
}

static void
AIEnter_Battle_Fight(bot_state_t *bs, qboolean suicidal)
{
	botlib->ai.BotResetLastAvoidReach(bs->ms);
	bs->ainode = AINode_Battle_Fight;

	if (suicidal)
	{
		bs->flags |= BFL_FIGHTSUICIDAL;
	}
	else
	{
		bs->flags &= ~BFL_FIGHTSUICIDAL;
	}
}

static void
AIEnter_Battle_Chase(bot_state_t *bs)
{
	bs->chase_time = BotTime();
	bs->ainode = AINode_Battle_Chase;
}

static void
AIEnter_Battle_Retreat(bot_state_t *bs)
{
	bs->ainode = AINode_Battle_Retreat;
}

static void
AIEnter_Battle_NBG(bot_state_t *bs)
{
	bs->ainode = AINode_Battle_NBG;
}

static void
AIEnter_Respawn(bot_state_t *bs)
{
	botlib->ai.BotResetMoveState(bs->ms);
	botlib->ai.BotResetGoalState(bs->gs);
	botlib->ai.BotResetAvoidGoals(bs->gs);
	botlib->ai.BotResetAvoidReach(bs->ms);
	bs->respawn_time = BotTime() + 1 + random();
	bs->respawn_wait = false;
	bs->ainode = AINode_Respawn;
}

// The checks every node starts with: true when the bot left the node.
static int
BotLeftNode(bot_state_t *bs)
{
	if (level.intermissiontime)
	{
		bs->ainode = AINode_Intermission;
		return true;
	}

	if (BotIsDead(bs))
	{
		AIEnter_Respawn(bs);
		return true;
	}

	bs->tfl = TFL_DEFAULT;

	// out of lava or slime, through it if need be
	if (BotInLavaOrSlime(bs))
	{
		bs->tfl |= TFL_LAVA | TFL_SLIME;
	}

	return false;
}

// The level is over: the bot waits, as people do.
static int
AINode_Intermission(bot_state_t *bs)
{
	if (!level.intermissiontime)
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}

	return true;
}

static int
AINode_Respawn(bot_state_t *bs)
{
	if (bs->respawn_wait)
	{
		if (!BotIsDead(bs))
		{
			AIEnter_Seek_LTG(bs);
		}
		else
		{
			botlib->ea.EA_Respawn(bs->client);
		}
	}
	else if (bs->respawn_time < BotTime())
	{
		bs->respawn_wait = true;
		botlib->ea.EA_Respawn(bs->client);
	}

	return true;
}

static int
AINode_Seek_NBG(bot_state_t *bs)
{
	bot_goal_t goal;
	bot_moveresult_t moveresult;

	if (BotLeftNode(bs))
	{
		return false;
	}

	bs->enemy = -1;

	if (!botlib->ai.BotGetTopGoal(bs->gs, &goal))
	{
		bs->nbg_time = 0;
	}
	else if (BotReachedGoal(bs, &goal))
	{
		BotChooseWeapon(bs);
		bs->nbg_time = 0;
	}

	if (bs->nbg_time < BotTime())
	{
		botlib->ai.BotPopGoal(bs->gs);
		// not at once, or it would switch nodes forever
		bs->check_time = BotTime() + 0.05;
		AIEnter_Seek_LTG(bs);
		return false;
	}

	if (BotAIPredictObstacles(bs, &goal))
	{
		return false;
	}

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		bs->nbg_time = 0;
	}

	BotAIBlocked(bs, &moveresult, true);

	if (!botlib->ai.BotGetSecondGoal(bs->gs, &goal))
	{
		botlib->ai.BotGetTopGoal(bs->gs, &goal);
	}

	BotMovementView(bs, &moveresult, &goal);

	if (BotFindEnemy(bs, -1))
	{
		if (BotWantsToRetreat(bs))
		{
			AIEnter_Battle_NBG(bs);
		}
		else
		{
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			botlib->ai.BotEmptyGoalStack(bs->gs);
			AIEnter_Battle_Fight(bs, false);
		}
	}

	return true;
}

static int
AINode_Seek_LTG(bot_state_t *bs)
{
	bot_goal_t goal;
	bot_moveresult_t moveresult;
	qboolean following;
	float range;

	if (BotLeftNode(bs))
	{
		return false;
	}

	bs->enemy = -1;

	if (BotFindEnemy(bs, -1))
	{
		if (BotWantsToRetreat(bs))
		{
			AIEnter_Battle_Retreat(bs);
		}
		else
		{
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			botlib->ai.BotEmptyGoalStack(bs->gs);
			AIEnter_Battle_Fight(bs, false);
		}

		return false;
	}

	// the person it follows, or else the items it wants
	following = BotLeaderGoal(bs, &goal);

	if (!following && !BotLongTermGoal(bs, bs->tfl, &goal))
	{
		return true;
	}

	// what lies near the way, or near where it waits
	if (bs->check_time < BotTime())
	{
		bs->check_time = BotTime() + 0.5;
		range = following && !bs->following ? 300 : 150;

		if (BotNearbyGoal(bs, bs->tfl, &goal, range))
		{
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			bs->nbg_time = BotTime() + 4 + range * 0.01;
			AIEnter_Seek_NBG(bs);
			return false;
		}
	}

	if (following && BotNearLeader(bs))
	{
		BotStandBy(bs);
		return true;
	}

	if (BotAIPredictObstacles(bs, &goal))
	{
		return false;
	}

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		// no route to the leader: the items a while
		if (following)
		{
			bs->leaderlost_time = BotTime() + 3;
		}

		bs->ltg_time = 0;
	}

	BotAIBlocked(bs, &moveresult, true);
	BotMovementView(bs, &moveresult, &goal);
	return true;
}

// Presses or shoots what opens a door on the bot's way, then goes on.
static int
AINode_Seek_ActivateEntity(bot_state_t *bs)
{
	bot_activategoal_t *activate;
	bot_moveresult_t moveresult;
	vec3_t target, dir, ideal_viewangles;
	qboolean targetvisible;
	trace_t tr;

	if (BotLeftNode(bs))
	{
		BotClearActivateGoalStack(bs);
		return false;
	}

	bs->enemy = -1;
	activate = bs->activatestack;

	if (!activate)
	{
		AIEnter_Seek_NBG(bs);
		return false;
	}

	targetvisible = false;
	memset(&moveresult, 0, sizeof(moveresult));

	if (activate->shoot)
	{
		BotTrace(&tr, bs->eye, NULL, NULL, activate->target, bs->entitynum, MASK_SHOT);

		if ((tr.fraction >= 1) || (tr.ent == &g_edicts[activate->goal.entitynum]))
		{
			targetvisible = true;

			if (BotHeldWeapon(bs) == activate->weapon)
			{
				VectorSubtract(activate->target, bs->eye, dir);
				vectoangles(dir, ideal_viewangles);

				if (InFieldOfVision(bs->viewangles, 20, ideal_viewangles))
				{
					botlib->ea.EA_Attack(bs->client);
				}
			}
		}
	}

	if (targetvisible)
	{
		// the thing shot at moved: it was hit
		if (!VectorCompare(activate->origin, g_edicts[activate->goal.entitynum].s.origin))
		{
			activate->time = 0;
		}
	}
	else if (!activate->shoot && botlib->ai.BotTouchingGoal(bs->origin, &activate->goal))
	{
		activate->time = 0;
	}

	// done, or taking too long: on to the next on the stack, or back
	if (activate->time < BotTime())
	{
		BotPopFromActivateGoalStack(bs);

		if (bs->activatestack)
		{
			bs->activatestack->time = BotTime() + 10;
			return false;
		}

		AIEnter_Seek_NBG(bs);
		return false;
	}

	if (!targetvisible)
	{
		if (BotAIPredictObstacles(bs, &activate->goal))
		{
			return false;
		}

		BotSetupForMovement(bs);
		botlib->ai.BotMoveToGoal(&moveresult, bs->ms, &activate->goal, bs->tfl);

		if (moveresult.failure)
		{
			botlib->ai.BotResetAvoidReach(bs->ms);
			activate->time = 0;
		}

		BotAIBlocked(bs, &moveresult, true);
	}

	if (activate->shoot)
	{
		if (!(moveresult.flags & MOVERESULT_MOVEMENTVIEW))
		{
			VectorSubtract(activate->target, bs->eye, dir);
			vectoangles(dir, moveresult.ideal_viewangles);
			moveresult.flags |= MOVERESULT_MOVEMENTVIEW;
		}

		if (!(moveresult.flags & MOVERESULT_MOVEMENTWEAPON))
		{
			moveresult.flags |= MOVERESULT_MOVEMENTWEAPON;
			activate->weapon = BotSelectActivateWeapon(bs);
			moveresult.weapon = activate->weapon;
		}
	}

	if (moveresult.flags & (MOVERESULT_MOVEMENTVIEWSET | MOVERESULT_MOVEMENTVIEW | MOVERESULT_SWIMVIEW))
	{
		VectorCopy(moveresult.ideal_viewangles, bs->ideal_viewangles);
	}
	else if (moveresult.flags & MOVERESULT_WAITING)
	{
		if (random() < bs->thinktime * 0.8)
		{
			BotRoamGoal(bs, target);
			VectorSubtract(target, bs->origin, dir);
			vectoangles(dir, bs->ideal_viewangles);
			bs->ideal_viewangles[2] *= 0.5;
		}
	}
	else if (!(bs->flags & BFL_IDEALVIEWSET))
	{
		if (botlib->ai.BotMovementViewTarget(bs->ms, &activate->goal, bs->tfl, 300, target))
		{
			VectorSubtract(target, bs->origin, dir);
			vectoangles(dir, bs->ideal_viewangles);
		}
		else
		{
			vectoangles(moveresult.movedir, bs->ideal_viewangles);
		}

		bs->ideal_viewangles[2] *= 0.5;
	}

	if (moveresult.flags & MOVERESULT_MOVEMENTWEAPON)
	{
		bs->weaponnum = moveresult.weapon;
	}

	if (BotFindEnemy(bs, -1))
	{
		if (BotWantsToRetreat(bs))
		{
			AIEnter_Battle_NBG(bs);
		}
		else
		{
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			botlib->ai.BotEmptyGoalStack(bs->gs);
			AIEnter_Battle_Fight(bs, false);
		}

		BotClearActivateGoalStack(bs);
	}

	return true;
}

// Keeps the enemy's last place up to date, where it can be routed to.
static void
BotSeeEnemy(bot_state_t *bs, aas_entityinfo_t *entinfo)
{
	int areanum;

	areanum = BotPointAreaNum(entinfo->origin);

	if (areanum && botlib->aas.AAS_AreaReachability(areanum))
	{
		VectorCopy(entinfo->origin, bs->lastenemyorigin);
		bs->lastenemyareanum = areanum;
	}
}

static int
AINode_Battle_Fight(bot_state_t *bs)
{
	aas_entityinfo_t entinfo;
	bot_moveresult_t moveresult;

	if (BotLeftNode(bs))
	{
		return false;
	}

	BotFindEnemy(bs, bs->enemy);

	if (bs->enemy < 0)
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}

	BotEntityInfo(bs->enemy, &entinfo);

	// the enemy died: on to the items, a moment later
	if (bs->enemydeath_time)
	{
		if (bs->enemydeath_time < BotTime() - 1.0)
		{
			bs->enemydeath_time = 0;
			bs->ltg_time = 0;
			AIEnter_Seek_LTG(bs);
			return false;
		}
	}
	else if (BotEntityDead(bs->enemy))
	{
		bs->enemydeath_time = BotTime();
	}

	BotSeeEnemy(bs, &entinfo);
	BotUpdateBattleInventory(bs, bs->enemy);

	if (!BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, 360, bs->enemy))
	{
		if (BotWantsToChase(bs))
		{
			AIEnter_Battle_Chase(bs);
		}
		else
		{
			AIEnter_Seek_LTG(bs);
		}

		return false;
	}

	BotChooseWeapon(bs);
	moveresult = BotAttackMove(bs, bs->tfl);

	if (moveresult.failure)
	{
		botlib->ai.BotResetAvoidReach(bs->ms);
		bs->ltg_time = 0;
	}

	BotAIBlocked(bs, &moveresult, false);
	BotAimAtEnemy(bs);
	BotCheckAttack(bs);

	if (!(bs->flags & BFL_FIGHTSUICIDAL) && BotWantsToRetreat(bs))
	{
		AIEnter_Battle_Retreat(bs);
	}

	return true;
}

static int
AINode_Battle_Chase(bot_state_t *bs)
{
	bot_goal_t goal;
	bot_moveresult_t moveresult;

	if (BotLeftNode(bs))
	{
		return false;
	}

	if (bs->enemy < 0)
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}

	if (BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, 360, bs->enemy))
	{
		AIEnter_Battle_Fight(bs, false);
		return false;
	}

	if (BotFindEnemy(bs, -1))
	{
		AIEnter_Battle_Fight(bs, false);
		return false;
	}

	if (!bs->lastenemyareanum)
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}

	memset(&goal, 0, sizeof(goal));
	goal.entitynum = bs->enemy;
	goal.areanum = bs->lastenemyareanum;
	VectorCopy(bs->lastenemyorigin, goal.origin);
	VectorSet(goal.mins, -8, -8, -8);
	VectorSet(goal.maxs, 8, 8, 8);

	// where the enemy was last seen is reached without finding it
	if (botlib->ai.BotTouchingGoal(bs->origin, &goal))
	{
		bs->chase_time = 0;
	}

	if (!bs->chase_time || (bs->chase_time < BotTime() - 10))
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}

	if (bs->check_time < BotTime())
	{
		bs->check_time = BotTime() + 1;

		if (BotNearbyGoal(bs, bs->tfl, &goal, 150))
		{
			bs->nbg_time = BotTime() + 0.1 * 150 + 1;
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			AIEnter_Battle_NBG(bs);
			return false;
		}
	}

	BotUpdateBattleInventory(bs, bs->enemy);

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		bs->ltg_time = 0;
	}

	BotAIBlocked(bs, &moveresult, false);

	if ((bs->chase_time > BotTime() - 2) && !(moveresult.flags & (MOVERESULT_MOVEMENTVIEWSET | MOVERESULT_MOVEMENTVIEW | MOVERESULT_SWIMVIEW)))
	{
		BotAimAtEnemy(bs);
	}
	else
	{
		BotMovementView(bs, &moveresult, &goal);
	}

	if (bs->areanum == bs->lastenemyareanum)
	{
		bs->chase_time = 0;
	}

	if (BotWantsToRetreat(bs))
	{
		AIEnter_Battle_Retreat(bs);
	}

	return true;
}

// Aims at the enemy while it moves for something else, a skilled bot that
// is; else it looks where it goes.
static void
BotBattleView(bot_state_t *bs, bot_moveresult_t *moveresult, bot_goal_t *goal)
{
	if (moveresult->flags & (MOVERESULT_MOVEMENTVIEW | MOVERESULT_SWIMVIEW))
	{
		VectorCopy(moveresult->ideal_viewangles, bs->ideal_viewangles);
	}
	else if (!(moveresult->flags & MOVERESULT_MOVEMENTVIEWSET) && !(bs->flags & BFL_IDEALVIEWSET))
	{
		if (BotFloat(bs, CHARACTERISTIC_ATTACK_SKILL) > 0.3)
		{
			BotAimAtEnemy(bs);
		}
		else
		{
			BotMovementView(bs, moveresult, goal);
		}
	}

	if (moveresult->flags & MOVERESULT_MOVEMENTWEAPON)
	{
		bs->weaponnum = moveresult->weapon;
	}
}

static int
AINode_Battle_Retreat(bot_state_t *bs)
{
	aas_entityinfo_t entinfo;
	bot_moveresult_t moveresult;
	bot_goal_t goal;

	if (BotLeftNode(bs))
	{
		return false;
	}

	if ((bs->enemy < 0) || BotEntityDead(bs->enemy))
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}

	BotFindEnemy(bs, bs->enemy);
	BotEntityInfo(bs->enemy, &entinfo);
	BotUpdateBattleInventory(bs, bs->enemy);

	// it picked up something good on the way
	if (BotWantsToChase(bs))
	{
		botlib->ai.BotEmptyGoalStack(bs->gs);
		AIEnter_Battle_Chase(bs);
		return false;
	}

	if (BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, 360, bs->enemy))
	{
		bs->enemyvisible_time = BotTime();
		BotSeeEnemy(bs, &entinfo);
	}

	if (bs->enemyvisible_time < BotTime() - 4)
	{
		AIEnter_Seek_LTG(bs);
		return false;
	}
	else if ((bs->enemyvisible_time < BotTime()) && BotFindEnemy(bs, -1))
	{
		AIEnter_Battle_Fight(bs, false);
		return false;
	}

	if (!BotLongTermGoal(bs, bs->tfl, &goal))
	{
		// no way out: fight on
		AIEnter_Battle_Fight(bs, true);
		return false;
	}

	if (bs->check_time < BotTime())
	{
		bs->check_time = BotTime() + 1;

		if (BotNearbyGoal(bs, bs->tfl, &goal, 150))
		{
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			bs->nbg_time = BotTime() + 150 / 100 + 1;
			AIEnter_Battle_NBG(bs);
			return false;
		}
	}

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		bs->ltg_time = 0;
	}

	BotAIBlocked(bs, &moveresult, false);
	BotChooseWeapon(bs);
	BotBattleView(bs, &moveresult, &goal);
	BotCheckAttack(bs);
	return true;
}

static int
AINode_Battle_NBG(bot_state_t *bs)
{
	aas_entityinfo_t entinfo;
	bot_moveresult_t moveresult;
	bot_goal_t goal;

	if (BotLeftNode(bs))
	{
		return false;
	}

	if ((bs->enemy < 0) || BotEntityDead(bs->enemy))
	{
		AIEnter_Seek_NBG(bs);
		return false;
	}

	BotEntityInfo(bs->enemy, &entinfo);

	if (BotEntityVisible(bs->entitynum, bs->eye, bs->viewangles, 360, bs->enemy))
	{
		bs->enemyvisible_time = BotTime();
		BotSeeEnemy(bs, &entinfo);
	}

	if (!botlib->ai.BotGetTopGoal(bs->gs, &goal) || BotReachedGoal(bs, &goal))
	{
		bs->nbg_time = 0;
	}

	if (bs->nbg_time < BotTime())
	{
		botlib->ai.BotPopGoal(bs->gs);

		if (botlib->ai.BotGetTopGoal(bs->gs, &goal))
		{
			AIEnter_Battle_Retreat(bs);
		}
		else
		{
			AIEnter_Battle_Fight(bs, false);
		}

		return false;
	}

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		bs->nbg_time = 0;
	}

	BotAIBlocked(bs, &moveresult, false);
	BotUpdateBattleInventory(bs, bs->enemy);
	BotChooseWeapon(bs);
	BotBattleView(bs, &moveresult, &goal);
	BotCheckAttack(bs);
	return true;
}

/*
 * Each think.
 */

// Turns the view towards the ideal one at the speed the bot's character
// turns, overshooting a little as Quake III's do.
void
BotChangeViewAngles(bot_state_t *bs, float thinktime)
{
	float diff, factor, maxchange, disired_speed, anglespeed;
	int i;

	if (bs->ideal_viewangles[PITCH] > 180)
	{
		bs->ideal_viewangles[PITCH] -= 360;
	}

	if (bs->enemy >= 0)
	{
		factor = botlib->ai.Characteristic_BFloat(bs->character, CHARACTERISTIC_VIEW_FACTOR, 0.01f, 1);
		maxchange = botlib->ai.Characteristic_BFloat(bs->character, CHARACTERISTIC_VIEW_MAXCHANGE, 1, 1800);
	}
	else
	{
		factor = 0.05f;
		maxchange = 360;
	}

	if (maxchange < 240)
	{
		maxchange = 240;
	}

	maxchange *= thinktime;

	for (i = 0; i < 2; i++)
	{
		bs->viewangles[i] = anglemod(bs->viewangles[i]);
		bs->ideal_viewangles[i] = anglemod(bs->ideal_viewangles[i]);
		diff = AngleDifference(bs->viewangles[i], bs->ideal_viewangles[i]);
		disired_speed = diff * factor;
		bs->viewanglespeed[i] += (bs->viewanglespeed[i] - disired_speed);

		if (bs->viewanglespeed[i] > 180)
		{
			bs->viewanglespeed[i] = maxchange;
		}

		if (bs->viewanglespeed[i] < -180)
		{
			bs->viewanglespeed[i] = -maxchange;
		}

		anglespeed = bs->viewanglespeed[i];

		if (anglespeed > maxchange)
		{
			anglespeed = maxchange;
		}

		if (anglespeed < -maxchange)
		{
			anglespeed = -maxchange;
		}

		bs->viewangles[i] = anglemod(bs->viewangles[i] + anglespeed);
		bs->viewanglespeed[i] *= 0.45 * (1 - factor);
	}

	if (bs->viewangles[PITCH] > 180)
	{
		bs->viewangles[PITCH] -= 360;
	}

	botlib->ea.EA_View(bs->client, bs->viewangles);
}

void
BotResetState(bot_state_t *bs)
{
	bs->ainode = NULL;
	bs->flags = 0;
	bs->enemy = -1;
	bs->lastenemyareanum = 0;
	bs->ltg_time = bs->nbg_time = bs->check_time = bs->chase_time = 0;
	bs->enemysight_time = bs->enemyvisible_time = bs->enemydeath_time = bs->enemyposition_time = 0;
	bs->attackstrafe_time = bs->attackcrouch_time = bs->attackchase_time = bs->attackjump_time = 0;
	bs->firethrottlewait_time = bs->firethrottleshoot_time = bs->weaponchange_time = bs->teleport_time = 0;
	bs->lastair_time = BotTime();
	bs->notblocked_time = BotTime();
	bs->respawn_wait = false;
	VectorClear(bs->viewanglespeed);
	bs->leader = -1;
	bs->leaderareanum = 0;
	bs->following = true;
	bs->leaderlost_time = 0;
	memset(bs->activategoalheap, 0, sizeof(bs->activategoalheap));
	bs->activatestack = NULL;
	bs->predictobstacles_goalareanum = 0;
	bs->predictobstacles_time = 0;

	if (bs->ms)
	{
		botlib->ai.BotResetMoveState(bs->ms);
		botlib->ai.BotResetAvoidReach(bs->ms);
	}

	if (bs->gs)
	{
		botlib->ai.BotResetGoalState(bs->gs);
		botlib->ai.BotResetAvoidGoals(bs->gs);
	}

	if (bs->ws)
	{
		botlib->ai.BotResetWeaponState(bs->ws);
	}
}

void
BotAI(bot_state_t *bs, float thinktime)
{
	pmove_state_t *pm;
	int i;

	bs->thinktime = thinktime;
	bs->ltime += thinktime;
	VectorCopy(bs->ent->s.origin, bs->origin);
	VectorCopy(bs->origin, bs->eye);
	bs->eye[2] += bs->ent->viewheight;
	bs->areanum = BotPointAreaNum(bs->origin);
	bs->flags &= ~BFL_IDEALVIEWSET;

	pm = &bs->ent->client->ps.pmove;

	if ((pm->pm_flags & PMF_TIME_TELEPORT) && (pm->pm_time > 0))
	{
		bs->teleport_time = BotTime();
	}

	if (!level.intermissiontime)
	{
		BotUpdateInventory(bs);
		BotCheckAir(bs);
	}

	if (!bs->weaponnum)
	{
		bs->weaponnum = BotHeldWeapon(bs);
	}

	if (BotIsObserver(bs))
	{
		return;
	}

	if (!bs->ainode)
	{
		AIEnter_Seek_LTG(bs);
	}

	for (i = 0; i < MAX_NODESWITCHES; i++)
	{
		if (bs->ainode(bs))
		{
			break;
		}
	}
}
