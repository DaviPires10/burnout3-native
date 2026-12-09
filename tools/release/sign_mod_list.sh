#!/usr/bin/env bash
# sign_mod_list.sh -- signs the GET MODS list (mods/catalogue.ini) with the release key, as SHA256SUMS is signed for a
# release (docs/release/RELEASING.md "Signing the mod list"): writes mods/catalogue.ini.sig, then checks it.
#
#   tools/release/sign_mod_list.sh <your release key>
#
# The launcher uses the list it reads from main only when catalogue.ini.sig is a valid signature by the key in
# src/b3launcher/update_key.h, in the namespace burnout3-native-mods (getmods.h kSignatureNamespace; not the update's,
# so neither signature can stand for the other). Commit both files together; test_launcher_getmods checks they match.
# Raise [catalogue] serial at each change: a changed list whose serial is not above the committed one is refused.
set -euo pipefail
PORT=$(cd "$(dirname "$0")/../.." && pwd)
NS=burnout3-native-mods
KEY=${1:-}
[ -n "$KEY" ] && [ -f "$KEY" ] || { echo "usage: tools/release/sign_mod_list.sh <your release key (the private key file)>" >&2; exit 2; }
LIST=$PORT/mods/catalogue.ini
# review (rollback): a changed list must raise [catalogue] serial (launchers refuse an online list older than theirs)
serial_of() { sed -n 's/^[[:space:]]*serial[[:space:]]*=[[:space:]]*\([0-9][0-9]*\)[[:space:]]*$/\1/p' | head -1; }
NEW=$(serial_of < "$LIST")
[ -n "$NEW" ] || { echo "sign_mod_list: mods/catalogue.ini has no serial = <number> in [catalogue]" >&2; exit 1; }
if OLD_TEXT=$(git -C "$PORT" show HEAD:mods/catalogue.ini 2>/dev/null) && [ "$OLD_TEXT" != "$(cat "$LIST")" ]; then
    OLD=$(printf '%s\n' "$OLD_TEXT" | serial_of)
    if [ -n "$OLD" ] && [ "$NEW" -le "$OLD" ]; then
        echo "sign_mod_list: the list changed since the last commit but its serial is still $NEW: raise it (serial = $((OLD + 1)))" >&2
        exit 1
    fi
fi
rm -f "$LIST.sig"
ssh-keygen -Y sign -q -f "$KEY" -n "$NS" "$LIST"   # writes mods/catalogue.ini.sig
# the check: by the public key the launcher has (update_key.h), in the list's namespace
PUB=$(sed -n 's/^inline constexpr const char\* kReleaseKey = "\(.*\)";$/\1/p' "$PORT/src/b3launcher/update_key.h")
[ -n "$PUB" ] || { echo "sign_mod_list: no release key in src/b3launcher/update_key.h" >&2; exit 1; }
ALLOWED=$(mktemp)
trap 'rm -f "$ALLOWED"' EXIT
printf 'release %s\n' "$PUB" > "$ALLOWED"
if ! ssh-keygen -Y verify -f "$ALLOWED" -I release -n "$NS" -s "$LIST.sig" < "$LIST"; then
    rm -f "$LIST.sig"
    echo "sign_mod_list: that key is not the release key in src/b3launcher/update_key.h: nothing kept" >&2
    exit 1
fi
echo "sign_mod_list: signed mods/catalogue.ini, serial $NEW (mods/catalogue.ini.sig); commit both"
