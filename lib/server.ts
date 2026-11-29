/**
 * The engine the quake-server service runs hosted games with (`GameServers`): each game is its
 * engine's dedicated server (`engine/server_ein.c`, `engine/quake2/server_ein.c`,
 * `engine/quake3/server_ein.c`), which the games module runs in a worker of its own
 * (`startWasmServer`), so a slow frame never holds up EiN, with the game's paks and files in its game
 * folder. A Quake or Quake II game has bots too, a deathmatch's or, Quake II's, a cooperative
 * game's: their files, and the maps' areas (`bspc.ts`), which they work out their routes over, the
 * hosted map's as it starts and those of the maps its levels' exits lead to as it runs.
 */
import type { Command } from '@ein/client';
import type { ServerInfo } from '@games/api';
import type { HostedGame, ServerEngine, ServerIo } from '@games/host';
import { startWasmServer } from '@games/wasm-server';
import type { EngineName } from './api.ts';
import { mapAreas, supplyAreas } from './bspc.ts';
import { gameFiles } from './catalog.ts';
import { gamedirOf, GAMES } from './games.ts';
import { openReader, packPak, PAK_HEADER_SIZE, pakDirectory, pakEntries, pakFiles, readWhole } from './paks.ts';
import { trimPk3 } from './pk3.ts';

/** Where the module is in EiN's tree: the servers' engines in `assets/`. */
const MODULE = '/usr/modules/quake';

/**
 * What each engine's dedicated server takes: its game folder for the game `info` hosts, its build in
 * `assets/`, the files it never reads (sounds, pictures, skins), which are left out of the paks and
 * the files it is given when it says, or for Quake 3 the only files it reads, its modes, and its
 * command line for a game.
 */
type ServerSpec = {
  folder(info: ServerInfo): string;
  build: string;
  unread?: RegExp;
  reads?: RegExp;
  /** Paks of the module's own the game is played with as well, by the name they load under and their path in EiN's tree. */
  extra?(info: ServerInfo): { name: string; path: string }[];
  /** Whether its bots play the game `info` hosts, on the maps' areas (`maps/<map>.aas`), made the first time each is played. */
  bots?(info: ServerInfo): boolean;
  /**
   * The folder its bots read their files and the map's areas from, apart from the game's, and the pak
   * of the bots' files the service unpacks there; without one, the areas are in the game's folder.
   */
  botsFolder?: { folder: string; pak: string };
  modes: string[];
  args(info: ServerInfo): string[];
};

/** Where Quake 3's server has its game's folder (`fs_basepath`), and its own files (`fs_homepath`). */
const QUAKE3_BASE = '/q3';
const QUAKE3_HOME = '/home';

/**
 * What a server is called in the games' own server lists, beside its map: the account that started
 * it, one word, which each engine's command line keeps whole (Quake's splits a word at a quote).
 */
const hostname = (info: ServerInfo): string => info.startedBy;

/**
 * What ends a match on every engine's server, as the cvars that set it: the frags a player reaches
 * (fraglimit) and the minutes played (timelimit), 0 for none. Quake's takes a cvar by its name alone.
 */
const limits = (info: ServerInfo, set: boolean): string[] =>
  ([['fraglimit', info.limits?.frags], ['timelimit', info.limits?.minutes]] as const)
    .flatMap(([cvar, value]) => value === undefined ? [] : set ? ['+set', cvar, String(value)] : [`+${cvar}`, String(value)]);

