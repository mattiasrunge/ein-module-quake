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
// bot_main.c -- the bots' place in Quake II's game, after Quake III's
// ai_main.c and its server's sv_bot.c: the bot library set up for a
// deathmatch or a cooperative game, the map's routes loaded and worked out
// as it loads (from maps/<map>.aas, its areas, which may come a while after
// the map), bots seated as clients and taken out again (addbot, removebot,
// bot_minplayers), the world as botlib sees it each frame, and each bot's
// input turned into the command the game moves it by.

#include "bot_local.h"

botlib_export_t *botlib;
bot_state_t botstates[MAX_CLIENTS];

// How many play at least while too few people do: bots fill the game up to
// it, at bot_skill, and give their seats up as people join.
static cvar_t *bot_minplayers;
// The skill, 1 to 5, of the bots that fill the game up and of those a
// player adds without one.
static cvar_t *bot_skill;

// The bots there are, from botfiles/bots.txt.
typedef struct
{
	char name[32];
	char skin[MAX_QPATH];
	char charfile[MAX_QPATH];
} botinfo_t;
static botinfo_t botinfos[MAX_BOTNAMES];
static int numbotinfos;

// The map: its name and entities, whether it has routes, and whether they
// are ready, worked out and its items placed on them. A map's areas are
// made the first time it is played, so those of a map a level's exit leads
// to may come while it is played: until then the bots wait, and those
// playing leave when they have not come by routeswait_time.
static char mapname[MAX_QPATH];
static char *entitystring;
static qboolean maphasroutes;
static qboolean mapready;
static float nextitems_time, nextfill_time;
static float routeswait_time, nextroutes_time;
static qboolean routesfailed;

// How long the bots wait for a map's areas: as long as the service gives
// bspc for one.
#define ROUTES_WAIT 90

// The most steps working out a map's routes takes: a thousand and a few.
#define MAX_ROUTE_STEPS 5000

// The weapons by botlib's numbers (WEAPONINDEX_), by their names in the game.
static const char *weaponnames[] = {
	NULL, "Blaster", "Shotgun", "Super Shotgun", "Machinegun", "Chaingun",
	"Grenade Launcher", "Rocket Launcher", "HyperBlaster", "Railgun", "BFG10K"
};

// The items a bot carries, by their names in the game and the inventory
// botlib's weights read them in.
static const struct
{
	const char *name;
	int inventory;
} carried[] = {
	{"Power Screen", INVENTORY_POWERSCREEN}, {"Power Shield", INVENTORY_POWERSHIELD},
	{"Blaster", INVENTORY_BLASTER}, {"Shotgun", INVENTORY_SHOTGUN},
	{"Super Shotgun", INVENTORY_SUPERSHOTGUN}, {"Machinegun", INVENTORY_MACHINEGUN},
	{"Chaingun", INVENTORY_CHAINGUN}, {"Grenade Launcher", INVENTORY_GRENADELAUNCHER},
	{"Rocket Launcher", INVENTORY_ROCKETLAUNCHER}, {"HyperBlaster", INVENTORY_HYPERBLASTER},
	{"Railgun", INVENTORY_RAILGUN}, {"BFG10K", INVENTORY_BFG10K},
	{"Shells", INVENTORY_SHELLS}, {"Bullets", INVENTORY_BULLETS},
	{"Grenades", INVENTORY_GRENADES}, {"Cells", INVENTORY_CELLS},
	{"Rockets", INVENTORY_ROCKETS}, {"Slugs", INVENTORY_SLUGS}
};
static int carriedindex[sizeof(carried) / sizeof(carried[0])];

