#!/bin/bash
# For the Mac test build of StrokeMaster for Illustrator, when Window > StrokeMaster is not there. It writes what macOS knows
# about the plugin to the file "StrokeMaster load report.txt" on the desktop: in what kind of place its copies are, whether they
# are blocked, their signature and processors, Illustrator's version, and the lines of the system log that name the plugin. It
# changes nothing else. No name of a person, a computer, a disk, or a folder that somebody made goes into the report.
#
# In Terminal, type bash and a space, drag this file into the window, and press Return.
# Only bash 3.2 and programs that every Mac has: lipo, otool, and the like would ask to install Apple's developer tools.

export LC_ALL=C PATH=/usr/bin:/bin:/usr/sbin:/sbin:/usr/libexec
plugin=StrokeMasterRegionProbe
name="StrokeMaster load report.txt"
here=$(cd "$(dirname "$0")" && pwd)

# Every copy of the plugin: in Illustrator's own folders, beside this file, and wherever Spotlight knows one.
copies() {
    for d in "/Applications/Adobe Illustrator "* "$HOME/Library/Application Support/Adobe/Adobe Illustrator "* "$here"; do
        [ -d "$d" ] && find "$d" -name '*.app' -prune -o -name "$plugin.aip" -prune -print 2>/dev/null
    done
    mdfind "kMDItemFSName == '$plugin.aip'" 2>/dev/null
}
list=$(copies | sort -u)

# Illustrator's own folder for plugins: the only one whose path is shown.
own() { case $1 in "/Applications/Adobe Illustrator "20[0-9][0-9]/Plug-ins|"/Applications/Adobe Illustrator "20[0-9][0-9]/Plug-ins.localized) return 0 ;; esac; return 1; }
place() {   # <the folder of a copy>
    own "$1" && { echo "$1"; return; }
    case $1 in
        "/Applications/Adobe Illustrator "*) echo "in Illustrator's folder, but not directly in Plug-ins" ;;
        "$here") echo "beside this script" ;;
        "$HOME/Downloads"|"$HOME/Downloads/"*) echo "in Downloads" ;;
        "$HOME/Desktop"|"$HOME/Desktop/"*) echo "on the desktop" ;;
        "$HOME"|"$HOME/"*) echo "elsewhere in the home folder" ;;
        *) echo "in another place" ;;
    esac
}

