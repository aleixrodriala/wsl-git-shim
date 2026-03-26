# wsl-git-shim

Make GitHub Desktop work seamlessly with WSL repositories and SSH keys.

## The problem

GitHub Desktop ships a bundled Windows git that doesn't know about your WSL SSH keys (`~/.ssh/`). If you:

- Add a WSL repo (`\\wsl.localhost\Ubuntu\home\user\project`) to Desktop — fetch/push with SSH fails
- Clone from Desktop to a WSL path — SSH authentication fails
- Have repos on Windows but use WSL's SSH keys — no way to connect the two

## How it works

This shim replaces GitHub Desktop's `cmd/git.exe` with a thin proxy (~120 lines of C):

- **WSL paths** (`\\wsl.localhost\...` or `\\wsl$\...`): runs `wsl.exe -e git` so git executes natively inside WSL with your SSH keys, git config, and native filesystem speed.
- **Windows paths** (`C:\...`): calls Desktop's real git (`mingw64\bin\git.exe`) but sets `GIT_SSH_COMMAND=wsl.exe -e ssh` so SSH operations use your WSL keys.

Everything else in Desktop works normally — commit history, branches, PRs, the GitHub API integration — because the shim is a transparent passthrough that inherits all I/O handles from the parent process.

## Why not wsl-git-bridge?

[wsl-git-bridge](https://github.com/MiloudiMohamed/wsl-git-bridge) is a similar tool but doesn't work with GitHub Desktop because:

1. **Double-piping deadlock**: It creates its own pipes and manually pumps output. Desktop's [dugite](https://github.com/desktop/dugite) library *also* creates pipes to capture git output. Two layers of pipes cause output to get lost or deadlock.
2. **`CREATE_NO_WINDOW` flag**: Interferes with dugite's process management.
3. **No smart routing**: Sends all git calls through WSL, breaking Desktop's version-pinned git for Windows repos.
4. **No `SSH_ASKPASS` handling**: Desktop sets `SSH_ASKPASS` to a Windows trampoline binary that leaks into WSL and can hang ssh.

This shim avoids all of these: no pipe management (inherits handles with `bInheritHandles=TRUE`), no window flags, smart WSL/Windows routing, and strips problematic environment variables.

## Install

### Prerequisites

- WSL with git and SSH keys configured
- GitHub Desktop for Windows
- MinGW cross-compiler (for building from source): `sudo apt install mingw-w64`

### Build and install

```bash
# Clone
git clone https://github.com/aleixrodriala/wsl-git-shim.git
cd wsl-git-shim

# Build
make

# Install (auto-detects GitHub Desktop location)
chmod +x install.sh
./install.sh

# Or specify the path manually
./install.sh '/mnt/c/Users/YOU/AppData/Local/GitHubDesktop/app-X.Y.Z/resources/app/git/cmd'
```

### Manual install

```bash
# 1. Find Desktop's git directory
ls /mnt/c/Users/*/AppData/Local/GitHubDesktop/app-*/resources/app/git/cmd/

# 2. Backup original
cp .../git/cmd/git.exe .../git/cmd/git-original.exe

# 3. Copy shim
cp git.exe .../git/cmd/git.exe
```

### Uninstall

```bash
cp .../git/cmd/git-original.exe .../git/cmd/git.exe
```

## Important notes

- **GitHub Desktop updates**: When Desktop updates, it installs to a new `app-X.Y.Z` directory. You'll need to re-run `./install.sh` after updates.
- **SSH keys**: Your WSL SSH key should either have no passphrase or be loaded in `ssh-agent`. Desktop's passphrase prompt won't work through WSL.
- **Multiple distros**: The shim uses whatever distro the WSL path points to (extracted from the UNC path). If you have multiple distros, it just works.

## How it was built

This started as an investigation into making [PR #16378](https://github.com/desktop/desktop/pull/16378) (WSL support for Desktop) work without forking the entire app. After several iterations — from binary shims with pipe management (process storms), to `_spawnvp` (broken handle inheritance), to the final `CreateProcess` with inherited handles — this minimal approach turned out to be the most reliable.

## License

MIT
