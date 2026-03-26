#!/bin/bash
#
# Install wsl-git-shim into GitHub Desktop's bundled git.
#
# Usage: ./install.sh [path-to-github-desktop-git-cmd-dir]

set -e

SHIM="$(dirname "$0")/git.exe"
if [ ! -f "$SHIM" ]; then
    echo "Error: git.exe shim not found. Run 'make' first."
    exit 1
fi

GIT_DIR="${1:-}"

if [ -z "$GIT_DIR" ]; then
    # Auto-detect: find the latest GitHub Desktop install
    WIN_USER=$(cmd.exe /C "echo %USERNAME%" 2>/dev/null | tr -d '\r' || whoami)
    PATTERN="/mnt/c/Users/$WIN_USER/AppData/Local/GitHubDesktop/app-*/resources/app/git/cmd"
    GIT_DIR=$(echo $PATTERN | tr ' ' '\n' | sort -V | tail -1)
fi

if [ ! -d "$GIT_DIR" ]; then
    echo "Error: GitHub Desktop git directory not found."
    echo "Usage: $0 <path-to-git-cmd-dir>"
    echo "  e.g. $0 '/mnt/c/Users/aleix/AppData/Local/GitHubDesktop/app-3.5.6/resources/app/git/cmd'"
    exit 1
fi

ORIGINAL="$GIT_DIR/git.exe"
BACKUP="$GIT_DIR/git-original.exe"

if [ ! -f "$ORIGINAL" ]; then
    echo "Error: git.exe not found in $GIT_DIR"
    exit 1
fi

# Verify mingw64 git exists (the shim needs it for Windows paths)
MINGW_GIT="$(dirname "$GIT_DIR")/mingw64/bin/git.exe"
if [ ! -f "$MINGW_GIT" ]; then
    echo "Error: mingw64/bin/git.exe not found. Is this a GitHub Desktop git directory?"
    exit 1
fi

if [ -f "$BACKUP" ]; then
    echo "Backup already exists at git-original.exe (previous install?), skipping backup."
else
    echo "Backing up original git.exe -> git-original.exe"
    cp "$ORIGINAL" "$BACKUP"
fi

echo "Installing shim as git.exe"
cp "$SHIM" "$ORIGINAL"

echo ""
echo "Done! GitHub Desktop will now:"
echo "  - WSL repos: use WSL's native git + SSH keys"
echo "  - Windows repos: use bundled git with SSH routed through WSL"
echo ""
echo "To uninstall: cp '$BACKUP' '$ORIGINAL'"
