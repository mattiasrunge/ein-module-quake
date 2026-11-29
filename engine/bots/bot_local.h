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
// beside Quake's server, and a bot's state, after Quake III's ai_main.h
// trimmed to deathmatch.

#ifndef EIN_BOT_LOCAL_H
#define EIN_BOT_LOCAL_H

#include "../quakedef.h"

// botlib's headers are written against Quake III's: what they take of it,
// its plane, and their own solid_t, whose names Quake's server has as
// numbers, kept aside while they are read. Its qboolean is an int, as
// Quake's is, so their structures are laid out alike on both sides.
typedef int fileHandle_t;
typedef enum { FS_READ, FS_WRITE, FS_APPEND, FS_APPEND_SYNC } fsMode_t;
typedef enum { FS_SEEK_CUR, FS_SEEK_END, FS_SEEK_SET } fsOrigin_t;
typedef struct pc_token_s pc_token_t;
typedef struct cplane_s
{
	vec3_t normal;
	float dist;
	byte type;
	byte signbits;
	byte pad[2];
} cplane_t;
#define QDECL
#define Q_PRINTF_FUNC(fmt, args)
#pragma push_macro("SOLID_NOT")
#pragma push_macro("SOLID_TRIGGER")
#pragma push_macro("SOLID_BBOX")
#pragma push_macro("SOLID_BSP")
#undef SOLID_NOT
#undef SOLID_TRIGGER
#undef SOLID_BBOX
#undef SOLID_BSP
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
#pragma pop_macro("SOLID_NOT")
#pragma pop_macro("SOLID_TRIGGER")
#pragma pop_macro("SOLID_BBOX")
#pragma pop_macro("SOLID_BSP")

// The bots' files share these with this code: a bot's characteristics,
// Quake III's, and the inventory, item and weapon numbers botlib knows
// Quake's by.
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
// traces answer with; Quake's world is edict 0, and edicts from 1022 on
// are not given to botlib.
#define ENTITYNUM_NONE 1023
#define ENTITYNUM_WORLD 1022

// Quake III's contents, which botlib's traces and masks are in.
#define BOT_CONTENTS_SOLID 1
#define BOT_CONTENTS_LAVA 8
#define BOT_CONTENTS_SLIME 16
#define BOT_CONTENTS_WATER 32
#define BOT_CONTENTS_BODY 0x2000000

// The inventory botlib's weights read.
#define MAX_INVENTORY 256

// How a bot stands, as botlib's routes say (aasfile.h): Quake's never
// crouch.
#define PRESENCE_NORMAL 2

// A goal at the water's surface, for air, as Quake III's ai_dmnet.c says.
#define GFL_AIR 128

// How often a bot thinks; it moves every frame in between, as it thought.
#define BOT_THINKTIME 0.1

// How high a player's eye is above their origin, as id's game code puts
// it (view_ofs), and where their shots leave from.
#define BOT_VIEWHEIGHT 22

// bot_state_t.flags
#define BFL_STRAFERIGHT 1 // strafe to the right
#define BFL_ATTACKED 2 // bot has attacked last ai frame
#define BFL_IDEALVIEWSET 4 // bot has ideal view angles set
#define BFL_AVOIDRIGHT 8 // avoid obstacles by going to the right
#define BFL_FIGHTSUICIDAL 16 // fights on with no way out

// How far a bot keeps from its enemy, as Quake III's does.
#define IDEAL_ATTACKDIST 140

#define MAX_NODESWITCHES 50

typedef struct bot_state_s
{
	qboolean inuse;
	int client; // its seat, from 0
	int entitynum; // its edict, client + 1
	client_t *cl;
	edict_t *ent;
	char name[32];
	float skill; // 1 to 5
	qboolean fill; // added to fill the game up (bot_minplayers)
	int character, gs, ws, ms; // botlib's handles
	float walker;

	int (*ainode)(struct bot_state_s *bs);
	int flags;
	float thinktime, ltime, think_residual;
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
	float attackstrafe_time, attackchase_time, attackjump_time;
	float firethrottlewait_time, firethrottleshoot_time;
	float weaponchange_time, teleport_time;
	qboolean respawn_wait;

	qboolean lastattack; // the last command's attack, for pressing again
} bot_state_t;

extern bot_state_t botstates[MAX_SCOREBOARD];

// What Quake III's shared code has and Quake's not.
#define VectorSet(v, x, y, z) ((v)[0] = (x), (v)[1] = (y), (v)[2] = (z))
#define VectorClear(v) ((v)[0] = (v)[1] = (v)[2] = 0)
#define VectorLength(v) Length(v)
#define VectorNegate(a, b) ((b)[0] = -(a)[0], (b)[1] = -(a)[1], (b)[2] = -(a)[2])
#define random() ((rand() & 0x7fff) / ((float)0x7fff))
#define crandom() (2.0 * (random() - 0.5))

// bot_main.c
float BotTime(void);
qboolean BotIntermission(void);
void BotUpdateInventory(bot_state_t *bs);
int BotPointAreaNum(vec3_t origin);
void BotEntityInfo(int entnum, aas_entityinfo_t *info);
qboolean BotEntityDead(int entnum);
int BotEntityNumber(edict_t *ent);
trace_t BotTrace(vec3_t start, vec3_t end, int passent, qboolean entities);
int BotContents(vec3_t point);

// bot_ai.c
void BotResetState(bot_state_t *bs);
void BotDeathmatchAI(bot_state_t *bs, float thinktime);
void BotChangeViewAngles(bot_state_t *bs, float thinktime);
void BotVectorToAngles(vec3_t value, vec3_t angles);

#endif
