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
// bot_main.c -- the bots' place in Quake's dedicated server, after Quake
// III's ai_main.c and its server's sv_bot.c: the bot library set up for a
// deathmatch, the map's routes loaded and worked out half a second into it
// (from maps/<map>.aas, its areas), bots seated as clients with no
// connection and taken out again (addbot, removebot, bot_minplayers), the
// world as botlib sees it each frame, and each bot's input turned into the
// command, view and buttons the server moves it by, as a player's would
// be. The game code is id's QuakeC as it is: a bot is a player to it.
//
// The bots' files and the map's areas are in BOTS_FOLDER, which the server
// reads apart from the game's own: Quake's shareware episode refuses files
// beside its paks.

#include "bot_local.h"

#include <stdio.h>

// Where the server's worker puts the bots' files (botfiles/) and the
// map's areas (maps/<map>.aas).
#define BOTS_FOLDER "/bots"

// The most bots there are to choose from, by name.
#define MAX_BOTNAMES 16

// Quake's server, which bots.h's callers leave undeclared.
ddef_t *ED_FindGlobal (char *name);
trace_t SV_ClipMoveToEntity (edict_t *ent, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end);

botlib_export_t *botlib;
bot_state_t botstates[MAX_SCOREBOARD];

// How many play at least while too few people do: bots fill the game up to
// it, at bot_skill, and give their seats up as people join.
static cvar_t bot_minplayers = {"bot_minplayers", "0"};
// The skill, 1 to 5, of the bots that fill the game up and of those a
// player adds without one.
static cvar_t bot_skill = {"bot_skill", "2"};

// The bots there are, from botfiles/bots.txt.
typedef struct
{
	char name[32];
	int colors;
	char charfile[MAX_QPATH];
} botinfo_t;
static botinfo_t botinfos[MAX_BOTNAMES];
static int numbotinfos;

// The map: its name, the entities botlib reads, whether it has routes,
// and whether they are ready, worked out and its items placed on them.
static char mapname[MAX_QPATH];
static char *entitystring;
static qboolean maphasroutes;
static qboolean mapready;
static float nextitems_time, nextfill_time, nextreport_time;
// The game code's intermission_running, when it has one.
static float *intermission;

// The most steps working out a map's routes takes: a thousand and a few.
#define MAX_ROUTE_STEPS 5000

// When the routes are worked out: half a second into the map (which
// starts at 1), once its items lie where the game dropped them.
#define BOT_ROUTES_TIME 1.5

/*
 * Items, by the class botlib knows each by (items.c): a map's own, but
 * health and ammo by their size, which id's game code reads from their
 * spawnflags, and a backpack a player dropped, which has no class.
 */

#define H_ROTTEN 1
#define H_MEGA 2
#define WEAPON_BIG2 1

static const struct
{
	const char *classname; // as the game spawns it
	int spawnflag; // which makes it this one, or 0
	int number;
	const char *botclass; // as items.c knows it
} itemclasses[] = {
	{"item_armor1", 0, MODELINDEX_ARMOR1, "item_armor1"},
	{"item_armor2", 0, MODELINDEX_ARMOR2, "item_armor2"},
	{"item_armorInv", 0, MODELINDEX_ARMORINV, "item_armorInv"},
	{"weapon_supershotgun", 0, MODELINDEX_SUPERSHOTGUN, "weapon_supershotgun"},
	{"weapon_nailgun", 0, MODELINDEX_NAILGUN, "weapon_nailgun"},
	{"weapon_supernailgun", 0, MODELINDEX_SUPERNAILGUN, "weapon_supernailgun"},
	{"weapon_grenadelauncher", 0, MODELINDEX_GRENADELAUNCHER, "weapon_grenadelauncher"},
	{"weapon_rocketlauncher", 0, MODELINDEX_ROCKETLAUNCHER, "weapon_rocketlauncher"},
	{"weapon_lightning", 0, MODELINDEX_LIGHTNING, "weapon_lightning"},
	{"item_shells", WEAPON_BIG2, MODELINDEX_SHELLS_LARGE, "item_shells_large"},
	{"item_shells", 0, MODELINDEX_SHELLS, "item_shells"},
	{"item_spikes", WEAPON_BIG2, MODELINDEX_NAILS_LARGE, "item_spikes_large"},
	{"item_spikes", 0, MODELINDEX_NAILS, "item_spikes"},
	{"item_rockets", WEAPON_BIG2, MODELINDEX_ROCKETS_LARGE, "item_rockets_large"},
	{"item_rockets", 0, MODELINDEX_ROCKETS, "item_rockets"},
	{"item_cells", WEAPON_BIG2, MODELINDEX_CELLS_LARGE, "item_cells_large"},
	{"item_cells", 0, MODELINDEX_CELLS, "item_cells"},
	{"item_health", H_ROTTEN, MODELINDEX_HEALTH_SMALL, "item_health_small"},
	{"item_health", H_MEGA, MODELINDEX_HEALTH_MEGA, "item_health_mega"},
	{"item_health", 0, MODELINDEX_HEALTH, "item_health"},
	{"item_artifact_super_damage", 0, MODELINDEX_QUAD, "item_artifact_super_damage"},
	{"item_artifact_invulnerability", 0, MODELINDEX_INVULNERABILITY, "item_artifact_invulnerability"},
	{"item_artifact_invisibility", 0, MODELINDEX_INVISIBILITY, "item_artifact_invisibility"},
	{"item_artifact_envirosuit", 0, MODELINDEX_ENVIRONMENTSUIT, "item_artifact_envirosuit"},
};

// The class botlib knows the item `ent` by, with its number in `number`,
// or NULL for none it goes for.
static const char *
BotItemClass(edict_t *ent, int *number)
{
	const char *classname;
	int i, spawnflags;

	if (!strcmp(pr_strings + ent->v.model, "progs/backpack.mdl"))
	{
		*number = MODELINDEX_BACKPACK;
		return "item_backpack";
	}

	classname = pr_strings + ent->v.classname;
	spawnflags = (int)ent->v.spawnflags;

	for (i = 0; i < sizeof(itemclasses) / sizeof(itemclasses[0]); i++)
	{
		if (!strcmp(classname, itemclasses[i].classname) &&
			(!itemclasses[i].spawnflag || (spawnflags & itemclasses[i].spawnflag)))
		{
			*number = itemclasses[i].number;
			return itemclasses[i].botclass;
		}
	}

	*number = 0;
	return NULL;
}

/*
 * The bot library's view of the game (botlib_import_t): traces and
 * contents, the map's entities and brush models, memory, and the files it
 * reads, from BOTS_FOLDER.
 */

