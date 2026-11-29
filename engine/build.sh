#!/bin/sh
# Compiles Quake to WebAssembly in quakegeneric's patched source tree, the current directory, into
# /out: the game the page plays (quake.js, quake.wasm) and its dedicated server, which the
# quake-server service runs in a worker (quake-server.js, quake-server.wasm), with the bots that play
# on it and their files (quake-bots.pak). Run by engine/Containerfile in the emsdk image; `client` or
# `server` builds one of them.
set -eu

# The engine's sources: quakegeneric's makefile's list without its null system, sound and CD
# drivers, its network of the loopback alone and its own start-up; this build's network in its place
# (net_ein.c, with id's datagram driver, net_dgrm.c), and what a leaf sees through liquids
# (watervis_ein.c).
COMMON="chase cl_demo cl_input cl_main cl_parse cl_tent cmd common console crc cvar d_edge d_fill d_init d_modech d_part d_polyse d_scan d_sky d_sprite d_surf d_vars d_zpoint draw host_cmd host in_null keys mathlib menu model net_loop net_main net_dgrm net_ein net_vcr nonintel pr_cmds pr_edict pr_exec r_aclip r_alias r_bsp r_draw r_edge r_efrag r_light r_main r_misc r_part r_sky r_sprite r_surf r_vars sbar screen sv_main sv_move sv_phys sv_user vid_null view wad world zone sys_ein watervis_ein"
# The game's: the page's frame, keys and mouse, id's mixer with the page's sound card, the page's CD,
# and the WebGL 2 renderer beside the software one.
CLIENT="snd_dma snd_mem snd_mix quakegeneric_ein snd_ein cd_ein gl_main gl_world gl_models gl_shaders gl_sky"
# The dedicated server's: no frame and no sound (quakegeneric's null sound and CD), and no WebGL;
# and the bots that play on it (bots/, EIN_BOTS in bots.patch), which the players' game has none of.
SERVER="snd_null cd_null server_ein gl_null bots/bot_main bots/bot_ai"

# Quake III's bot library, which the server's bots think with, from ioquake3 (../ioq3/): its own
# code, Quake III's shared code it is written against, and what it takes of Quake III's engine
# (../ein/botlib_ein, Quake II's). Built with Quake III's headers apart from Quake's.
BOTLIB="../ioq3/botlib/be_aas_bspq3 ../ioq3/botlib/be_aas_cluster ../ioq3/botlib/be_aas_debug ../ioq3/botlib/be_aas_entity ../ioq3/botlib/be_aas_file ../ioq3/botlib/be_aas_main ../ioq3/botlib/be_aas_move ../ioq3/botlib/be_aas_optimize ../ioq3/botlib/be_aas_reach ../ioq3/botlib/be_aas_route ../ioq3/botlib/be_aas_routealt ../ioq3/botlib/be_aas_sample ../ioq3/botlib/be_ai_char ../ioq3/botlib/be_ai_chat ../ioq3/botlib/be_ai_gen ../ioq3/botlib/be_ai_goal ../ioq3/botlib/be_ai_move ../ioq3/botlib/be_ai_weap ../ioq3/botlib/be_ai_weight ../ioq3/botlib/be_ea ../ioq3/botlib/be_interface ../ioq3/botlib/l_crc ../ioq3/botlib/l_libvar ../ioq3/botlib/l_log ../ioq3/botlib/l_memory ../ioq3/botlib/l_precomp ../ioq3/botlib/l_script ../ioq3/botlib/l_struct
../ioq3/qcommon/q_shared ../ioq3/qcommon/q_math ../ein/botlib_ein"

# The largest frame the software renderer draws, the 16:10 one of full HD's width: the player
# chooses the mode up to it in Video Options (vid_null.c), 640 by 480 until they do.
WIDTH=1920
HEIGHT=1200

sources() {
  for name in "$@"; do echo "$name.c"; done
}