// The number botlib knows an item on the map by (items.c), by its class.
static const struct
{
	const char *classname;
	int number;
} itemnumbers[] = {
	{"item_armor_body", MODELINDEX_ARMORBODY}, {"item_armor_combat", MODELINDEX_ARMORCOMBAT},
	{"item_armor_jacket", MODELINDEX_ARMORJACKET}, {"item_armor_shard", MODELINDEX_ARMORSHARD},
	{"item_power_screen", MODELINDEX_POWERSCREEN}, {"item_power_shield", MODELINDEX_POWERSHIELD},
	{"weapon_shotgun", MODELINDEX_SHOTGUN}, {"weapon_supershotgun", MODELINDEX_SUPERSHOTGUN},
	{"weapon_machinegun", MODELINDEX_MACHINEGUN}, {"weapon_chaingun", MODELINDEX_CHAINGUN},
	{"weapon_grenadelauncher", MODELINDEX_GRENADELAUNCHER}, {"weapon_rocketlauncher", MODELINDEX_ROCKETLAUNCHER},
	{"weapon_hyperblaster", MODELINDEX_HYPERBLASTER}, {"weapon_railgun", MODELINDEX_RAILGUN},
	{"weapon_bfg", MODELINDEX_BFG10K},
	{"ammo_shells", MODELINDEX_SHELLS}, {"ammo_bullets", MODELINDEX_BULLETS},
	{"ammo_grenades", MODELINDEX_GRENADES}, {"ammo_cells", MODELINDEX_CELLS},
	{"ammo_rockets", MODELINDEX_ROCKETS}, {"ammo_slugs", MODELINDEX_SLUGS},
	{"item_health_small", MODELINDEX_STIMPACK}, {"item_health", MODELINDEX_HEALTH},
	{"item_health_large", MODELINDEX_HEALTHLARGE}, {"item_health_mega", MODELINDEX_HEALTHMEGA},
	{"item_adrenaline", MODELINDEX_ADRENALINE}, {"item_ancient_head", MODELINDEX_ANCIENTHEAD},
	{"item_quad", MODELINDEX_QUAD}, {"item_invulnerability", MODELINDEX_INVULNERABILITY},
	{"item_silencer", MODELINDEX_SILENCER}, {"item_breather", MODELINDEX_REBREATHER},
	{"item_enviro", MODELINDEX_ENVIRONMENTSUIT}, {"item_bandolier", MODELINDEX_BANDOLIER},
	{"item_pack", MODELINDEX_AMMOPACK}
};

/*
 * The bot library's view of the game (botlib_import_t): traces and
 * contents, the map's entities and brush models, memory, and the files it
 * reads, which come whole from the game's.
 */

// botlib's masks and contents are Quake III's, which for these are Quake
// II's bit for bit; Quake II's windows are solid to the bots as to players.
#define BOT_CONTENTS (CONTENTS_SOLID | CONTENTS_LAVA | CONTENTS_SLIME | CONTENTS_WATER | CONTENTS_MIST | \
		CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP | CONTENTS_MONSTER | CONTENTS_DEADMONSTER)

static int
BotGameMask(int mask)
{
	return (mask & BOT_CONTENTS) | ((mask & CONTENTS_SOLID) ? CONTENTS_WINDOW : 0);
}

static int
BotLibContents(int contents)
{
	return (contents & BOT_CONTENTS) | ((contents & CONTENTS_WINDOW) ? CONTENTS_SOLID : 0);
}

static edict_t *
BotEdict(int entnum)
{
	return (entnum > 0 && entnum < globals.num_edicts) ? &g_edicts[entnum] : NULL;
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
			gi.dprintf("Warning: %s", text);
			break;
		case PRT_ERROR:
			gi.dprintf("Error: %s", text);
			break;
		case PRT_FATAL:
			gi.dprintf("Fatal: %s", text);
			break;
		case PRT_EXIT:
			gi.error("%s", text);
			break;
		default:
			gi.dprintf("%s", text);
			break;
	}
}

static void
BotImport_Trace(bsp_trace_t *out, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int passent, int contentmask)
{
	trace_t tr;

	tr = gi.trace(start, mins, maxs, end, BotEdict(passent), BotGameMask(contentmask));
	memset(out, 0, sizeof(*out));
	out->allsolid = tr.allsolid;
	out->startsolid = tr.startsolid;
	out->fraction = tr.fraction;
	VectorCopy(tr.endpos, out->endpos);
	out->plane = tr.plane;

	if (tr.surface)
	{
		Q_strlcpy(out->surface.name, tr.surface->name, sizeof(out->surface.name));
		out->surface.flags = tr.surface->flags;
		out->surface.value = tr.surface->value;
	}

	out->contents = BotLibContents(tr.contents);

	if (tr.fraction >= 1)
	{
		out->ent = ENTITYNUM_NONE;
	}
	else if (!tr.ent || (tr.ent == g_edicts))
	{
		out->ent = ENTITYNUM_WORLD;
	}
	else
	{
		out->ent = tr.ent - g_edicts;
	}
}