static edict_t *
BotEdict(int entnum)
{
	return (entnum > 0 && entnum < sv.num_edicts && entnum < ENTITYNUM_WORLD) ? EDICT_NUM(entnum) : NULL;
}

int
BotEntityNumber(edict_t *ent)
{
	if (!ent || ent == sv.edicts)
	{
		return ENTITYNUM_WORLD;
	}

	return NUM_FOR_EDICT(ent);
}

// Quake's contents as botlib's: the sky is a wall to a player, as stone is.
static int
BotLibContents(int contents)
{
	switch (contents)
	{
		case CONTENTS_SOLID:
		case CONTENTS_SKY:
			return BOT_CONTENTS_SOLID;
		case CONTENTS_WATER:
			return BOT_CONTENTS_WATER;
		case CONTENTS_SLIME:
			return BOT_CONTENTS_SLIME;
		case CONTENTS_LAVA:
			return BOT_CONTENTS_LAVA;
		default:
			return 0;
	}
}

int
BotContents(vec3_t point)
{
	return SV_PointContents(point);
}

static void
BotImport_Print(int type, char *fmt, ...)
{
	char text[2048];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), fmt, ap);
	va_end(ap);

	// what botlib counts up on a terminal's line, which the log has not
	if (text[0] == '\r')
	{
		return;
	}

	switch (type)
	{
		case PRT_WARNING:
			Con_Printf("Warning: %s", text);
			break;
		case PRT_ERROR:
			Con_Printf("Error: %s", text);
			break;
		case PRT_FATAL:
			Con_Printf("Fatal: %s", text);
			break;
		case PRT_EXIT:
			Sys_Error("%s", text);
			break;
		default:
			Con_Printf("%s", text);
			break;
	}
}

// Turns Quake's trace into botlib's: what it hit by botlib's numbers, and
// solid where it hit something.
static void
BotLibTrace(bsp_trace_t *out, trace_t *tr)
{
	memset(out, 0, sizeof(*out));
	out->allsolid = tr->allsolid;
	out->startsolid = tr->startsolid;
	out->fraction = tr->fraction;
	VectorCopy(tr->endpos, out->endpos);
	VectorCopy(tr->plane.normal, out->plane.normal);
	out->plane.dist = tr->plane.dist;

	if (tr->fraction >= 1 && !tr->startsolid)
	{
		out->ent = ENTITYNUM_NONE;
		return;
	}

	out->ent = BotEntityNumber(tr->ent);
	out->contents = (tr->ent && tr->ent != sv.edicts && tr->ent->v.solid != SOLID_BSP) ? BOT_CONTENTS_BODY : BOT_CONTENTS_SOLID;
}

// A trace, against the players and other bodies too when the mask has
// them; Quake's traces stop at what is solid, never at liquids.
static void
BotImport_Trace(bsp_trace_t *out, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int passent, int contentmask)
{
	edict_t *pass;
	trace_t tr;

	pass = BotEdict(passent);
	tr = SV_Move(start, mins ? mins : vec3_origin, maxs ? maxs : vec3_origin, end,
		(contentmask & BOT_CONTENTS_BODY) ? MOVE_NORMAL : MOVE_NOMONSTERS, pass ? pass : sv.edicts);
	BotLibTrace(out, &tr);
}

static void
BotImport_EntityTrace(bsp_trace_t *out, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int entnum, int contentmask)
{
	edict_t *ent;
	trace_t tr;

	ent = BotEdict(entnum);

	if (!ent || ent->free)
	{
		memset(out, 0, sizeof(*out));
		out->fraction = 1;
		VectorCopy(end, out->endpos);
		out->ent = ENTITYNUM_NONE;
		return;
	}

	tr = SV_ClipMoveToEntity(ent, start, mins ? mins : vec3_origin, maxs ? maxs : vec3_origin, end);
	BotLibTrace(out, &tr);
}

static int
BotImport_PointContents(vec3_t point)
{
	return BotLibContents(SV_PointContents(point));
}

static int
BotImport_inPVS(vec3_t p1, vec3_t p2)
{
	mleaf_t *leaf;
	byte *pvs;
	int num;

	pvs = Mod_LeafPVS(Mod_PointInLeaf(p1, sv.worldmodel), sv.worldmodel);
	leaf = Mod_PointInLeaf(p2, sv.worldmodel);
	num = leaf - sv.worldmodel->leafs - 1;
	return num < 0 || (pvs[num >> 3] & (1 << (num & 7)));
}

static char *
BotImport_BSPEntityData(void)
{
	return entitystring ? entitystring : "";
}

// The brush model `*modelnum`'s bounds, the map's own: a trigger's entity
// lets go of its model as it spawns.
static void
BotImport_BSPModelMinsMaxsOrigin(int modelnum, vec3_t angles, vec3_t outmins, vec3_t outmaxs, vec3_t origin)
{
	vec3_t mins = {0, 0, 0}, maxs = {0, 0, 0};
	model_t *model;

	model = (modelnum >= 0 && modelnum + 1 < MAX_MODELS) ? sv.models[modelnum + 1] : NULL;

	if (model)
	{
		VectorCopy(model->mins, mins);
		VectorCopy(model->maxs, maxs);
	}

	if (outmins)
	{
		VectorCopy(mins, outmins);
	}

	if (outmaxs)
	{
		VectorCopy(maxs, outmaxs);
	}

	if (origin)
	{
		VectorClear(origin);
	}
}

// What botlib's elementary actions would say as commands; a bot says nothing.
static void
BotImport_BotClientCommand(int client, char *command)
{
}

static void *
BotImport_GetMemory(int size)
{
	return malloc(size);
}

static void
BotImport_FreeMemory(void *ptr)
{
	free(ptr);
}

static int
BotImport_AvailableMemory(void)
{
	return 256 * 1024 * 1024;
}

// botlib's hunk, which it never frees: what it sets up with (its entities,
// items and weapons), kept for good, and then each map's routes, freed
// once the next map's are loaded in their place. The blocks are kept the
// latest first.
typedef union hunkblock_u
{
	union hunkblock_u *next;
	double align[2];
} hunkblock_t;
static hunkblock_t *hunk, *setuphunk;

static void *
BotImport_HunkAlloc(int size)
{
	hunkblock_t *block;

	block = calloc(1, sizeof(hunkblock_t) + size);

	if (!block)
	{
		return NULL;
	}

	block->next = hunk;
	hunk = block;
	return block + 1;
}

