/*
 * wsl-git-shim — Make GitHub Desktop work seamlessly with WSL repositories.
 *
 * Replaces GitHub Desktop's bundled cmd/git.exe with a thin shim that:
 *
 * - WSL paths (\\wsl.localhost\... or \\wsl$\...):
 *   Routes to "wsl.exe -e git" so git runs natively inside WSL.
 *   SSH keys (~/.ssh) and git config from WSL are used automatically.
 *   Strips SSH_ASKPASS/DISPLAY to prevent Desktop's Windows-only trampoline
 *   from leaking into WSL and breaking ssh.
 *
 * - Windows paths (C:\...):
 *   Calls the real git at mingw64/bin/git.exe directly.
 *   Sets GIT_SSH_COMMAND=wsl.exe -e ssh so SSH operations use WSL's keys.
 *
 * Key design decision: NO pipe management. GitHub Desktop's dugite library
 * already creates pipes to capture git output. This shim uses CreateProcess
 * with bInheritHandles=TRUE and no flags, so dugite's pipes flow through
 * transparently. This is why wsl-git-bridge (which creates its own pipes)
 * doesn't work with Desktop — double-piping causes deadlocks.
 *
 * https://github.com/aleixrodriala/wsl-git-shim
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int is_wsl_path(const char *path) {
    return (_strnicmp(path, "\\\\wsl.localhost\\", 16) == 0 ||
            _strnicmp(path, "\\\\wsl$\\", 7) == 0);
}

static int parse_wsl_path(const char *win_path, char *linux_path, size_t size) {
    const char *start;
    if (_strnicmp(win_path, "\\\\wsl.localhost\\", 16) == 0)
        start = win_path + 16;
    else if (_strnicmp(win_path, "\\\\wsl$\\", 7) == 0)
        start = win_path + 7;
    else
        return 0;

    const char *slash = strchr(start, '\\');
    if (!slash) {
        snprintf(linux_path, size, "/");
        return 1;
    }

    snprintf(linux_path, size, "%s", slash);
    for (int i = 0; linux_path[i]; i++)
        if (linux_path[i] == '\\') linux_path[i] = '/';

    return 1;
}

static int get_mingw_git_path(char *buf, size_t size) {
    DWORD len = GetModuleFileName(NULL, buf, (DWORD)size);
    if (len == 0 || len >= size) return 0;

    /* Navigate from cmd/git.exe up to git/, then into mingw64/bin/git.exe */
    char *last_slash = strrchr(buf, '\\');
    if (!last_slash) return 0;
    *last_slash = '\0';

    last_slash = strrchr(buf, '\\');
    if (!last_slash) return 0;
    last_slash[1] = '\0';

    strncat(buf, "mingw64\\bin\\git.exe", size - strlen(buf) - 1);
    return 1;
}

static void append_arg(char *cmdline, size_t size, const char *arg) {
    size_t len = strlen(cmdline);
    if (len + 1 < size) { cmdline[len] = ' '; cmdline[len + 1] = '\0'; }

    len = strlen(cmdline);
    if (len + 2 < size) { cmdline[len] = '"'; cmdline[len + 1] = '\0'; }

    for (const char *p = arg; *p; p++) {
        len = strlen(cmdline);
        if (len + 3 >= size) break;
        if (*p == '"') {
            cmdline[len] = '\\'; cmdline[len + 1] = '"'; cmdline[len + 2] = '\0';
        } else {
            cmdline[len] = *p; cmdline[len + 1] = '\0';
        }
    }

    len = strlen(cmdline);
    if (len + 2 < size) { cmdline[len] = '"'; cmdline[len + 1] = '\0'; }
}

static DWORD run_inherit(char *cmdline) {
    STARTUPINFO si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcess(NULL, cmdline, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
        return 1;

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return exit_code;
}

int main(int argc, char *argv[]) {
    char win_cwd[4096];
    if (GetCurrentDirectory(sizeof(win_cwd), win_cwd) == 0)
        return 1;

    char cmdline[32768];

    if (is_wsl_path(win_cwd)) {
        char linux_path[4096];
        parse_wsl_path(win_cwd, linux_path, sizeof(linux_path));

        snprintf(cmdline, sizeof(cmdline),
                 "wsl.exe --cd \"%s\" -e env -u SSH_ASKPASS -u DISPLAY git",
                 linux_path);

        for (int i = 1; i < argc; i++)
            append_arg(cmdline, sizeof(cmdline), argv[i]);

    } else {
        char real_git[MAX_PATH];
        if (!get_mingw_git_path(real_git, sizeof(real_git)))
            return 1;

        SetEnvironmentVariable("GIT_SSH_COMMAND", "wsl.exe -e ssh");
        SetEnvironmentVariable("SSH_ASKPASS", "");

        snprintf(cmdline, sizeof(cmdline), "\"%s\"", real_git);

        for (int i = 1; i < argc; i++)
            append_arg(cmdline, sizeof(cmdline), argv[i]);
    }

    return (int)run_inherit(cmdline);
}
