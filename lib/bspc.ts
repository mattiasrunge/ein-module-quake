/**
 * A Quake or Quake II map's areas, the AAS file its bots work out their routes over as it loads, made
 * by Quake III's bspc (`assets/bspc.wasm`, `engine/quake2/build.sh`) in a worker of EiN's process of
 * its own (`bspc-worker.ts`), so a map's seconds of it never hold up EiN. They are made the first
 * time the map is played and kept in the module's data folder, `/var/lib/games/quake/bots/<game>`,
 * under the map's name and the start of its SHA-256: a map replaced by another of its name gets areas
 * of its own, and the other's go. The hosted map's are made before its server starts; those of the
 * maps its levels' exits lead to while it runs (`supplyAreas`).
 */
import { type Command, shq } from '@ein/client';
import { dataFolder } from '@games/api';
import type { FromWorker, ToWorker } from './bspc-worker.ts';
import { readWhole } from './paks.ts';

/** Where the module is in EiN's tree: bspc's build in `assets/`, its worker in `lib/`. */
const MODULE = '/usr/modules/quake';

/**
 * The folder of the games' areas, a folder for each game by its name: made by machine and made again
 * when gone, so kept beside the games rather than in them.
 */
const AREAS_FOLDER = `${dataFolder('quake')}/bots`;

/**
 * How long bspc may take: id's maps take a second or ten, and the server has yet to start within the
 * two minutes the games module gives it; the largest of Quake's BSP2 maps take longer, and are hosted
 * without bots.
 */
const BSPC_MS = 100_000;

/**
 * bspc's settings for a Quake map: Quake's player, 32 by 32 by 56, whom botlib asks of crouched too,
 * the same size, as Quake's never crouch. Without them bspc makes Quake II's areas, its default.
 */
const QUAKE_CFG = `bbox
{
	presencetype 2
	flags 0x0000
	mins {-16, -16, -24}
	maxs {16, 16, 32}
}

bbox
{
	presencetype 4
	flags 0x0001
	mins {-16, -16, -24}
	maxs {16, 16, 32}
}

settings
{
	phys_gravitydirection {0, 0, -1}
	phys_maxsteepness 0.7
}
`;

/** Whether `bsp` is a Quake map, BSP 29, BSP2 or 2PSB, by its first four bytes; Quake II's start with IBSP. */
function isQuakeMap(bsp: Uint8Array): boolean {
  const head = String.fromCharCode(...bsp.subarray(0, 4));
  return head === '\x1d\0\0\0' || head === 'BSP2' || head === '2PSB';
}

/** The hex digits of a map's SHA-256 its areas' file is named by. */
const HASH_DIGITS = 16;

/** How many exits away from the map played the server is given the maps' areas. */
const SUPPLY_EXITS = 2;

/** How often the supply looks again whether the game went on to another map, when it has nothing to do. */
const SUPPLY_IDLE_MS = 2000;

/** The file the areas of the map `map`, `bsp`, of the game named `game` are kept in. */
async function areasPath(game: string, map: string, bsp: Uint8Array): Promise<string> {
  const hash = Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bsp as Uint8Array<ArrayBuffer>)), (byte) => byte.toString(16).padStart(2, '0')).join('');
  return `${AREAS_FOLDER}/${game}/${map}.${hash.slice(0, HASH_DIGITS)}.aas`;
}

/** Whether the areas of the map `map`, `bsp`, of the game named `game` are kept. */
async function areasKept(cmd: Command, game: string, map: string, bsp: Uint8Array): Promise<boolean> {
  return await cmd.sys.vfs.exists(cmd.access, await areasPath(game, map, bsp));
}

/**
 * The areas of the map `map`, `bsp`, of the game named `game`: those kept, or made now and
 * kept; none, said to `log`, when bspc made none.
 */