static void
BotFreeHunk(hunkblock_t *block)
{
	hunkblock_t *next;

	for (; block; block = next)
	{
		next = block->next;
		free(block);
	}
}

// The file `path` in BOTS_FOLDER, whole, its length in `length`; NULL when
// there is none.
static byte *
BotReadFile(const char *path, int *length)
{
	char fullpath[MAX_OSPATH];
	FILE *file;
	byte *data;
	long size;

	snprintf(fullpath, sizeof(fullpath), "%s/%s", BOTS_FOLDER, path);
	file = fopen(fullpath, "rb");

	if (!file)
	{
		return NULL;
	}

	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	data = malloc(size + 1);

	if (!data || fread(data, 1, size, file) != size)
	{
		free(data);
		fclose(file);
		return NULL;
	}

	fclose(file);
	data[size] = 0;
	*length = size;
	return data;
}

// The files botlib reads, each read whole when opened; a handle is its
// place here, from 1.
#define MAX_BOTFILES 16
static struct
{
	byte *data;
	int length, pos;
} botfiles[MAX_BOTFILES];

static int
BotImport_FS_FOpenFile(const char *qpath, fileHandle_t *f, fsMode_t mode)
{
	int i, length;
	byte *data;

	*f = 0;

	if (mode != FS_READ)
	{
		return -1;
	}

	for (i = 0; i < MAX_BOTFILES && botfiles[i].data; i++)
	{
	}

	if (i == MAX_BOTFILES)
	{
		return -1;
	}

	data = BotReadFile(qpath, &length);

	if (!data)
	{
		return -1;
	}

	botfiles[i].data = data;
	botfiles[i].length = length;
	botfiles[i].pos = 0;
	*f = i + 1;
	return length;
}

static int
BotImport_FS_Read(void *buffer, int len, fileHandle_t f)
{
	int left;

	if ((f < 1) || (f > MAX_BOTFILES) || !botfiles[f - 1].data)
	{
		return 0;
	}

	left = botfiles[f - 1].length - botfiles[f - 1].pos;
	len = len < left ? len : left;
	memcpy(buffer, botfiles[f - 1].data + botfiles[f - 1].pos, len);
	botfiles[f - 1].pos += len;
	return len;
}

static int
BotImport_FS_Write(const void *buffer, int len, fileHandle_t f)
{
	return 0;
}

static void
BotImport_FS_FCloseFile(fileHandle_t f)
{
	if ((f < 1) || (f > MAX_BOTFILES) || !botfiles[f - 1].data)
	{
		return;
	}

	free(botfiles[f - 1].data);
	botfiles[f - 1].data = NULL;
}

static int
BotImport_FS_Seek(fileHandle_t f, long offset, int origin)
{
	int pos;

	if ((f < 1) || (f > MAX_BOTFILES) || !botfiles[f - 1].data)
	{
		return -1;
	}

	pos = origin == FS_SEEK_SET ? offset : origin == FS_SEEK_CUR ? botfiles[f - 1].pos + offset : botfiles[f - 1].length + offset;
	botfiles[f - 1].pos = pos < 0 ? 0 : pos > botfiles[f - 1].length ? botfiles[f - 1].length : pos;
	return 0;
}

// The server draws nothing for botlib's debugging.
static int
BotImport_DebugLineCreate(void)
{
	return 0;
}

static void
BotImport_DebugLineDelete(int line)
{
}

static void
BotImport_DebugLineShow(int line, vec3_t start, vec3_t end, int color)
{
}

static int
BotImport_DebugPolygonCreate(int color, int numPoints, vec3_t *points)
{
	return 0;
}

static void
BotImport_DebugPolygonDelete(int id)
{
}

/*
 * What the AI asks of the game and of botlib.
 */

float
BotTime(void)
{
	return sv.time;
}

qboolean
BotIntermission(void)
{
	return intermission && *intermission;
}

int
BotPointAreaNum(vec3_t origin)
{
	int areanum, numareas, areas[10];
	vec3_t end;

	areanum = botlib->aas.AAS_PointAreaNum(origin);

	if (areanum)
	{
		return areanum;
	}

	VectorCopy(origin, end);
	end[2] += 10;
	numareas = botlib->aas.AAS_TraceAreas(origin, end, areas, NULL, 10);
	return numareas > 0 ? areas[0] : 0;
}

void
BotEntityInfo(int entnum, aas_entityinfo_t *info)
{
	botlib->aas.AAS_EntityInfo(entnum, info);
}

qboolean
BotEntityDead(int entnum)
{
	edict_t *e;

	e = BotEdict(entnum);
	return !e || e->free || (e->v.health <= 0) || e->v.deadflag;
}

// A trace of a point from `start` to `end`, through the players and other
// bodies unless `entities`, past `passent`.
trace_t
BotTrace(vec3_t start, vec3_t end, int passent, qboolean entities)
{
	edict_t *pass;

	pass = BotEdict(passent);
	return SV_Move(start, vec3_origin, vec3_origin, end, entities ? MOVE_NORMAL : MOVE_NOMONSTERS, pass ? pass : sv.edicts);
}

/*
 * The bots one can add.
 */

static void
BotLoadInfos(void)
{
	char *data, *text;
	botinfo_t *info;
	int length, top, bottom;

	numbotinfos = 0;
	data = (char *)BotReadFile("botfiles/bots.txt", &length);

	if (!data)
	{
		Con_Printf("Warning: no botfiles/bots.txt, so no bots\n");
		return;
	}

	for (text = data; text && numbotinfos < MAX_BOTNAMES;)
	{
		text = COM_Parse(text);

		if (!text || !com_token[0])
		{
			break;
		}

		info = &botinfos[numbotinfos];
		snprintf(info->name, sizeof(info->name), "%s", com_token);
		text = COM_Parse(text);
		top = Q_atoi(com_token);
		text = COM_Parse(text);
		bottom = Q_atoi(com_token);
		info->colors = ((top & 15) << 4) | (bottom & 15);
		text = COM_Parse(text);
		snprintf(info->charfile, sizeof(info->charfile), "%s", com_token);

		if (info->charfile[0])
		{
			numbotinfos++;
		}
	}

	free(data);
}

// The bot of that name, without regard to case, or the first nobody plays
// with no name, or none.
static botinfo_t *
BotFindInfo(const char *name)
{
	int i, j;

	for (i = 0; i < numbotinfos; i++)
	{
		if (name && name[0])
		{
			if (!Q_strcasecmp(botinfos[i].name, (char *)name))
			{
				return &botinfos[i];
			}

			continue;
		}

		for (j = 0; j < MAX_SCOREBOARD; j++)
		{
			if (botstates[j].inuse && !strcmp(botstates[j].name, botinfos[i].name))
			{
				break;
			}
		}

		if (j == MAX_SCOREBOARD)
		{
			return &botinfos[i];
		}
	}

	return (name && name[0]) || !numbotinfos ? NULL : &botinfos[rand() % numbotinfos];
}