// A trace against `entnum` alone: Quake II's game traces against all, so
// what else is hit first counts as nothing hit.
static void
BotImport_EntityTrace(bsp_trace_t *out, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int entnum, int contentmask)
{
	BotImport_Trace(out, start, mins, maxs, end, -1, contentmask);

	if (out->ent != entnum)
	{
		out->allsolid = out->startsolid = false;
		out->fraction = 1;
		VectorCopy(end, out->endpos);
		out->ent = ENTITYNUM_NONE;
	}
}

static int
BotImport_PointContents(vec3_t point)
{
	return BotLibContents(gi.pointcontents(point));
}

static int
BotImport_inPVS(vec3_t p1, vec3_t p2)
{
	return gi.inPVS(p1, p2);
}

static char *
BotImport_BSPEntityData(void)
{
	return entitystring ? entitystring : "";
}

// The edict of the brush model `*modelnum`, whose bounds are the model's own.
edict_t *
BotModelEdict(int modelnum)
{
	int i;
	edict_t *e;

	for (i = 1, e = g_edicts + 1; i < globals.num_edicts; i++, e++)
	{
		if (e->inuse && e->model && (e->model[0] == '*') && (atoi(e->model + 1) == modelnum))
		{
			return e;
		}
	}

	return NULL;
}

static void
BotImport_BSPModelMinsMaxsOrigin(int modelnum, vec3_t angles, vec3_t outmins, vec3_t outmaxs, vec3_t origin)
{
	vec3_t mins = {0, 0, 0}, maxs = {0, 0, 0};
	edict_t *e;
	float max;
	int i;

	e = BotModelEdict(modelnum);

	if (e)
	{
		VectorCopy(e->mins, mins);
		VectorCopy(e->maxs, maxs);
	}

	// a rotated model is the sphere around it
	if (angles && (angles[0] || angles[1] || angles[2]))
	{
		max = 0;

		for (i = 0; i < 3; i++)
		{
			max = fmax(max, fmax(fabs(mins[i]), fabs(maxs[i])));
		}

		max *= 1.7321f;
		VectorSet(mins, -max, -max, -max);
		VectorSet(maxs, max, max, max);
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
// items and weapons), kept until it shuts down, and then each map's routes,
// freed once the next map's are loaded in their place. The blocks are kept
// the latest first.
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

// The files botlib reads, each read whole from the game's when opened; a
// handle is its place here, from 1.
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
	void *data;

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

	length = gi.LoadFile(qpath, &data);

	if ((length <= 0) || !data)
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

	gi.FreeFile(botfiles[f - 1].data);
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
	return level.time;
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
	return !e || !e->inuse || (e->health <= 0) || e->deadflag;
}

void
BotTrace(trace_t *tr, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int passent, int mask)
{
	*tr = gi.trace(start, mins, maxs, end, BotEdict(passent), mask);
}

qboolean
BotIsBot(edict_t *ent)
{
	int clientnum;

	clientnum = ent ? ent - g_edicts - 1 : -1;
	return ent && ent->client && (clientnum >= 0) && (clientnum < MAX_CLIENTS) && botstates[clientnum].inuse;
}

qboolean
Bot_KeptOut(edict_t *trigger, edict_t *other)
{
	edict_t *target;

	if (!BotIsBot(other) || !trigger->target)
	{
		return false;
	}

	for (target = G_Find(NULL, FOFS(targetname), trigger->target); target;
		target = G_Find(target, FOFS(targetname), trigger->target))
	{
		if (target->classname && !strcmp(target->classname, "target_changelevel"))
		{
			return true;
		}
	}

	return false;
}

/*
 * The bots one can add.
 */

static void
BotLoadInfos(void)
{
	char *file, *data, *text;
	const char *token;
	botinfo_t *info;
	int length;

	numbotinfos = 0;
	length = gi.LoadFile("botfiles/bots.txt", (void **)&file);

	if (length <= 0)
	{
		gi.dprintf("Warning: no botfiles/bots.txt, so no bots\n");
		return;
	}

	// the file as text, which it is not as the game reads it
	data = malloc(length + 1);
	memcpy(data, file, length);
	data[length] = 0;
	gi.FreeFile(file);

	for (text = data; numbotinfos < MAX_BOTNAMES;)
	{
		token = COM_Parse(&text);

		if (!text || !token[0])
		{
			break;
		}

		info = &botinfos[numbotinfos];
		Q_strlcpy(info->name, token, sizeof(info->name));
		Q_strlcpy(info->skin, COM_Parse(&text), sizeof(info->skin));
		Q_strlcpy(info->charfile, COM_Parse(&text), sizeof(info->charfile));

		if (info->skin[0] && info->charfile[0])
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
			if (!Q_stricmp(botinfos[i].name, name))
			{
				return &botinfos[i];
			}

			continue;
		}

		for (j = 0; j < MAX_CLIENTS; j++)
		{
			if (botstates[j].inuse && !strcmp(botstates[j].name, botinfos[i].name))
			{
				break;
			}
		}

		if (j == MAX_CLIENTS)
		{
			return &botinfos[i];
		}
	}

	return (name && name[0]) || !numbotinfos ? NULL : &botinfos[randk() % numbotinfos];
}

