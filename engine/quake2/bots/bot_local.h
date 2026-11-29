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
// bot_local.h -- what the bots' code shares: botlib's interface, read
// beside Quake II's game code, and a bot's state, after Quake III's
// ai_main.h trimmed to a free for all and a cooperative game.

#ifndef EIN_BOT_LOCAL_H
#define EIN_BOT_LOCAL_H

#include "../../src/game/header/local.h"
#include "bots.h"

// botlib's headers are written against Quake III's: what they take of it,
// and their own solid_t, which Quake II's game has too, under another name
// while they are read. Its qboolean is an int, as Quake II's is, so their
// structures are laid out alike on both sides.
typedef int fileHandle_t;
typedef enum { FS_READ, FS_WRITE, FS_APPEND, FS_APPEND_SYNC } fsMode_t;
typedef enum { FS_SEEK_CUR, FS_SEEK_END, FS_SEEK_SET } fsOrigin_t;
typedef struct pc_token_s pc_token_t;
#define QDECL
#define Q_PRINTF_FUNC(fmt, args)
#define solid_t botlib_solid_t
#define SOLID_NOT BOTLIB_SOLID_NOT
#define SOLID_TRIGGER BOTLIB_SOLID_TRIGGER
#define SOLID_BBOX BOTLIB_SOLID_BBOX
#define SOLID_BSP BOTLIB_SOLID_BSP
#include "../../ioq3/botlib/botlib.h"
#include "../../ioq3/botlib/be_aas.h"
#include "../../ioq3/botlib/be_ai_goal.h"
#include "../../ioq3/botlib/be_ai_move.h"
#include "../../ioq3/botlib/be_ai_weap.h"
#undef solid_t
#undef SOLID_NOT
#undef SOLID_TRIGGER
#undef SOLID_BBOX
#undef SOLID_BSP

// The bots' files share these with this code: a bot's characteristics,
// Quake III's, and the inventory, item and weapon numbers botlib knows
// Quake II's by.
#include "../../ioq3/game/chars.h"
#include "../botfiles/inv.h"

// The bot library, compiled apart with its names prefixed (build.sh).
botlib_export_t *bot_GetBotLibAPI(int apiVersion, botlib_import_t *import);
extern botlib_export_t *botlib;

// Entity types as botlib takes them, Quake III's.
#define ET_GENERAL 0
#define ET_PLAYER 1
#define ET_ITEM 2
#define ET_MISSILE 3
#define ET_MOVER 4

// Quake III's entity numbers for no entity and the world, which botlib's
// traces answer with; Quake II's world is edict 0.
#define ENTITYNUM_NONE (MAX_EDICTS - 1)
#define ENTITYNUM_WORLD (MAX_EDICTS - 2)

// The inventory botlib's weights read.
#define MAX_INVENTORY 256

// How a bot stands, as botlib's routes say (aasfile.h).
#define PRESENCE_NORMAL 2
#define PRESENCE_CROUCH 4

// What an area holds, as botlib's routes say (aasfile.h): a mover's, a
// door's or a platform's, with the number of its model.
#define AREACONTENTS_MOVER 1024
#define AREACONTENTS_MODELNUMSHIFT 24
#define AREACONTENTS_MAXMODELNUM 0xFF
#define AREACONTENTS_MODELNUM (AREACONTENTS_MAXMODELNUM << AREACONTENTS_MODELNUMSHIFT)

// A goal at the water's surface, for air, as Quake III's ai_dmnet.c says.
#define GFL_AIR 128

// bot_state_t.flags
#define BFL_STRAFERIGHT 1 // strafe to the right
#define BFL_ATTACKED 2 // bot has attacked last ai frame
#define BFL_IDEALVIEWSET 4 // bot has ideal view angles set
#define BFL_AVOIDRIGHT 8 // avoid obstacles by going to the right
#define BFL_FIGHTSUICIDAL 16 // fights on with no way out

// How far a bot keeps from its enemy, as Quake III's does.
#define IDEAL_ATTACKDIST 140

#define MAX_NODESWITCHES 50

// What a bot opens its way with, as Quake III's: a button to press or
// shoot, or a trigger to walk into, which opens a door on its route.
#define MAX_ACTIVATESTACK 8
#define MAX_ACTIVATEAREAS 32

typedef struct bot_activategoal_s
{
	qboolean inuse;
	bot_goal_t goal; // where it is pressed or shot from
	float time; // by when it is done
	float start_time; // when the bot went for it
	float justused_time; // when it was last done
	qboolean shoot; // shot, not pressed
	int weapon; // what it is shot with
	vec3_t target; // where it is shot at
	vec3_t origin; // where the thing shot at stood, which moves once hit
	int areas[MAX_ACTIVATEAREAS]; // the routes through the closed door, left out meanwhile
	int numareas;
	qboolean areasdisabled;
	struct bot_activategoal_s *next;
} bot_activategoal_t;

typedef struct bot_state_s
{
	qboolean inuse;
	int client; // its seat, from 0
	int entitynum; // its edict, client + 1
	edict_t *ent;
	char name[32];
	float skill; // 1 to 5
	qboolean fill; // added to fill the game up (bot_minplayers)
	int character, gs, ws, ms; // botlib's handles
	float walker;

	int (*ainode)(struct bot_state_s *bs);
	int flags;
	float thinktime, ltime;
	vec3_t origin, eye;
	int areanum;
	int inventory[MAX_INVENTORY];
	int tfl;
	int weaponnum; // WEAPONINDEX_
	vec3_t viewangles, ideal_viewangles, viewanglespeed;

	int enemy; // an edict, or -1
	int lasthealth;
	float enemysight_time, enemyvisible_time, enemydeath_time, enemyposition_time;
	vec3_t enemyvelocity, enemyorigin, lastenemyorigin, aimtarget;
	int lastenemyareanum;

	float ltg_time, nbg_time, check_time, chase_time;
	float respawn_time, lastair_time, notblocked_time;
	float attackstrafe_time, attackcrouch_time, attackchase_time, attackjump_time;
	float firethrottlewait_time, firethrottleshoot_time;
	float weaponchange_time, teleport_time;
	qboolean respawn_wait;

	int lastbuttons; // of the last command, for pressing again

	// in a cooperative game: the person it follows, an edict or -1, where
	// they were last on a route, and whether it is on its way to them
	int leader;
	int leaderareanum;
	vec3_t leaderorigin;
	qboolean following;
	float leaderlost_time; // none of its routes led to them, until then

	bot_activategoal_t activategoalheap[MAX_ACTIVATESTACK];
	bot_activategoal_t *activatestack;
	int predictobstacles_goalareanum;
	float predictobstacles_time;
} bot_state_t;

extern bot_state_t botstates[MAX_CLIENTS];

// bot_main.c
float BotTime(void);
void BotUpdateInventory(bot_state_t *bs);
int BotPointAreaNum(vec3_t origin);
void BotEntityInfo(int entnum, aas_entityinfo_t *info);
qboolean BotEntityDead(int entnum);
void BotTrace(trace_t *tr, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int passent, int mask);
edict_t *BotModelEdict(int modelnum);
qboolean BotIsBot(edict_t *ent);

// bot_ai.c
void BotResetState(bot_state_t *bs);
void BotAI(bot_state_t *bs, float thinktime);
void BotChangeViewAngles(bot_state_t *bs, float thinktime);

#endif