/*
 * Bots seated and taken out.
 */

// Says `text` to the player who asked, or to the console.
static void
BotReply(client_t *asker, const char *text)
{
	client_t *old;

	if (!asker)
	{
		Con_Printf("%s", text);
		return;
	}

	old = host_client;
	host_client = asker;
	SV_ClientPrintf("%s", text);
	host_client = old;
}

static float
BotSkill(const char *text)
{
	float skill;

	skill = (text && text[0]) ? Q_atof((char *)text) : bot_skill.value;
	return skill < 1 ? 1 : skill > 5 ? 5 : skill;
}

static int
BotCount(qboolean fillonly)
{
	int i, count;

	for (i = count = 0; i < MAX_SCOREBOARD; i++)
	{
		if (botstates[i].inuse && (!fillonly || botstates[i].fill))
		{
			count++;
		}
	}

	return count;
}

// Puts the bot in seat `cl` into the game, as a player's spawn and begin
// do: its edict set up afresh, the game code's ClientConnect and
// PutClientInServer run for it with the parms it carries.
static void
BotSpawn(client_t *cl)
{
	edict_t *ent;
	int i;

	ent = cl->edict;
	memset(&cl->cmd, 0, sizeof(cl->cmd));
	memset(&ent->v, 0, progs->entityfields * 4);
	ent->v.colormap = NUM_FOR_EDICT(ent);
	ent->v.team = (cl->colors & 15) + 1;
	ent->v.netname = cl->name - pr_strings;

	for (i = 0; i < NUM_SPAWN_PARMS; i++)
	{
		(&pr_global_struct->parm1)[i] = cl->spawn_parms[i];
	}

	pr_global_struct->time = sv.time;
	pr_global_struct->self = EDICT_TO_PROG(ent);
	PR_ExecuteProgram(pr_global_struct->ClientConnect);
	PR_ExecuteProgram(pr_global_struct->PutClientInServer);
	cl->spawned = true;
}

// Drops the bot in seat `clientnum`, as a player who leaves is dropped.
static void
BotDrop(int clientnum)
{
	client_t *old;

	if (clientnum < 0 || clientnum >= svs.maxclients || !svs.clients[clientnum].active || svs.clients[clientnum].netconnection)
	{
		return;
	}

	old = host_client;
	host_client = &svs.clients[clientnum];
	SV_DropClient(false);
	host_client = old;
}

// Seats the bot `info` at `skill` in a free seat, with no connection: the
// game counts it among its connections, and everyone learns its name and
// colours as a player's. False, said to `asker`, when it could not be; one
// that fills the game up says nothing: it tries again.
static qboolean
BotConnect(botinfo_t *info, float skill, qboolean fill, client_t *asker)
{
	char filename[MAX_QPATH];
	int i, clientnum;
	client_t *cl;
	bot_state_t *bs;

	for (clientnum = 0; clientnum < svs.maxclients && svs.clients[clientnum].active; clientnum++)
	{
	}

	if (clientnum == svs.maxclients)
	{
		if (!fill)
		{
			BotReply(asker, "No place is free for another bot.\n");
		}

		return false;
	}

	bs = &botstates[clientnum];
	memset(bs, 0, sizeof(*bs));
	bs->character = botlib->ai.BotLoadCharacter(info->charfile, skill);

	if (bs->character)
	{
		bs->gs = botlib->ai.BotAllocGoalState(clientnum);
		botlib->ai.Characteristic_String(bs->character, CHARACTERISTIC_ITEMWEIGHTS, filename, sizeof(filename));

		if (botlib->ai.BotLoadItemWeights(bs->gs, filename) == BLERR_NOERROR)
		{
			bs->ws = botlib->ai.BotAllocWeaponState();
			botlib->ai.Characteristic_String(bs->character, CHARACTERISTIC_WEAPONWEIGHTS, filename, sizeof(filename));

			if (botlib->ai.BotLoadWeaponWeights(bs->ws, filename) == BLERR_NOERROR)
			{
				bs->ms = botlib->ai.BotAllocMoveState();
			}
		}
	}

	if (!bs->ms)
	{
		BotReply(asker, va("%s's files could not be read.\n", info->name));
		bs->inuse = true;
		Bot_Dropped(&svs.clients[clientnum]);
		return false;
	}

	cl = &svs.clients[clientnum];
	memset(cl, 0, sizeof(*cl));
	cl->active = true;
	cl->edict = EDICT_NUM(clientnum + 1);
	cl->message.data = cl->msgbuf;
	cl->message.maxsize = sizeof(cl->msgbuf);
	cl->message.allowoverflow = true;
	snprintf(cl->name, sizeof(cl->name), "%s", info->name);
	cl->colors = info->colors;
	net_activeconnections++;

	PR_ExecuteProgram(pr_global_struct->SetNewParms);

	for (i = 0; i < NUM_SPAWN_PARMS; i++)
	{
		cl->spawn_parms[i] = (&pr_global_struct->parm1)[i];
	}

	MSG_WriteByte(&sv.reliable_datagram, svc_updatename);
	MSG_WriteByte(&sv.reliable_datagram, clientnum);
	MSG_WriteString(&sv.reliable_datagram, cl->name);
	MSG_WriteByte(&sv.reliable_datagram, svc_updatecolors);
	MSG_WriteByte(&sv.reliable_datagram, clientnum);
	MSG_WriteByte(&sv.reliable_datagram, cl->colors);

	bs->inuse = true;
	bs->client = clientnum;
	bs->entitynum = clientnum + 1;
	bs->cl = cl;
	bs->ent = cl->edict;
	bs->skill = skill;
	bs->fill = fill;
	bs->walker = botlib->ai.Characteristic_BFloat(bs->character, CHARACTERISTIC_WALKER, 0, 1);
	snprintf(bs->name, sizeof(bs->name), "%s", info->name);
	BotResetState(bs);
	BotSpawn(cl);
	return true;
}

// Adds the bot `name` (any when empty) at `skill`; false, said to `asker`,
// when it is not added.
static qboolean
BotAdd(const char *name, float skill, qboolean fill, client_t *asker)
{
	botinfo_t *info;

	if (!mapready)
	{
		BotReply(asker, va("%s has no routes for bots.\n", mapname));
		return false;
	}

	info = BotFindInfo(name);

	if (!info)
	{
		BotReply(asker, va("There is no bot called %s.\n", name));
		return false;
	}

	return BotConnect(info, skill, fill, asker);
}

