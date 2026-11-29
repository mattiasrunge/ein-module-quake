/**
 * A Quake II map's areas, the AAS file its bots work out their routes over as it loads, made by Quake
 * III's bspc (`assets/bspc.wasm`, `engine/quake2/build.sh`) in a worker of EiN's process of its own
 * (`bspc-worker.ts`), so a map's seconds of it never hold up EiN. They are made the first time the
 * map is hosted and kept in its game's `.bots` folder, under the map's name and the start of its
 * SHA-256: a map replaced by another of its name gets areas of its own, and the other's go.
 */
import { type Command, shq } from '@ein/client';
import type { FromWorker, ToWorker } from './bspc-worker.ts';
import { GAMES } from './games.ts';
import { readWhole } from './paks.ts';

/** Where the module is in EiN's tree: bspc's build in `assets/`, its worker in `lib/`. */
const MODULE = '/usr/modules/quake';

/** The folder of a game's areas, beside its servers' `.servers`. */
export const AREAS_FOLDER = '.bots';

/** How long bspc may take: the largest of id's maps take ten seconds, and the server has yet to start. */
const BSPC_MS = 90_000;

/** The hex digits of a map's SHA-256 its areas' file is named by. */
const HASH_DIGITS = 16;

/**
 * The areas of the map `map`, `bsp`, of the game in the folder `game`: those kept, or made now and
 * kept; none, said to `log`, when bspc made none.
 */
export async function mapAreas(cmd: Command, game: string, map: string, bsp: Uint8Array, log: (line: string) => void): Promise<Uint8Array | undefined> {
  const folder = `${GAMES}/${game}/${AREAS_FOLDER}`;
  const hash = Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bsp as Uint8Array<ArrayBuffer>)), (byte) => byte.toString(16).padStart(2, '0')).join('');
  const name = `${map}.${hash.slice(0, HASH_DIGITS)}.aas`;
  if (await cmd.sys.vfs.exists(cmd.access, `${folder}/${name}`)) return await readWhole(cmd, `${folder}/${name}`);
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

/** Keeps `aas` as `name` in `folder`, made when it is not there, in place of the map's areas before. */
async function keepAreas(cmd: Command, folder: string, map: string, name: string, aas: Uint8Array): Promise<void> {
  const vfs = cmd.sys.vfs;
  if (!(await vfs.exists(cmd.access, folder))) {
    await vfs.create(cmd.access, 'directory', folder.slice(0, folder.lastIndexOf('/')), AREAS_FOLDER, { props: { mode: 0o755 } });
  }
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
    const start: ToWorker = { glue, wasm, bsp: bsp.slice() };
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