/*
 * Bots seated and taken out.
 */

static float
BotSkill(const char *text)
{
	float skill;

	skill = (text && text[0]) ? atof(text) : bot_skill->value;
	return skill < 1 ? 1 : skill > 5 ? 5 : skill;
}

static int
BotCount(qboolean fillonly)
{
	int i, count;

	for (i = count = 0; i < MAX_CLIENTS; i++)
	{
		if (botstates[i].inuse && (!fillonly || botstates[i].fill))
		{
			count++;
		}
	}

	return count;
}

// Seats the bot `info` at `skill`; false, said to `asker`, when it could
// not be. One that fills the game up says nothing: it tries again.
static qboolean
BotConnect(botinfo_t *info, float skill, qboolean fill, edict_t *asker)
{
	char userinfo[MAX_INFO_STRING], filename[MAX_QPATH];
	int clientnum;
	bot_state_t *bs;

	Com_sprintf(userinfo, sizeof(userinfo), "\\name\\%s\\skin\\%s\\hand\\2\\fov\\90\\rate\\25000\\msg\\1",
			info->name, info->skin);
	clientnum = gi.BotConnect(userinfo);

	if (clientnum < 0)
	{
		if (!fill)
		{
			gi.cprintf(asker, PRINT_HIGH, "No place is free for another bot.\n");
		}

		return false;
	}

	bs = &botstates[clientnum];
	memset(bs, 0, sizeof(*bs));
	bs->client = clientnum;
	bs->entitynum = clientnum + 1;
	bs->ent = &g_edicts[bs->entitynum];
	bs->skill = skill;
	bs->fill = fill;
	Q_strlcpy(bs->name, info->name, sizeof(bs->name));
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
				bs->walker = botlib->ai.Characteristic_BFloat(bs->character, CHARACTERISTIC_WALKER, 0, 1);
				bs->inuse = true;
				BotResetState(bs);
				gi.configstring(CS_BOTSEATS + clientnum, bs->name);
				return true;
			}
		}
	}

	gi.cprintf(asker, PRINT_HIGH, "%s's files could not be read.\n", info->name);
	bs->inuse = true;
	gi.BotDisconnect(clientnum);
	return false;
}

// Adds the bot `name` (any when empty) at `skill`; false, said to `asker`,
// when it is not added.
static qboolean
BotAdd(const char *name, float skill, qboolean fill, edict_t *asker)
{
	botinfo_t *info;

	if (!mapready)
	{
		gi.cprintf(asker, PRINT_HIGH, "%s has no routes for bots.\n", mapname);
		return false;
	}

	info = BotFindInfo(name);

	if (!info)
	{
		gi.cprintf(asker, PRINT_HIGH, "There is no bot called %s.\n", name);
		return false;
	}

	return BotConnect(info, skill, fill, asker);
}

void
Bot_Disconnected(edict_t *ent)
{
	bot_state_t *bs;
	int clientnum;

	clientnum = ent - g_edicts - 1;

	if ((clientnum < 0) || (clientnum >= MAX_CLIENTS) || !botstates[clientnum].inuse)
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
	gi.configstring(CS_BOTSEATS + clientnum, "");
}

