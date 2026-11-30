# Run by EiN at each setup of the module, as the administrator, after the games module's. Once, on
# an installation that kept Quake's games in /groups/users/quake, a folder for each game: each
# folder holding a pak0.pak (Quake's or Quake II's) or pk3s (Quake III's) becomes a game in
# /archive/games by its own name, so its id, its players' saves and their favourites stay as they
# are. Its bots' areas move first to the module's data folder, /var/lib/games/quake/bots/<game>, or
# go when that game has areas there already, as bspc makes them again. Then the folder goes, with
# what is left of the games' servers and fetches in it. Without that folder it does nothing.
old=/groups/users/quake
if [ -d "$old" ]; then
  for game in "$old"/*; do
    if [ -d "$game" ] && ls "$game" | grep -qiE '^pak0\.pak$|\.pk3$'; then
      name=${game##*/}
      if [ -d "$game/.bots" ]; then
        mkdir -p /var/lib/games/quake/bots
        if [ -e "/var/lib/games/quake/bots/$name" ]; then
          rm -r "$game/.bots"
        else
          mv "$game/.bots" "/var/lib/games/quake/bots/$name"
        fi
      fi
      games-adopt quake "$game" "$name"
    fi
  done

  for left in "$old"/.servers "$old"/servers "$old"/.fetch-*; do
    if [ -e "$left" ]; then rm -r "$left"; fi
  done
  rmdir "$old"
fi
