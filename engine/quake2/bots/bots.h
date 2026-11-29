/*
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
// bots.h -- the bots of a hosted game, in the dedicated server's
// game code (EIN_BOTS, bots.patch): Quake III's bot library, botlib,
// playing Quake II. These are what the game calls; the bots' own code is
// bot_main.c and bot_ai.c.

#ifndef EIN_BOTS_H
#define EIN_BOTS_H

// InitGame: the cvars and the bot library, in a deathmatch or a
// cooperative game.
void Bot_Init(void);
// ShutdownGame: the bot library's memory.
void Bot_Shutdown(void);
// SpawnEntities: a new map, whose routes the bots load when one is wanted.
void Bot_LoadMap(const char *mapname, const char *entities);
// G_RunFrame, before the entities run: each bot thinks and moves.
void Bot_RunFrame(void);
// A player's command, addbot or removebot: true when it was one.
qboolean Bot_ClientCommand(edict_t *ent, const char *cmd);
// The server console's sv addbot or sv removebot: true when it was one.
qboolean Bot_ServerCommand(const char *cmd);
// ClientDisconnect: a bot that left lets go of its state.
void Bot_Disconnected(edict_t *ent);
// Touch_Multi: true when `other` is a bot, which `trigger` leaves out
// because it would end the level (target_changelevel), which people do.
qboolean Bot_KeptOut(edict_t *trigger, edict_t *other);

#endif