// The bot by name, without regard to case, or by its seat's number, or -1.
static int
BotFindPlaying(const char *name)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (botstates[i].inuse && !Q_stricmp(botstates[i].name, name))
		{
			return i;
		}
	}

	if (Q_strisnum(name))
	{
		i = atoi(name);

		if ((i >= 0) && (i < MAX_CLIENTS) && botstates[i].inuse)
		{
			return i;
		}
	}

	return -1;
}

// Keeps as many playing as bot_minplayers says while people are fewer:
// a bot is added when too few play, and the last added so leaves when
// too many do.
static void
BotCheckFill(void)
{
	int i, people, fill;

	if (nextfill_time > level.time)
	{
		return;
	}

	nextfill_time = level.time + 1;
	fill = bot_minplayers->value < game.maxclients ? (int)bot_minplayers->value : game.maxclients;

	// a level come back to has its players' bodies, but says none is
	// connected until they are again
	for (i = people = 0; i < game.maxclients; i++)
	{
		if ((game.clients[i].pers.connected || g_edicts[i + 1].inuse) && !botstates[i].inuse)
		{
			people++;
		}
	}

	if (people + BotCount(false) < fill)
	{
		BotAdd(NULL, bot_skill->value, true, NULL);
	}
	else if ((people + BotCount(false) > fill) && BotCount(true))
	{
		for (i = MAX_CLIENTS - 1; i >= 0 && !(botstates[i].inuse && botstates[i].fill); i--)
		{
		}

		gi.BotDisconnect(i);
	}
}

/*
 * Each frame.
 */

// What botlib sees of each entity: players, items by botlib's numbers for
// them, and brush models by their model's number, as Quake III's game says
// them (BotAIStartFrame); projectiles and what nobody sees are left out.
static void
BotUpdateEntities(void)
{
	static int numupdated;
	bot_entitystate_t state;
	edict_t *ent;
	int i, j;

	for (i = 1; i < globals.num_edicts; i++)
	{
		ent = &g_edicts[i];

		if (!ent->inuse || (ent->svflags & SVF_NOCLIENT) || !ent->area.prev ||
			(ent->movetype == MOVETYPE_FLYMISSILE) || (ent->clipmask == MASK_SHOT) ||
			((ent->solid == SOLID_NOT) && !ent->item))
		{
			botlib->BotLibUpdateEntity(i, NULL);
			continue;
		}

		memset(&state, 0, sizeof(state));
		VectorCopy(ent->s.origin, state.origin);
		VectorCopy(ent->s.angles, state.angles);
		VectorCopy(ent->s.old_origin, state.old_origin);
		VectorCopy(ent->mins, state.mins);
		VectorCopy(ent->maxs, state.maxs);
		state.solid = ent->solid;
		state.groundent = ent->groundentity ? ent->groundentity - g_edicts : ENTITYNUM_NONE;
		state.modelindex = ent->s.modelindex;
		state.frame = ent->s.frame;
		state.flags = ent->s.effects;
		state.type = ET_GENERAL;

		if (ent->client)
		{
			state.type = ET_PLAYER;
		}
		else if (ent->item)
		{
			state.type = ET_ITEM;
			state.modelindex = 0;

			for (j = 0; j < sizeof(itemnumbers) / sizeof(itemnumbers[0]); j++)
			{
				if (ent->classname && !strcmp(ent->classname, itemnumbers[j].classname))
				{
					state.modelindex = itemnumbers[j].number;
					break;
				}
			}
		}
		else if (ent->model && (ent->model[0] == '*'))
		{
			state.type = ET_MOVER;
			state.solid = SOLID_BSP;
			state.modelindex = atoi(ent->model + 1);
		}

		botlib->BotLibUpdateEntity(i, &state);
	}

	for (; i < numupdated; i++)
	{
		botlib->BotLibUpdateEntity(i, NULL);
	}

	numupdated = globals.num_edicts;
}

