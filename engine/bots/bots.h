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
// bots.h -- the bots of a hosted deathmatch, in Quake's dedicated server
// (EIN_BOTS, bots.patch): Quake III's bot library, botlib, playing Quake
// with id's game code as it is. A bot is a client with no connection,
// whose command the server makes each frame. These are what the server
// calls; the bots' own code is bot_main.c and bot_ai.c.

#ifndef EIN_BOTS_H
#define EIN_BOTS_H

// Host_Init: the cvars and commands.
void Bot_Init (void);
// SV_SpawnServer, its map spawned: the bots go on on it, in a deathmatch
// whose map has routes, and the routes load half a second in.
void Bot_SpawnServer (void);
// SV_RunClients, before the clients run: each bot thinks and says how it
// moves (its cmd, v_angle and buttons), which SV_ClientThink then moves.
void Bot_Frame (void);
// A person joins a game whose places are all taken: a bot gives its up.
void Bot_GiveSeat (void);
// SV_DropClient of a bot: it lets go of its state.
void Bot_Dropped (client_t *cl);
// addbot [name] [skill] and removebot [name], from the console or a player.
void Bot_Command_f (void);

#endif
