/** Which engine plays a game: Quake's, Quake II's or Quake 3's. A game's `family` on the Games page. */
export type EngineName = 'quake' | 'quake2' | 'quake3';

/**
 * A game of Quake's, a game node in `/archive/games`, as `quake-games` answers it: what the Games
 * page reads of it (its `GameEntry`), and what the adapter needs to start it: its paks, the files
 * beside them and its music.
 */
export type InstalledGame = {
  /** Its node's name, which is also how the game's page, its saves and a card remember it. */
  id: string;
  /** What the Games page calls it: the game's title when it is one the module knows, else its node's name. */
  title: string;
  state: 'installed';
  /** The engine that plays it, which the files in its paks say. */
  family: EngineName;
  /** The game's node, `/archive/games/<id>`. */
  path: string;
  /** Its engine, its size and whether it has music, as the Games page shows them under its title. */
  detail: string;
  /** Its genre on the Games page: `Shooter`, as libretro's database names Quake's. */
  genre: 'Shooter';
  /** What the game is, for a game the module knows, shown under its title on its page. */
  description?: string;
  /** When a game the module knows came out, who made it and published it, and what for (`dos`, `windows`), which its node keeps. */
  year?: number;
  developer?: string;
  publisher?: string;
  platform?: string;
  /**
   * Its picture, `coverPath` once it is there: its title art, its console background read out of its
   * paks (a Quake 3 game's an arena's levelshot), written there the first time it is listed, or a
   * frame taken on its page since; none when its paks have none.
   */
  cover?: string;
  /** `coverPhoto` in its node, where its picture is kept. */
  coverPath: string;
  /**
   * The game's paks, in the order the engine loads them: `pak0.pak`, `pak1.pak` and on, as named
   * in its node; a Quake 3 game's are its pk3s, by name.
   */
  paks: string[];
  /**
   * The folder a Quake 3 game is played in, as its engine names it: `baseq3` for id's game, a folder
   * of its own for any other (`baseoa`), which ioquake3 then plays as a game of its own.
   */
  gamedir?: string;
  /** Bytes, the paks together. */
  size: number;
  /** Bytes of each of its paks, in the order of `paks`: what a Quake 3 game's worker reads them by. */
  sizes: number[];
  /**
   * The files beside its paks that the engine reads as if they were in them, by their paths in the
   * node: Quake II's demo has its players' models and skins in `players/` rather than in its pak,
   * and a map dropped on the Games page is in `maps/`.
   */
  files: string[];
  /** Its maps, in its paks and in its `maps/` folder (but Quake's shareware episode's), by the name a game is started on (`q2dm1`, `e1m1`). */
  maps: string[];
  /** The titles of its maps the game shows, by their names (`e1m1`: `the Slipgate Complex`): Quake's and Quake II's from each map, Quake 3's from its arena scripts. */
  mapTitles?: Record<string, string>;
  /** Whether it can be hosted: it has maps. */
  hostable: boolean;
  /** The game's music, when it has any: its `music` folder, and the file of each track the game asks for by number. */
  music?: { folder: string; tracks: Record<number, string> };
};

/** A free game the module offers, fetched with `games-fetch`, while there is no game by its id. */
export type OfferedGame = {
  /** The name of the game node it is fetched into, and what `games-fetch quake` takes. */
  id: string;
  title: string;
  state: 'offered';
  family: EngineName;
  /** Its genre on the Games page, as its offer in the drop-in says it. */
  genre?: string;
  /** What it is, and the bytes fetching it downloads. */
  about: string;
  download: number;
};

/** A game as `quake-games` answers it: installed, or offered to fetch. */
export type Game = InstalledGame | OfferedGame;