void
Bot_Dropped(client_t *cl)
{
	bot_state_t *bs;
	int clientnum;

	clientnum = cl - svs.clients;

	if ((clientnum < 0) || (clientnum >= MAX_SCOREBOARD) || !botstates[clientnum].inuse)
	{
		return;
	}

	bs = &botstates[clientnum];

	if (bs->ms)
	{
		botlib->ai.BotFreeMoveState(bs->ms);
	}

	if (bs->gs)
	{
		botlib->ai.BotFreeGoalState(bs->gs);
	}

	if (bs->ws)
	{
		botlib->ai.BotFreeWeaponState(bs->ws);
	}

	if (bs->character)
	{
		botlib->ai.BotFreeCharacter(bs->character);
	}

	memset(bs, 0, sizeof(*bs));
}

// The last seat's bot, one that fills the game up first, or -1.
static int
BotLastSeat(void)
{
	int i;

	for (i = MAX_SCOREBOARD - 1; i >= 0; i--)
	{
		if (botstates[i].inuse && botstates[i].fill)
		{
			return i;
		}
	}

	for (i = MAX_SCOREBOARD - 1; i >= 0; i--)
	{
		if (botstates[i].inuse)
		{
			return i;
		}
	}

	return -1;
}

void
Bot_GiveSeat(void)
{
	BotDrop(BotLastSeat());
}

// The bot by name, without regard to case, or by its seat's number from
// 1, as status shows it, or -1.
static int
BotFindPlaying(const char *name)
{
	int i;

	for (i = 0; i < MAX_SCOREBOARD; i++)
	{
		if (botstates[i].inuse && !Q_strcasecmp(botstates[i].name, (char *)name))
		{
			return i;
		}
	}

	i = Q_atoi((char *)name) - 1;

	if (name[0] >= '0' && name[0] <= '9' && (i >= 0) && (i < MAX_SCOREBOARD) && botstates[i].inuse)
	{
		return i;
	}

	return -1;
}

// Keeps as many playing as bot_minplayers says while people are fewer:
// a bot is added when too few play, and the last added so leaves when
// too many do. The bots a player added play besides: they are not counted.
static void
BotCheckFill(void)
{
	int i, people, fill;

	if (nextfill_time > sv.time)
	{
		return;
	}

	nextfill_time = sv.time + 1;
	fill = bot_minplayers.value < svs.maxclients ? (int)bot_minplayers.value : svs.maxclients;

	for (i = people = 0; i < svs.maxclients; i++)
	{
		if (svs.clients[i].active && svs.clients[i].netconnection)
		{
			people++;
		}
	}

	if (people + BotCount(true) < fill)
	{
		BotAdd(NULL, bot_skill.value, true, NULL);
	}
	else if ((people + BotCount(true) > fill) && BotCount(true))
	{
		for (i = MAX_SCOREBOARD - 1; i >= 0 && !(botstates[i].inuse && botstates[i].fill); i--)
		{
		}

		BotDrop(i);
	}
}

/*
 * Each frame.
 */

// What botlib sees of each entity: players, items by botlib's numbers for
// them, and brush models by their model's number, as Quake III's game says
// them (BotAIStartFrame); projectiles and what nobody sees (an item taken,
// a trigger) are left out.
static void
BotUpdateEntities(void)
{
	static int numupdated;
	bot_entitystate_t state;
	const char *model;
	edict_t *ent;
	int i, count, number;

	count = sv.num_edicts < ENTITYNUM_WORLD ? sv.num_edicts : ENTITYNUM_WORLD;

	for (i = 1; i < count; i++)
	{
		ent = EDICT_NUM(i);

		if (ent->free || !ent->area.prev || !ent->v.modelindex ||
			(ent->v.movetype == MOVETYPE_FLYMISSILE) || (ent->v.movetype == MOVETYPE_BOUNCE) ||
			((i <= svs.maxclients) && !svs.clients[i - 1].active))
		{
			botlib->BotLibUpdateEntity(i, NULL);
			continue;
		}

		memset(&state, 0, sizeof(state));
		VectorCopy(ent->v.origin, state.origin);
		VectorCopy(ent->v.angles, state.angles);
		VectorCopy(ent->v.origin, state.old_origin);
		VectorCopy(ent->v.mins, state.mins);
		VectorCopy(ent->v.maxs, state.maxs);
		state.solid = ent->v.solid == SOLID_BSP ? BOTLIB_SOLID_BSP :
			ent->v.solid == SOLID_TRIGGER ? BOTLIB_SOLID_TRIGGER :
			ent->v.solid == SOLID_NOT ? BOTLIB_SOLID_NOT : BOTLIB_SOLID_BBOX;
		state.groundent = ((int)ent->v.flags & FL_ONGROUND) ? BotEntityNumber(PROG_TO_EDICT(ent->v.groundentity)) : ENTITYNUM_NONE;
		state.modelindex = ent->v.modelindex;
		state.frame = ent->v.frame;
		state.flags = ent->v.effects;
		state.type = ET_GENERAL;
		model = sv.model_precache[(int)ent->v.modelindex];

		if (i <= svs.maxclients)
		{
			state.type = ET_PLAYER;
		}
		else if ((int)ent->v.flags & FL_ITEM)
		{
			state.type = ET_ITEM;
			BotItemClass(ent, &number);
			state.modelindex = number;
		}
		else if (model && (model[0] == '*'))
		{
			state.type = ET_MOVER;
			state.solid = BOTLIB_SOLID_BSP;
			state.modelindex = atoi(model + 1);
		}

		botlib->BotLibUpdateEntity(i, &state);
	}

	for (; i < numupdated; i++)
	{
		botlib->BotLibUpdateEntity(i, NULL);
	}

	numupdated = count;
}