const SPECS: Record<EngineName, ServerSpec> = {
  quake2: {
    folder: () => '/baseq2',
    build: 'quake2-server',
    // Quake II's server reads its maps and its configuration; models, sounds and pictures it names only.
    unread: /\.(wav|pcx|wal|md2|sp2|cin|tga|jpg|png|ogg|mp3|dm2)$/,
    // The bots' files (engine/quake2/botfiles), which the bots are played with.
    extra: () => [{ name: 'ein-bots.pak', path: `${MODULE}/assets/quake2-bots.pak` }],
    bots: (info) => info.mode === 'deathmatch' || info.mode === 'coop',
    // The mode is the cvar that sets it: deathmatch or coop. The bots its host chose fill the
    // game up to as many (bot_minplayers) at their skill, 1 to 5 (bot_skill).
    modes: ['deathmatch', 'coop'],
    args: (info) => [
      'quake2',
      '+set',
      'dedicated',
      '1',
      '+set',
      'hostname',
      hostname(info),
      '+set',
      info.mode,
      '1',
      '+set',
      'maxclients',
      String(info.maxPlayers),
      ...(info.bots ? ['+set', 'bot_minplayers', String(info.bots.fill), '+set', 'bot_skill', info.bots.skill] : []),
      ...limits(info, true),
      '+map',
      info.map,
    ],
  },
  quake: {
    folder: () => '/id1',
    build: 'quake-server',
    // Quake's paks are given whole: one with fewer files than id's is a modified game, which the
    // shareware episode refuses to run. So are its bots' files and the map's areas, which the server
    // reads from /bots instead (engine/bots), the bots' pak unpacked there.
    bots: (info) => info.mode === 'deathmatch',
    botsFolder: { folder: '/bots', pak: `${MODULE}/assets/quake-bots.pak` },
    // -dedicated sets deathmatch when it has room for more than one; a cooperative game says otherwise.
    // The bots its host chose fill a deathmatch up to as many (bot_minplayers) at their skill, 1 to 5
    // (bot_skill).
    modes: ['deathmatch', 'coop'],
    args: (
      info,
    ) => [
      'quake',
      '-dedicated',
      String(info.maxPlayers),
      '+hostname',
      hostname(info),
      ...(info.mode === 'coop' ? ['+deathmatch', '0', '+coop', '1'] : []),
      ...(info.bots ? ['+bot_minplayers', String(info.bots.fill), '+bot_skill', info.bots.skill] : []),
      ...limits(info, false),
      '+map',
      info.map,
    ],
  },
  quake3: {
    folder: (info) => `${QUAKE3_BASE}/${gamedirOf(info.game, info.title)}`,
    build: 'quake3-server',
    // Quake 3's server reads its arenas and their bots' routes, its game code, its scripts and bots,
    // and its configuration; textures, models and sounds are the players'. Its pk3s are not its
    // players' then, so it asks for none of them (sv_pure 0) and each player plays with their own.
    reads: /^(maps\/[^/]+\.(bsp|aas)|vm\/qagame\.qvm|scripts\/.*|botfiles\/.*|[^/]+\.cfg)$/,
    // id's demo is played with ioquake3's own game code, whose name sorts after the demo's pk3, as
    // the players' pages play it (`ui/quake/quake3.ts`).
    extra: (info) => gamedirOf(info.game, info.title) === 'demoq3' ? [{ name: 'zz-ein-game.pk3', path: `${MODULE}/assets/quake3-game.pk3` }] : [],
    // Quake 3 has no cooperative game: a deathmatch is its free for all (g_gametype 0). The bots its
    // host chose fill the game up to as many (bot_minplayers) at their skill, 1 to 5 (g_spSkill), as
    // the game's own code does; its players add bots and remove them with the in-game menu too, which
    // sends `addbot` and `removebot` (`engine/quake3/bots.patch`).
    modes: ['deathmatch'],
    args: (info) => [
      'quake3',
      '+set',
      'dedicated',
      '1',
      '+set',
      'fs_basepath',
      QUAKE3_BASE,
      '+set',
      'fs_homepath',
      QUAKE3_HOME,
      '+set',
      'com_basegame',
      gamedirOf(info.game, info.title),
      '+set',
      'sv_pure',
      '0',
      '+set',
      'g_gametype',
      '0',
      '+set',
      'sv_maxclients',
      String(info.maxPlayers + quake3BotPlace(info)),
      '+set',
      'sv_privateClients',
      String(quake3BotPlace(info)),
      '+set',
      'sv_hostname',
      hostname(info),
      ...(info.bots ? ['+set', 'bot_minplayers', String(info.bots.fill), '+set', 'g_spSkill', info.bots.skill] : []),
      ...limits(info, true),
      '+map',
      info.map,
    ],
  },
};

