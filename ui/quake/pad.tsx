import type { KeptFiles } from '@games/adapter';
import { KeyCap, MouseDrawing, PadDrawing, PadNote } from '@games/keyboard';
import type { EngineName, Game } from '../../lib/api.ts';
import { bindsFor, CONFIG, keysOf, pointing } from './binds.ts';

/**
 * The keyboard and the mouse a Quake game is played with, drawn with the player's binds on them:
 * the keys they move, jump and run with, and what the mouse's buttons and wheel do. The binds are
 * the game's own, which the player changes in its menu, so the drawing only shows them: they are
 * read from the player's configuration among their kept files of the game, which the games page
 * reads again each time the game writes it.
 */

/** Where each game's menu has its keys, which the player changes them in. */
const MENU: Record<EngineName, string> = { quake: 'Options › Customize controls', quake2: 'Options › Customize controls', quake3: 'Setup › Controls' };

/** What a command does, as the drawing names it; a command not here is named as it is. */
const ACTIONS: Record<string, string> = {
  '+attack': 'Fire',
  '+forward': 'Forward',
  '+back': 'Back',
  '+moveleft': 'Left',
  '+moveright': 'Right',
  '+jump': 'Jump',
  '+moveup': 'Jump',
  '+movedown': 'Crouch',
  '+speed': 'Run',
  '+strafe': 'Strafe',
  '+mlook': 'Look',
  '+klook': 'Key look',
  '+zoom': 'Zoom',
  '+button2': 'Use item',
  '+left': 'Turn left',
  '+right': 'Turn right',
  '+lookup': 'Look up',
  '+lookdown': 'Look down',
  'centerview': 'Center view',
  'impulse 10': 'Next weapon',
  'impulse 12': 'Prev weapon',
  'weapnext': 'Next weapon',
  'weapprev': 'Prev weapon',
};

const actionOf = (command: string): string => ACTIONS[command.toLowerCase()] ?? command;

/** A key's name short enough for a key cap: `W`, `↑` for UPARROW, `⇧` for SHIFT. */
function keyLabel(key: string): string {
  const named: Record<string, string> = {
    UPARROW: '↑',
    DOWNARROW: '↓',
    LEFTARROW: '←',
    RIGHTARROW: '→',
    SPACE: 'Space',
    SHIFT: '⇧',
    CTRL: 'Ctrl',
    ALT: 'Alt',
    ENTER: '⏎',
    TAB: '⇥',
    BACKSPACE: '⌫',
    ESCAPE: 'Esc',
    SEMICOLON: ';',
    PGUP: 'PgUp',
    PGDN: 'PgDn',
  };
  return named[key] ?? key.replace(/^KP_/, 'N').slice(0, 4);
}

/** A key's name in full, for a tooltip: `W`, `up arrow`, `Shift`. */
function keyName(key: string): string {
  const arrow = /^(UP|DOWN|LEFT|RIGHT)ARROW$/.exec(key);
  if (arrow) return `${arrow[1].toLowerCase()} arrow`;
  return key.length === 1 ? key : key[0] + key.slice(1).toLowerCase();
}

/** A key cap at `x`,`y`, `w` wide: the player's key for the action on it, the action's name under it, dim when no key does it. */
function Cap({ x, y, w, action, keys }: { x: number; y: number; w: number; action: string; keys: string[] }) {
  const title = keys.length ? `${action}: ${keys.map(keyName).join(' or ')}` : `${action}: no key`;
  return <KeyCap id={action} x={x} y={y} w={w} label={keys.length ? keyLabel(keys[0]) : undefined} name={action} title={title} dim={!keys.length} />;
}

/** The mouse at `x`,`y`: what its buttons do on them, and its wheel's two ways and its click under them. */
function Mouse({ x, y, binds }: { x: number; y: number; binds: Map<string, string> }) {
  const button = (key: string) => binds.get(key) ? actionOf(binds.get(key)!) : '';
  const wheel = (key: string) => button(key) || 'nothing';
  return (
    <MouseDrawing
      x={x}
      y={y}
      left={button('MOUSE1')}
      right={button('MOUSE2')}
      wheel={{ up: wheel('MWHEELUP'), down: wheel('MWHEELDOWN') }}
      middle={button('MOUSE3')}
      title={`Left button: ${button('MOUSE1') || 'nothing'}. Right button: ${button('MOUSE2') || 'nothing'}. Wheel up: ${wheel('MWHEELUP')}, down: ${wheel('MWHEELDOWN')}.`}
    />
  );
}

/**
 * The keys and the mouse `game` is played with, the player's binds on them. An `editable` one, in
 * the Keys dialog, says under it where in the game's menu they are changed.
 */
export function QuakePad({ game, editable, kept }: { game: Game; editable: boolean; kept: KeptFiles }) {
  const family = game.family;
  const binds = bindsFor(family, kept.text(CONFIG[family]));
  const keys = (...commands: string[]) => keysOf(binds, commands).filter((key) => !pointing(key));
  return (
    <PadDrawing below={editable && <PadNote>The keys are changed in the game, in {MENU[family]}.</PadNote>}>
      <Cap x={78} y={2} w={34} action='Forward' keys={keys('+forward')} />
      <Cap x={40} y={42} w={34} action='Left' keys={keys('+moveleft')} />
      <Cap x={78} y={42} w={34} action='Back' keys={keys('+back')} />
      <Cap x={116} y={42} w={34} action='Right' keys={keys('+moveright')} />
      <Cap x={0} y={82} w={60} action='Run' keys={keys('+speed')} />
      <Cap x={66} y={82} w={118} action='Jump' keys={keys(family === 'quake' ? '+jump' : '+moveup')} />
      <Mouse x={222} y={4} binds={binds} />
    </PadDrawing>
  );
}
