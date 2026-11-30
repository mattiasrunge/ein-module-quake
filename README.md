# quake

A module for [EiN](https://einhq.eu) that plays Quake, Quake II and Quake III
Arena, and the games made for their engines, in the browser, with sound and
music, alone or together: a game someone hosts runs on
EiN, and others here, or someone a game is shared with by a link, join it. Its games
are on EiN's **Games** page, which the games module gives: the module brings the
engines and its games, and the games module the page each is played on, the
saves, the sound, the dropped files and the playing together.

Each game has its engine, built to WebAssembly with Emscripten,
single-threaded, with a platform layer of its own and no SDL:

- Quake's is [quakegeneric](https://github.com/erysdren/quakegeneric), id
  Software's WinQuake made easy to port (`engine/quakegeneric_ein.c`). It draws
  with a WebGL 2 renderer of the module's own (`engine/gl_main.c`), made to
  look as Quake's software renderer looks, or with that software renderer, as
  the player chooses, at 1280 by 720, or the video mode the player chooses.
- Quake II's is [Yamagi Quake II](https://github.com/yquake2/yquake2), the
  community's continuation of id Software's Quake II, with its game code and
  two of its renderers linked in (`engine/quake2/quake2_ein.c`). It draws with
  Yamagi's OpenGL ES 3 renderer on the browser's WebGL 2
  (`engine/quake2/glimp_ein.c`), or with its software renderer, as the player
  chooses in its **Video** menu, at 1280 by 720, or the video mode the player
  chooses. A browser without WebGL 2 plays it with the software renderer.
- Quake 3's is [ioquake3](https://github.com/ioquake/ioq3), the community's
  continuation of id Software's Quake III Arena (`engine/quake3/quake3_ein.c`).
  Quake 3 has no software renderer: it draws with ioquake3's OpenGL 2 renderer
  on the browser's WebGL 2 (`engine/quake3/glimp_ein.c`), at 1920 by 1080, or
  the video mode the player chooses. Its game code is the game's own QVMs, in
  its pk3s, which ioquake3's interpreter runs, but for its menus (below).

Each engine runs in the module's worker (`ui/quake/engine-worker.ts`, `ui.workers`
in `mod.json`), not in the page, so a frame the game takes long over never holds
up the page. Both ends are the games module's engine kit: the page starts the
worker with `startWorkerGame` (`@games/worker`), and the worker runs the engine
with `serveEngine` and the kit's Emscripten helpers (`@games/engine`); what the
module adds is each engine's start, its files and its frames. The worker reads
the game's paks from EiN a megabyte at a time as the engine asks for them, with
range requests, so a game starts without downloading all of it: a level of the
whole Quake II reads some 18 MB of its 208, one of Quake some 13 MB of its 53.
The browser keeps what it read, so the next start reads it from there.

The engine waits for each such read, the whole game with it. So in Quake III a
player's model and sounds, a bot's or another player's, are fetched in the
background as soon as the server says they play (`ui/quake/players.ts`), before
the game loads them: it does when it shows the scores, the first time you die
say, so the game no longer stops for a second or two to fetch them there. When
you add a bot to a game in your own browser, the game loads its model at once;
that waits until it is fetched, at most five seconds, so the bot looks like
another player for a moment rather than the game standing still.

The module tells the games apart by what their paks hold: a game of pk3s is a
Quake 3 game. Its adapter (`ui/adapter.ts`) starts the game's engine, from the
module's `assets/` directory, in the worker, and hands it to the games module's
page, which ticks it from `requestAnimationFrame` and draws on a canvas each
frame the worker hands back as a picture: Quake 3 draws its own with WebGL on
the worker's canvas, and Quake and Quake II do too unless the player chose their
software renderers, whose pixels the worker puts on a canvas of their own.
The sound the engine mixes, and its music, are played by the page.

It is not one of EiN's own modules and has nothing to do with a family's
archive.

## Install

It needs EiN's games module (`games`, 0.3.0-dev.7 or later). As an administrator, open
**Settings → Modules**, choose **Install**, and give
`https://github.com/mattiasrunge/ein-module-quake` under **From a repository**.

An installation that kept Quake's games in `/groups/users/quake`, a folder each,
has them moved by the module's setup (`setup.sh`) the first time it runs: each
folder with a `pak0.pak` or pk3s becomes a game in `/archive/games` by the
folder's name, so its saves and the players' favourites stay its own, and the
bots' areas move to `/var/lib/games/quake/bots`. The folder goes once it is
empty.

The games are on the **Games** page, under Browse in the sidebar, a card each.
The module comes with no games. Until they are there, the Games page offers
five free ones under **Free to fetch**, each with a **Fetch** button for an
administrator (EiN lets only the administrator fetch from the internet) that
downloads it from where its makers published it, checks it against the
release's SHA-256 and makes it a game of its own in `/archive/games`, named as
the offer (`shareware`, `quake2-demo`, `librequake`, `quake3-demo`,
`openarena`):

- **Quake (shareware)**: the first episode of id Software's Quake 1.06, which id
  let anyone play and pass on unchanged. The list has it first.
- **Quake II (demo)**: the demo of id Software's Quake II 3.14, the first three
  levels of its first unit, which id let anyone play and pass on free of charge
  with its licence. The licence is beside it, `license.txt` in the game: it is
  for playing at home, not for showing in public. Its players' models and skins
  are beside its pak, in `players/`, which the game loads as if they were in it;
  without them other players are not drawn.
