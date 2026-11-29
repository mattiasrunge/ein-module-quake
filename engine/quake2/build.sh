#!/bin/sh
# Compiles Yamagi Quake II to WebAssembly in its patched source tree, the current directory, with
# this module's platform layer in ein/, into /out: the game the page plays, in the module's worker
# (quake2.js, quake2.wasm), and its dedicated server, which the quake-server service runs in a worker
# (quake2-server.js, quake2-server.wasm), with the bots that play on it and their files
# (quake2-bots.pak); and Quake III's bspc, which makes a map's routes for them (bspc.js, bspc.wasm).
# Run by engine/quake2/Containerfile in the emsdk image; `client`, `server` or `bspc` builds one of
# them.
set -eu

# Yamagi's own, as its Makefile sets them, with EIN for the patches and this platform layer.
FLAGS="-O2 -std=gnu99 -w -fno-strict-aliasing -fwrapv -DEIN -DNOUNCRYPT -DIOAPI_NO_64"

# The engine's sources, from Yamagi's Makefile: what the game and its server share, the server and
# id's file formats; then the client's, without SDL's input, sound device, window and main loop, cURL
# and OpenAL, but this build's in their place (ein/): the page's keys and mouse, its music and its
# frames. The sound is the game's own mixer (sound/sdl.c, patched), which the page plays.
COMMON="src/backends/generic/misc src/backends/unix/system src/common/argproc src/common/clientserver src/common/collision src/common/crc src/common/cmdparser src/common/cvar src/common/filesystem src/common/glob src/common/md4 src/common/frame src/common/movemsg src/common/netchan src/common/pmove src/common/szone src/common/zone src/common/shared/flash src/common/shared/rand src/common/shared/shared src/common/unzip/ioapi src/common/unzip/unzip src/common/unzip/miniz/miniz src/common/unzip/miniz/miniz_tdef src/common/unzip/miniz/miniz_tinfl
src/server/sv_cmd src/server/sv_conless src/server/sv_entities src/server/sv_game src/server/sv_init src/server/sv_main src/server/sv_save src/server/sv_send src/server/sv_user src/server/sv_world
ein/net_ein"
CLIENT="src/client/cl_cin src/client/cl_image src/client/cl_console src/client/cl_download src/client/cl_effects src/client/cl_entities src/client/cl_input src/client/cl_inventory src/client/cl_keyboard src/client/cl_lights src/client/cl_main src/client/cl_network src/client/cl_parse src/client/cl_particles src/client/cl_prediction src/client/cl_screen src/client/cl_tempentities src/client/cl_view
src/client/menu/menu src/client/menu/qmenu src/client/menu/videomenu src/client/sound/sdl src/client/sound/sound src/client/sound/wave src/client/vid/vid
ein/quake2_ein ein/glimp_ein ein/input_ein ein/ogg_ein"
# The dedicated server's entry.
SERVER="ein/server_ein"

# Quake III's bot library, which the server's bots think with, from ioquake3 (ioq3/): its own code,
# Quake III's shared code it is written against, and what it takes of Quake III's engine
# (ein/botlib_ein). Built with Quake III's headers apart from Quake II's.
BOTLIB="ioq3/botlib/be_aas_bspq3 ioq3/botlib/be_aas_cluster ioq3/botlib/be_aas_debug ioq3/botlib/be_aas_entity ioq3/botlib/be_aas_file ioq3/botlib/be_aas_main ioq3/botlib/be_aas_move ioq3/botlib/be_aas_optimize ioq3/botlib/be_aas_reach ioq3/botlib/be_aas_route ioq3/botlib/be_aas_routealt ioq3/botlib/be_aas_sample ioq3/botlib/be_ai_char ioq3/botlib/be_ai_chat ioq3/botlib/be_ai_gen ioq3/botlib/be_ai_goal ioq3/botlib/be_ai_move ioq3/botlib/be_ai_weap ioq3/botlib/be_ai_weight ioq3/botlib/be_ea ioq3/botlib/be_interface ioq3/botlib/l_crc ioq3/botlib/l_libvar ioq3/botlib/l_log ioq3/botlib/l_memory ioq3/botlib/l_precomp ioq3/botlib/l_script ioq3/botlib/l_struct
ioq3/qcommon/q_shared ioq3/qcommon/q_math ein/botlib_ein"
# The bots' own code, in the server's game code beside id's (EIN_BOTS, bots.patch): the players'
# game, in their browsers, has none.
BOTS="ein/bots/bot_main ein/bots/bot_ai"