/**
 * The places a Quake III game has past those it is for, which only bots take: Quake III's own code
 * keeps a place free for a person, filling a game up to one fewer than its places, so a game whose
 * host filled it up to as many as it is for has one more, a private place (sv_privateClients) whose
 * password nobody has.
 */
function quake3BotPlace(info: ServerInfo): number {
  return info.bots && info.bots.fill >= info.maxPlayers ? 1 : 0;
}

/** The engine that runs `cmd`'s hosted games, Quake's, Quake II's and Quake 3's, each a dedicated server in a worker of its own. */
export function serverEngine(cmd: Command): ServerEngine {
  return { start: (info, io) => start(cmd, info, io) };
}

/**
 * Start the game `info` asks for: its paks and files but those its server never reads, in its game
 * folder, on the server's build, and the map's areas for its bots, which are given those of the maps
 * the game goes on to as it runs.
 */
async function start(cmd: Command, info: ServerInfo, io: ServerIo): Promise<HostedGame> {
  const spec = SPECS[info.family as EngineName];
  if (!spec) throw new Error(`${info.title} is played by none of Quake's, Quake II's and Quake 3's engines`);
  if (!spec.modes.includes(info.mode)) throw new Error(`${info.title} is hosted in ${spec.modes.join(' or ')}, not ${info.mode}`);
  const { paks, files } = await gameData(cmd, info, spec);
  const bots = spec.bots?.(info) ?? false;
  const bsp = bots ? mapFile(paks, files, `maps/${info.map}.bsp`) : undefined;
  const folder = spec.folder(info);
  const placed = [...paks, ...files].map(({ name, data }) => ({ path: `${folder}/${name}`, data }));
  const areas = spec.botsFolder?.folder ?? folder;
  const aas = bsp && await mapAreas(cmd, info.game, info.map, bsp, io.log);
  if (aas) placed.push({ path: `${areas}/maps/${info.map}.aas`, data: aas });
  if (bots && spec.botsFolder) placed.push(...unpack(await readWhole(cmd, spec.botsFolder.pak), spec.botsFolder.folder));
  // The map it plays now, as it says.
  let playing = info.map;
  const game = await startWasmServer(cmd, {
    glue: `${MODULE}/assets/${spec.build}.js`,
    wasm: `${MODULE}/assets/${spec.build}.wasm`,
    args: spec.args(info),
    files: placed,
  }, {
    ...io,
    status: (map, players) => {
      if (map) playing = map;
      io.status(map, players);
    },
  });
  if (!bots) return game;
  let stopped = false;
  const maps = await gameMaps(cmd, info.game);
  void supplyAreas(cmd, {
    game: info.game,
    ...maps,
    playing: () => playing,
    give: (map, data) => game.write(`${areas}/maps/${map}.aas`, data),
    stopped: () => stopped,
    log: io.log,
  }).catch((error) => io.log(`${info.game}: the maps' areas stopped: ${error instanceof Error ? error.message : String(error)}`));
  return {
    ...game,
    stop: () => {
      stopped = true;
      game.stop();
    },
  };
}

/**
 * The maps of the game in the folder `game`, read from its paks and its folder when asked for, as
 * Quake's and Quake II's file systems find them: the last pak that has one, else the folder. The paks' bytes
 * the server was given are its own by then.
 */
async function gameMaps(cmd: Command, game: string): Promise<{ has(map: string): boolean; read(map: string): Promise<Uint8Array | undefined> }> {
  const folder = `${GAMES}/${game}`;
  const found = await gameFiles(cmd, folder);
  const where = new Map<string, () => Promise<Uint8Array>>();
  for (const pak of found.paks) {
    for (const [name, entry] of await pakFiles(cmd, `${folder}/${pak}`)) {
      const map = /^maps\/([^/]+)\.bsp$/.exec(name)?.[1];
      if (!map) continue;
      where.set(map, async () => {
        const reader = await openReader(cmd, `${folder}/${pak}`);
        try {
          return await reader.read(entry.at, entry.size);
        } finally {
          await reader.close();
        }
      });
    }
  }
  for (const name of found.files) {
    const map = /^maps\/([^/]+)\.bsp$/i.exec(name)?.[1]?.toLowerCase();
    if (map && !where.has(map)) where.set(map, () => readWhole(cmd, `${folder}/${name}`));
  }
  return { has: (map) => where.has(map), read: async (map) => await where.get(map)?.() };
}