- **LibreQuake**: [LibreQuake](https://github.com/lavenderdotpet/LibreQuake)'s
  free game data for Quake's engine, its lite release, the one made for the
  original engine. With it comes its music.
- **Quake III Arena (demo)**: the demo of id Software's Quake III Arena, four
  of its arenas, which id let anyone copy and pass on free of charge and not
  for profit with its licence. The licence is beside it, `license.txt` in the
  game. Its own game code is older than ioquake3 runs, so it is played with
  ioquake3's, built from its source with the engine (`assets/quake3-game.pk3`),
  as ioquake3 says to, which notes that the demo's bot files do not wholly match
  it.
- **OpenArena**: [OpenArena](https://openarena.ws) 0.8.8, a free arena shooter
  for Quake 3's engine, under the GPL: its own arenas, characters, weapons, bots
  and music. Its release is 425 MB, for every platform; only its game data is
  kept, its pk3s (390 MB) but `pak2-players-mature.pk3`, which puts more
  revealing models of some of its characters in place of its own. A game reads
  of it only what it shows: its menus some 23 MB, an arena some 50 MB more.

## Play

Each game's card on the Games page has its title art, read out of its paks, and
under its title whether it is a Quake, a Quake II or a Quake III game, its size
and whether it has music (a Quake III game's music is in its pk3s, so its card
says how many arenas it has instead). A Quake III game's title art is the
picture its menus show of one of its arenas. Choose one to open its page, `/games/quake/<game>`, and **Play**
to play it. **Play on a map**, in the page's header, starts the game on the map
you choose instead, without its demos and menus.

Click the game to give it the mouse and the keyboard: the browser hides the
pointer and the mouse turns and looks, as players have played since (`+mlook`
in Quake, free look in Quake II). The left button fires and the wheel changes
weapon, up to the next and down to the one before, in all three games; the right
button walks forward in Quake and Quake II, and zooms in Quake III, as long as it
is held, to aim the railgun. WASD or the arrows move, Space jumps, Shift runs,
Alt strafes, Escape opens the game's menu, and the key under Escape (`` ` ``)
its console. While the game has the
mouse or the focus it takes its keys before EiN does, Alt+letter included. Quit
in the game's menu leaves the page as it was before **Play**.

Where a mouse and keyboard play and the page is wide enough, its header shows
your keys: the ones you move, jump and run with, what the mouse's buttons and
wheel do, the menu's and the console's keys, and F11, which is also the
fullscreen button there. **⋮** > **Keys** shows them on any width. They are the
game's own binds, read from your settings and shown again as the game writes
them; you change them in the game: **Options** > **Customize controls** in
Quake and Quake II, **Setup** > **Controls** in Quake III. Each of the three
has the next and the previous weapon there, and its options turn the crosshair
on and off (**Options** > **Crosshair** in Quake, **crosshair** in Quake II,
**Setup** > **Game Options** in Quake III).

On a touch screen the game is shown fullscreen in landscape, with its controls
beside it. On the left, a joystick walks forward and back and turns, slowly near
its middle and faster the further out, and its up and down move through the
game's menus; a tap in its middle uses in Quake II and Quake III (the item
chosen in the inventory in Quake II, the one carried in Quake III). **Menu**
over it is Escape, and **OK** is Enter, which chooses in the menus. On the right
a slider looks up and down, faster the further from its middle, and levels the
view again when let go; slid a little left it jumps, right it fires. **Weapon**
above it takes the next weapon, and **Run** below it runs until tapped again;
it says **Walk** in Quake II and Quake III while you always run, since it walks
then. Each control presses the key your settings bind to its action, so they
follow the keys you change in the game; the joystick's up and down are the
arrows while they walk, as each game binds them at first. A finger dragged over
the game looks: across the frame turns about half a turn. Quake III's menus are
worked with the joystick and **OK**; a drag moves their pointer too, but a tap
chooses nothing.

In the page, the mouse is yours while the game's menu or console is up, and
the game's again when you close it. If the browser does not hand the mouse back
then (Chrome does not after you let it go with Escape), click the game. Quake
III's menus have a pointer of their own, which the mouse moves, so there the
game keeps the mouse in its menus too; only its console, and a map loading,
give it back.

Fullscreen is in the game's video menu: **Options** > **Video Options** >
**Fullscreen** in Quake, **Video** > **fullscreen** and **apply** in Quake II,
**Setup** > **System** > **Fullscreen** and **Accept** in Quake III.
F11, or the button in the page's header, turns it on and off as well. In
fullscreen the game keeps the mouse, and Escape only opens and closes its menu;
turn fullscreen off in the menu, press F11, or quit the game to leave. A game
always starts in the page, since a browser goes fullscreen only when you press
a key or click. That Escape stays the game's takes Chrome or Edge, with EiN's
address starting `https://` (or on the computer EiN runs on), where holding
Escape still leaves fullscreen; elsewhere, and in Firefox and Safari, Escape
leaves fullscreen, and the game carries on in the page with its menu open. The
header's other buttons turn the sound off and on.

A player who has played before starts with their own settings: the game's
**Options** and the keys bound in its controls menu are kept (below), and the
WASD keys, free look, always run and the crosshair are only the first settings
of a player who has none yet. The wheel is the weapons' too for a player whose
settings leave it unbound, or bound the other way round, as Quake III's own
defaults have it, and the right button walks forward, or zooms in Quake III, for
a player whose settings leave it unbound or strafing, as Quake III's own defaults
have it; a right button bound to anything else is the player's own choice, which
**Setup** > **Controls** > **Look** > **zoom view** changes in Quake III. Until
you choose a name in the game's **Multiplayer** menu, you play under your
account's.

The game's frame is 1280 by 720 in Quake and Quake II, and 1920 by 1080 in
Quake III, until you choose another size, which the game keeps; a player who has
played before keeps the size they had. In Quake, **Options** > **Video Options**
lists the modes, from 320 by 240 up to 1920 by 1200, 4:3 and widescreen (16:9
and 16:10); **Enter** sets the one under the cursor. A wider frame sees more at
its sides, not less above and below. The console's `vid_width` and `vid_height`
set any size up to 1920 by 1200. In Quake II, **Video** > **video mode** sets the
frame's size, from 320 by 240 up to 1920 by 1200, or **auto**, the screen's, in
its pixels, but no wider than 1920, once you choose **apply**. The page shows
the frame at its shape. A larger frame takes more of the computer to draw.

Quake II draws with WebGL 2, the browser's 3D graphics, until you choose
otherwise: **Video** > **renderer** chooses **WebGL 2** or **Software**, Quake II's
own renderer, which draws as it did in 1997, and **apply** starts the game's
video again with it, where you are in the game; the game keeps your choice. A
browser that has no WebGL 2 draws with the software renderer, and its menu
offers only that. With WebGL 2 the textures are filtered trilinearly and
anisotropically, as sharp as the browser offers (16x on most), which **texture
filter** and **aniso filtering** change.

Quake draws with WebGL 2 unless the player chooses otherwise: **Options** >
**Video Options** > **Renderer** switches between **WebGL** and **Software**,
the original software renderer, at once and without leaving the game (the
console's `vid_renderer gl` or `soft`). The WebGL renderer draws as the
software renderer does, through Quake's palette and colormap, so the light falls
in its bands, the fullbright parts of the textures glow and the light reaches
twice a texture's own brightness, as it did on the software renderer and not
on GLQuake; the water, the slime, the lava and the sky move as they did there,
the view under water sways as it did there, at the frame's size, and the
particles are its squares. It draws more of the computer's graphics card and
less of its processor, each pixel in perspective, and its textures' smaller
mip levels farther than the software renderer chose them, per pixel rather than
per surface. **Filtering**, below it, chooses **Linear**, the first setting:
textures filtered between their mip levels (trilinear) and, on floors and walls
seen at a slant, along the slope too (`gl_texture_anisotropy`, 8 samples, 1 for
none), with smooth light, as GLQuake drew them but as bright as the software
renderer; or **Nearest**, the software renderer's look (`gl_filter linear` or
`nearest`).

Water is translucent in WebGL, half (`r_wateralpha 0.5`), and slime with it;
lava and teleporters are opaque (`r_slimealpha`, `r_lavaalpha` and
`r_telealpha`, each 0 to follow `r_wateralpha`, as QuakeSpasm has them; 1 is
opaque). id's maps were made for opaque water: their visibility treats water
as a wall, so through translucent water they would show the void and miss the
monsters behind it. On such a map the game sees through its liquids itself:
where a place sees a liquid's surface, it sees what is behind it as well
(`engine/watervis_ein.c`), and the server sends the monsters and items there, so
they are seen through the water too. A map made for translucent water is drawn
by its own visibility. What the monsters see is unchanged. `r_watervis 0` draws
only what the map's own visibility has. The software renderer draws the liquids
opaque.

Maps and mods made for QuakeSpasm play as they do there. The game speaks
FitzQuake's protocol 666, as QuakeSpasm does, with its larger limits (8192
entities, 4096 models, 2048 sounds, larger messages and more static entities),
and still id's protocol 15: id's demos play, and a game hosted here speaks 666
unless its console's `sv_protocol 15` asks for id's. BSP2 and 2PSB maps load,
and maps past the old limits of nodes and clipnodes, in both renderers. In
WebGL:

- **Fog**, from the map (its worldspawn's `fog`, "density red green blue"),
  the server or the console's `fog` command (`fog 0.05`, `fog 0.3 0.3 0.4`, or
  all four and a time to fade over), thicker with the distance. Nearest bands
  it in 16 steps, as the colormap bands the light (`gl_fogbands`, 0 for smooth).
  The sky takes `r_skyfog` (0.5) of its colour, or the map's own `skyfog`.