# Quake III's bspc, from its own tree (/bspc), as its Makefile builds it but without threads: a
# Quake or Quake II map's areas, the routes the bots go by, made the first time the map is hosted.
BSPC="_files aas_areamerging aas_cfg aas_create aas_edgemelting aas_facemerging aas_file aas_gsubdiv aas_map aas_prunenodes aas_store be_aas_bspc brushbsp bspc csg glfile l_bsp_ent l_bsp_hl l_bsp_q1 l_bsp_q2 l_bsp_q3 l_bsp_sin l_cmd l_log l_math l_mem l_poly l_qfiles l_threads l_utils leakfile map map_hl map_q1 map_q2 map_q3 map_sin nodraw portals textures tree
deps/botlib/be_aas_bspq3 deps/botlib/be_aas_cluster deps/botlib/be_aas_move deps/botlib/be_aas_optimize deps/botlib/be_aas_reach deps/botlib/be_aas_sample deps/botlib/l_libvar deps/botlib/l_precomp deps/botlib/l_script deps/botlib/l_struct
deps/qcommon/cm_load deps/qcommon/cm_patch deps/qcommon/cm_test deps/qcommon/cm_trace deps/qcommon/md4 deps/qcommon/unzip"

# id's game code, Yamagi's baseq2, linked in rather than loaded as game.so: Sys_GetGameAPI
# (system.patch) calls its GetGameAPI, named game_GetGameAPI here.
GAME="src/common/shared/flash src/common/shared/rand src/common/shared/shared
src/game/g_ai src/game/g_chase src/game/g_cmds src/game/g_combat src/game/g_func src/game/g_items src/game/g_main src/game/g_misc src/game/g_monster src/game/g_phys src/game/g_spawn src/game/g_svcmds src/game/g_target src/game/g_trigger src/game/g_turret src/game/g_utils src/game/g_weapon
src/game/monster/berserker/berserker src/game/monster/boss2/boss2 src/game/monster/boss3/boss3 src/game/monster/boss3/boss31 src/game/monster/boss3/boss32 src/game/monster/brain/brain src/game/monster/chick/chick src/game/monster/flipper/flipper src/game/monster/float/float src/game/monster/flyer/flyer src/game/monster/gladiator/gladiator src/game/monster/gunner/gunner src/game/monster/hover/hover src/game/monster/infantry/infantry src/game/monster/insane/insane src/game/monster/medic/medic src/game/monster/misc/move src/game/monster/mutant/mutant src/game/monster/parasite/parasite src/game/monster/soldier/soldier src/game/monster/supertank/supertank src/game/monster/tank/tank
src/game/player/client src/game/player/hud src/game/player/trail src/game/player/view src/game/player/weapon src/game/savegame/savegame"

# The renderers, linked in rather than loaded as ref_*.so (renderers.patch): the OpenGL ES 3 one,
# drawing with WebGL 2 through its context here (ein/gl3_ein, in place of gl3_sdl), and the software
# one (soft.patch), each with its own copy of the files they share and model memory without mmap
# (ein/hunk_ein). Their GetRefAPI is named gles3_GetRefAPI and soft_GetRefAPI here.
FILES="src/client/refresh/files/common src/client/refresh/files/surf src/client/refresh/files/models src/client/refresh/files/pcx src/client/refresh/files/stb src/client/refresh/files/wal src/client/refresh/files/pvs src/common/shared/shared src/common/md4 ein/hunk_ein"
GLES3="src/client/refresh/gl3/gl3_draw src/client/refresh/gl3/gl3_image src/client/refresh/gl3/gl3_light src/client/refresh/gl3/gl3_lightmap src/client/refresh/gl3/gl3_main src/client/refresh/gl3/gl3_mesh src/client/refresh/gl3/gl3_misc src/client/refresh/gl3/gl3_model src/client/refresh/gl3/gl3_surf src/client/refresh/gl3/gl3_warp src/client/refresh/gl3/gl3_shaders src/client/refresh/gl3/glad-gles3/src/glad ein/gl3_ein $FILES"
SOFT="src/client/refresh/soft/sw_aclip src/client/refresh/soft/sw_alias src/client/refresh/soft/sw_bsp src/client/refresh/soft/sw_draw src/client/refresh/soft/sw_edge src/client/refresh/soft/sw_image src/client/refresh/soft/sw_light src/client/refresh/soft/sw_main src/client/refresh/soft/sw_misc src/client/refresh/soft/sw_model src/client/refresh/soft/sw_part src/client/refresh/soft/sw_poly src/client/refresh/soft/sw_polyset src/client/refresh/soft/sw_rast src/client/refresh/soft/sw_scan src/client/refresh/soft/sw_sprite src/client/refresh/soft/sw_surf $FILES"