void
BotUpdateInventory(bot_state_t *bs)
{
	gclient_t *client;
	int i, armor;

	client = bs->ent->client;

	for (i = 0; i < ENEMY_HORIZONTAL_DIST; i++)
	{
		bs->inventory[i] = 0;
	}

	armor = ArmorIndex(bs->ent);
	bs->inventory[INVENTORY_ARMOR] = armor ? client->pers.inventory[armor] : 0;

	for (i = 0; i < sizeof(carried) / sizeof(carried[0]); i++)
	{
		if (carriedindex[i])
		{
			bs->inventory[carried[i].inventory] = client->pers.inventory[carriedindex[i]];
		}
	}

	bs->inventory[INVENTORY_HEALTH] = bs->ent->health;
	bs->inventory[INVENTORY_QUAD] = client->quad_framenum > level.framenum;
	bs->inventory[INVENTORY_INVULNERABILITY] = client->invincible_framenum > level.framenum;
	bs->inventory[INVENTORY_SILENCER] = client->silencer_shots > 0;
	bs->inventory[INVENTORY_REBREATHER] = client->breather_framenum > level.framenum;
	bs->inventory[INVENTORY_ENVIRONMENTSUIT] = client->enviro_framenum > level.framenum;
	bs->inventory[INVENTORY_BANDOLIER] = client->pers.max_bullets > 200;
	bs->inventory[INVENTORY_AMMOPACK] = client->pers.max_rockets > 50;
}

// Turns the bot's input into the command it moves by, as Quake III's
// BotInputToUserCommand: its view, without the angles the game adds to
// every command (delta_angles), its buttons, and its movement relative to
// its view, at up to 400 a frame, which the game takes as running.
static void
BotInputToCommand(bot_state_t *bs, bot_input_t *bi, usercmd_t *cmd)
{
	vec3_t angles, forward, right;
	float f, r, u, m;
	int i;

	memset(cmd, 0, sizeof(*cmd));
	cmd->msec = FRAMETIME * 1000;

	if (bi->actionflags & ACTION_DELAYEDJUMP)
	{
		bi->actionflags |= ACTION_JUMP;
		bi->actionflags &= ~ACTION_DELAYEDJUMP;
	}

	if (bi->actionflags & (ACTION_ATTACK | ACTION_RESPAWN))
	{
		cmd->buttons |= BUTTON_ATTACK;
	}

	if (bi->actionflags & ACTION_USE)
	{
		cmd->buttons |= BUTTON_USE;
	}

	// a dead bot respawns as attack goes down, so it lets go in between
	if (bs->ent->deadflag && (bs->lastbuttons & BUTTON_ATTACK))
	{
		cmd->buttons &= ~BUTTON_ATTACK;
	}

	// any button ends the intermission, which a bot leaves to the people
	if (level.intermissiontime)
	{
		cmd->buttons = 0;
	}

	bs->lastbuttons = cmd->buttons;

	for (i = 0; i < 3; i++)
	{
		cmd->angles[i] = ANGLE2SHORT(bi->viewangles[i]) - bs->ent->client->ps.pmove.delta_angles[i];
	}

	angles[PITCH] = bi->dir[2] ? bi->viewangles[PITCH] : 0;
	angles[YAW] = bi->viewangles[YAW];
	angles[ROLL] = 0;
	AngleVectors(angles, forward, right, NULL);
	f = DotProduct(forward, bi->dir);
	r = DotProduct(right, bi->dir);
	u = fabs(forward[2]) * bi->dir[2];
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

// Takes the weapon botlib chose, as the player's use command would.
static void
BotUseWeapon(bot_state_t *bs, int weapon)
{
	gitem_t *item;
	gclient_t *client;

	if ((weapon < 1) || (weapon >= sizeof(weaponnames) / sizeof(weaponnames[0])))
	{
		return;
	}

	client = bs->ent->client;
	item = FindItem(weaponnames[weapon]);

	if (!item || (item == client->pers.weapon) || (item == client->newweapon) ||
		!client->pers.inventory[ITEM_INDEX(item)])
	{
		return;
	}

	item->use(bs->ent, item);
}

// The bots the in-game menu adds, on a map they can play.
static void
BotSayNames(void)
{
	int i;

	for (i = 0; i < MAX_BOTNAMES; i++)
	{
		gi.configstring(CS_BOTNAMES + i, maphasroutes && i < numbotinfos ? botinfos[i].name : "");
	}
}

// Whether the map's areas, waited for, have come: the bots playing leave
// when they have not come in time.
static qboolean
BotRoutesCame(void)
{
	char path[MAX_QPATH];
	int i;

	if (routesfailed || (nextroutes_time > level.time))
	{
		return false;
	}

	nextroutes_time = level.time + 1;
	Com_sprintf(path, sizeof(path), "maps/%s.aas", mapname);

	if (gi.LoadFile(path, NULL) > 0)
	{
		routeswait_time = 0;
		maphasroutes = true;
		BotSayNames();
		return true;
	}

	if (routeswait_time && (routeswait_time < level.time))
	{
		routeswait_time = 0;
		gi.dprintf("%s's routes did not come: its bots leave\n", mapname);

		for (i = 0; i < MAX_CLIENTS; i++)
		{
			if (botstates[i].inuse)
			{
				gi.BotDisconnect(i);
			}
		}
	}

	return false;
}

// The routes of the map: its areas loaded, the routes between them worked
// out, all at once, and its items placed on them. The last map's are let go
// once the new ones are in their place.
static void
BotLoadRoutes(void)
{
	hunkblock_t *old;
	char value[16];
	int steps, i;

	// the entities of the map a game at this skill has
	Com_sprintf(value, sizeof(value), "%d", (int)skill->value);
	botlib->BotLibVarSet("skill", value);
	old = hunk;
	hunk = NULL;
	mapready = botlib->BotLibLoadMap(mapname) == BLERR_NOERROR;
	BotFreeHunk(old);

	for (steps = 0; mapready && !botlib->aas.AAS_Initialized() && steps < MAX_ROUTE_STEPS; steps++)
	{
		botlib->BotLibStartFrame(level.time);
	}

	if (!mapready || !botlib->aas.AAS_Initialized())
	{
		maphasroutes = mapready = false;
		routesfailed = true;
		gi.dprintf("%s's routes could not be worked out: no bots\n", mapname);
		BotSayNames();

		for (i = 0; i < MAX_CLIENTS; i++)
		{
			if (botstates[i].inuse)
			{
				gi.BotDisconnect(i);
			}
		}

		return;
	}

	botlib->ai.BotInitLevelItems();
}

void
Bot_RunFrame(void)
{
	bot_input_t bi;
	usercmd_t cmd;
	bot_state_t *bs;
	int i;

	if (!botlib)
	{
		return;
	}

	if (!maphasroutes && !BotRoutesCame())
	{
		return;
	}

	// the first frame of a map, as it loads
	if (!mapready)
	{
		BotLoadRoutes();

		if (!mapready)
		{
			return;
		}
	}

	botlib->BotLibStartFrame(level.time);
	BotUpdateEntities();

	if (nextitems_time < level.time)
	{
		botlib->ai.BotUpdateEntityItems();
		nextitems_time = level.time + 0.3f;
	}

	BotCheckFill();

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		bs = &botstates[i];

		if (!bs->inuse || !bs->ent->inuse || !bs->ent->client)
		{
			continue;
		}

		botlib->ea.EA_ResetInput(bs->client);
		VectorCopy(bs->ent->client->v_angle, bs->viewangles);
		BotAI(bs, FRAMETIME);

		// it may have left
		if (!bs->inuse)
		{
			continue;
		}

		botlib->ea.EA_SelectWeapon(bs->client, bs->weaponnum);
		BotChangeViewAngles(bs, FRAMETIME);
		botlib->ea.EA_GetInput(bs->client, FRAMETIME, &bi);
		BotInputToCommand(bs, &bi, &cmd);
		BotUseWeapon(bs, bi.weapon);
		ClientThink(bs->ent, &cmd);
	}
}