/**
 * The files of the pak `pak`, each at its path in `folder`, each in bytes of its own: the server's
 * worker takes each file's bytes as its own.
 */
function unpack(pak: Uint8Array, folder: string): { path: string; data: Uint8Array }[] {
  const directory = pakDirectory(pak.subarray(0, PAK_HEADER_SIZE));
  if (!directory) throw new Error(`${folder}'s files are not a pak`);
  return [...pakEntries(pak.subarray(directory.offset, directory.offset + directory.length)).values()]
    .map((entry) => ({ path: `${folder}/${entry.name}`, data: pak.slice(entry.at, entry.at + entry.size) }));
}

/** Files by their names in a game folder, and their bytes. */
type Files = { name: string; data: Uint8Array }[];

/**
 * The file `name` as the server reads it: from the last pak that has it, as Quake's and Quake II's
 * file systems look in the paks before the folder, or from the folder.
 */
function mapFile(paks: Files, files: Files, name: string): Uint8Array | undefined {
  for (const pak of [...paks].reverse()) {
    const directory = pakDirectory(pak.data.subarray(0, PAK_HEADER_SIZE));
    const entry = directory && pakEntries(pak.data.subarray(directory.offset, directory.offset + directory.length)).get(name.toLowerCase());
    if (entry) return pak.data.subarray(entry.at, entry.at + entry.size);
  }
  return files.find((file) => file.name.toLowerCase() === name.toLowerCase())?.data;
}

/**
 * The paks of the game in the folder `game` under the names its server loads them by: Quake's and
 * Quake II's as `pak<N>.pak`, each without its files `spec.unread` matches (left out when none is
 * left), or whole without it;
 * Quake 3's pk3s under their own names, each with only the files `spec.reads` matches, and the
 * module's own `spec.extra` gives for the game. And the files beside them the server reads, by
 * their paths in the folder.
 */
async function gameData(cmd: Command, info: ServerInfo, { unread, reads, extra }: ServerSpec): Promise<{ paks: Files; files: Files }> {
  const folder = `${GAMES}/${info.game}`;
  const found = await gameFiles(cmd, folder);
  if (found.paks.length === 0) throw new Error(`${info.game} has no paks`);
  const skipped = (name: string) => reads ? !reads.test(name.toLowerCase()) : !!unread?.test(name.toLowerCase());
  const paks: Files = [];
  for (const pak of found.paks) {
    if (reads) {
      paks.push({ name: pak, data: await trimPk3(cmd, `${folder}/${pak}`, (name) => reads.test(name)) });
      continue;
    }
    if (!unread) {
      paks.push({ name: `pak${paks.length}.pak`, data: await readWhole(cmd, `${folder}/${pak}`) });
      continue;
    }
    const reader = await openReader(cmd, `${folder}/${pak}`);
    try {
      const directory = pakDirectory(await reader.read(0, PAK_HEADER_SIZE));
      if (!directory) throw new Error(`${pak} is not a pak`);
      const files = [];
      for (const entry of pakEntries(await reader.read(directory.offset, directory.length)).values()) {
        if (!unread.test(entry.name.toLowerCase())) files.push({ name: entry.name, data: await reader.read(entry.at, entry.size) });
      }
      // A pak with nothing the server reads is left out: an engine refuses one with no files.
      if (files.length > 0) paks.push({ name: `pak${paks.length}.pak`, data: packPak(files) });
    } finally {
      await reader.close();
    }
  }
  for (const pak of extra?.(info) ?? []) paks.push({ name: pak.name, data: await readWhole(cmd, pak.path) });
  const read = found.files.filter((name) => !skipped(name));
  const files = await Promise.all(read.map(async (name) => ({ name, data: await readWhole(cmd, `${folder}/${name}`) })));
  return { paks, files };
}