# What each set of objects is compiled with beside FLAGS.
extra() {
  case "$1" in
    server) echo "-DDEDICATED_ONLY" ;;
    gles3*) echo "-DYQ2_GL3_GLES3 -DYQ2_GL3_GLES -Isrc/client/refresh/gl3/glad-gles3/include" ;;
    game-server*) echo "-DEIN_BOTS -Iein/bots" ;;
    botlib*) echo "-DBOTLIB" ;;
    *) echo "" ;;
  esac
}

# Compile the sources, each to its object in obj/$1, two at a time, and list the objects. Each is
# compiled by this script again (`object`), so a failed one fails the build. With $2, each is
# compiled with that header first.
compile() {
  set=$1
  include=$2
  shift 2
  for name in "$@"; do echo "$name"; done | xargs -P "${EMCC_CORES:-2}" -n 1 sh "$0" object "$set" "$include" >&2 || exit 1
  for name in "$@"; do echo "obj/$set/$name.o"; done
}

# A set of objects, `$2`, linked in beside others that defines names of its own those define too
# (the renderers' and the game's copies of the shared code, their Com_Printf and their GetRefAPI or
# GetGameAPI, botlib's Quake III code): compiled once to find every name it defines, then again with
# each of them prefixed with `$1_`, so the sets never meet but through the functions the engine is
# handed, or the game's bots are (bot_GetBotLibAPI).
namespaced() {
  prefix=$1
  set=$2
  shift 2
  plain=$(compile "$set-plain" "" "$@") || exit 1
  mkdir -p "obj/$set"
  emnm -g --defined-only -j $plain | sort -u | awk -v prefix="$prefix" 'NF { print "#define " $1 " " prefix "_" $1 }' > "obj/$set/names.h"
  compile "$set" "obj/$set/names.h" "$@"
}

# The bots' files (ein/botfiles), with Quake III's characteristics they name (chars.h), as the pak
# the server is given beside the game's (lib/server.ts): /out/quake2-bots.pak.
botfiles() {
  python3 - ein/botfiles ioq3/game/chars.h /out/quake2-bots.pak <<'PAK'
import os, struct, sys
folder, chars, out = sys.argv[1:]
files = [(os.path.relpath(os.path.join(root, name), folder), os.path.join(root, name)) for root, _, names in os.walk(folder) for name in names]
files = sorted(files + [('chars.h', chars)])
data, directory = b'', b''
for name, path in files:
    body = open(path, 'rb').read()
    directory += struct.pack('<56sii', ('botfiles/' + name).encode(), 12 + len(data), len(body))
    data += body
open(out, 'wb').write(b'PACK' + struct.pack('<ii', 12 + len(data), len(directory)) + data + directory)
PAK
}

# The glue is headed with Deno's ignore comments, so core's `deno fmt` and `deno lint` pass over the
# generated file. Quake 2's Com_Error leaves a frame with longjmp, which Emscripten's own setjmp
# handles.
link() {
  name=$1
  objects=$2
  shift 2
  emcc -O2 $objects -o "/out/$name.js" \
    -sMODULARIZE=1 -sEXPORT_ES6=1 \
    -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1MB \
    -sSUPPORT_LONGJMP=emscripten \
    -sEXPORTED_RUNTIME_METHODS=FS,HEAPU8,HEAP16,HEAPU32,stringToNewUTF8,UTF8ToString \
    -sFORCE_FILESYSTEM=1 "$@"
  { printf '%s\n' '// deno-fmt-ignore-file' '// deno-lint-ignore-file' '// Generated by engine/quake2/Containerfile with Emscripten. Do not edit.'; cat "/out/$name.js"; } > "/out/$name.js.new"
  mv "/out/$name.js.new" "/out/$name.js"
}

