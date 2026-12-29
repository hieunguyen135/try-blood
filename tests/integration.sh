#!/usr/bin/env bash
# The quotes and backslashes are literal test data; the nested programs
# deliberately expand variables in the shell under test.
# shellcheck disable=SC2089,SC2090,SC2016
# No network, user config, or persistent Git checkouts.
set -euo pipefail
bin=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" GIT_CONFIG_NOSYSTEM=1
cd "$tmp"
root="$tmp/tries ' \ \$(touch bad)"
export root bin
for sh in bash zsh; do
    command -v "$sh" >/dev/null || continue
    SHELL=$sh "$sh" -ec '
        source <("$bin" init "$SHELL" "$root")
        try --and-keys ENTER "two words" >/dev/null
        test "$PWD" = "$root/$(date +%F)-two-words"
        test "$(try list two | cat)" = "$(date +%F)-two-words"
        test "$(try --version)" = "try 0.2.0"
        try --and-keys CTRL-R,new,ENTER two-words >/dev/null 2>&1
        test "$PWD" = "$root/$(date +%F)-new"
        cd "$HOME"
        try --and-keys CTRL-D,ENTER,YES,ENTER cd new 2>/dev/null
        test "$PWD" = "$HOME"
        test ! -e "$root/$(date +%F)-new"
        if try --and-keys ESC 2>/dev/null; then exit 1; fi
        try new temporary >"$HOME/out"
        test ! -s "$HOME/out"
        try remove temporary --and-keys YES,ENTER
        test "$PWD" = "$root"
        test ! -e "$HOME/bad"
    '
    echo "$sh wrapper OK"
done
if command -v fish >/dev/null; then
    SHELL=fish fish --no-config -c '
        $bin init fish "$root" | source
        try --and-keys ENTER fish >/dev/null; or exit 1
        test "$PWD" = "$root/"(date +%F)"-fish"; or exit 1
        try list fish | string match -q (date +%F)"-fish"; or exit 1
        test (try --version) = "try 0.2.0"; or exit 1
        cd "$HOME"
        try --and-keys CTRL-D,ENTER,YES,ENTER fish 2>/dev/null; or exit 1
        test "$PWD" = "$HOME"; or exit 1
        test ! -e "$root/"(date +%F)"-fish"; or exit 1
    '
    echo 'fish wrapper OK'
fi
for zone in Pacific/Auckland America/Los_Angeles; do
    today=$(TZ=$zone date +%F)
    script=$(TZ=$zone "$bin" exec --path "$root" clone https://example.org/user/repo.git)
    [[ $script == *"$today-user-repo"* ]]
done
repo="$tmp/git source"
git init -q "$repo"
git -C "$repo" -c user.name=Test -c user.email=test@example.org commit --allow-empty -qm initial
"$bin" --path "$root" clone "$repo" local >/dev/null
test -d "$root/$(date +%F)-local/.git"
"$bin" --path "$root" worktree "$repo" topic >/dev/null
test -f "$root/$(date +%F)-topic/.git"
(cd "$repo" && "$bin" --path "$root" . topic >/dev/null)
test -f "$root/$(date +%F)-topic-2/.git"
# exec must never execute the script itself.
"$bin" exec --path "$root" --and-keys ENTER untouched > script
test ! -e "$root/$(date +%F)-untouched"
sh -n script
if "$bin" exec --path "$root" clone "$repo" ../escape >/dev/null 2>&1; then exit 1; fi
test ! -e bad
echo 'local clone, worktrees and exec OK'

# No protocol bytes on stdout. No informational output on the cd channel.
newroot="$tmp/channel"
cli=("$bin" --path "$newroot")
"${cli[@]}" new demo --cd-fd=7 7>dest >out
test ! -s out
test "$(cat dest)" = "$newroot/$(date +%F)-demo"
"${cli[@]}" list --cd-fd=7 7>dest >out
test ! -s dest
test "$(cat out)" = "$(date +%F)-demo"
if "${cli[@]}" new blocked --cd-fd=7 7>&- 2>/dev/null; then exit 1; fi
test ! -e "$newroot/$(date +%F)-blocked"
"${cli[@]}" rename demo renamed --cd-fd=3 3>dest >out
test ! -s out
test "$(cat dest)" = "$newroot/$(date +%F)-renamed"
if "${cli[@]}" remove renamed --and-keys no,ENTER --cd-fd=3 3>dest 2>/dev/null; then exit 1; fi
test ! -s dest
test -d "$newroot/$(date +%F)-renamed"
mkdir -p "$newroot/2000-01-01-renamed"
if "${cli[@]}" remove renamed --and-keys YES,ENTER 2>/dev/null; then exit 1; fi
test -d "$newroot/2000-01-01-renamed"
mkdir -p "$tmp/target"
touch "$tmp/target/safe"
ln -s "$tmp/target" "$newroot/link"
"${cli[@]}" remove link --and-keys YES,ENTER
test ! -L "$newroot/link"
test -f "$tmp/target/safe"
# Git is launched with an argv vector. It must not inherit the hook pipe.
mkdir "$tmp/bin"
cat > "$tmp/bin/git" <<'GIT'
#!/bin/sh
if (echo wrong >&3) 2>/dev/null; then exit 42; fi
printf '%s\n' "Git output"
exit 2
GIT
chmod +x "$tmp/bin/git"
if PATH="$tmp/bin:$PATH" "${cli[@]}" clone "$repo" --cd-fd=3 3>dest >out 2>err; then exit 1; fi
test ! -s dest
test "$(cat out)" = 'Git output'
echo 'navigation FD, confirmation, symlinks and Git isolation OK'

# Error paths must not corrupt the Blood allocator or report success.
status=0
"${cli[@]}" new renamed >out 2>err || status=$?
test "$status" = 1
test ! -s out
[[ $(<err) == *"$newroot/$(date +%F)-renamed"* ]]
mkdir -p "$newroot/tree/sub"
ln -s "$tmp/target" "$newroot/tree/sub/outside"
"${cli[@]}" remove tree --and-keys YES,ENTER
test ! -e "$newroot/tree"
test -f "$tmp/target/safe"
for zone in Pacific/Kiritimati America/Los_Angeles; do
    test "$(TZ=$zone "$bin" --path "$tmp/$zone" new dated)" = "$tmp/$zone/$(TZ=$zone date +%F)-dated"
done
echo 'creation conflict, nested symlink and local dates OK'
