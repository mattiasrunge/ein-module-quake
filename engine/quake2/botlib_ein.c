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
// botlib_ein.c -- what Quake III's bot library and its shared code take of
// Quake III's engine, for Quake's and Quake II's dedicated servers, which
// they are linked into with their names prefixed (each one's build.sh):
// its errors and messages, which go to the game through the library's own
// imports.
// Compiled with Quake III's headers, beside botlib.

#include "../ioq3/qcommon/q_shared.h"
#include "../ioq3/botlib/botlib.h"
#include "../ioq3/botlib/be_interface.h"

char *Cvar_VariableString(const char *var_name);
char *FS_BuildOSPath(const char *base, const char *game, const char *qpath);

void QDECL
Com_Error(int level, const char *error, ...)
{
	char text[1024];
	va_list ap;

	va_start(ap, error);
	Q_vsnprintf(text, sizeof(text), error, ap);
	va_end(ap);
	// the game's error, which does not come back
	botimport.Print(PRT_EXIT, "%s\n", text);
	abort();
}

void QDECL
Com_Printf(const char *msg, ...)
{
	char text[1024];
	va_list ap;

	va_start(ap, msg);
	Q_vsnprintf(text, sizeof(text), msg, ap);
	va_end(ap);
	botimport.Print(PRT_MESSAGE, "%s", text);
}

// For botlib's log (l_log.c), which it keeps only when debugging
// (bot_developer): no cvars, and the log where the server runs.
char *
Cvar_VariableString(const char *var_name)
{
	return "";
}

char *
FS_BuildOSPath(const char *base, const char *game, const char *qpath)
{
	return (char *)qpath;
}
