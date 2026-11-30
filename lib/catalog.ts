import type { Command, NodeAttrs } from '@ein/client';
import { coverPathOf, keepCover } from '@games/cover';
import { gameNodes } from '@games/nodes';
import { offeredGames } from '@games/offers';
import type { EngineName, Game, InstalledGame, OfferedGame } from './api.ts';
import { coverOf, quake3CoverOf } from './cover.ts';
import { aboutOf, byRank, DATA_FOLDERS, ENGINE_TITLES, engineOf, gamedirOf, mapsOf, PAK_FILE, PK3_FILE, QUAKE3_FOLDERS, titleOf, tracksOf } from './games.ts';
import { arenaTitles, bspTitles } from './maps.ts';
import { type PakEntry, pakFiles } from './paks.ts';
import type { Pk3Entry } from './pk3-entries.ts';
import { pk3Files } from './pk3.ts';

/** The files in the folder `path` and in its folders, by their paths in it. */
async function filesUnder(cmd: Command, path: string, prefix = ''): Promise<string[]> {
  const found: string[] = [];
  for (const child of await cmd.sys.vfs.children(cmd.access, path).catch(() => [])) {
    const name = `${prefix}${child.name}`;
    if (child.node.type === 'directory') found.push(...await filesUnder(cmd, `${path}/${child.name}`, `${name}/`));
    else found.push(name);
  }
  return found;
}

/**
 * What the engine reads of the game in the folder `folder`: its paks, in the order the engine loads
 * them, and the files beside them in the folders it reads as it reads a pak's (`DATA_FOLDERS`, and
 * Quake 3's `QUAKE3_FOLDERS`), by their paths in it; whether it is a Quake 3 game, one with pk3s
 * and no `pak0.pak`. No paks is no game.
 */
export async function gameFiles(cmd: Command, folder: string): Promise<{ paks: string[]; files: string[]; quake3: boolean }> {
  // Quake and Quake II load pak0, pak1 and on, and stop at the first number missing; Quake 3 loads
  // every pk3 there is.
  const found = new Map<number, string>();
  const pk3s: string[] = [];
  const folders: string[] = [];
  const children = await cmd.sys.vfs.children(cmd.access, folder);
  for (const child of children) {
    const match = PAK_FILE.exec(child.name);
    if (match && child.node.type !== 'directory') found.set(Number(match[1]), child.name);
    if (PK3_FILE.test(child.name) && child.node.type !== 'directory') pk3s.push(child.name);
  }
  const quake3 = !found.has(0) && pk3s.length > 0;
  const read = quake3 ? [...DATA_FOLDERS, ...QUAKE3_FOLDERS] : DATA_FOLDERS;
  for (const child of children) {
    if (child.node.type === 'directory' && read.includes(child.name.toLowerCase())) folders.push(child.name);
  }
  const paks: string[] = [];
  if (quake3) paks.push(...pk3s.sort((a, b) => a.toLowerCase().localeCompare(b.toLowerCase())));
  else while (found.has(paks.length)) paks.push(found.get(paks.length)!);
  const files = (await Promise.all(folders.map((name) => filesUnder(cmd, `${folder}/${name}`, `${name}/`)))).flat();
  return { paks, files, quake3 };
}

/** `bytes` as a person reads a size: `18 MB`. */
const sizeText = (bytes: number): string =>
  bytes >= 1e9 ? `${(bytes / 1e9).toFixed(1)} GB` : bytes >= 1e6 ? `${Math.round(bytes / 1e6)} MB` : `${Math.max(1, Math.round(bytes / 1e3))} kB`;

/**
 * The game named `name`, its node at `path`, as `quake-games` lists it; undefined when it is no game
 * yet, a node without paks. A game with a `pak0.pak` is Quake's or Quake II's, as Quake's `id1` and
 * Quake II's `baseq2` are: its paks, maps of its own in `maps/`, and in `music/` the CD's tracks,
 * when it has music. A game with pk3s instead is a Quake 3 game, as its `baseq3` is: its pk3s and
 * the files beside them, its music among them.
 */