void
BotUpdateInventory(bot_state_t *bs)
{
	static const struct
	{
		int item, inventory;
	} carried[] = {
		{IT_AXE, INVENTORY_AXE}, {IT_SHOTGUN, INVENTORY_SHOTGUN},
		{IT_SUPER_SHOTGUN, INVENTORY_SUPERSHOTGUN}, {IT_NAILGUN, INVENTORY_NAILGUN},
		{IT_SUPER_NAILGUN, INVENTORY_SUPERNAILGUN}, {IT_GRENADE_LAUNCHER, INVENTORY_GRENADELAUNCHER},
		{IT_ROCKET_LAUNCHER, INVENTORY_ROCKETLAUNCHER}, {IT_LIGHTNING, INVENTORY_LIGHTNING},
		{IT_QUAD, INVENTORY_QUAD}, {IT_INVULNERABILITY, INVENTORY_INVULNERABILITY},
		{IT_INVISIBILITY, INVENTORY_INVISIBILITY}, {IT_SUIT, INVENTORY_ENVIRONMENTSUIT}
	};
	edict_t *ent;
	int i, items;

	ent = bs->ent;
	items = (int)ent->v.items;
	memset(bs->inventory, 0, ENEMY_HORIZONTAL_DIST * sizeof(bs->inventory[0]));

	for (i = 0; i < sizeof(carried) / sizeof(carried[0]); i++)
	{
		bs->inventory[carried[i].inventory] = (items & carried[i].item) != 0;
	}

	// the Thunderbolt under water kills whoever is in it
	if (ent->v.waterlevel > 1)
	{
		bs->inventory[INVENTORY_LIGHTNING] = 0;
	}

	bs->inventory[INVENTORY_ARMOR] = (int)(ent->v.armortype * ent->v.armorvalue);
	bs->inventory[INVENTORY_SHELLS] = ent->v.ammo_shells;
	bs->inventory[INVENTORY_NAILS] = ent->v.ammo_nails;
	bs->inventory[INVENTORY_ROCKETS] = ent->v.ammo_rockets;
	bs->inventory[INVENTORY_CELLS] = ent->v.ammo_cells;
	bs->inventory[INVENTORY_HEALTH] = ent->v.health;
}

// Turns the bot's input into the command, view and buttons it moves by, as
// Quake III's BotInputToUserCommand and as a player's arrive
// (SV_ReadClientMove): its movement relative to its view, at up to 400,
// which the game takes as running, its attack and its jump, which also
// swims it up.
static void
BotInputToCommand(bot_state_t *bs, bot_input_t *bi)
{
	vec3_t angles, forward, right;
	float f, r, u, m, c;
	usercmd_t *cmd;
	edict_t *ent;

	ent = bs->ent;
	cmd = &bs->cl->cmd;
	memset(cmd, 0, sizeof(*cmd));

	if (bi->actionflags & ACTION_DELAYEDJUMP)
	{
		bi->actionflags |= ACTION_JUMP;
		bi->actionflags &= ~ACTION_DELAYEDJUMP;
	}

	ent->v.button0 = (bi->actionflags & (ACTION_ATTACK | ACTION_RESPAWN)) != 0;
	ent->v.button2 = (bi->actionflags & ACTION_JUMP) != 0;

	// a dead bot respawns as attack goes down, so it lets go in between
	if ((ent->v.health <= 0) && bs->lastattack)
	{
		ent->v.button0 = 0;
	}

	// any button ends the intermission, which a bot leaves to the people
	if (BotIntermission())
	{
		ent->v.button0 = ent->v.button2 = 0;
	}

	bs->lastattack = ent->v.button0 != 0;
	VectorCopy(bi->viewangles, ent->v.v_angle);
	VectorCopy(bi->viewangles, cmd->viewangles);

	// under water the view's pitch moves the bot too, which the upward
	// move makes up for (SV_WaterMove)
	angles[PITCH] = ent->v.waterlevel >= 2 ? bi->viewangles[PITCH] : 0;
	angles[YAW] = bi->viewangles[YAW];
	angles[ROLL] = 0;
	AngleVectors(angles, forward, right, NULL);
	c = sqrt(forward[0] * forward[0] + forward[1] * forward[1]);
	f = (forward[0] * bi->dir[0] + forward[1] * bi->dir[1]) / (c > 0.1 ? c * c : 1);
	r = DotProduct(right, bi->dir);
	u = bi->dir[2] - f * forward[2];
	m = fmax(fabs(f), fmax(fabs(r), fabs(u)));

	if (m > 0)
	{
		f *= bi->speed / m;
		r *= bi->speed / m;
		u *= bi->speed / m;
	}

	cmd->forwardmove = f;
	cmd->sidemove = r;
	cmd->upmove = u;

	if (bi->actionflags & ACTION_MOVEFORWARD)
	{
		cmd->forwardmove = 400;
	}

	if (bi->actionflags & ACTION_MOVEBACK)
	{
		cmd->forwardmove = -400;
	}

	if (bi->actionflags & ACTION_MOVELEFT)
	{
		cmd->sidemove = -400;
	}

	if (bi->actionflags & ACTION_MOVERIGHT)
	{
		cmd->sidemove = 400;
	}

	if (bi->actionflags & ACTION_JUMP)
	{
		cmd->upmove = 200;
	}

	if (bi->actionflags & ACTION_CROUCH)
	{
		cmd->upmove = -200;
	}
}

// Takes the weapon botlib chose with its impulse, 1 to 8, as a player's
// keys would.
static void
BotUseWeapon(bot_state_t *bs, int weapon)
{
	static const int items[] = {0, IT_AXE, IT_SHOTGUN, IT_SUPER_SHOTGUN, IT_NAILGUN, IT_SUPER_NAILGUN,
		IT_GRENADE_LAUNCHER, IT_ROCKET_LAUNCHER, IT_LIGHTNING};

	if ((weapon < 1) || (weapon > WEAPONINDEX_LIGHTNING) || ((int)bs->ent->v.weapon == items[weapon]) ||
		!((int)bs->ent->v.items & items[weapon]))
	{
		return;
	}

	bs->ent->v.impulse = weapon;
}

