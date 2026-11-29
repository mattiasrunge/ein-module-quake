/**
 * The player's binds as the engines write them into config.cfg and q3config.cfg, one line a key
 * (`bind "w" "+forward"` in Quake's, `bind w "+forward"` in Quake II's and Quake 3's), the binds
 * every player starts with that the games' own default.cfg leaves out or has otherwise, and the keys
 * an action is bound to.
 */
import type { EngineName } from '../../lib/api.ts';

/** The file each engine keeps the player's binds and settings in, by its name in their saves folder. */
export const CONFIG: Record<EngineName, string> = { quake: 'config.cfg', quake2: 'config.cfg', quake3: 'q3config.cfg' };

/** The command that changes to the next weapon and to the one before, in each engine's games. */
export const WEAPONS: Record<EngineName, { next: string; prev: string }> = {
  quake: { next: 'impulse 10', prev: 'impulse 12' },
  quake2: { next: 'weapnext', prev: 'weapprev' },
  quake3: { next: 'weapnext', prev: 'weapprev' },
};

/** What the right mouse button does in each engine's games: it walks forward, but zooms in Quake 3, where a railgun is aimed. */
const RIGHT: Record<EngineName, string> = { quake: '+forward', quake2: '+forward', quake3: '+zoom' };

/** The command bound to each key in a configuration's text, by the key's name upper-cased (`W`, `MWHEELUP`). */
export function bindsOf(config: string): Map<string, string> {
  const binds = new Map<string, string>();
  for (const [, quoted, bare, command] of config.matchAll(/^bind\s+(?:"([^"]*)"|(\S+))\s+"([^"]*)"/gim)) {
    binds.set((quoted ?? bare).toUpperCase(), command);
  }
  return binds;
}

/**
 * The binds every game is played with alike, unless the player's configuration `config` has chosen
 * otherwise: the wheel the weapons, up the next and down the one before, and the right button
 * forward in Quake and Quake II and the zoom in Quake 3 (`RIGHT`). A wheel bound to nothing, or the
 * other way round as Quake 3's own default.cfg binds it, is no player's choice, nor is a right
 * button bound to nothing or to Quake 3's strafe.
 */
export function sharedBinds(family: EngineName, config: string | undefined): string[] {
  const { next, prev } = WEAPONS[family];
  const binds = bindsOf(config ?? '');
  const up = binds.get('MWHEELUP');
  const down = binds.get('MWHEELDOWN');
  const right = binds.get('MOUSE2');
  const wheelChosen = (up || down) && !(up === prev && down === next);
  const rightChosen = right && !(family === 'quake3' && right === '+strafe');
  return [
    ...(wheelChosen ? [] : [`bind mwheelup "${next}"`, `bind mwheeldown "${prev}"`]),
    ...(rightChosen ? [] : [`bind mouse2 "${RIGHT[family]}"`]),
  ];
}

/**
 * The binds of a player who has not played the game yet: those of the game's default.cfg the keys'
 * drawing (`pad.tsx`) and the touch controls (`touch.ts`) show and press, with the module's WASD
 * (`engine.ts`, `quake3.ts`) over them; the binds all games share are `bindsFor`'s.
 */
const DEFAULTS: Record<EngineName, Record<string, string>> = {
  quake: {
    W: '+forward',
    S: '+back',
    A: '+moveleft',
    D: '+moveright',
    UPARROW: '+forward',
    DOWNARROW: '+back',
    LEFTARROW: '+left',
    RIGHTARROW: '+right',
    END: 'centerview',
    SPACE: '+jump',
    ENTER: '+jump',
    SHIFT: '+speed',
    CTRL: '+attack',
    MOUSE1: '+attack',
    MOUSE2: '+forward',
    MOUSE3: '+mlook',
  },
  quake2: {
    W: '+forward',
    S: '+back',
    A: '+moveleft',
    D: '+moveright',
    UPARROW: '+forward',
    DOWNARROW: '+back',
    LEFTARROW: '+left',
    RIGHTARROW: '+right',
    END: 'centerview',
    SPACE: '+moveup',
    ENTER: 'invuse',
    SHIFT: '+speed',
    CTRL: '+attack',
    MOUSE1: '+attack',
    MOUSE2: '+forward',
    MOUSE3: '+forward',
  },
  quake3: {
    W: '+forward',
    S: '+back',
    A: '+moveleft',
    D: '+moveright',
    UPARROW: '+forward',
    DOWNARROW: '+back',
    LEFTARROW: '+left',
    RIGHTARROW: '+right',
    END: 'centerview',
    SPACE: '+moveup',
    ENTER: '+button2',
    SHIFT: '+speed',
    CTRL: '+attack',
    MOUSE1: '+attack',
    MOUSE2: '+zoom',
    MOUSE3: '+zoom',
  },
};

/** The command of each key the game plays with: the player's configuration's, or the defaults without one, and the binds all games share as the game is started with them (`sharedBinds`). */
export function bindsFor(family: EngineName, config: string | null | undefined): Map<string, string> {
  const binds = config ? bindsOf(config) : new Map(Object.entries(DEFAULTS[family]));
  for (const [key, command] of bindsOf(sharedBinds(family, config ?? undefined).join('\n'))) binds.set(key, command);
  return binds;
}

/** Whether a key's name is the mouse's or a joystick's, not the keyboard's. */
export const pointing = (key: string): boolean => /^(MOUSE|MWHEEL|JOY|AUX)/.test(key);

/** How usual a key is for an action, the most usual first: a letter, Space or a modifier, then another character's key (Quake's `,` and `.` step), an arrow, the rest (Quake's Enter jumps as Space does), the mouse's and a joystick's last. */
const usual = (key: string): number => pointing(key) ? 4 : /^([A-Z0-9]|SPACE|SHIFT|CTRL|ALT)$/.test(key) ? 0 : key.length === 1 ? 1 : key.endsWith('ARROW') ? 2 : 3;

/** The keys bound to `commands`, the most usual first: Quake's jump is `+jump`, Quake II's and Quake 3's `+moveup`. */
export function keysOf(binds: Map<string, string>, commands: string[]): string[] {
  const keys = [...binds].filter(([, bound]) => commands.includes(bound.trim().toLowerCase())).map(([key]) => key);
  return keys.sort((a, b) => usual(a) - usual(b));
}