- **Skyboxes**, from the map's `sky` key, the server or the console's `sky
  <name>`: six pictures, `gfx/env/<name>rt.tga` (or `.pcx`) and `bk`, `lf`,
  `ft`, `up`, `dn`, in a pak or in the game's `gfx/env` folder. Without one the
  sky scrolls as before.
- **Translucent entities**: a door, a wall or a model whose `alpha` the map or
  the game gives is drawn as translucent, after the water; the map's
  `wateralpha`, `lavaalpha`, `slimealpha` and `telealpha` set its liquids'.

The software renderer draws none of these: no fog, the scrolling sky, and every
entity opaque.

The WebGL renderer blends the models' poses and the monsters' steps, as
QuakeSpasm does: a monster or a weapon between two of its frames moves
smoothly rather than in the server's tenths of a second (`r_lerpmodels`, 0 to
turn it off, and `r_lerpmove` for the monsters' steps); doors and lifts move
between the server's updates in either renderer, as they always have. A model whose frames
are flames (`r_nolerp_list`), a jump of a hundred units (a teleport or a
respawn), a muzzle's flash and a monster just come into view are not blended.
The software renderer draws the poses as they come.

A map with coloured light has it in WebGL: a `.lit` beside the map
(`maps/<map>.lit`, in a pak or in the game's `maps` folder), as QuakeSpasm reads
it; LibreQuake brings its own. The dynamic lights stay white. Linear filtering
lights each colour of the textures by its own light, as bright as the white
light is; Nearest lights each colour through the colormap at its own light, so
the light still falls in Quake's bands (`r_litpalette 1` puts the colour back on
the palette's nearest colour instead, as software engines with coloured light
did, at the cost of the light's own hue). The models take the light's colour
where they stand. A map without a `.lit` is lit white, as before; the shareware
episode reads no file outside its pak, so a `.lit` for it has to be in a pak. A browser without WebGL 2
draws with the software renderer, and the menu says **no WebGL**. The settings
are kept with the others.

In Quake III, **Setup** > **System** lists the modes by their shape: **Aspect
Ratio** chooses 4:3, 16:9 or 16:10, **Resolution** one of its sizes, from 640 by
480 up to 1920 by 1200, and **Accept** sets it, and **Fullscreen** with it. Its
**Graphics Settings**, from **Very High Quality** to **Fastest**, set the
detail, lighting and filtering, and leave the mode and fullscreen as they are.
The menus have no GL driver, GL extensions, colour depth or texture quality to
choose: the browser's WebGL has one of each. OpenArena's own menus are played
patched alike, with its flares and anisotropic filtering, but without its bloom,
which ioquake3 does not draw. The console's `r_mode -1` with `r_customwidth` and
`r_customheight` sets any size, and `r_mode -2` the size of the screen, in its
pixels, but no wider than 1920. Its menus and status bar are drawn to the
frame's size, as Quake III draws them.

Quake III Arena's and its demo's menus are ioquake3's, built from its source
with the engine (`assets/quake3-ui.pk3`), and OpenArena's are its own 0.8.8 menus
built from its source (`assets/openarena-ui.pk3`), each with the module's changes
to **Setup** > **System**; the rest of each game's code is its own. id's whole
game's menus are the same as its 1.32 point release's, whose source id published
and ioquake3 carries on.

In Quake, the menus, the status bar and the console keep about the
size they have at 640 by 480 on any frame: each of their pixels is a block of the frame's, 2 by 2 at
720 to 1080 lines, 3 by 3 at 1200, so they stay sharp. The console's `vid_scale`
sets the block's size instead (`vid_scale 3` makes them larger at 1080 lines);
`vid_scale 0` goes back to the frame's. In Quake II they are drawn alike, at
**auto** of **Video** > **ui scale**, 2 by 2 at 720 lines and 3 by 3 at 1080,
which sets another size too.

## Play together

Playing together is in the game's page's header, beside the sound and full
screen. **Start server** starts a server of the game that everyone here can play
on: choose the map, deathmatch (everyone against everyone) or cooperative
(together against the monsters), and how many may play, from 2 to 16, and for a
Quake II game, or a Quake or Quake III deathmatch, its bots (below). A Quake
III game is hosted as a deathmatch, its free for all; it has no cooperative
game. A deathmatch ends when a player reaches its frag limit, 20 unless its host
says otherwise, or when its time limit runs out, none unless its host sets one;
0 is no limit. The scores are shown, and the next map begins: in Quake II and
Quake III the same map again, in Quake the map its exit leads to, the start map
for a deathmatch map without one. While it
runs, **Play** enters the game on it, for everyone here who has the game, and
says whose server it is and who plays; the one who started it, or an
administrator, has **Stop server**, which drops everyone in it. A server nobody
has played on for five minutes stops by itself.

The game's own **Multiplayer** menu sets who you are in a game: your name, and
your colours in Quake or your model and skin in Quake II (**player setup**,
beside the keys you play together with). It also finds the servers of the game
that run here, as on a home network: in Quake, **Join a Game** searches for
them at once and lists them, **Space** searches again; in Quake II, **join network server** > **refresh server list**;
in Quake III, the server browser's **LAN** list. Each is at an address of its
own, `10.66.1.1` and on, which `connect` in the console takes as well. Starting
a server is the page's: a server started in the game would run in your browser,
where nobody else reaches it, so Quake's **New Game** is passed over and Quake
II's **start network server** is not there. In Quake III, **Setup** >
**Player** sets your name and model; a server its **Multiplayer** menu starts
runs in your browser, where nobody else reaches it. Its **Single Player**
arenas, against bots, are played in the browser, as any game on your own.

A Quake III server starts with bots when **Start server** turns on **Bots**,
at a **Skill** from **Easy** to **Nightmare**, the game's own five, and **Fill
up to** as many as you choose: the game's own code adds a bot every ten seconds
while fewer play, you among them, and takes one out while more do, so each
gives up its place as someone joins. It keeps one place free for a person, so
a game filled up to as many as it is for has one place more, which only a bot
takes.

On a Quake III server, anyone who plays on it adds bots to it, as the one who
starts a game in their own browser does: Escape opens the game's menu, **Add
Bots** lists the game's bots, with their **Skill**, from **I Can Win** to
**Nightmare!**, and **Accept** adds the bot chosen, once each time it is
pressed; **Remove Bots** lists the bots playing, and **Delete** takes the one
chosen out of the game. Each bot takes one of the places the server was started
with, so a server for 4 has room for 3 bots beside its first player, and the
game says so when there is no room for another; a person who joins a game
whose every place is taken takes a bot's. The bots play on the server, in
EiN, with the routes their arena brings (its `.aas`); a map without them has no
bots. Bots are not players: a server only bots play on still stops when nobody
has played on it for five minutes.

A Quake II game has bots too, Quake III's, which play Quake II's weapons and
items as its own bots play Quake III's, in a deathmatch and in a cooperative
game. **Start server** turns on
**Bots**, at a **Skill** from **Easy** to **Nightmare**, and **Fill up to** as
many as you choose: bots take the places nobody has until that many play, you
among them, and each gives up its place as someone joins. In the game, Escape >
**Multiplayer** > **bots** adds one: the **bot**, by name or **any**, its
**skill**, then **add bot**; **playing** lists the bots in the game, and
**remove bot** takes the one chosen out. Anyone who plays on the server may.
Each bot takes one of the places the server was started with, and a person who
joins a game whose every place is taken takes a bot's.

In a deathmatch the bots go for the items they want and fight everyone. In a
cooperative game they fight the monsters, and each follows the person nearest
it: it goes to them when they are off or out of sight, waits beside them
looking where they look, and picks up what lies near. It holds its fire when a
player is in the way, or would be caught by its rocket's blast, and it never
takes a level's exit: the level ends when a person does, and the bots go on to
the next with everyone, keeping what they carry, as people do. Either way the
bots ride the jump pads, Quake II's lifts and pushes (`trigger_push`), and the
trains and lifts that run on their own (`func_train`): a bot waits beside a stop
for the train, steps on, and steps off at the stop it wants. A train that waits
for a button or a trigger to set it going they leave alone. They open the doors
on their way that do not open as they come: they press or shoot the button, or
walk into the trigger, that opens one, through relays and the locks of keys
they hold.

A Quake deathmatch has Quake III's bots as well, which play id's game code as
players do, its weapons, items and powerups, so a mission pack or a mod that
keeps id's has them too. **Start server** turns on **Bots** as for Quake II. In
the game, Escape > **Multiplayer** > **Bots** sets the **skill**; **add a bot**
adds one, the first of the game's sixteen who is not playing, and **remove a
bot** takes out the last one added. In the console, `addbot <name> [skill]`
adds one by name and `removebot <name>` takes that one out. Anyone who plays on
the server may. Each bot takes one of the places the server was started with,
and a person who joins a game whose every place is taken takes a bot's. They go
for the items they want, fight everyone and ride the pushes (`trigger_push`);
they open no doors, and a cooperative game has no bots.

The bots of Quake and Quake II go by a map's areas, which Quake III's map
compiler, bspc, makes from it the first time the map is played
(`assets/bspc.wasm`), in a second or ten for id's maps and a minute or more for
the largest of Quake's BSP2 maps, and which are kept in the module's data
folder, `/var/lib/games/quake/bots/<game>`, under the map's name, as they are
made again when they are gone; the routes between them are worked out as the
map loads, in under a second. The hosted map's are made before its server
starts; those of the maps its levels' exits lead to are made one at a time
while it runs, nearest first, so a game reaching a map whose areas are still
being made has its bots wait for them, as long as bspc may take. A map bspc
makes no areas of, or none within a minute and a half, has no bots.

The game's server runs on EiN, not in anyone's browser: the module's
`quake-server` service runs each hosted game as Quake's, Quake II's or Quake
III's dedicated server, built for it beside the game (`assets/quake-server.wasm`,
`assets/quake2-server.wasm`, `assets/quake3-server.wasm`), in a worker of EiN's
own, so a slow frame never holds up EiN. A Quake III server is given only what
it reads of the game's pk3s, its arenas and their bots' routes, its game code,
scripts and bots, so it holds a fraction of the game; its pk3s are then not its
players', so it asks for none of them (`sv_pure 0`), and each player plays with
their own copy of the game. Its players see a warning that they lack its pk3s,
which they may pass over. The games module's `GameServers` does the rest: it listens on each
game's socket node, seats each connection under its account's name (`visitor`
for a share link's) at a fake address (10.66.0.2 and on), which a page reloaded
gets again, and carries the game's datagrams both ways. To a player each server
is at an address of its own, 10.66.1.1 and on; the game connects to it as to
any other server, and its search for local games, a broadcast, reaches them all. The server is
given the game's maps beside its paks too, so a map dropped on the Games page
can be hosted. A page in a hidden tab stops the game, as it always has: the
player stands still in the game, and the server drops them after a while
(Quake II's after two minutes, Quake's after five).

An administrator starts the service with `service start quake-server`; it runs
until it is stopped. The hosted games are in each game's `.servers`, which the
games module links to `/var/lib/games/servers/<game>`, a folder each with its
`server.json` and its `socket`; the service
empties them when it starts, since no game outlives it.

### Someone without an account

**⋮** > **Share** on a game's page makes a link to the game that you send to
someone without an account here: they open it in their browser and play the
game, alone or on a server of it that runs here, under the name they give in the
game. Nothing of theirs is kept. It is the games module's share link (its
documentation has the rest); `quake-games <path>` lists the game at that path
in `/archive/games` alone, which is all they read.