// The entities botlib reads: the map's, but its items, which it is given
// where they lie now the game has dropped them to the floor, under the
// class it knows each by and with none of a map's spawnflags (Quake III's
// spawnflag 1 hangs an item in the air).
static void
BotMapEntities(void)
{
	char *text, key[64], line[1200], *entity;
	size_t size, length;
	const char *botclass;
	qboolean item, destination, hasorigin;
	vec3_t origin;
	int i, number, entlength, items;
	edict_t *ent;

	free(entitystring);
	size = strlen(sv.worldmodel->entities) + 64 * 1024;
	entitystring = malloc(size);
	entitystring[0] = 0;
	length = 0;
	entity = malloc(size);

	for (text = sv.worldmodel->entities;;)
	{
		text = COM_Parse(text);

		if (!text || com_token[0] != '{')
		{
			break;
		}

		strcpy(entity, "{\n");
		entlength = 2;
		item = destination = false;
		VectorClear(origin);
		hasorigin = false;

		for (;;)
		{
			text = COM_Parse(text);

			if (!text || com_token[0] == '}')
			{
				break;
			}

			snprintf(key, sizeof(key), "%s", com_token);
			text = COM_Parse(text);

			if (!text)
			{
				break;
			}

			if (!strcmp(key, "classname") && (!strncmp(com_token, "item_", 5) || !strncmp(com_token, "weapon_", 7)))
			{
				item = true;
			}

			if (!strcmp(key, "classname") && !strcmp(com_token, "info_teleport_destination"))
			{
				destination = true;
			}

			if (!strcmp(key, "origin"))
			{
				sscanf(com_token, "%f %f %f", &origin[0], &origin[1], &origin[2]);
				hasorigin = true;
				continue;
			}

			snprintf(line, sizeof(line), "\"%s\" \"%s\"\n", key, com_token);

			if (entlength + strlen(line) + 3 < size)
			{
				strcpy(entity + entlength, line);
				entlength += strlen(line);
			}
		}

		// a teleporter's destination is where a player arrives, which id's
		// game code puts 27 above where the map has it (triggers.qc)
		if (hasorigin)
		{
			snprintf(line, sizeof(line), "\"origin\" \"%f %f %f\"\n", origin[0], origin[1], origin[2] + (destination ? 27 : 0));

			if (entlength + strlen(line) + 3 < size)
			{
				strcpy(entity + entlength, line);
				entlength += strlen(line);
			}
		}

		if (!item && length + entlength + 3 < size)
		{
			strcpy(entitystring + length, entity);
			length += entlength;
			strcpy(entitystring + length, "}\n");
			length += 2;
		}

		if (!text)
		{
			break;
		}
	}

	free(entity);
	items = 0;

	for (i = svs.maxclients + 1; i < sv.num_edicts && i < ENTITYNUM_WORLD; i++)
	{
		ent = EDICT_NUM(i);

		if (ent->free || !((int)ent->v.flags & FL_ITEM))
		{
			continue;
		}

		botclass = BotItemClass(ent, &number);

		if (!botclass)
		{
			continue;
		}

		snprintf(line, sizeof(line), "{\n\"classname\" \"%s\"\n\"origin\" \"%f %f %f\"\n}\n", botclass,
			ent->v.origin[0], ent->v.origin[1], ent->v.origin[2]);

		if (length + strlen(line) < size)
		{
			strcpy(entitystring + length, line);
			length += strlen(line);
			items++;
		}
	}

	Con_DPrintf("%s: %d items for the bots\n", mapname, items);
}

// The routes of the map: its areas loaded, the routes between them worked
// out, all at once, and its items placed on them. The last map's are let go
// once the new ones are in their place.
static void
BotLoadRoutes(void)
{
	hunkblock_t *old;
	int steps;

	BotMapEntities();
	old = hunk;
	hunk = NULL;
	mapready = botlib->BotLibLoadMap(mapname) == BLERR_NOERROR;
	BotFreeHunk(old);

	for (steps = 0; mapready && !botlib->aas.AAS_Initialized() && steps < MAX_ROUTE_STEPS; steps++)
	{
		botlib->BotLibStartFrame(sv.time);
	}

	if (!mapready || !botlib->aas.AAS_Initialized())
	{
		maphasroutes = mapready = false;
		Con_Printf("%s's routes could not be worked out: no bots\n", mapname);
		return;
	}

	botlib->ai.BotInitLevelItems();
}

void
Bot_Frame(void)
{
	char goalname[64];
	bot_input_t bi;
	bot_goal_t goal;
	bot_state_t *bs;
	int i;

	if (!botlib || !maphasroutes || !sv.active)
	{
		return;
	}

	// once id's game code has placed the map's items, 0.2 s in
	if (!mapready)
	{
		if (sv.time < BOT_ROUTES_TIME)
		{
			return;
		}

		BotLoadRoutes();

		if (!mapready)
		{
			return;
		}
	}

	botlib->BotLibStartFrame(sv.time);
	BotUpdateEntities();

	if (nextitems_time < sv.time)
	{
		botlib->ai.BotUpdateEntityItems();
		nextitems_time = sv.time + 0.3f;
	}

	BotCheckFill();

	// with developer set, where each bot is and how it does, every 5 s
	if (developer.value && (nextreport_time < sv.time))
	{
		nextreport_time = sv.time + 5;

		for (i = 0; i < MAX_SCOREBOARD; i++)
		{
			bs = &botstates[i];

			if (bs->inuse)
			{
				goalname[0] = 0;

				if (botlib->ai.BotGetTopGoal(bs->gs, &goal))
				{
					botlib->ai.BotGoalName(goal.number, goalname, sizeof(goalname));
				}

				Con_Printf("bot %s: at %.0f %.0f %.0f, area %d, health %.0f, armor %.0f, frags %.0f, items %x, ammo %.0f/%.0f/%.0f/%.0f, weapon %d, enemy %d, goal %s\n",
					bs->name, bs->ent->v.origin[0], bs->ent->v.origin[1], bs->ent->v.origin[2], bs->areanum,
					bs->ent->v.health, bs->ent->v.armorvalue, bs->ent->v.frags, (int)bs->ent->v.items,
					bs->ent->v.ammo_shells, bs->ent->v.ammo_nails, bs->ent->v.ammo_rockets, bs->ent->v.ammo_cells,
					bs->weaponnum, bs->enemy, goalname);
			}
		}
	}

	for (i = 0; i < MAX_SCOREBOARD; i++)
	{
		bs = &botstates[i];

		if (!bs->inuse || !bs->cl->active || !bs->cl->spawned)
		{
			continue;
		}

		// the game turned it, as it does a player it teleports or
		// respawns, whose view the server sets (svc_setangle)
		if (bs->ent->v.fixangle)
		{
			VectorCopy(bs->ent->v.angles, bs->viewangles);
			bs->viewangles[PITCH] = 0;
			VectorCopy(bs->viewangles, bs->ideal_viewangles);
			bs->ent->v.fixangle = 0;
		}

		bs->think_residual += host_frametime;

		if (bs->think_residual >= BOT_THINKTIME)
		{
			bs->think_residual = fmin(bs->think_residual - BOT_THINKTIME, BOT_THINKTIME);
			botlib->ea.EA_ResetInput(bs->client);
			BotDeathmatchAI(bs, BOT_THINKTIME);

			// it may have left
			if (!bs->inuse)
			{
				continue;
			}

			botlib->ea.EA_SelectWeapon(bs->client, bs->weaponnum);
		}

		BotChangeViewAngles(bs, host_frametime);
		botlib->ea.EA_GetInput(bs->client, BOT_THINKTIME, &bi);
		BotInputToCommand(bs, &bi);
		BotUseWeapon(bs, bi.weapon);
	}
}

