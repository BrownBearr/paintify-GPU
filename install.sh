#!/bin/bash
# Installs Paintify on macOS:
#
#   curl -fsSL https://raw.githubusercontent.com/BrownBearr/paintify-GPU/main/install.sh | bash
#
# Why a script instead of just the DMG: a browser marks everything it downloads
# as "from the internet", and macOS then refuses to open an app that is not
# notarized by Apple. Files fetched by curl carry no such mark, so the app
# opens like any other. Run it again to update.
#
# Everything is inside main(), called on the last line, so a download cut off
# halfway runs nothing at all.
set -euo pipefail

main() {
    local repo="BrownBearr/paintify-GPU"

    # uname -m says x86_64 when this shell runs under Rosetta on Apple silicon;
    # the hardware flag does not.
    local arch="x86_64"
    if [ "$(sysctl -n hw.optional.arm64 2>/dev/null || echo 0)" = "1" ]; then
        arch="arm64"
    fi

    # Global, not local: the EXIT trap runs after main has returned.
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' EXIT

    if [ -n "${PAINTIFY_ZIP:-}" ]; then
        cp "$PAINTIFY_ZIP" "$tmp/Paintify.zip"          # a local build, for testing
    else
        local api="https://api.github.com/repos/$repo/releases/latest"
        local json url
        if ! json="$(curl -fsSL "$api" 2>&1)"; then
            echo "Could not reach GitHub to find the latest Paintify:" >&2
            echo "  $json" >&2
            echo "If it says 403, GitHub is rate-limiting this network; try again in an hour," >&2
            echo "or download the zip from https://github.com/$repo/releases/latest" >&2
            exit 1
        fi
        url="$(printf '%s' "$json" | grep -o "https://[^\"]*-macOS-$arch\.zip" | head -1 || true)"
        if [ -z "$url" ]; then
            echo "Could not find a Paintify download for this Mac ($arch)." >&2
            exit 1
        fi
        echo "Downloading $(basename "$url")..."
        curl -fL --progress-bar "$url" -o "$tmp/Paintify.zip"
    fi

    ditto -x -k "$tmp/Paintify.zip" "$tmp"
    if [ ! -d "$tmp/Paintify.app" ]; then
        echo "The download did not contain Paintify.app." >&2
        exit 1
    fi

    local dest="/Applications"
    if [ ! -w "$dest" ]; then
        dest="$HOME/Applications"
        echo "No write access to /Applications, installing in $dest instead."
    fi
    mkdir -p "$dest"

    # Copy next to the old app first, so a failed copy leaves it untouched.
    local staged="$dest/.Paintify.app.new"
    rm -rf "$staged"
    ditto "$tmp/Paintify.app" "$staged"
    # Belt and braces: clear the mark in case the zip came through a browser.
    xattr -dr com.apple.quarantine "$staged" 2>/dev/null || true

    # Ask a running copy to quit the normal way, rather than killing it.
    if pgrep -x Paintify >/dev/null 2>&1; then
        echo "Quitting the running Paintify..."
        osascript -e 'quit app "Paintify"' >/dev/null 2>&1 || true
        local i
        for i in 1 2 3 4 5 6 7 8 9 10; do
            pgrep -x Paintify >/dev/null 2>&1 || break
            sleep 1
        done
        if pgrep -x Paintify >/dev/null 2>&1; then
            rm -rf "$staged"
            echo "Paintify is still open. Quit it, then run this again." >&2
            exit 1
        fi
    fi

    rm -rf "$dest/Paintify.app"
    mv "$staged" "$dest/Paintify.app"

    echo "Installed Paintify in $dest."
    if ! command -v ffmpeg >/dev/null 2>&1 && [ ! -x /opt/homebrew/bin/ffmpeg ] && [ ! -x /usr/local/bin/ffmpeg ]; then
        echo "For video, also install ffmpeg:  brew install ffmpeg"
    fi
    [ -n "${PAINTIFY_NO_OPEN:-}" ] || open "$dest/Paintify.app"
}

main "$@"
