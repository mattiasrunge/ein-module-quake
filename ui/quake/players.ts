/**
 * The players' models Quake 3 is told of, fetched in the engine's worker before the game loads
 * them. The engine names each model as the server says who plays (`ein_player`, quake3_ein.c); its
 * files, `models/players/<model>/` and `sound/player/<model>/` in any of the game's pk3s, are
 * fetched in the background (`fetchAhead`), so the game, which loads a player's model when it shows
 * the scores or, on a server running in the game, as soon as a bot joins, finds them here rather
 * than stopping to fetch them. A model a browser has fetched before is kept there, as all the
 * game's pieces are. While any is fetched (`fetching`), the engine holds back a load it is asked
 * for at once.
 */
import { fetchAhead } from '@games/engine';
import { pk3Entries, type Pk3Entry } from '../../lib/pk3-entries.ts';

/** The part of the engine's file system the models' files are found with: the game's pk3s, read as the engine reads them. */
export type PlayersFS = {
  stat(path: string): { size: number };
  open(path: string, flags: string): unknown;
  read(stream: unknown, buffer: Uint8Array, offset: number, length: number, position: number): number;
  close(stream: unknown): void;
};

/** The bytes a file of a pk3 is in, from its local header to the end of its data: its central directory entry is at least as long as the header. */
const span = (entry: Pk3Entry): [number, number] => [entry.at, entry.at + entry.entry.length + entry.packed];

/** The models of the game whose pk3s are at `paks` in the engine's file system `fs`, fetched as the engine names them. */
export class PlayerModels {
  readonly #seen = new Set<string>();
  readonly #fetching = new Set<Promise<void>>();
  #directories?: Promise<{ path: string; entries: Map<string, Pk3Entry> }[]>;

  constructor(private readonly fs: PlayersFS, private readonly paks: string[]) {}

  /** How many models are being fetched. */
  get fetching(): number {
    return this.#fetching.size;
  }

  /** The engine was told of a player with the model `model` (`sarge`): its files are fetched, the first time. */
  seen(model: string): void {
    const name = model.toLowerCase();
    if (!name || this.#seen.has(name)) return;
    this.#seen.add(name);
    // A model that cannot be fetched now is read as the game loads it.
    const fetching: Promise<void> = this.#fetch(name).catch(() => {}).finally(() => this.#fetching.delete(fetching));
    this.#fetching.add(fetching);
  }

  async #fetch(name: string): Promise<void> {
    const folders = [`models/players/${name}/`, `sound/player/${name}/`];
    const fetches = [];
    for (const { path, entries } of await this.#pk3s()) {
      const spans = [...entries].filter(([file]) => folders.some((folder) => file.startsWith(folder))).map(([, entry]) => span(entry));
      spans.sort((a, b) => a[0] - b[0]);
      // A model's files lie together in a pk3: what lies end to end is fetched as one.
      for (let i = 0; i < spans.length;) {
        const [from] = spans[i];
        let to = spans[i][1];
        for (i++; i < spans.length && spans[i][0] <= to; i++) to = Math.max(to, spans[i][1]);
        fetches.push(fetchAhead(path, from, to));
      }
    }
    await Promise.all(fetches);
  }

  /** Each pk3's files, read once: its central directory, which the engine read as it started, is here. */
  #pk3s(): Promise<{ path: string; entries: Map<string, Pk3Entry> }[]> {
    this.#directories ??= Promise.all(this.paks.map(async (path) => ({ path, entries: await pk3Entries(this.#source(path)) })));
    return this.#directories;
  }

  #source(path: string) {
    const fs = this.fs;
    return {
      size: fs.stat(path).size,
      read(at: number, length: number): Promise<Uint8Array> {
        const bytes = new Uint8Array(length);
        const stream = fs.open(path, 'r');
        try {
          fs.read(stream, bytes, 0, length, at);
        } finally {
          fs.close(stream);
        }
        return Promise.resolve(bytes);
      },
    };
  }
}