/*
 * The server's hooks.
 */

// The bot library, set up the first time a deathmatch is played.
static void
BotSetup(void)
{
	botlib_import_t import;
	char value[32];

	memset(&import, 0, sizeof(import));
	import.Print = BotImport_Print;
	import.Trace = BotImport_Trace;
	import.EntityTrace = BotImport_EntityTrace;
	import.PointContents = BotImport_PointContents;
	import.inPVS = BotImport_inPVS;
	import.BSPEntityData = BotImport_BSPEntityData;
	import.BSPModelMinsMaxsOrigin = BotImport_BSPModelMinsMaxsOrigin;
	import.BotClientCommand = BotImport_BotClientCommand;
	import.GetMemory = BotImport_GetMemory;
	import.FreeMemory = BotImport_FreeMemory;
	import.AvailableMemory = BotImport_AvailableMemory;
	import.HunkAlloc = BotImport_HunkAlloc;
	import.FS_FOpenFile = BotImport_FS_FOpenFile;
	import.FS_Read = BotImport_FS_Read;
	import.FS_Write = BotImport_FS_Write;
	import.FS_FCloseFile = BotImport_FS_FCloseFile;
	import.FS_Seek = BotImport_FS_Seek;
	import.DebugLineCreate = BotImport_DebugLineCreate;
	import.DebugLineDelete = BotImport_DebugLineDelete;
	import.DebugLineShow = BotImport_DebugLineShow;
	import.DebugPolygonCreate = BotImport_DebugPolygonCreate;
	import.DebugPolygonDelete = BotImport_DebugPolygonDelete;
	botlib = bot_GetBotLibAPI(BOTLIB_API_VERSION, &import);

	if (!botlib)
	{
		return;
	}

	snprintf(value, sizeof(value), "%d", svs.maxclients);
	botlib->BotLibVarSet("maxclients", value);
	snprintf(value, sizeof(value), "%d", ENTITYNUM_NONE + 1);
	botlib->BotLibVarSet("maxentities", value);
	botlib->BotLibVarSet("nochat", "1");
	// what a deathmatch leaves out of a map (spawnflag 2048), as id's game
	// code does, which bots play only
	botlib->BotLibVarSet("deathmatch", "1");
	// Quake's movement (sv_user.c, sv_phys.c and id's game code), where it
	// is not Quake III's: friction, steps, running, swimming at 0.7 of it,
	// and falling, which hurts by 5 only past 650 a second
	botlib->BotLibVarSet("phys_friction", "4");
	botlib->BotLibVarSet("phys_waterfriction", "4");
	botlib->BotLibVarSet("phys_maxstep", "18");
	botlib->BotLibVarSet("phys_maxvelocity", "320");
	botlib->BotLibVarSet("phys_maxwalkvelocity", "320");
	botlib->BotLibVarSet("phys_maxswimvelocity", "224");
	botlib->BotLibVarSet("phys_swimaccelerate", "10");
	botlib->BotLibVarSet("phys_falldelta5", "42");
	botlib->BotLibVarSet("phys_falldelta10", "10000");
	// Quake's weapons by botlib's numbers for them, and no grapple
	snprintf(value, sizeof(value), "%d", WEAPONINDEX_ROCKET_LAUNCHER);
	botlib->BotLibVarSet("weapindex_rocketlauncher", value);
	botlib->BotLibVarSet("weapindex_bfg10k", "0");
	botlib->BotLibVarSet("weapindex_grapple", "0");

	if (botlib->BotLibSetup() != BLERR_NOERROR)
	{
		Con_Printf("The bot library did not set up: no bots\n");
		botlib->BotLibShutdown();
		botlib = NULL;
		return;
	}

	setuphunk = hunk;
	hunk = NULL;
	BotLoadInfos();
}

void
Bot_Init(void)
{
	Cvar_RegisterVariable(&bot_minplayers);
	Cvar_RegisterVariable(&bot_skill);
}

void
Bot_SpawnServer(void)
{
	char path[MAX_QPATH];
	ddef_t *global;
	byte *aas;
	int i, length;

	snprintf(mapname, sizeof(mapname), "%s", sv.name);
	global = ED_FindGlobal("intermission_running");
	intermission = global ? (float *)&pr_globals[global->ofs] : NULL;
	maphasroutes = mapready = false;
	nextitems_time = nextfill_time = nextreport_time = 0;

	if (deathmatch.value && !coop.value && !botlib)
	{
		BotSetup();
	}

	if (botlib && deathmatch.value && !coop.value)
	{
		snprintf(path, sizeof(path), "maps/%s.aas", mapname);
		aas = BotReadFile(path, &length);
		maphasroutes = aas != NULL;
		free(aas);

		if (!maphasroutes)
		{
			Con_Printf("%s has no routes for bots (%s)\n", mapname, path);
		}
	}

	// the bots playing go on on the new map, or leave a map they cannot play
	for (i = 0; i < MAX_SCOREBOARD; i++)
	{
		if (!botstates[i].inuse)
		{
			continue;
		}

		if (!maphasroutes)
		{
			BotDrop(i);
			continue;
		}

		botstates[i].ent = botstates[i].cl->edict;
		BotResetState(&botstates[i]);
		BotSpawn(botstates[i].cl);
	}
}

// addbot [name] [skill] and removebot [name or number], from the console
// or a player on the server.
void
Bot_Command_f(void)
{
	client_t *asker;
	char *name;
	int clientnum;

	asker = cmd_source == src_client ? host_client : NULL;

	if (!botlib || !deathmatch.value || coop.value)
	{
		BotReply(asker, "Bots play deathmatch only.\n");
		return;
	}

	if (!Q_strcasecmp(Cmd_Argv(0), "addbot"))
	{
		name = Cmd_Argc() > 1 ? Cmd_Argv(1) : "";
		BotAdd(strcmp(name, "-") ? name : "", BotSkill(Cmd_Argc() > 2 ? Cmd_Argv(2) : NULL), false, asker);
		return;
	}

	clientnum = Cmd_Argc() > 1 ? BotFindPlaying(Cmd_Argv(1)) : BotLastSeat();

	if (clientnum < 0)
	{
		BotReply(asker, Cmd_Argc() > 1 ? va("%s is not a bot.\n", Cmd_Argv(1)) : "No bot is playing.\n");
		return;
	}

	BotDrop(clientnum);
}