async function readGame(cmd: Command, name: string, path: string): Promise<InstalledGame | undefined> {
  const vfs = cmd.sys.vfs;
  const { paks, files, quake3 } = await gameFiles(cmd, path);
  if (paks.length === 0) return undefined;
  const sizes = await Promise.all(paks.map(async (pak) => (await vfs.get<NodeAttrs & { size?: number }>(cmd.access, `${path}/${pak}`)).attrs.size ?? 0));
  // What the paks hold says which game it is; a pak that cannot be read says nothing.
  const read = quake3
    ? []
    : await Promise.all(paks.map(async (pak) => ({ path: `${path}/${pak}`, files: await pakFiles(cmd, `${path}/${pak}`).catch(() => new Map<string, PakEntry>()) })));
  const zipped = quake3
    ? await Promise.all(paks.map(async (pak) => ({ path: `${path}/${pak}`, files: await pk3Files(cmd, `${path}/${pak}`).catch(() => new Map<string, Pk3Entry>()) })))
    : [];
  const inPaks = new Set([...read, ...zipped].flatMap(({ files }) => [...files.keys()]));
  const engine: EngineName = quake3 ? 'quake3' : engineOf(inPaks);
  const size = sizes.reduce((sum, each) => sum + each, 0);
  // Quake 3's music is files it plays, in its pk3s or beside them; Quake's and Quake II's a CD's tracks.
  const musicFolder = `${path}/music`;
  const tracks = quake3 ? {} : tracksOf((await vfs.children(cmd.access, musicFolder).catch(() => [])).map((child) => child.name));
  const music = Object.keys(tracks).length > 0 ? { folder: musicFolder, tracks } : undefined;
  // Quake's shareware episode reads no file in a folder but from its paks (it is registered when its
  // paks have `gfx/pop.lmp`), so its own maps are those of its paks alone.
  const loose = engine !== 'quake' || inPaks.has('gfx/pop.lmp');
  const maps = mapsOf(loose ? [...inPaks, ...files] : inPaks);
  const titled = await (quake3 ? arenaTitles(cmd, zipped) : bspTitles(cmd, read, path, loose ? files : [])).catch(() => ({} as Record<string, string>));
  const mapTitles = Object.fromEntries(maps.filter((map) => titled[map.toLowerCase()]).map((map) => [map, titled[map.toLowerCase()]]));
  const title = titleOf(name, engine, sizes, inPaks);
  const cover = await keepCover(cmd, path, () => quake3 ? quake3CoverOf(cmd, zipped, maps) : coverOf(cmd, engine, read));
  const about = aboutOf(title);
  return {
    id: name,
    title,
    state: 'installed',
    family: engine,
    path,
    genre: 'Shooter',
    detail: quake3 ? `${ENGINE_TITLES[engine]} · ${sizeText(size)} · ${maps.length} maps` : `${ENGINE_TITLES[engine]} · ${sizeText(size)} · ${music ? 'music' : 'no music'}`,
    ...about,
    ...(cover ? { cover } : {}),
    coverPath: coverPathOf(path),
    paks,
    ...(quake3 ? { gamedir: gamedirOf(name, title) } : {}),
    size,
    sizes,
    files,
    maps,
    ...(Object.keys(mapTitles).length > 0 ? { mapTitles } : {}),
    hostable: maps.length > 0,
    // A map dropped for the shareware episode could never be played.
    ...(loose ? {} : { sealed: true }),
    ...(music ? { music } : {}),
  };
}

/**
 * Quake's games, its game nodes, id's first, then the free games the module offers that are not
 * there, as `quake-games` lists them. With `only`, a game's path, as `games-of` gives it, that game
 * alone, or none when it is no game of Quake's: what someone who opened a share link to it reads, who
 * may not list the games.
 */
export async function findGames(cmd: Command, only?: string): Promise<Game[]> {
  const nodes = await gameNodes(cmd, 'quake', only);
  if (only !== undefined) {
    const game = nodes[0] && await readGame(cmd, nodes[0].name, nodes[0].path).catch(() => undefined);
    return game ? [game] : [];
  }
  const installed = (await Promise.all(nodes.map((node) => readGame(cmd, node.name, node.path)))).filter((game) => game !== undefined).sort(byRank);
  return [...installed, ...await offeredGames(cmd, 'quake') as OfferedGame[]];
}
