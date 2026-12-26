#!/bin/bash
# For the Mac test build of StrokeMaster for Illustrator, when Window > StrokeMaster is not there. It writes what macOS knows
# about the plugin to the file "StrokeMaster load report.txt" on the desktop: where its copies are, whether they are blocked,
# their signature and processors, Illustrator's version, and the lines of the system log that name the plugin. It changes
# nothing else. Home folders, the names of the account, and the name of the computer are replaced by ~.
#
# In Terminal, type bash and a space, drag this file into the window, and press Return.
# Only bash 3.2 and programs that every Mac has: lipo, otool, and the like would ask to install Apple's developer tools.

export LC_ALL=C PATH=/usr/bin:/bin:/usr/sbin:/sbin:/usr/libexec
plugin=StrokeMasterRegionProbe
report="$HOME/Desktop/StrokeMaster load report.txt"
here=$(cd "$(dirname "$0")" && pwd)

# sed commands that take out who uses this Mac. A name counts where it stands as a word of its own.
plain() { printf '%s' "$1" | sed -e 's/[[\.*^$|(){}+?#]/\\&/g'; }
word() { [ ${#1} -lt 2 ] || printf 's#(^|[^[:alnum:]])%s([^[:alnum:]]|$)#\\1~\\2#g\n' "$(plain "$1")"; }
rules() {
    printf 's#%s#~#g\n' "$(plain "$HOME")"
    printf '%s\n' 's#/Users(/Shared)#/(shared)#g' 's#/Users/[^/"[:space:]]+#~#g'
    full=$(id -F 2>/dev/null)
    word "$(scutil --get ComputerName 2>/dev/null)"; word "$(scutil --get LocalHostName 2>/dev/null)"; word "$(hostname -s 2>/dev/null)"
    word "$full"; word "$(id -un)"
    for part in $full; do [ ${#part} -lt 3 ] || word "$part"; done
}
names=$(rules)
hide() { sed -E -e "$names" | sed -E -e "$names"; }   # twice, because two names can share the sign between them

# Every copy of the plugin: in Illustrator's own folders, beside this file, and wherever Spotlight knows one.
copies() {
    for d in "/Applications/Adobe Illustrator "* "$HOME/Library/Application Support/Adobe/Adobe Illustrator "* "$here"; do
        [ -d "$d" ] && find "$d" -name '*.app' -prune -o -name "$plugin.aip" -prune -print 2>/dev/null
    done
    mdfind "kMDItemFSName == '$plugin.aip'" 2>/dev/null
}

# What the Info.plist of a program or a plugin says for a key.
info() { PlistBuddy -c "Print :$2" "$1/Contents/Info.plist" 2>/dev/null || echo "unknown"; }

about_copy() {   # <the plugin>
    binary="$1/Contents/MacOS/$plugin"
    echo "Copy: $1"
    echo "  Changed: $(stat -f '%Sm' "$1")"
    if [ ! -f "$binary" ]; then echo "  NOT COMPLETE: the program inside is missing"; return; fi
    echo "  Build: $(info "$1" CFBundleGetInfoString)"
    echo "  SHA-256: $(shasum -a 256 < "$binary" | cut -c1-64)"
    echo "  Processors: $(file -b "$binary" | head -1)"
    marked=$(xattr -lr "$1" 2>/dev/null | grep -c 'com.apple.quarantine')
    if [ "$marked" -gt 0 ]; then echo "  BLOCKED: the mark of a download is on $marked of its files and folders"; else echo "  Not blocked: the mark of a download is on none of its files"; fi
    if codesign --verify --strict "$1" 2>/dev/null; then echo "  Signature: in order"; else echo "  Signature: NOT IN ORDER"; codesign --verify --strict --verbose=2 "$1" 2>&1 | sed 's/^/    /'; fi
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
        echo "Illustrator: $(info "$app" CFBundleShortVersionString), $app"
    done
    [ $found = 1 ] || echo "Illustrator: NONE FOUND in the folder Applications"
    if pgrep -f "MacOS/Adobe Illustrator" > /dev/null; then echo "Illustrator is running now."; else echo "Illustrator is not running now."; fi
    for prefs in "$HOME/Library/Preferences/Adobe Illustrator "*" Settings"/*/"Adobe Illustrator Prefs"; do
        [ -f "$prefs" ] || continue
        echo "Additional Plug-ins Folder (1 is on): $(grep -a -o '/loadAdditionalPlugins [01]' "$prefs" | head -1 | cut -d' ' -f2), $prefs"
    done
    echo
    list=$(copies | sort -u)
    [ -n "$list" ] || echo "Copy: NONE FOUND of $plugin.aip"
    [ -z "$list" ] || printf '%s\n' "$list" | while IFS= read -r copy; do about_copy "$copy"; echo; done
    crashes=$(find "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports -name '*Illustrator*' -mtime -7 -print 2>/dev/null | grep -c .)
    naming=$(find "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports -name '*Illustrator*' -mtime -7 -exec grep -l -a "$plugin" {} + 2>/dev/null | grep -c .)
    echo "Crash reports of Illustrator from the last 7 days: $crashes. That name the plugin: $naming."
    echo
    echo "The system log of the last hour, only lines that name the plugin (at most 150):"
    log show --last 1h --info --style compact --predicate 'eventMessage CONTAINS[c] "StrokeMaster"' 2>&1 | tail -150
    echo "(end)"
}

echo "Looking. The system log can take a minute or two..."
text=$(look 2>&1 | hide)
if printf '%s\n' "$text" 2>/dev/null > "$report"; then
    echo "Done. The report is on your desktop: StrokeMaster load report.txt"
    echo "Please look through it before you send it."
else
    printf '%s\n' "$text"
    echo
    echo "The report could not be put on the desktop. Please copy the text above instead."
fi