# What takes names out of the other lines, as sed commands: the folder of each copy and of this file, letter by letter; the home
# folder; and the names of the account and the computer, where they stand as words of their own.
plain() { printf '%s' "$1" | sed -e 's/[[\.*^$|(){}+?#]/\\&/g'; }
word() { [ ${#1} -lt 2 ] || printf 's#(^|[^[:alnum:]])%s([^[:alnum:]]|$)#\\1~\\2#g\n' "$(plain "$1")"; }
rules() {
    { printf '%s\n' "$list"; echo "$here/this file"; } | while IFS= read -r copy; do
        [ -z "$copy" ] || own "${copy%/*}" || printf 's#%s/#(a folder)/#g\n' "$(plain "${copy%/*}")"
    done
    printf 's#%s#~#g\n' "$(plain "$HOME")"
    printf '%s\n' 's#/Users/[^/"[:space:]]+#~#g'
    full=$(id -F 2>/dev/null)
    word "$(scutil --get ComputerName 2>/dev/null)"; word "$(scutil --get LocalHostName 2>/dev/null)"; word "$(hostname -s 2>/dev/null)"
    word "$full"; word "$(id -un)"
    for part in $(printf '%s' "$full" | tr ',;' '  '); do word "$part"; done
}
names=$(rules)
# Every line of the report goes through this. First the names, twice, because two of them can share the sign between them. Then the
# paths. Four signs that no line has stand for the plugin's name (p), for the same behind a path that is done with (d), and for what
# stays: "/Applications/" before Illustrator's own folders (o), and Apple's "/System/Library/" (y).
#   In the home folder, on a disk, or in the network, a path goes up to the plugin's name, or else to the line's end.
#   In the other places, where most paths are Apple's or Adobe's, it goes if it ends at the plugin's name: first without the signs that
#   usually stand between two paths, then with them, because a folder can have them in its name.
p=$(printf '\002') d=$(printf '\003') o=$(printf '\004') y=$(printf '\005')
hide() {
    sed -E -e 's#/System/Volumes/(Data|Preboot/Cryptexes/OS)/#/#g' -e "$names" | sed -E -e "$names" |
        sed -E -e "s#$plugin#$p#g" -e "s#/System/Library/#$y#g" \
            -e "s#/Applications/(Adobe Illustrator 20[0-9][0-9]/Plug-ins(\.localized)?/)$p#$o\1$d#g" -e "s#/Applications/(Adobe Illustrator 20[0-9][0-9]/Adobe Illustrator\.app)#$o\1#g" \
            -e "s#(~|/Volumes|/Network)/[^$p$d]*$p#(a path)/$d#g" -e 's#(~|/Volumes|/Network)/.*#(a path)#' \
            -e "s#/(Applications|Library|private|opt|tmp|var|usr/local)/([^$p$d$o:'\",()]*/)?$p#(a path)/$d#g" -e "s#/(Applications|Library|private|opt|tmp|var|usr/local)/[^$p$d$o]*$p#(a path)/$d#g" \
            -e "s#$o#/Applications/#g" -e "s#$y#/System/Library/#g" -e "s#[$p$d]#$plugin#g" -e 's#[^[:space:]/]+@[^[:space:]/]+#(a mail address)#g'
}

# What the Info.plist of a program or a plugin says for a key.
info() { PlistBuddy -c "Print :$2" "$1/Contents/Info.plist" 2>/dev/null || echo "unknown"; }
refused() { printf '%s\n' "$1" | grep -q -i -e 'not permitted' -e 'denied'; }
allow="    Where macOS allows it: System Settings > Privacy & Security > Files and Folders > Terminal"

about_copy() {   # <the plugin>
    binary="$1/Contents/MacOS/$plugin"
    echo "Copy: $(place "${1%/*}")"
    echo "  Changed: $(stat -f '%Sm' "$1")"
    if [ ! -f "$binary" ]; then echo "  NOT COMPLETE: the program inside is missing, or macOS does not let Terminal look"; return; fi
    echo "  Build: $(info "$1" CFBundleGetInfoString)"
    echo "  SHA-256: $(shasum -a 256 < "$binary" | cut -c1-64)"
    echo "  Processors: $(file -b "$binary" | head -1)"
    marks=$(xattr -lr "$1" 2>&1); code=$?
    marked=$(printf '%s\n' "$marks" | grep -c 'com.apple.quarantine')
    if [ "$marked" -gt 0 ]; then echo "  BLOCKED: the mark of a download is on $marked of its files and folders"
    elif [ $code = 0 ]; then echo "  Not blocked: the mark of a download is on none of its files"
    else echo "  Blocked or not: COULD NOT BE LOOKED AT"; printf '%s\n' "$marks" | tail -1 | sed 's/^/    /'; echo "$allow"; fi
    if said=$(codesign --verify --strict --verbose=2 "$1" 2>&1); then echo "  Signature: in order"
    elif refused "$said"; then echo "  Signature: COULD NOT BE LOOKED AT"; printf '%s\n' "$said" | tail -1 | sed 's/^/    /'; echo "$allow"
    else echo "  Signature: NOT IN ORDER"; printf '%s\n' "$said" | sed 's/^/    /'; fi
    codesign -dv "$1" 2>&1 | grep -E '^(Identifier|Format|Signature|TeamIdentifier)=' | sed 's/^/    /'
}

look() {
    echo "StrokeMaster for Illustrator on the Mac: what is known when it does not load"
    echo
    echo "Date: $(date '+%Y-%m-%d %H:%M')"
    echo "macOS: $(sw_vers -productVersion) ($(sw_vers -buildVersion))"
    if [ "$(sysctl -in hw.optional.arm64)" = 1 ]; then echo "Processor: Apple silicon"; else echo "Processor: Intel"; fi
    echo "Gatekeeper: $(spctl --status 2>&1 | head -1)"
    echo
    found=0
    for app in "/Applications/Adobe Illustrator "*/"Adobe Illustrator.app"; do
        [ -d "$app" ] || continue
        found=1
        echo "Illustrator: $(info "$app" CFBundleShortVersionString)"
    done
    [ $found = 1 ] || echo "Illustrator: NONE FOUND in the folder Applications"
    if pgrep -f "MacOS/Adobe Illustrator" > /dev/null; then echo "Illustrator is running now."; else echo "Illustrator is not running now."; fi
    for prefs in "$HOME/Library/Preferences/Adobe Illustrator "[0-9][0-9]" Settings"/*/"Adobe Illustrator Prefs"; do
        [ -f "$prefs" ] || continue
        version=${prefs#"$HOME/Library/Preferences/Adobe Illustrator "}
        case $(grep -a -o '/loadAdditionalPlugins [01]' "$prefs" | head -1) in *1) set_="on" ;; *0) set_="off" ;; *) set_="not known" ;; esac
        echo "Additional Plug-ins Folder in Illustrator ${version%% *}: $set_"
    done
    echo
    [ -n "$list" ] || echo "Copy: NONE FOUND of $plugin.aip"
    [ -z "$list" ] || printf '%s\n' "$list" | while IFS= read -r copy; do about_copy "$copy"; echo; done
    crashes=$(find "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports -name '*Illustrator*' -mtime -7 -print 2>/dev/null | grep -c .)
    naming=$(find "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports -name '*Illustrator*' -mtime -7 -exec grep -l -a "$plugin" {} + 2>/dev/null | grep -c .)
    echo "Crash reports of Illustrator from the last 7 days: $crashes. That name the plugin: $naming."
    echo
    echo "The system log of the last hour, only lines that name the plugin (at most 150):"
    log show --last 1h --info --style compact --predicate 'eventMessage CONTAINS[c] "StrokeMaster" AND process != "log"' 2>&1 | tail -150
    echo "(end)"
}

echo "Looking. The system log can take a minute or two..."
text=$(look 2>&1 | hide)
# The desktop, or the home folder if macOS does not allow it, or else this window.
write() { { printf '%s\n' "$text" > "$1/$name"; } 2>/dev/null; }
if write "$HOME/Desktop"; then
    echo "Done. The report is on your desktop: $name"
elif write "$HOME"; then
    echo "Done. The report is in your home folder: $name"
    echo "In Finder, choose Go > Home."
else
    printf '\n%s\n\n' "$text"
    echo "The report could not be written. Please copy it from here instead: from the line \"StrokeMaster for Illustrator\" to"
    echo "the line \"(end)\", and nothing else. The other lines of this window show your name and your computer's name."
    exit 1
fi
echo "Please look through it before you send it."