export async function mapAreas(cmd: Command, game: string, map: string, bsp: Uint8Array, log: (line: string) => void): Promise<Uint8Array | undefined> {
  const path = await areasPath(game, map, bsp);
  if (await cmd.sys.vfs.exists(cmd.access, path)) return await readWhole(cmd, path);
  const folder = path.slice(0, path.lastIndexOf('/'));
  const name = path.slice(folder.length + 1);
  const started = Date.now();
  const made = await runBspc(cmd, bsp);
  if ('error' in made) {
    log(`${game}: ${map} has no areas, so no bots: ${made.error}`);
    return undefined;
  }
  log(`${game}: ${map}'s areas made in ${((Date.now() - started) / 1000).toFixed(1)} s`);
  try {
    await keepAreas(cmd, folder, map, name, made.aas);
  } catch (error) {
    log(`${game}: ${map}'s areas not kept: ${error instanceof Error ? error.message : String(error)}`);
  }
  return made.aas;
}

/**
 * The maps the exits of the level `bsp` lead to. A Quake II level's are each target_changelevel's
 * map as its server reads it, past the cinematic or picture played first, without the `*` that
 * starts a new unit or the spawn point after `$`. A Quake level goes on to its first
 * trigger_changelevel's map, as id's game code does when a deathmatch ends, or to the start map when
 * it has none.
 */
export function exitsOf(bsp: Uint8Array): string[] {
  if (bsp.length < 16) return [];
  const quake = isQuakeMap(bsp);
  // The entities are the first lump, whose place a Quake map's header has after its version alone.
  const view = new DataView(bsp.buffer, bsp.byteOffset, bsp.byteLength);
  const offset = view.getInt32(quake ? 4 : 8, true);
  const length = view.getInt32(quake ? 8 : 12, true);
  if (offset < 0 || length <= 0 || offset + length > bsp.length) return [];
  const text = new TextDecoder('latin1').decode(bsp.subarray(offset, offset + length));
  const maps = new Set<string>();
  for (const block of text.match(/\{[^{}]*\}/g) ?? []) {
    const keys = new Map([...block.matchAll(/"([^"]*)"\s*"([^"]*)"/g)].map(([, key, value]) => [key.toLowerCase(), value]));
    if (keys.get('classname') !== (quake ? 'trigger_changelevel' : 'target_changelevel')) continue;
    for (const piece of (keys.get('map') ?? '').split('+')) {
      const name = piece.replace(/^\*/, '').split('$')[0].toLowerCase();
      if (name && !name.includes('.')) maps.add(name);
    }
  }
  if (quake) return [[...maps][0] ?? 'start'];
  return [...maps];
}

/** What `supplyAreas` takes: the game's maps, the one played now, and where the areas go. */
export type AreasSupply = {
  /** The game's name. */
  game: string;
  /** Whether the game has the map. */
  has(map: string): boolean;
  /** The map's bytes, as the server reads it, or none when the game has no such map. */
  read(map: string): Promise<Uint8Array | undefined>;
  /** The map the server plays now. */
  playing(): string;
  /** Hands the areas `aas` of `map` to the running server. */
  give(map: string, aas: Uint8Array): void;
  /** Whether the game has stopped. */
  stopped(): boolean;
  log(line: string): void;
};

/**
 * Keeps a running server supplied with the areas of the maps its levels' exits lead to, for its
 * bots, from the map it plays on: the server is given those kept of the maps up to `SUPPLY_EXITS`
 * exits away, nearest first, and those not made yet are made one at a time, nearest first, and
 * kept, those of the maps further on too. The server has `playing()`'s own already. Runs until the
 * game stops.
 */
