#!/usr/bin/env bash
#
# Make a macOS app bundle stand on its own.
#
# macdeployqt copies Qt and most of what the main binary links against, but it
# does not chase every library-to-library reference: a dylib it copied in can
# still name a Homebrew path for one of *its* dependencies. The bundle then
# runs on the machine that built it and aborts at launch anywhere else, with
# "Library not loaded: /opt/homebrew/...", before any of our code runs.
#
# So this walks the bundle repeatedly -- copying in anything still referenced
# from outside, rewriting the reference to @executable_path -- until a pass
# finds nothing left to do. Then it re-signs, because install_name_tool
# invalidates the signature and an unsigned arm64 binary will not launch.
#
# Usage: macos-bundle-fixup.sh <path to .app>

set -euo pipefail

APP="${1:?usage: $0 <path to .app>}"
FRAMEWORKS="$APP/Contents/Frameworks"
mkdir -p "$FRAMEWORKS"

# A path is "outside" if it is neither already relative to the bundle nor part
# of macOS itself. /usr/lib and /System are present on every Mac; anything else
# has to come with us.
is_external() {
  case "$1" in
    @*|/usr/lib/*|/System/*) return 1 ;;
    /*) return 0 ;;
    *) return 1 ;;
  esac
}

machos() {
  find "$APP" -type f \( -perm -u+x -o -name '*.dylib' -o -name '*.so' \) -print0 |
    while IFS= read -r -d '' f; do
      file -b "$f" | grep -q 'Mach-O' && printf '%s\n' "$f"
    done
}

# A dylib carries its own install name, and macdeployqt leaves that alone for
# the ones it copies in itself -- so a bundled library can still announce
# itself by the path it was built at. Nothing loads it by that name once the
# references are rewritten, but it reads as an external dependency to anything
# auditing the bundle, including upstream's sanity check.
for lib in "$FRAMEWORKS"/*.dylib; do
  [ -f "$lib" ] || continue
  chmod u+w "$lib"
  install_name_tool -id "@executable_path/../Frameworks/$(basename "$lib")" \
    "$lib" 2>/dev/null || true
done

for pass in 1 2 3 4 5; do
  changed=0
  while IFS= read -r macho; do
    while IFS= read -r dep; do
      is_external "$dep" || continue
      base="$(basename "$dep")"

      # Bring it along if this is the first time we have seen it.
      if [ ! -f "$FRAMEWORKS/$base" ]; then
        cp -L "$dep" "$FRAMEWORKS/$base" 2>/dev/null || continue
        chmod u+w "$FRAMEWORKS/$base"
        install_name_tool -id "@executable_path/../Frameworks/$base" \
          "$FRAMEWORKS/$base" 2>/dev/null || true
        echo "  bundled $base"
        changed=1
      fi

      install_name_tool -change "$dep" "@executable_path/../Frameworks/$base" \
        "$macho" 2>/dev/null || true
      changed=1
    done < <(otool -L "$macho" | tail -n +2 | awk '{print $1}')
  done < <(machos)

  [ "$changed" -eq 0 ] && { echo "  settled after $((pass - 1)) pass(es)"; break; }
done

# install_name_tool invalidates the signature; on Apple Silicon an unsigned
# binary is killed at launch, so this is not optional.
codesign --force --deep --sign - "$APP" 2>/dev/null

echo "  remaining external references:"
machos | while IFS= read -r m; do
  otool -L "$m" | tail -n +2 | awk '{print $1}' | grep -E '^/(opt|usr/local)/' || true
done | sort -u | sed 's/^/    /'
