/**
 * Quake III's bspc for one map, in a worker of EiN's process of its own (`bspc.ts`): started with
 * bspc's glue as a URL it imports, its wasm and the map, it makes the map's areas (`-bsp2aas`), the
 * AAS file Quake's and Quake II's bots work out their routes over, and answers them, or why it made
 * none with the last lines bspc printed. It imports nothing itself, so it runs as it is.
 */

/** Make the areas of the map `bsp` with bspc's glue at the URL `glue` and its `wasm`, and its settings `cfg` when given. */
export type ToWorker = { glue: string; wasm: Uint8Array; bsp: Uint8Array; cfg?: string };

/** The map's areas, or why there are none. */
export type FromWorker = { aas: Uint8Array } | { error: string };

/** bspc's exports, built with `INVOKE_RUN=0`: its file system and its `main`. */
type Bspc = {
  FS: {
    mkdirTree(path: string): void;
    writeFile(path: string, data: Uint8Array): void;
    readFile(path: string): Uint8Array;
    analyzePath(path: string): { exists: boolean };
  };
  callMain(args: string[]): number;
};

type Scope = { onmessage: ((event: MessageEvent<ToWorker>) => void) | null; postMessage(message: FromWorker, transfer?: Transferable[]): void };
const scope = globalThis as unknown as Scope;

/** How many of the last lines bspc printed say why it failed. */
const LINES_KEPT = 8;

async function make({ glue, wasm, bsp, cfg }: ToWorker): Promise<FromWorker> {
  const { default: create } = await import(glue) as { default: (options: object) => Promise<Bspc> };
  const lines: string[] = [];
  const print = (line: string) => {
    lines.push(line);
    if (lines.length > LINES_KEPT) lines.shift();
  };
  // The wasm is handed over, so the glue never looks for it: its own URL, a blob's, has nothing beside it.
  const instantiateWasm = (imports: WebAssembly.Imports, receive: (instance: WebAssembly.Instance) => void) => {
    WebAssembly.instantiate(wasm as Uint8Array<ArrayBuffer>, imports).then(({ instance }) => receive(instance));
    return {};
  };
  const bspc = await create({ instantiateWasm, print, printErr: print });
  bspc.FS.mkdirTree('/maps');
  bspc.FS.mkdirTree('/aas');
  bspc.FS.writeFile('/maps/map.bsp', bsp);
  if (cfg) bspc.FS.writeFile('/bspc.cfg', new TextEncoder().encode(cfg));
  try {
    bspc.callMain([...(cfg ? ['-cfg', '/bspc.cfg'] : []), '-bsp2aas', '/maps/map.bsp', '-output', '/aas']);
  } catch (error) {
    // bspc's Error exits; the areas say whether it got that far.
    print(String(error));
  }
  if (!bspc.FS.analyzePath('/aas/map.aas').exists) return { error: `bspc made no areas: ${lines.join(' / ')}` };
  return { aas: bspc.FS.readFile('/aas/map.aas') };
}

scope.onmessage = ({ data }) => {
  make(data).then(
    (answer) => scope.postMessage(answer, 'aas' in answer ? [answer.aas.buffer as ArrayBuffer] : []),
    (error) => scope.postMessage({ error: String(error) }),
  );
};