### In the terminal

The games module's commands host, list, join and stop the games, of this module
as of any other; a game is the module's name and the game's id, its node's name
in `/archive/games`:

| Command                                                                                          | What it does                                                                                                                                                                                                                                              |
| ------------------------------------------------------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `games-host quake <game> [map] [--max N] [--mode M] [--bots S --fill F] [--frags N --minutes T]` | Hosts a game (`--mode deathmatch` or `coop`) and prints its id once its server runs; a game with bots of skill `S`, 1 to 5, until `F` play; a deathmatch ends at `N` frags (20 when not given) or after `T` minutes (none when not given), 0 for no limit |
| `games-servers [--module quake]`                                                                 | Lists the hosted games, with who plays in each                                                                                                                                                                                                            |
| `games-join <id>`, `games-stop <id>`                                                             | The way into a game, and stopping it                                                                                                                                                                                                                      |

The game's own console works as well: `status`, `say`, `kill`, and on a Quake
III server `addbot <name> [skill]` and `removebot <player number>`, which its
**Add Bots** and **Remove Bots** send; on a Quake II server `cmd addbot
[name] [skill]` and `cmd removebot <name>`, which its **bots** menu sends; on a
Quake deathmatch `addbot [name] [skill]` and `removebot [name]`, which its
**Bots** menu sends, the last one added without a name.

## Saved games and settings

The game's **Save** and **Load** keep your games in your home, in
`~/.games/quake/<game>/`, one folder for each game you play, so a save is loaded only
into the game it was made in and nobody else sees it. Beside them is
`config.cfg`, the game's settings and key bindings, written each time you close
the game's menu or console, where they change, when you quit the game, and when
you go to another page of EiN's.

- Quake's slots are a file each, `s0.sav` to `s11.sav`, as Quake writes them.
- Quake II's are a folder each, `save/<slot>/`, as Quake II writes them: the
  game's `server.ssv` and `game.ssv`, and a `.sav` and a `.sv2` for each level
  of the unit you have been to. `save/save0` is the save Quake II makes itself
  when a new unit starts. A slot saved again replaces all of what was kept of
  it. A save holds the game code's own places in the engine, so one made with
  an earlier release of this module's Quake II may not load into a later one.

- Quake III keeps no saved games, only its settings, `q3config.cfg`, written
  whenever they change.

Without an account, saves and settings last only as long as the page.

## On a dashboard

With EiN's Dashboards module, add the **Quake** card to a dashboard and choose
its game, one of those installed. The card plays the game as it does when nobody plays: the demos
recorded in its paks, one after the other. It makes no sound and takes no keys.
Quake III plays no demos when nobody plays, so its card shows its main menu.

## Add your own games

A game is a folder of paks, as Quake's `id1` and Quake II's `baseq2` are:
`pak0.pak`, and `pak1.pak` and on when it has them. Drag the folder from your
computer and drop it anywhere on the Games page; it becomes a game of its own in
`/archive/games`, named as the folder (`id1`), its paks and all uploaded into
it, and appears as a card.

The Games page's **?** (**How to add games**) says the same in short: which
folders, files and music the module takes (`etc/games.d/help.md`).

The Games page knows what else of a game's is dropped on it, and asks which game
it goes into when more than one could take it:

- a Quake map (a `.bsp` of Quake's) into a Quake game's `maps/` folder, a
  Quake II map into a Quake II game's, and a Quake III map into a Quake III
  game's. **Play on a map** and **Start server**
  then offer it. Quake's shareware episode plays only the maps in its paks, so
  give a map to the whole game or to LibreQuake.
- another pak, `pak1.pak` and on, into a game.
- a pk3 into a Quake III game: a map someone made comes as one, with its
  textures and levelshot, and Quake III loads every pk3 in the game.
- a folder called `music` into a game (below).

Which engine plays it, the paks say: a game of pk3s and no `pak0.pak` is a
Quake III game; a game whose paks have Quake II's pictures (`pics/`), wall
textures (`.wal`), models (`.md2`) or players' skins (`players/`) is a Quake II
game, and any other a Quake one.

- id's whole Quake: drop the `id1` folder of your Quake 1.06. The list calls a
  game with id's `pak0.pak` and a `pak1.pak` **Quake**.
- To make the shareware episode the whole game, drop the whole game's `pak1.pak`
  on the Games page and choose the shareware episode: id's `pak0.pak` is the same
  in both.
- id's whole Quake II: drop the `baseq2` folder of your Quake II, 3.20 or
  later. The list calls a Quake II game with the map `base1` **Quake II**. Its
  single-player game is played; the mission packs, and mods with game code of
  their own (a `gamex86.dll`), are not yet.
- id's whole Quake III Arena: drop the `baseq3` folder of your Quake III Arena,
  with `pak0.pk3` and the 1.32 point release's `pak1.pk3` to `pak8.pk3`. The
  list calls a Quake III game with the arena `q3dm0` **Quake III Arena**. It
  asks for no CD key: the key was only ever checked by id's servers, which a
  game here never reaches. Its mission pack, Team Arena, is not played yet.
- A game of its own for Quake 3's engine, as OpenArena is: drop the folder of
  its pk3s. It is played in a folder named as its own, as ioquake3 plays a game
  that is not id's.

## Add the music

Quake III plays its music from files in its pk3s, so it needs nothing here.
Quake and Quake II played their music from the CD's audio tracks. To play the
CD's music, or any other, with a game, put the tracks in a `music` folder in the
game, `/archive/games/<game>/music`: drop the folder on the Games page
and choose the game, or copy it there with EiN's files or `scp`. Ogg, MP3, or
whatever else the browser plays. The game's card then says **music**. A game without its own music plays none: the
shareware episode and Quake II's demo have none until you add it.

A track is known by the number its file's name starts with, after `track` or
not: `track02.ogg`, `02 - Quake.mp3`, `Track 2.mp3`. The games ask for the
CD's numbers, on which track 1 was the game's data and the music runs from 2 on;
a rip numbered from 1 skipped the data track, so when a folder has a track 1,
each of its tracks plays as the CD's one on. Rename a file whose name starts
otherwise, the artist's name say, in EiN's file browser.

Mods that need a game under them (`-game` in Quake, `game` in Quake II) are not
played yet.

Each game is a game node of its own in `/archive/games`, so everyone with an
account plays the same ones and may add to them, and they stay when the module
is updated or installed again; EiN's media pipelines leave them alone, music and
all. What is known of a game the module knows, its title, year, developer and
publisher, is kept on its node, which search finds it by. **Delete
game**, in the ⋮ menu of the game's page, deletes it for everyone; one of the
free ones is offered again once it is gone.

In EiN's terminal, `quake-games` lists the games with their titles, engines,
paks, maps and music, and the free ones not fetched yet; `games-list` lists them
with every other game module's. `games-fetch quake` with `shareware`,
`quake2-demo`, `librequake`, `quake3-demo` or `openarena` fetches one of the free
ones, as **Fetch** does, as the module's drop-in offers them (`offers`); it
downloads and unpacks the release in a hidden folder in `/var/lib/games`, which
it removes once the game is in its node. Quake III's demo,
a shell script with a tar after it, it hands to `quake-fetch`.

## Sound

The sound effects are each game's own mixer, id's `snd_dma.c` and `snd_mix.c`,
painting a ring of samples ahead of where the page plays it, as it painted a
sound card's DMA buffer; Web Audio plays the ring. The games played their music
from the CD's audio tracks; here the page plays the game's file for the track
the game asks for. Quake III's mixer mixes its music too, from the Ogg Vorbis
files in its pk3s, into the same ring. The browser plays the files itself (Ogg in Safari from 18.4).
Quake II's mix passes a limiter before it is cut to 16 bits, so sounds that pile up, as the
earthquake's rumble does, are turned down rather than distorted.
In Quake, **Options → Sound Volume** and **CD Music Volume** set the effects and
the music; in Quake II, **Options → effects volume** and **music volume** set
them, and **music** turns the music on and off.

## Layout

| Path                                                                              | What it is for                                                                                                                                                                                                                                                                                                                                |
| --------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `mod.json`                                                                        | The manifest: the games module it needs, and the routes of a game's page and the dashboard card.                                                                                                                                                                                                                                              |
| `setup.sh`                                                                        | Run at each setup: moves the games of an installation that kept them in `/groups/users/quake` into `/archive/games`, once.                                                                                                                                                                                                                    |
| `etc/games.d/games.json`                                                          | What the games module knows of the module: its title, icon and route, its list and fetch commands, the free games it offers, the files it takes when dropped, and how its games are played together.                                                                                                                                          |
| `etc/games.d/help.md`                                                             | How to add games, their music and maps, which the Games page's **?** shows.                                                                                                                                                                                                                                                                   |
| `ui/pages/game.tsx`                                                               | A game's page, `/games/quake/<game>`: the games module's page for a game, with the module's adapter.                                                                                                                                                                                                                                          |
| `ui/cards/demo.tsx`                                                               | The dashboard card, offered in `etc/dashboard.d/cards.json`: the games module's demo card, a game running its demos.                                                                                                                                                                                                                          |
| `ui/adapter.ts`                                                                   | The adapter the games module plays the games with: lists them, starts one, maps the keys, the mouse and the wheel, and names the saves kept.                                                                                                                                                                                                  |
| `ui/quake/engine.ts`, `ui/quake/quake3.ts`                                        | Start Quake and Quake II, and Quake III, in the engine worker with the games module's `startWorkerGame`: what each is given, its command line and its keys; Quake III's the characters they type too.                                                                                                                                         |
| `ui/quake/typing.ts`                                                              | The keys of Yamagi Quake II and Quake III, with the characters they type for the console and the menus' fields.                                                                                                                                                                                                                               |
| `ui/quake/files.ts`                                                               | The engines' builds in `assets/`, and a game's paks, read as the engine asks, and the files beside them, fetched whole.                                                                                                                                                                                                                       |
| `ui/quake/engine-worker.ts`, `ui/quake/start.ts`                                  | The worker every engine runs in (`ui.workers` in `mod.json`), on the games module's `serveEngine`: each engine's start call, its frame from WebGL or from its memory, its sound and its input; and what the page starts it with.                                                                                                              |
| `ui/quake/keys.ts`                                                                | Browser key codes and mouse buttons to Quake's, and to Quake III's, which are Yamagi Quake II's too, with the characters they type; a bind's key's code, the touch controls' for the mouse too.                                                                                                                                               |
| `ui/quake/binds.ts`                                                               | The player's binds in config.cfg and q3config.cfg, the binds of a player who has none yet, and the binds every game shares: the wheel's and the right button's.                                                                                                                                                                               |
| `ui/quake/touch.ts`                                                               | The touch controls beside the game on a touch screen, each pressing the player's key for its action, and how far a finger dragged over the game looks.                                                                                                                                                                                        |
| `ui/quake/players.ts`                                                             | Quake III's players' models and sounds, found in the game's pk3s and fetched in the background as the engine names them.                                                                                                                                                                                                                      |
| `ui/quake/pad.tsx`                                                                | The keys' drawing the games page shows: the player's binds on the keyboard and the mouse.                                                                                                                                                                                                                                                     |
| `bin/quake-games`                                                                 | Lists the games with their titles, engines, title art, paks, maps and music, and the free ones not fetched yet, for the Games page, a game's page and the card's choice of game.                                                                                                                                                              |
| `lib/games.ts`, `lib/api.ts`                                                      | Which engine plays a game, its maps and music, the games known by name, the free games offered, and the shape `quake-games` answers in.                                                                                                                                                                                                       |
| `lib/catalog.ts`                                                                  | Reads Quake's game nodes: each game's paks, the files beside them, and what `quake-games` says of it.                                                                                                                                                                                                                                         |
| `lib/cover.ts`                                                                    | Decodes a game's title art out of its console background, Quake's with its palette, Quake II's a PCX, reading only those, as a PNG, and a Quake 3 game's levelshot, as the game's `coverPhoto`.                                                                                                                                               |
| `lib/paks.ts`                                                                     | Reads a pak's header and directory and the files in it, and packs a pak.                                                                                                                                                                                                                                                                      |
| `lib/pk3.ts`                                                                      | Reads a pk3's central directory and the files in it, and trims a pk3 to the files a Quake III server reads.                                                                                                                                                                                                                                   |
| `bin/quake-fetch`                                                                 | Fetches Quake III Arena's demo as a game of its own for `games-fetch`, which fetches the other free games itself.                                                                                                                                                                                                                             |
| `bin/quake-server`, `services/quake-server/`                                      | The service that runs the hosted games with the games module's `GameServers`: `lib/server.ts` runs each server in a worker of its own with the games module's `startWasmServer`.                                                                                                                                                              |
| `lib/bspc.ts`, `lib/bspc-worker.ts`                                               | A Quake or Quake II map's areas for its bots, made by bspc in a worker of its own the first time the map is played, and kept in `/var/lib/games/quake/bots`; a running server is given those of the maps its levels' exits lead to.                                                                                                           |
| `engine/quakegeneric_ein.c`                                                       | quakegeneric's platform layer for the page: the frame, keys, mouse, start-up, and whether a menu is up and the frame fullscreen.                                                                                                                                                                                                              |
| `engine/gl_main.c`                                                                | Quake's WebGL 2 renderer: the context on the worker's canvas, the view, and the last pass with the 2D, the shifts and the gamma.                                                                                                                                                                                                              |
| `engine/gl_world.c`                                                               | The WebGL renderer's world and brush models: their surfaces, lightmaps, water and sky.                                                                                                                                                                                                                                                        |
| `engine/gl_models.c`                                                              | The WebGL renderer's alias models, sprites and particles.                                                                                                                                                                                                                                                                                     |
| `engine/gl_shaders.c`                                                             | The WebGL renderer's GLSL ES 3.00 shaders. `engine/gl_null.c` is the dedicated server's, which draws nothing.                                                                                                                                                                                                                                 |
| `engine/gl_sky.c`                                                                 | The WebGL renderer's skyboxes and fog, and the map's liquid alphas.                                                                                                                                                                                                                                                                           |
| `engine/watervis_ein.c`                                                           | What a leaf sees through liquids on a map vised as if they were walls, for translucent water.                                                                                                                                                                                                                                                 |
| `engine/sys_ein.c`                                                                | The system driver: files, the clock, and Quit and errors that end the game.                                                                                                                                                                                                                                                                   |
| `engine/snd_ein.c`                                                                | The sound card: the ring Quake's mixer paints, handed to the page.                                                                                                                                                                                                                                                                            |
| `engine/cd_ein.c`                                                                 | The CD player: tracks and their volume, handed to the page.                                                                                                                                                                                                                                                                                   |
| `engine/Containerfile`                                                            | Quake's build: pinned emsdk image, quakegeneric commit and id's Quake source, for the sound.                                                                                                                                                                                                                                                  |
| `engine/resolution.patch`                                                         | Makes the frame's size the mode the player chooses, up to the build's, with Video Options, which also sets fullscreen, and a field of view as wide as the frame.                                                                                                                                                                              |
| `engine/scale.patch`                                                              | Draws the menus, the status bar and the console at a scale of the frame's height, so they keep their size.                                                                                                                                                                                                                                    |
| `engine/files.patch`                                                              | Tells the page when Quake has saved a game or written its settings, so it can keep them.                                                                                                                                                                                                                                                      |
| `engine/webgl.patch`                                                              | Hands the view, a new map and the particles to the WebGL renderer while it draws, and puts the renderer and its filtering in Video Options.                                                                                                                                                                                                   |
| `engine/watervis.patch`                                                           | Has the server send what a player sees through liquids too (`engine/watervis_ein.c`).                                                                                                                                                                                                                                                         |
| `engine/lerp.patch`                                                               | Keeps on each entity what the WebGL renderer blends its poses and moves with.                                                                                                                                                                                                                                                                 |
| `engine/protocol.patch`                                                           | FitzQuake's protocol 666 beside id's 15, with QuakeSpasm's larger limits.                                                                                                                                                                                                                                                                     |
| `engine/bsp2.patch`                                                               | BSP2 and 2PSB maps, and maps past the old node and clipnode limits.                                                                                                                                                                                                                                                                           |
| `engine/long-strings.patch`                                                       | Saves strings longer than 256 bytes, as LibreQuake's are, instead of overrunning the buffer they were written into.                                                                                                                                                                                                                           |
| `engine/net_ein.c`, `engine/connect.patch`                                        | Quake's network: the loopback, and id's datagram driver over the page's or the worker's; connecting without waiting in a loop for answers.                                                                                                                                                                                                    |
| `engine/controls.patch`                                                           | Puts the previous weapon (`impulse 12`) beside the next in Customize controls, and a Crosshair line in Options.                                                                                                                                                                                                                               |
| `engine/menu.patch`                                                               | Makes the main menu's Multiplayer the player's setup, without the menu of joining and starting a game, which the page does.                                                                                                                                                                                                                   |
| `engine/server_ein.c`, `engine/build.sh`                                          | Quake's dedicated server's platform layer, and the build of the game and the server.                                                                                                                                                                                                                                                          |
| `engine/bots.patch`                                                               | Seats a bot as a client with no connection, begins bots on a new map, moves them by their bots' commands, leaves them out of what is sent, gives a person a bot's place in a full game; `addbot` and `removebot`; the Multiplayer menu's **Bots**.                                                                                            |
| `engine/bots/`                                                                    | The bots in Quake's server: `bot_main.c` sets botlib up, works out a map's routes, seats and drops bots and turns their input into commands; `bot_ai.c` is how they play, Quake III's AI trimmed to Quake's deathmatch.                                                                                                                       |
| `engine/botfiles/`                                                                | The bots' own files, in Quake's terms, after OpenArena's: the items and weapons, the weights they choose them by, and each bot's character.                                                                                                                                                                                                   |
| `engine/quake2/quake2_ein.c`                                                      | Yamagi Quake II's entry for the page: start-up, a frame a tick, keys and the characters they type, and whether a menu is up and the frame fullscreen.                                                                                                                                                                                         |
| `engine/quake2/glimp_ein.c`, `engine/quake2/gl3_ein.c`                            | Quake II's video: the WebGL 2 context its OpenGL ES 3 renderer draws with, the software renderer's frame, the mode's size or the screen's.                                                                                                                                                                                                    |
| `engine/quake2/input_ein.c`                                                       | The mouse's movement, which looks as the game's own input makes it; no gamepad.                                                                                                                                                                                                                                                               |
| `engine/quake2/ogg_ein.c`                                                         | The music: tracks and their volume, handed to the page; sound effects kept as Ogg Vorbis, decoded.                                                                                                                                                                                                                                            |
| `engine/quake2/hunk_ein.c`                                                        | The renderers' model memory, without the mmap WebAssembly has no use for.                                                                                                                                                                                                                                                                     |
| `engine/quake2/Containerfile`                                                     | Quake II's build: pinned emsdk image, Yamagi Quake II commit, and the ioquake3 and bspc commits its bots are built from.                                                                                                                                                                                                                      |
| `engine/quake2/main.patch`                                                        | Sets the game up and returns, and runs a frame each time the page asks (`Qcommon_Tick`), rather than looping.                                                                                                                                                                                                                                 |
| `engine/quake2/system.patch`                                                      | Calls the game code linked in rather than loading `game.so`, without a server's console input or a binary's folder.                                                                                                                                                                                                                           |
| `engine/quake2/renderers.patch`                                                   | Starts the renderers linked in, WebGL 2 by default and software without it, rather than loading `ref_*.so`; fullscreen takes no video restart.                                                                                                                                                                                                |
| `engine/quake2/soft.patch`                                                        | Hands the software renderer's frame to the platform layer rather than to SDL.                                                                                                                                                                                                                                                                 |
| `engine/quake2/sound.patch`                                                       | Mixes the sound into a ring the page plays, at the page's rate, rather than one SDL plays, through a limiter.                                                                                                                                                                                                                                 |
| `engine/quake2/files.patch`                                                       | Tells the page when Quake II has saved a game or written its settings, so it can keep them.                                                                                                                                                                                                                                                   |
| `engine/quake2/menu.patch`                                                        | Makes the Multiplayer menu the player's setup and keys, without the menus of joining and starting a server, which the page does; the Options menu's music is the page's.                                                                                                                                                                      |
| `engine/quake2/video.patch`                                                       | Makes the Video menu the page's: the two renderers, modes up to 1920 by 1200, fullscreen yes or no, no vertical sync or multisampling.                                                                                                                                                                                                        |
| `engine/quake2/signatures.patch`                                                  | Declares the speed meter's `GetPlayerSpeed` as it is defined, which WebAssembly holds it to.                                                                                                                                                                                                                                                  |
| `engine/quake2/bots.patch`                                                        | Seats a bot as a client nothing is sent to, gives a person a bot's place in a full game, begins bots on a new map once a level come back to is read, leaves them out of who plays and out of a level's exits; calls the bots from the server's game code; the Multiplayer menu's **bots**; a player heard before seen in their own voice.     |
| `engine/quake2/bots/`                                                             | The bots in the server's game code: `bot_main.c` sets botlib up, works out a map's routes, seats and drops bots and turns their input into commands; `bot_ai.c` is how they play, Quake III's AI trimmed to Quake II's deathmatch and cooperative game, with its doors' buttons and triggers.                                                 |
| `engine/quake2/botfiles/`                                                         | The bots' own files, in Quake II's terms, after OpenArena's: the items and weapons, the weights they choose them by, and each bot's character.                                                                                                                                                                                                |
| `engine/quake2/botlib_ein.c`, `engine/quake2/botlib.patch`                        | What botlib takes of Quake III's engine, in Quake's server too; the map's player size, Quake II's teleporters and its jump pads, Quake's too, trains ridden from stop to stop, nothing the game leaves out of a deathmatch or of its skill, routes worked out as a map loads and saved nowhere, entity links kept across maps, no chat files. |
| `engine/quake2/bspc.patch`                                                        | Builds bspc with a compiler of today's, for WebAssembly.                                                                                                                                                                                                                                                                                      |
| `engine/quake2/net_ein.c`, `engine/quake2/server_ein.c`, `engine/quake2/build.sh` | Quake II's network, its dedicated server's platform layer, and the build of the game, with its game code and two renderers, and the server.                                                                                                                                                                                                   |
| `engine/quake3/quake3_ein.c`                                                      | ioquake3's platform layer for the page: start-up, a frame a tick, keys, characters, the mouse, whether the console is up and the frame fullscreen, and the players' models to fetch ahead.                                                                                                                                                    |
| `engine/quake3/glimp_ein.c`                                                       | Quake III's OpenGL: a WebGL 2 context on the page's canvas for the OpenGL 2 renderer, at the video mode's size or the screen's, and the modes the menus list.                                                                                                                                                                                 |
| `engine/quake3/snd_ein.c`, `engine/quake3/net_ein.c`                              | Quake III's sound card, as Quake's, and its network over the page's or the worker's.                                                                                                                                                                                                                                                          |
| `engine/quake3/server_ein.c`, `engine/quake3/build.sh`                            | Quake III's dedicated server's platform layer, and the build of the game and the server.                                                                                                                                                                                                                                                      |
| `engine/quake3/Containerfile`                                                     | Quake III's build: pinned emsdk image and ioquake3 commit.                                                                                                                                                                                                                                                                                    |
| `engine/quake3/main.patch`                                                        | Makes the system layer's main `Sys_Main`, which sets the game up and returns, without SDL.                                                                                                                                                                                                                                                    |
| `engine/quake3/frame.patch`                                                       | Returns at once from a frame that is not due yet, rather than waiting for its time.                                                                                                                                                                                                                                                           |
| `engine/quake3/config.patch`                                                      | Tells the page when Quake III has written its settings, so it can keep them.                                                                                                                                                                                                                                                                  |
| `engine/quake3/cdkey.patch`                                                       | Asks no game for a CD key, which only id's servers checked, and drops CD Key from the menus' Setup.                                                                                                                                                                                                                                           |
| `engine/quake3/truncate.patch`                                                    | Makes a QVM's cast of a float to an int truncate, as C's does, where ioquake3's interpreter rounded it off x86.                                                                                                                                                                                                                               |
| `engine/quake3/graphics.patch`                                                    | Makes ioquake3's Setup > System the page's: the modes the engine offers, no driver, extensions, colour depth or texture bits, presets that leave the mode and fullscreen.                                                                                                                                                                     |
| `engine/quake3/openarena-graphics.patch`                                          | The same for OpenArena 0.8.8's Setup > System, without its bloom too.                                                                                                                                                                                                                                                                         |
| `engine/quake3/bots.patch`                                                        | Has the dedicated server take a player's `addbot` and `removebot`, and the in-game menu's Add Bots and Remove Bots send them on a server EiN hosts, rather than greyed out.                                                                                                                                                                   |
| `engine/quake3/openarena-bots.patch`                                              | The same for OpenArena 0.8.8's in-game menu.                                                                                                                                                                                                                                                                                                  |
| `engine/quake3/players.patch`                                                     | Hands the platform layer each config string the server sends, a player's for their model to be fetched, and holds back the game's loading the players' models it put off while they are fetched.                                                                                                                                              |
| `engine/quake3/qvms.sh`                                                           | Compiles the menus and game code the module brings to QVMs with ioquake3's compiler and packs them.                                                                                                                                                                                                                                           |
| `assets/icon.svg`                                                                 | The Q of Quake, drawn for the module: its icon on the Games page and the dashboard card's, filled with the text colour.                                                                                                                                                                                                                       |
| `assets/quake.js`, `assets/quake.wasm`, `assets/quake2.js`, `assets/quake2.wasm`  | The built engines, committed, since a module is installed as its repository stands. `assets/quake-build.txt` and `assets/quake2-build.txt` say what built them.                                                                                                                                                                               |
| `assets/quake3.js`, `assets/quake3.wasm`                                          | Quake III's built engine; `assets/quake3-build.txt` says what built it.                                                                                                                                                                                                                                                                       |
| `assets/quake3-ui.pk3`, `assets/quake3-game.pk3`                                  | ioquake3's own menus for Quake III Arena, which the demo and the whole game are played with, and its cgame and qagame, which the demo is played with, as QVMs.                                                                                                                                                                                |
| `assets/openarena-ui.pk3`                                                         | OpenArena 0.8.8's menus, as a QVM, which OpenArena is played with.                                                                                                                                                                                                                                                                            |
| `assets/quake-server.*`, `assets/quake2-server.*`, `assets/quake3-server.*`       | The built dedicated servers, which the quake-server service runs.                                                                                                                                                                                                                                                                             |
| `assets/quake2-bots.pak`, `assets/bspc.js`, `assets/bspc.wasm`                    | The Quake II bots' files, which the server is given beside the game's paks, and the built bspc, which makes a Quake or Quake II map's areas for them.                                                                                                                                                                                         |
| `assets/quake-bots.pak`                                                           | The Quake bots' files, which the service unpacks into the server's `/bots`, apart from the game's, which Quake's shareware episode keeps to its own paks.                                                                                                                                                                                     |
| `scripts/build-engine.sh`                                                         | Rebuilds the three engines into `assets/`.                                                                                                                                                                                                                                                                                                    |
| `test/smoke.mjs`                                                                  | Signs in with headless Chrome, plays a little, saves screenshots.                                                                                                                                                                                                                                                                             |
| `deno.jsonc`                                                                      | Generated from `mod.json` by core's `deno task sync:modules`, for type-checking in a core checkout.                                                                                                                                                                                                                                           |

## Building the engine

Needs only docker with buildx, or podman; nothing is installed on the host.

    scripts/build-engine.sh

It builds `engine/Containerfile`, `engine/quake2/Containerfile` and
`engine/quake3/Containerfile` and exports the results into `assets/` with the
local exporter: each engine twice, the game and its dedicated server
(`engine/build.sh`, `engine/quake2/build.sh`, `engine/quake3/build.sh`). The source of the committed
`assets/quake.wasm` is quakegeneric at the commit `engine/Containerfile` pins,
with `engine/resolution.patch`, `engine/scale.patch`, `engine/files.patch` and
`engine/long-strings.patch` applied, id Software's `snd_dma.c`, `snd_mem.c`,
`snd_mix.c` and `net_dgrm.c` from WinQuake at the commit it pins, with
`engine/connect.patch`, `engine/menu.patch`, `engine/controls.patch`,
`engine/webgl.patch`, `engine/watervis.patch`, `engine/lerp.patch`,
`engine/protocol.patch`, `engine/bsp2.patch` and `engine/bots.patch` applied, and the `engine/` files added.
`assets/quake-server.wasm` is Quake's dedicated server from the same source, with
the bots in it (`engine/bots/`, built with `EIN_BOTS`) and ioquake3's botlib as
Quake II's server has it, its names prefixed (`bot_`); `assets/quake-bots.pak` is
`engine/botfiles/` with ioquake3's `code/game/chars.h`.
The source of `assets/quake2.wasm` is Yamagi Quake II at the commit
`engine/quake2/Containerfile` pins, its 8.70 release, with
`engine/quake2/main.patch`, `engine/quake2/system.patch`,
`engine/quake2/renderers.patch`, `engine/quake2/soft.patch`,
`engine/quake2/sound.patch`, `engine/quake2/files.patch`,
`engine/quake2/menu.patch`, `engine/quake2/video.patch`,
`engine/quake2/signatures.patch` and `engine/quake2/bots.patch` applied and the
`engine/quake2/` files added;
it builds Yamagi's sources itself (`engine/quake2/build.sh`) rather than with
Yamagi's Makefile, which links SDL and loads the game code and the renderers as
libraries. Here they are linked in, the game code with its server, the OpenGL ES
3 and the software renderer with the game: each is compiled with every name it
defines prefixed (`game_`, `gles3_`, `soft_`), so their copies of the code they
share stay apart. `assets/quake2-server.wasm` is Yamagi's dedicated server from
the same source, with the same game code and the bots in it
(`engine/quake2/bots/`, built with `EIN_BOTS`), and ioquake3's botlib from the
commit Quake III is built from, with `engine/quake2/botlib.patch` applied,
compiled apart with Quake III's headers and its names prefixed (`bot_`).
`assets/quake2-bots.pak` is `engine/quake2/botfiles/` with ioquake3's
`code/game/chars.h`. `assets/bspc.wasm` is Quake III's bspc as TTimo/bspc keeps
it building, at the commit `engine/quake2/Containerfile` pins, with
`engine/quake2/bspc.patch` applied, built without threads.
The source of `assets/quake3.wasm` is ioquake3 at the commit
`engine/quake3/Containerfile` pins, with `engine/quake3/main.patch`,
`engine/quake3/frame.patch`, `engine/quake3/config.patch`,
`engine/quake3/cdkey.patch`, `engine/quake3/truncate.patch`,
`engine/quake3/graphics.patch`, `engine/quake3/bots.patch` and
`engine/quake3/players.patch` applied and the
`engine/quake3/` files added; it builds ioquake3's sources itself
(`engine/quake3/build.sh`) rather than with ioquake3's CMake, which builds the
browser's game with SDL and no dedicated server. `assets/quake3-ui.pk3` and
`assets/quake3-game.pk3` are ioquake3's `baseq3` menus and game code from the
same source, compiled to QVMs with its CMake and its own compiler.
`assets/openarena-ui.pk3` is OpenArena's menus from its game code at the commit
`engine/quake3/Containerfile` pins, the head of its 0.8.8 branch, with
`engine/quake3/openarena-graphics.patch` and `engine/quake3/openarena-bots.patch`
applied, compiled with the same compiler
as OpenArena's Makefile compiles them (`engine/quake3/qvms.sh`); without the
patches it is byte for byte the `ui.qvm` of OpenArena 0.8.8's
`pak6-patch088.pk3`.

## Developing

Mount the checkout read-only in EiN's container as `/modules-dev/quake` and set
`DEV_MODULES_PATH=/modules-dev`; EiN sets the module up when it starts, and it
runs instead of an installed one. The folder must be called `quake`, the
module's name. The games module has to be there too, installed or mounted beside
it. After a change under `ui/`, run `ui-build quake` in EiN's terminal
and reload the browser; after a change to `mod.json`,
`mod setup quake`. A file in `assets/` is read as it is.

The smoke test wants a running EiN with the games module, this one and a game
(`--game`, the shareware episode's id when not given), Google Chrome, and
Node 22 or later:

    EIN_PASSWORD=... CHROME=/usr/bin/google-chrome node test/smoke.mjs --game shareware --out /some/directory

## Licence

GPL-2.0-or-later, as quakegeneric, Yamagi Quake II, ioquake3, bspc and id's source are:
see `LICENSE`. Quake's, Quake II's and Quake III's source is © id Software and
the quakegeneric, Yamagi Quake II and ioquake3 authors; their notices are in the
source the builds fetch. The Quake and Quake II bots' files (`engine/botfiles/`,
`engine/quake2/botfiles/`) follow OpenArena's, GPL-2.0-or-later, © id Software and their authors. `assets/quake.js`, `assets/quake2.js`,
`assets/quake3.js` and the servers' `.js` are Emscripten's runtime, under the MIT
licence. `assets/icon.svg` is the module's own drawing of Quake's Q, which is id
Software's trademark. The module fetches, when asked, and does not ship the games: Quake's
shareware episode is id Software's, under its own shareware licence; Quake II's
demo is id Software's, under its own demo licence, which is fetched with it;
LibreQuake is under the BSD licence, its game code under the GPL; Quake III
Arena's demo is id Software's, under its own demo licence, which is fetched with
it; and OpenArena is under the GPL.