# botlib's sources, each compiled to its object in obj/$1, two at a time, with the header $2 first
# when there is one, and their objects listed. Each is compiled by this script again (`object`), so a
# failed one fails the build.
compile() {
  set=$1
  include=$2
  shift 2
  for name in "$@"; do echo "$name"; done | xargs -P "${EMCC_CORES:-2}" -n 1 sh "$0" object "$set" "$include" >&2 || exit 1
  for name in "$@"; do echo "obj/$set/$(basename "$name").o"; done
}

# botlib, linked in beside Quake, which defines names of its own Quake's code defines too (its shared
# code's COM_Parse, va, AngleVectors and the like): compiled once to find every name it defines, then
# again with each of them prefixed with `bot_`, so the two never meet but through the functions the
# bots are handed (bot_GetBotLibAPI).
botlib() {
  plain=$(compile botlib-plain "" $BOTLIB) || exit 1
  mkdir -p obj/botlib
  emnm -g --defined-only -j $plain | sort -u | awk 'NF { print "#define " $1 " bot_" $1 }' > obj/botlib/names.h
  compile botlib "$PWD/obj/botlib/names.h" $BOTLIB
}

# The bots' files (botfiles/), with Quake III's characteristics they name (chars.h), as a pak the
# service unpacks beside the server's game (lib/server.ts): /out/quake-bots.pak.
botfiles() {
  python3 - botfiles ../ioq3/game/chars.h /out/quake-bots.pak <<'PAK'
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

case "${1:-all}" in object)
  # One of botlib's sources, `$4`, for the set `$2`, with the header `$3` first when there is one.
  object="obj/$2/$(basename "$4").o"
  mkdir -p "$(dirname "$object")"
  exec emcc -O2 -std=gnu99 -w -DEIN -DBOTLIB ${3:+-include "$3"} -c "$4.c" -o "$object"
  ;;
esac

# Quake's Host_Error leaves a frame with longjmp, which Emscripten's own setjmp handles. The glue is
# headed with Deno's ignore comments, so core's `deno fmt` and `deno lint` pass over the generated
# file.
link() {
  name=$1
  shift
  emcc -O2 -std=gnu99 -w -DQUAKEGENERIC_RES_X=$WIDTH -DQUAKEGENERIC_RES_Y=$HEIGHT "$@" -o "/out/$name.js" \
    -sMODULARIZE=1 -sEXPORT_ES6=1 \
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=128MB -sSTACK_SIZE=1MB \
    -sSUPPORT_LONGJMP=emscripten \
    -sEXPORTED_RUNTIME_METHODS=FS,HEAPU8,HEAP16,HEAPU32,stringToNewUTF8,UTF8ToString \
    -sFORCE_FILESYSTEM=1
  { printf '%s\n' '// deno-fmt-ignore-file' '// deno-lint-ignore-file' '// Generated by engine/Containerfile with Emscripten. Do not edit.'; cat "/out/$name.js"; } > "/out/$name.js.new"
  mv "/out/$name.js.new" "/out/$name.js"
}

mkdir -p /out
# The game runs in the module's worker (ui/quake/engine-worker.ts), which reads the game's paks a
# piece at a time as the engine asks, with synchronous range requests, which only a worker may make.
case "${1:-all}" in all | client)
  link quake $(sources $COMMON $CLIENT) -sEXPORT_NAME=createQuake -sENVIRONMENT=worker \
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
    -sEXPORTED_FUNCTIONS=_ein_start,_ein_tick,_ein_key,_ein_mouse,_ein_disconnect,_ein_write_config,_ein_screen,_ein_width,_ein_height,_ein_frames,_ein_gl,_ein_menu,_ein_fullscreen,_ein_set_fullscreen,_ein_audio_rate,_ein_audio_render,_malloc
  ;;
esac
# The server runs in a Deno worker, which Emscripten's web runtime suits once it is handed the wasm.
# It has the bots (EIN_BOTS), and botlib beside them.
case "${1:-all}" in all | server)
  objects=$(botlib) || exit 1
  link quake-server $(sources $COMMON $SERVER) $objects -DEIN_BOTS -sEXPORT_NAME=createQuakeServer -sENVIRONMENT=web \
    -sEXPORTED_FUNCTIONS=_ein_start,_ein_tick,_ein_status,_malloc
  botfiles
  ;;
esac