case "${1:-all}" in object)
  # One source, `$4`, for the set `$2`, with the header `$3` first when there is one.
  object="obj/$2/$4.o"
  mkdir -p "$(dirname "$object")"
  exec emcc $FLAGS -DYQ2OSTYPE='"EiN"' -DYQ2ARCH='"wasm32"' -DBUILD_DATE='"May 14 2026"' $(extra "$2") ${3:+-include "$3"} -c "$4.c" -o "$object"
  ;;
bspc-object)
  # One source of bspc's, `$2`, with its Makefile's flags but LINUX, which would make it threaded.
  object="/src/obj/bspc/$2.o"
  mkdir -p "$(dirname "$object")"
  cd /bspc
  exec emcc -O2 -w -fno-common -Dstricmp=strcasecmp -DCom_Memcpy=memcpy -DCom_Memset=memset -DMAC_STATIC= -DQDECL= -DBSPC -I. -Ideps -c "$2.c" -o "$object"
  ;;
esac

mkdir -p /out
# The game runs in the module's worker (ui/quake/engine-worker.ts), which reads the game's paks a
# piece at a time as the engine asks, with synchronous range requests, which only a worker may make.
case "${1:-all}" in all | client)
  client=$(compile client "" $COMMON $CLIENT)
  game=$(namespaced game game $GAME)
  gles3=$(namespaced gles3 gles3 $GLES3)
  soft=$(namespaced soft soft $SOFT)
  # With its functions' names, which a trap's stack then says (games' `engineFrames`), for some
  # 100 kB; the code is the same as without.
  link quake2 "$client $game $gles3 $soft" --profiling-funcs \
    -sEXPORT_NAME=createQuake2 -sENVIRONMENT=worker -sINITIAL_MEMORY=128MB \
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sGL_ENABLE_GET_PROC_ADDRESS=1 \
    -sEXPORTED_FUNCTIONS=_ein_start,_ein_tick,_ein_key,_ein_char,_ein_mouse,_ein_disconnect,_ein_write_config,_ein_menu,_ein_fullscreen,_ein_set_fullscreen,_ein_frames,_ein_gl,_ein_screen,_ein_width,_ein_height,_ein_audio_rate,_ein_audio_render,_malloc
  ;;
esac
# The server runs in a Deno worker, which Emscripten's web runtime suits once it is handed the wasm.
# Its game code is the players' with the bots (game-server), and botlib beside it.
case "${1:-all}" in all | server)
  server=$(compile server "" $COMMON $SERVER)
  gameserver=$(namespaced game game-server $GAME $BOTS)
  botlib=$(namespaced bot botlib $BOTLIB)
  link quake2-server "$server $gameserver $botlib" \
    -sEXPORT_NAME=createQuake2Server -sENVIRONMENT=web -sINITIAL_MEMORY=64MB \
    -sEXPORTED_FUNCTIONS=_ein_start,_ein_tick,_ein_status,_malloc
  botfiles
  ;;
esac
# bspc runs in a Deno worker of the service's for one map at a time (lib/bspc.ts), given the map and
# its command line (callMain).
case "${1:-all}" in all | bspc)
  for name in $BSPC; do echo "$name"; done | xargs -P "${EMCC_CORES:-2}" -n 1 sh "$0" bspc-object || exit 1
  emcc -O2 $(for name in $BSPC; do echo "obj/bspc/$name.o"; done) -o /out/bspc.js \
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createBspc -sENVIRONMENT=web \
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=256MB -sSTACK_SIZE=8MB \
    -sINVOKE_RUN=0 -sEXIT_RUNTIME=0 -sFORCE_FILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS,callMain
  { printf '%s\n' '// deno-fmt-ignore-file' '// deno-lint-ignore-file' '// Generated by engine/quake2/Containerfile with Emscripten. Do not edit.'; cat /out/bspc.js; } > /out/bspc.js.new
  mv /out/bspc.js.new /out/bspc.js
  ;;
esac