export async function supplyAreas(cmd: Command, supply: AreasSupply): Promise<void> {
  const exits = new Map<string, string[]>();
  const linked = async (map: string) => {
    let to = exits.get(map);
    if (!to) {
      const bsp = await supply.read(map);
      to = bsp ? exitsOf(bsp).filter((other) => supply.has(other)) : [];
      exits.set(map, to);
    }
    return to;
  };
  // The maps the game comes to from `from`, each with how many exits away, nearest first.
  const ahead = async (from: string) => {
    const found = new Map([[from, 0]]);
    for (const [map, steps] of found) {
      for (const to of await linked(map)) if (!found.has(to)) found.set(to, steps + 1);
    }
    return found;
  };
  const given = new Set<string>();
  const done = new Set<string>();
  let last = '';
  while (!supply.stopped()) {
    const playing = supply.playing();
    if (playing !== last) given.add(playing);
    last = playing;
    const next = [...await ahead(playing)].find(([map, steps]) => !done.has(map) || (steps <= SUPPLY_EXITS && !given.has(map)));
    if (!next) {
      await new Promise((resolve) => setTimeout(resolve, SUPPLY_IDLE_MS));
      continue;
    }
    const [map, steps] = next;
    done.add(map);
    const bsp = await supply.read(map);
    if (!bsp) {
      given.add(map);
      continue;
    }
    // Further on, the areas are only made, for when the game comes nearer.
    if (steps > SUPPLY_EXITS) {
      if (!(await areasKept(cmd, supply.game, map, bsp))) await mapAreas(cmd, supply.game, map, bsp, supply.log);
      continue;
    }
    const aas = await mapAreas(cmd, supply.game, map, bsp, supply.log);
    if (aas && !supply.stopped()) supply.give(map, aas);
    given.add(map);
  }
}

/** Keeps `aas` as `name` in `folder`, made when it is not there, and the folders it is in, in place of the map's areas before. */
async function keepAreas(cmd: Command, folder: string, map: string, name: string, aas: Uint8Array): Promise<void> {
  const vfs = cmd.sys.vfs;
  if (!(await vfs.exists(cmd.access, folder)) && (await cmd.execute(`mkdir -p ${shq(folder)}`)).code !== 0) throw new Error(`${folder} could not be made`);
  for (const child of await vfs.children(cmd.access, folder)) {
    if (child.name.startsWith(`${map}.`) && child.name.endsWith('.aas') && child.name.split('.').length === 3) await cmd.execute(`rm ${shq(`${folder}/${child.name}`)}`);
  }
  await vfs.create(cmd.access, 'file', folder, name, { props: { mode: 0o644 }, attrs: { mimetype: 'application/octet-stream', size: aas.length } });
  const handle = await vfs.open(cmd.access, `${folder}/${name}`, { mode: 'w' });
  try {
    await handle.write(aas);
  } finally {
    await handle.close();
  }
}

/** bspc's areas of the map `bsp`, from its worker, or why there are none. */
async function runBspc(cmd: Command, bsp: Uint8Array): Promise<FromWorker> {
  const urls: string[] = [];
  const blob = async (path: string, type: string) => {
    const url = URL.createObjectURL(new Blob([await readWhole(cmd, path) as Uint8Array<ArrayBuffer>], { type }));
    urls.push(url);
    return url;
  };
  let worker: Worker | undefined;
  let timer: ReturnType<typeof setTimeout> | undefined;
  try {
    const [glue, code, wasm] = await Promise.all([
      blob(`${MODULE}/assets/bspc.js`, 'text/javascript'),
      blob(`${MODULE}/lib/bspc-worker.ts`, 'application/typescript'),
      readWhole(cmd, `${MODULE}/assets/bspc.wasm`),
    ]);
    const answer = Promise.withResolvers<FromWorker>();
    worker = new Worker(code, { type: 'module' });
    worker.onmessage = ({ data }: MessageEvent<FromWorker>) => answer.resolve(data);
    worker.onerror = (event) => {
      event.preventDefault();
      answer.resolve({ error: event.message });
    };
    timer = setTimeout(() => answer.resolve({ error: `bspc took more than ${BSPC_MS / 1000} s` }), BSPC_MS);
    const start: ToWorker = { glue, wasm, bsp: bsp.slice(), ...(isQuakeMap(bsp) ? { cfg: QUAKE_CFG } : {}) };
    worker.postMessage(start, [start.wasm.buffer as ArrayBuffer, start.bsp.buffer as ArrayBuffer]);
    return await answer.promise;
  } catch (error) {
    return { error: error instanceof Error ? error.message : String(error) };
  } finally {
    clearTimeout(timer);
    worker?.terminate();
    urls.forEach((url) => URL.revokeObjectURL(url));
  }
}
