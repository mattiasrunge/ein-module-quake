/**
 * The maps a level's exits lead to, which the bots' areas are made for as a game goes on: a Quake II
 * level's each target_changelevel's map, past a cinematic, without a new unit's `*` or the spawn
 * point; a Quake level's its first trigger_changelevel's map, or the start map.
 */
import { assertEquals } from '@std/assert';
import { exitsOf } from '../lib/bspc.ts';

/** A map whose entities are `entities`: a BSP's header, its first lump the entities. */
function bsp(entities: string): Uint8Array {
  const text = new TextEncoder().encode(entities);
  const header = 8 + 19 * 8;
  const data = new Uint8Array(header + text.length);
  const view = new DataView(data.buffer);
  data.set(new TextEncoder().encode('IBSP'));
  view.setInt32(4, 38, true);
  view.setInt32(8, header, true);
  view.setInt32(12, text.length, true);
  data.set(text, header);
  return data;
}

Deno.test("a level's exits lead to the maps its target_changelevels name", () => {
  const map = bsp(`{
"classname" "worldspawn"
}
{
"classname" "target_changelevel"
"map" "base3$base2a"
"targetname" "t1"
}
{
"map" "eou1_.cin+*bunk1$start"
"classname" "target_changelevel"
}
{
"classname" "target_changelevel"
"map" "BASE3$base2b"
}
{
"classname" "target_changelevel"
"map" "end.cin+victory.pcx"
}
{
"classname" "info_player_coop"
"map" "elsewhere"
}
`);
  assertEquals(exitsOf(map), ['base3', 'bunk1']);
});

/** A Quake map whose entities are `entities`: BSP 29's header, its first lump the entities. */
function quakeBsp(entities: string): Uint8Array {
  const text = new TextEncoder().encode(entities);
  const header = 4 + 15 * 8;
  const data = new Uint8Array(header + text.length);
  const view = new DataView(data.buffer);
  view.setInt32(0, 29, true);
  view.setInt32(4, header, true);
  view.setInt32(8, text.length, true);
  data.set(text, header);
  return data;
}

Deno.test("a Quake level goes on to its first trigger_changelevel's map, or the start map", () => {
  const map = quakeBsp(`{
"classname" "worldspawn"
}
{
"classname" "trigger_changelevel"
"map" "E1M2"
}
{
"classname" "trigger_changelevel"
"map" "e1m3"
}
`);
  assertEquals(exitsOf(map), ['e1m2']);
  assertEquals(exitsOf(quakeBsp('{\n"classname" "worldspawn"\n}\n')), ['start']);
});

Deno.test('a map with no exits, or no map at all, leads nowhere', () => {
  assertEquals(exitsOf(bsp('{\n"classname" "worldspawn"\n}\n')), []);
  assertEquals(exitsOf(new Uint8Array(4)), []);
});