/*
 * The game's hooks.
 */

void
Bot_Init(void)
{
	botlib_import_t import;
	char value[32];
	int i;

	bot_minplayers = gi.cvar("bot_minplayers", "0", 0);
	bot_skill = gi.cvar("bot_skill", "2", 0);

	if (!(deathmatch->value || coop->value) || botlib)
	{
		return;
	}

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

	Com_sprintf(value, sizeof(value), "%d", game.maxclients);
	botlib->BotLibVarSet("maxclients", value);
	Com_sprintf(value, sizeof(value), "%d", game.maxentities);
	botlib->BotLibVarSet("maxentities", value);
	botlib->BotLibVarSet("nochat", "1");
	// what the map has, which a deathmatch leaves out of some of it
	botlib->BotLibVarSet("deathmatch", deathmatch->value ? "1" : "0");
	// Quake II's movement (pmove.c), where it is not Quake III's
	botlib->BotLibVarSet("phys_maxvelocity", "300");
	botlib->BotLibVarSet("phys_maxwalkvelocity", "300");
	botlib->BotLibVarSet("phys_maxswimvelocity", "150");
	botlib->BotLibVarSet("phys_swimaccelerate", "10");
	botlib->BotLibVarSet("phys_maxstep", "18");
	botlib->BotLibVarSet("phys_falldelta10", "50");
	// Quake II's weapons by botlib's numbers for them, and no grapple
	Com_sprintf(value, sizeof(value), "%d", WEAPONINDEX_ROCKET_LAUNCHER);
	botlib->BotLibVarSet("weapindex_rocketlauncher", value);
	Com_sprintf(value, sizeof(value), "%d", WEAPONINDEX_BFG);
	botlib->BotLibVarSet("weapindex_bfg10k", value);
	botlib->BotLibVarSet("weapindex_grapple", "0");

	if (botlib->BotLibSetup() != BLERR_NOERROR)
	{
		gi.dprintf("The bot library did not set up: no bots\n");
		botlib->BotLibShutdown();
		botlib = NULL;
		return;
	}

	setuphunk = hunk;
	hunk = NULL;

	for (i = 0; i < sizeof(carried) / sizeof(carried[0]); i++)
	{
		carriedindex[i] = FindItem(carried[i].name) ? ITEM_INDEX(FindItem(carried[i].name)) : 0;
	}

	BotLoadInfos();
}

