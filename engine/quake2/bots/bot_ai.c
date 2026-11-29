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
// bot_ai.c -- how a bot plays Quake II's deathmatch: Quake III's AI nodes
// (ai_dmnet.c) and what they decide by (ai_dmq3.c), trimmed to a free for
// all with Quake II's weapons. A bot seeks the items it wants most (its
// long term goal) and those it passes by (nearby goals), fights the enemy
// it sees, chases one it lost sight of while it feels strong, retreats
// while it feels weak, and respawns when it dies. No teams, chat, camping,
// rocket jumps or buttons to press.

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

// Around whatever blocks the bot: sideways, the other way when that fails.
static void
BotAIBlocked(bot_state_t *bs, bot_moveresult_t *moveresult)
{
	vec3_t hordir, sideward, angles, up = {0, 0, 1};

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

// The enemy to fight: a player the bot sees, nearer than its current one,
// whom it does not leave alone when it would rather not fight and is not
// seen.
static int
BotFindEnemy(bot_state_t *bs, int curenemy)
{
	float alertness, squaredist, cursquaredist, f, vis;
	aas_entityinfo_t entinfo, curenemyinfo;
	vec3_t dir, angles;
	int i, healthdecrease;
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

	for (i = 1; i <= game.maxclients; i++)
	{
		other = &g_edicts[i];

		if ((i == bs->entitynum) || (i == curenemy) || !other->inuse || !other->client ||
			(other->flags & FL_NOTARGET) || (other->svflags & SVF_NOCLIENT) || BotEntityDead(i))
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
			VectorSubtract(bs->origin, entinfo.origin, dir);
			vectoangles(dir, angles);

			if (!InFieldOfVision(other->client->v_angle, 90, angles))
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

// Fires when the enemy is in the bot's sights, once it has seen it for its
// reaction time, as often as its character throttles fire, and not with an
// explosive at a wall in its face.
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

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		bs->nbg_time = 0;
	}

	BotAIBlocked(bs, &moveresult);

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

	if (!BotLongTermGoal(bs, bs->tfl, &goal))
	{
		return true;
	}

	// what lies near the way
	if (bs->check_time < BotTime())
	{
		bs->check_time = BotTime() + 0.5;

		if (BotNearbyGoal(bs, bs->tfl, &goal, 150))
		{
			botlib->ai.BotResetLastAvoidReach(bs->ms);
			bs->nbg_time = BotTime() + 4 + 150 * 0.01;
			AIEnter_Seek_NBG(bs);
			return false;
		}
	}

	if (!BotGoForGoal(bs, &goal, &moveresult))
	{
		bs->ltg_time = 0;
	}

	BotAIBlocked(bs, &moveresult);
	BotMovementView(bs, &moveresult, &goal);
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

	BotAIBlocked(bs, &moveresult);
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

	BotAIBlocked(bs, &moveresult);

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

	BotAIBlocked(bs, &moveresult);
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

	BotAIBlocked(bs, &moveresult);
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
BotDeathmatchAI(bot_state_t *bs, float thinktime)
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
