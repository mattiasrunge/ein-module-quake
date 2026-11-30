/**
 * A pk3, Quake 3's pak, as the commands read it from EiN's tree: only the bytes they need of one,
 * by its central directory (`pk3-entries.ts`).
 */

import type { Command, NodeAttrs } from '@ein/client';
import { openReader } from './paks.ts';
import { pk3Entries, type Pk3Entry, type Pk3Source } from './pk3-entries.ts';

/** A pk3 open to read pieces of, closed once read. */
type Pk3 = Pk3Source & { close(): Promise<void> };

/** Open the pk3 at `path`. */
async function openPk3(cmd: Command, path: string): Promise<Pk3> {
  const size = (await cmd.sys.vfs.get<NodeAttrs & { size?: number }>(cmd.access, path)).attrs.size ?? 0;
  return { size, ...await openReader(cmd, path) };
}

/** The files in the pk3 at `path`, by their lower-case paths: only its end and its central directory are read. */
export async function pk3Files(cmd: Command, path: string): Promise<Map<string, Pk3Entry>> {
  const pk3 = await openPk3(cmd, path);
  try {
    return await pk3Entries(pk3);
  } finally {
    await pk3.close();
  }
}

/** Where an entry's local header ends and its bytes start, from the header's first 30 bytes. */
function dataAt(entry: Pk3Entry, header: Uint8Array): number {
  const view = new DataView(header.buffer, header.byteOffset, header.byteLength);
  return entry.at + 30 + view.getUint16(26, true) + view.getUint16(28, true);
}

/** The bytes of `entry`, a file of the pk3 at `path`, unpacked. */
export async function readPk3File(cmd: Command, path: string, entry: Pk3Entry): Promise<Uint8Array> {
  const pk3 = await openPk3(cmd, path);
  try {
    const packed = await pk3.read(dataAt(entry, await pk3.read(entry.at, 30)), entry.packed);
    if (entry.method === 0) return packed;
    if (entry.method !== 8) throw new Error(`${entry.name} is packed in a way pk3s are not (${entry.method})`);
    const stream = new Blob([packed as Uint8Array<ArrayBuffer>]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
    return new Uint8Array(await new Response(stream).arrayBuffer());
  } finally {
    await pk3.close();
  }
}

/**
 * The pk3 at `path` with only the files `keep` takes, by their lower-case paths, as a zip of its
 * own: each kept file's local header and bytes as they are, unpacked or not, then a central
 * directory of their entries.
 */
export async function trimPk3(cmd: Command, path: string, keep: (name: string) => boolean): Promise<Uint8Array> {
  const pk3 = await openPk3(cmd, path);
  try {
    const kept = [...(await pk3Entries(pk3)).entries()].filter(([name]) => keep(name)).map(([, entry]) => entry);
    const locals: Uint8Array[] = [];
    const directory: Uint8Array[] = [];
    let at = 0;
    for (const entry of kept) {
      const local = await pk3.read(entry.at, dataAt(entry, await pk3.read(entry.at, 30)) - entry.at + entry.packed);
      const central = entry.entry.slice();
      new DataView(central.buffer).setUint32(42, at, true);
      locals.push(local);
      directory.push(central);
      at += local.length;
    }
    const directorySize = directory.reduce((sum, bytes) => sum + bytes.length, 0);
    const zip = new Uint8Array(at + directorySize + 22);
    let offset = 0;
    for (const bytes of [...locals, ...directory]) {
      zip.set(bytes, offset);
      offset += bytes.length;
    }
    const end = new DataView(zip.buffer, offset, 22);
    end.setUint32(0, 0x06054b50, true);
    end.setUint16(8, kept.length, true);
    end.setUint16(10, kept.length, true);
    end.setUint32(12, directorySize, true);
    end.setUint32(16, at, true);
    return zip;
  } finally {
    await pk3.close();
  }
}