void
Bot_Shutdown(void)
{
	if (!botlib)
	{
		return;
	}

	botlib->BotLibShutdown();
	botlib = NULL;
	BotFreeHunk(hunk);
	BotFreeHunk(setuphunk);
	hunk = setuphunk = NULL;
	memset(botstates, 0, sizeof(botstates));
	free(entitystring);
	entitystring = NULL;
}

void
Bot_LoadMap(const char *name, const char *entities)
{
	char path[MAX_QPATH];
	int i;

	if (!botlib)
	{
		return;
	}

	Q_strlcpy(mapname, name, sizeof(mapname));
	free(entitystring);
	entitystring = strdup(entities ? entities : "");
	Com_sprintf(path, sizeof(path), "maps/%s.aas", mapname);
	maphasroutes = gi.LoadFile(path, NULL) > 0;
	mapready = false;
	nextitems_time = nextfill_time = nextroutes_time = 0;
	routeswait_time = maphasroutes ? 0 : level.time + ROUTES_WAIT;
	routesfailed = false;
	BotSayNames();

	// the bots playing go on on the new map, waiting for its routes when
	// they are still being made
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (!botstates[i].inuse)
		{
			continue;
		}

		botstates[i].ent = &g_edicts[botstates[i].entitynum];
		BotResetState(&botstates[i]);
		gi.configstring(CS_BOTSEATS + i, botstates[i].name);
	}

	if (!maphasroutes)
	{
		gi.dprintf("%s has no routes for bots yet (%s)\n", mapname, path);
	}
}

// addbot [name] [skill] and removebot <name or number>, the words from
// `first` on: false when it is neither.
static qboolean
BotCommand(edict_t *asker, const char *cmd, int first)
{
	const char *name;
	int clientnum;

	if (Q_stricmp(cmd, "addbot") && Q_stricmp(cmd, "removebot"))
	{
		return false;
	}

	if (!botlib)
	{
		gi.cprintf(asker, PRINT_HIGH, "Bots play a deathmatch or a cooperative game only.\n");
		return true;
	}

	if (!Q_stricmp(cmd, "addbot"))
	{
		name = gi.argc() > first ? gi.argv(first) : "";
		BotAdd(strcmp(name, "-") ? name : "", BotSkill(gi.argc() > first + 1 ? gi.argv(first + 1) : NULL), false, asker);
		return true;
	}

	if (gi.argc() <= first)
	{
		gi.cprintf(asker, PRINT_HIGH, "removebot <name or number>\n");
		return true;
	}

	clientnum = BotFindPlaying(gi.argv(first));

	if (clientnum < 0)
	{
		gi.cprintf(asker, PRINT_HIGH, "%s is not a bot.\n", gi.argv(first));
		return true;
	}

	gi.BotDisconnect(clientnum);
	return true;
}

qboolean
Bot_ClientCommand(edict_t *ent, const char *cmd)
{
	return BotCommand(ent, cmd, 1);
}

qboolean
Bot_ServerCommand(const char *cmd)
{
	return BotCommand(NULL, cmd, 2);
}
