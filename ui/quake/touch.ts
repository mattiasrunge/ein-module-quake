import type { GameTouch, TouchControl } from '@games/adapter';
import type { EngineName, Game } from '../../lib/api.ts';
import { bindsFor, CONFIG, keysOf, WEAPONS } from './binds.ts';
import { keyCode } from './keys.ts';

/**
 * The controls of Quake, Quake II and Quake 3 on a touch screen, beside the game: on the left a
 * d-pad that walks forward and back, turns, slowly near its middle and faster further out, and moves
 * through the menus, a tap in its middle using in Quake II and Quake 3, with the menu's key
 * and Enter over it; by the game's edge a slider that looks up and down, slid aside to jump or
 * fire; on the right Fire, Jump, Run, the next weapon and, in Quake II and Quake 3,
 * Use. Each presses the player's own key for its action, as their configuration binds it, so the
 * game hears it as it hears the keyboard or the mouse; a finger dragged over the game looks.
 */

const RED = '#c8342e';

/**
 * How far the mouse moves for each pixel a finger is dragged over the game. The engines turn
 * `sensitivity` × `m_yaw` degrees a pixel of the mouse, 3 × 0.022 by Quake's and Quake II's defaults
 * and 5 × 0.022 by Quake 3's, so a drag across a phone's frame, some 480 pixels, turns about 140°
 * in Quake and Quake II and 230° in Quake 3, each near half a turn.
 */
const LOOK = 4.4;

/**
 * How fast the d-pad turns with the thumb at its rim, in the mouse's pixels a second: about 200° a
 * second by each engine's default `sensitivity` × `m_yaw`, 0.066° a pixel in Quake and Quake II and
 * 0.11° in Quake 3, a little faster than the arrows' `cl_yawspeed` of 140.
 */
const TURN: Record<EngineName, number> = { quake: 3000, quake2: 3000, quake3: 1800 };

/** How fast the slider looks up or down with the thumb at an end: about 170° a second, from the floor to the sky, by the same default sensitivities. */
const AIM: Record<EngineName, number> = { quake: 2600, quake2: 2600, quake3: 1550 };

/** The command Quake II and Quake 3 use an item with: Quake II's the one chosen in the inventory, Quake 3's the one carried. */
const USE: Partial<Record<EngineName, string>> = { quake2: 'invuse', quake3: '+button2' };

/**
 * Whether the player always runs, so that Run (`+speed`) walks while held: Quake II's `cl_run`,
 * which a player starts with on (`engine.ts`), and Quake 3's, on unless they turned it off. Quake's
 * Always Run is its speeds, which `+speed` only makes faster.
 */
function alwaysRuns(family: EngineName, config: string | null | undefined): boolean {
  if (family === 'quake') return false;
  if (!config) return true;
  const run = /^seta?\s+cl_run\s+"?(\d+)/m.exec(config);
  return run ? run[1] !== '0' : family === 'quake3';
}

/** The touch controls for the games page (`GameAdapter.touch`), each control by an id of its own, so a game's layout can change it. */
export const touch: GameTouch<Game> = {
  controls(game, kept) {
    const family = game.family;
    const config = kept.text(CONFIG[family]);
    const binds = bindsFor(family, config);
    // The code of the player's key for `command`: the first of `preferred` bound to it, else the
    // most usual key bound to it, else `fallback`, which then does nothing in the game.
    const key = (command: string, fallback: string, preferred: string[] = []): string => {
      const keys = keysOf(binds, [command]);
      const ordered = [...preferred.filter((name) => keys.includes(name)), ...keys];
      return ordered.map(keyCode).find((code) => code !== undefined) ?? fallback;
    };
    const pill = (id: string, x: number, key: string, label: string): TouchControl => ({ kind: 'button', id, x, y: 52, size: 36, key, label, shape: 'pill' });
    const round = (id: string, x: number, y: number, size: number, key: string, label: string, color?: string): TouchControl => ({
      kind: 'button',
      id,
      x,
      y,
      size,
      key,
      label,
      color,
    });
    const use = USE[family];
    // The arrows walk and turn where they are bound to, as the default.cfg of each game binds them, since the
    // menus move with them too; Escape and Enter are the menus' own keys, whatever they are bound to.
    const left: TouchControl[] = [
      pill('menu', 26, 'Escape', 'Menu'),
      pill('ok', 74, 'Enter', 'OK'),
      {
        kind: 'dpad',
        id: 'dpad',
        x: 50,
        y: 128,
        size: 88,
        keys: {
          up: key('+forward', 'ArrowUp', ['UPARROW']),
          down: key('+back', 'ArrowDown', ['DOWNARROW']),
          left: key('+left', 'ArrowLeft', ['LEFTARROW']),
          right: key('+right', 'ArrowRight', ['RIGHTARROW']),
        },
        turn: TURN[family],
        ...(use ? { center: { key: key(use, 'Enter'), label: 'Use' } } : {}),
      },
    ];
    // Fire presses a key of the keyboard before the mouse's button, which Quake 3's menus take as a
    // click where their pointer is; the next weapon is the wheel's, which every game turns to it
    // (`sharedBinds`) and which types nothing into a menu's field, as `/` would.
    const fire = key('+attack', 'Mouse1');
    const jump = key(family === 'quake' ? '+jump' : '+moveup', 'Space');
    const right: TouchControl[] = [
      { kind: 'slider', id: 'aim', x: -22, y: 110, size: 130, look: AIM[family], keys: { left: jump, right: fire }, labels: { left: 'Jump', right: 'Fire' } },
      round('fire', 64, 148, 54, fire, 'Fire', RED),
      round('jump', 20, 106, 36, jump, 'Jump'),
      round('run', 18, 178, 30, key('+speed', 'ShiftLeft'), alwaysRuns(family, config) ? 'Walk' : 'Run'),
      round('weapon', 72, 82, 34, key(WEAPONS[family].next, 'WheelUp', ['MWHEELUP']), 'Weapon'),
      ...(use ? [round('use', 30, 46, 30, key(use, 'Enter'), 'Use')] : []),
    ];
    return { left, right };
  },
  look: LOOK,
};
