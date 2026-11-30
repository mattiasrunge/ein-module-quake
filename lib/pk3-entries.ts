/**
 * The files in a pk3, Quake 3's pak: a zip file. At its end the end of central directory record says
 * where the central directory is; each of the directory's entries names a file, says how it is stored
 * (0 as it is, 8 deflated), its sizes, and where its local header is, which its bytes follow.
 * Import-free, so the engine's worker reads a pk3 with it as the commands do.
 */

/** A file in a pk3: its path as the pk3 spells it, how it is stored, its sizes, and its central directory entry's bytes. */
export type Pk3Entry = { name: string; method: number; packed: number; size: number; at: number; entry: Uint8Array };

/** The longest the end of central directory record is: 22 bytes and a comment of up to 65535. */
const END_MAX = 22 + 65535;

/** A pk3 to read pieces of: the file's size and a reader, EiN's file or a game's in its engine's file system. */
export type Pk3Source = { size: number; read(at: number, length: number): Promise<Uint8Array> };

/** The files in a pk3, by their lower-case paths; none when it is not a zip file. Only its end and its central directory are read. */
export async function pk3Entries(pk3: Pk3Source): Promise<Map<string, Pk3Entry>> {
  const files = new Map<string, Pk3Entry>();
  const tail = await pk3.read(Math.max(0, pk3.size - END_MAX), Math.min(pk3.size, END_MAX));
  const view = new DataView(tail.buffer, tail.byteOffset, tail.byteLength);
  let end = -1;
  for (let i = tail.length - 22; i >= 0 && end < 0; i--) {
    if (view.getUint32(i, true) === 0x06054b50) end = i;
  }
  if (end < 0) return files;
  const directory = await pk3.read(view.getUint32(end + 16, true), view.getUint32(end + 12, true));
  const entries = new DataView(directory.buffer, directory.byteOffset, directory.byteLength);
  for (let i = 0; i + 46 <= directory.length && entries.getUint32(i, true) === 0x02014b50;) {
    const nameLength = entries.getUint16(i + 28, true);
    const size = 46 + nameLength + entries.getUint16(i + 30, true) + entries.getUint16(i + 32, true);
    const name = new TextDecoder().decode(directory.subarray(i + 46, i + 46 + nameLength));
    if (!name.endsWith('/')) {
      files.set(name.toLowerCase(), {
        name,
        method: entries.getUint16(i + 10, true),
        packed: entries.getUint32(i + 20, true),
        size: entries.getUint32(i + 24, true),
        at: entries.getUint32(i + 42, true),
        entry: directory.subarray(i, i + size),
      });
    }
    i += size;
  }
  return files;
}
