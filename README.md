# NCD — NewChangeDirectory

**Jump anywhere in your filesystem in a few keystrokes. Built for humans at the prompt and for AI coding agents.**

NCD is a modern take on the MS-DOS-era **Norton Change Directory**: it indexes every directory on your drives into a compact binary database, so `ncd tests` takes you straight to the folder you meant instead of a chain of `cd ../../..` and tab-guessing. The same index is exposed through a deterministic `--agent:` interface, so coding agents can find and manage directories with one cheap call instead of repeated `find` / `ls` sweeps.

Written in C11. Runs on Windows (x64, ARM64) and Linux (x64, ARM64, RISC-V), including WSL.

![NCD selector: search for "src", type "acme" to filter, Enter to jump](assets/screenshots/ncd-selector.png)

---

## Why NCD?

### For humans: type a fragment, land in the directory

- **Search by fragment.** `ncd downloads`, `ncd down*`, or `ncd -z donloads` (typo-tolerant).
- **Chain fragments.** `ncd contoso/2026` matches `.../clients/contoso/reports/2026`. The parts must appear in order, but the levels between them can be skipped.
- **Pick from a live list.** When several directories match, an interactive selector opens. Start typing to filter it, then press Enter.
- **Browse when you don't know the name.** `ncd .` opens a two-pane navigator with the siblings of the current directory above and its children below.
- **It learns.** The directory you pick for a search moves to the top the next time you run that search.
- **Bookmarks and history.** `ncd -g:@proj` tags the current directory, and `ncd @proj` jumps back to it. `ncd -0` ping-pongs between your last two directories.

### For AI agents: one call, structured answer

Agents that explore a filesystem with `find`, `ls -R` and `tree` waste tokens on output they then have to parse. `ncd --agent:<cmd>` answers from the index with compact text or `--json`, uses stable exit codes, and never opens an interactive UI:

```bash
ncd --agent:query tests --json --limit 5        # where are the "tests" dirs?
ncd --agent:tree ~/projects/acme-api --depth 2  # structure from the index, no disk walk
ncd --agent:check ~/projects/infra/terraform    # EXISTS / NOT_FOUND + exit code
ncd --agent:mkdir ~/projects/acme-api/src/routes --json
```

There is also an optional **MCP server** (`mcp_server/`) that exposes these commands as tools to MCP clients such as Claude Desktop.

### Companion: LOC for files

NCD works at the **directory** level. Its sibling project **[LOC](https://github.com/DanDuncalf/loc)** targets the **file** level: line counting and code search today, with an agent-facing interface for indexed file, symbol and text lookup in development. NCD finds *where* to work, and LOC finds *what* to read once you are there.

---

## Quick start

### 1. Install a release package

Download the archive for your platform from [Releases](https://github.com/DanDuncalf/NewChangeDirectory/releases).

**Linux / WSL** (`linux-x64`, `linux-arm64`, `linux-riscv64`):

```bash
tar -xzf NCD-<version>-linux-x64.tar.gz
cd NCD-<version>-linux-x64
sudo ./install.sh            # → /usr/local/bin   (or: ./install.sh ~/.local/bin)
source ~/.bashrc
```

**Windows** (`windows-x64`, `windows-arm64`): extract the ZIP and run `install.bat`. It asks for a scope:

| Choice | Binaries + wrappers | PATH | Data |
|---|---|---|---|
| `[1] All users` (default, needs Admin) | `%ProgramFiles%\NCD\bin` | Machine | `%ProgramData%\NCD` |
| `[2] Current user` | `%LOCALAPPDATA%\NCD\bin` | User | `%LOCALAPPDATA%\NCD` |

### 2. Shell integration (required for `cd` to stick)

A child process can't change its parent shell's working directory. NCD gets around this by having the binary (`NewChangeDirectory`) write the chosen path to a small result file (`ncd_result.sh` in `$XDG_RUNTIME_DIR` or `/tmp`; `%TEMP%\ncd_result.bat` on Windows). A wrapper, which runs in your shell, then reads that file and performs the `cd`.

| Shell | Wrapper | Setup |
|---|---|---|
| **bash** (Linux, WSL) | `ncd`, a script that must be **sourced** | `install.sh` adds this to `~/.bashrc`: `ncd() { source /usr/local/bin/ncd "$@"; }` |
| **CMD** (Windows) | `ncd.bat` | On `PATH` after `install.bat`; keep it next to `NewChangeDirectory.exe` |

Tab completion (it uses `--agent:complete`) is available for bash, zsh and PowerShell:

```bash
source completions/ncd.bash                   # bash (install.sh installs it system-wide)
fpath+=(/path/to/completions); autoload -U compinit && compinit   # zsh: uses completions/_ncd
. /path/to/completions/ncd.ps1                # PowerShell: add to $PROFILE
```

> Only bash and CMD ship a wrapper that changes directory. The zsh and PowerShell scripts provide completion only.

### 3. Build the index and go

```bash
ncd -r              # scan all drives / mounted filesystems (multi-threaded)
ncd downloads       # jump
ncd .               # browse
ncd -v              # version
```

Scans run one worker thread per drive or mount. Automatic rescans are off by default. To turn them on, set **Auto-rescan hours** (1–168) in `ncd -c`. NCD then starts a background rescan after a successful jump whenever the index is older than that.

### Build from source

The build scripts compile `src/` together with a sibling platform library at `../shared` (`platform.c`, `strbuilder.c`, `common.c`). Check that repository out next to this one first.

```bash
./build.sh                  # Linux, GCC (CC=clang ./build.sh for Clang); also: x64 | arm64 | riscv64 | all | debug
```
```bat
build.bat                   :: Windows, MSVC (auto-detects Visual Studio 2019/2022)
make                        :: Windows, MinGW-w64
```

---

## Interactive reference

![NCD navigator mode](assets/screenshots/ncd-navigator.png)

### Selector (several matches)

| Key | Action |
|---|---|
| `↑` `↓` | Move selection |
| `PgUp` `PgDn` / `Home` `End` | Page / jump to first or last |
| *type characters* | Live-filter the list (matches anywhere in the path) |
| `Backspace` | Remove the last filter character |
| `Tab` | Open the navigator on the highlighted directory |
| `Enter` | `cd` to the highlighted directory |
| `Esc` | Clear the filter; press again to cancel |

### Navigator (`ncd .`, `ncd /`, `ncd C:`, or `Tab` from the selector)

| Key | Action |
|---|---|
| `↑` `↓` | Move to the previous / next sibling directory |
| `→` | Enter the highlighted child |
| `←` | Go up to the parent |
| `Tab` | Cycle the highlighted child |
| `Home` `End` | First / last sibling |
| `Enter` | `cd` to the current directory |
| `Backspace` | Return to the selector (when opened from it) |
| `Esc` | Cancel |

### History browser (`ncd -h`)

`↑` `↓` `PgUp` `PgDn` `Home` `End` to move, `Enter` to jump, `Del` to remove an entry, `Esc` to cancel.

---

## Command reference

On Windows, `/x` works as an alias for `-x`, one flag at a time. Run `ncd -?` or `ncd --help` for the built-in help.

| Command | What it does |
|---|---|
| `ncd <search>` | Find and jump. Supports `*` and `?` wildcards and `a/b` chains |
| `ncd -i` / `-s` / `-a <search>` | Include hidden / system / all directories (flags can be bundled, e.g. `-az`) |
| `ncd -z <search>` | Fuzzy, typo-tolerant match |
| `ncd .` · `ncd /` · `ncd C:` | Navigator from the current directory, the filesystem root, or a drive root |
| `ncd @<group>` | Jump to a bookmark group |
| `ncd -g:@<name>` · `-G:@<name>` · `-g:l` | Add the current directory to a group · remove it · list groups |
| `ncd -0` | Swap to the previous directory |
| `ncd -1` … `-9` | Jump to history entry N (`-1` = oldest, `-9` = newest) |
| `ncd -h` · `-h:l` · `-h:c` · `-h:c3` | Browse history · list · clear · remove entry 3 |
| `ncd -f` · `-f:c` | Show / clear frequent searches |
| `ncd -r` | Rescan all drives (Windows) or mounted filesystems (Linux) |
| `ncd -r:bde` · `-r:-c` | Rescan only drives B, D, E · all drives except C |
| `ncd -r:/` | Linux: rescan the root filesystem only (skips `/mnt/*`) |
| `ncd -r <path>` · `-r .` | Rescan one directory subtree |
| `ncd -x:<pat>` · `-X:<pat>` · `-x:l` | Add / remove / list exclusion patterns |
| `ncd -c` | Edit default options interactively |
| `ncd -t:<sec>` · `--retry:<n>` | Scan timeout · service-busy retry count |
| `ncd -d:<path>` | Use an alternate database file |
| `ncd -u:8` · `-u:16` | Database text encoding (UTF-8 / UTF-16) |
| `ncd -v` | Version |

### Agent mode (`--agent:<cmd>`)

Agent commands print to stdout, never open the TUI, and exit `0` for success or found and `1` for not found or an error. Add `--json` for machine-readable output (each object carries `"v":1`).

![NCD agent mode output](assets/screenshots/ncd-agent.png)

| Command | Purpose | Key options |
|---|---|---|
| `query <search>` | Search the index | `--json`, `--limit N`, `--all`, `--depth` (shallowest first) |
| `ls <path>` | List the live filesystem | `--depth N`, `--dirs-only`, `--files-only`, `--pattern <glob>`, `--json` |
| `tree <path>` | Directory structure from the index | `--depth N` (default 3), `--flat`, `--json` |
| `check <path>` | Path in the index? Prints `EXISTS` / `NOT_FOUND` | `--db-age`, `--stats`, `--service-status`, `--json` |
| `complete <partial>` | Completion candidates | `--limit N` (default 20), `--json` |
| `mkdir <path>` | Create a directory and add it to the index | `--dry-run`, `--parents-required`, `--force`, `--mode`, `--verify`, `--json` |
| `mkdirs <spec>` | Create a tree from JSON or indented text (or `--file`, or stdin) | `--atomic`, `--dry-run`, `--stop-on-error`, `--verify`, `--json` |
| `rmdir <path>` · `rmdirs <path>` | Remove an empty directory · a tree (requires `--force`) | `--dry-run`, `--preserve-root`, `--json` |
| `mv <src> <dst>` | Move or rename | `--force` (empty destination only), `--json` |
| `ln <target> <link>` | Symbolic link | `--json` |
| `verify <path>` | Check existence, emptiness, mode, or tree shape | `--empty`, `--mode`, `--tree <spec>`, `--json` |
| `chmod <path>` | Linux only | `--mode <octal>`, `--recursive`, `--json` |
| `quit` | Ask the resident service to shut down | `--json` |
| `help` | Built-in agent help | |

Full flag matrix: [docs/agent_mode.md](docs/agent_mode.md).

**Example `CLAUDE.md` / `AGENTS.md` snippet for your projects:**

```markdown
To locate directories, use `ncd --agent:query <name> --json --limit 10` instead of `find`.
To see a project's layout, use `ncd --agent:tree <path> --depth 2 --flat`.
To confirm a path exists, use `ncd --agent:check <path>` (exit code 0 = exists).
```

**MCP server:** `pip install ./mcp_server`, then register the `ncd-mcp-server` command with your MCP client. Set `NCD_BINARY_PATH` if `NewChangeDirectory` isn't on `PATH`. The tools are `ncd_query`, `ncd_ls`, `ncd_tree`, `ncd_check`, `ncd_complete`, `ncd_mkdir`, `ncd_mkdirs`, `ncd_rmdir`, `ncd_rmdirs`, `ncd_mv`, `ncd_ln`, `ncd_verify`, `ncd_chmod` and `ncd_help`. See [mcp_server/README.md](mcp_server/README.md).

---

## How it works

```
 ncd (bash) / ncd.bat (CMD)              ← wrapper: runs the binary, then cd's
        │
 NewChangeDirectory  ──► matcher (chains, wildcards, fuzzy) + learned ranking
        │
  state backend ─┬─ service: NCDService keeps the index in shared memory (zero-copy)
                 └─ standalone: loads per-drive database files from disk
        │
 scanner: one thread per drive/mount → ncd_<drive>.database (binary, per drive)
```

- **Compact index.** Each directory is stored as a 12-byte record (a parent index and an offset into a shared string pool), with one binary file per drive or mount (`NCDB` magic, versioned). Because the data is per drive, a single drive can be rescanned without touching the others.
- **Optional resident service.** `NCDService` (started with `ncd_service start`, or installed as a Windows service or the systemd unit in `packaging/linux/ncd.service`) keeps the index in shared memory, so clients skip loading from disk. If the service isn't running, NCD silently falls back to standalone mode.
- **Safe writes.** Database files are written to a temporary file and then renamed into place, keeping a `.old` backup.
- **Where data lives.** By default the data is system-wide: `%ProgramData%\NCD` on Windows, `/var/lib/ncd` on Linux. With `--user-mode` it is per user: `%LOCALAPPDATA%\NCD` on Windows, `${XDG_DATA_HOME:-~/.local/share}/ncd` on Linux.
- **Cross-platform.** OS-specific code sits behind a platform layer: Win32 threads and console on Windows; pthreads, termios and ANSI escape codes on Linux. Under WSL, `/mnt/<x>` mounts map to drive letters.

Deeper dives: [docs/architecture/OVERVIEW.md](docs/architecture/OVERVIEW.md) · [docs/service_vs_standalone.md](docs/service_vs_standalone.md) · [AGENTS.md](AGENTS.md)

---

## Development

```bash
python test/runner.py            # build if needed, then run all tests (Windows + Linux via WSL)
python test/runner.py unit       # unit tests only (also: integration, --quick, --repair)
cd test && make test             # Linux test targets (also: fuzz, bench, corruption)
```

`python test/generate_report.py` writes `test.results`, which is checked in with each commit. CI (`.github/workflows/ci.yml`) requires zero failures and zero skips on both platforms, and pushing a `v*` tag runs the release workflow that builds the packages. See [AGENT_TESTING_GUIDE.md](AGENT_TESTING_GUIDE.md) for details.

README screenshots are generated by `scripts/screenshots/capture.sh`. It drives the real binary in tmux against a throwaway demo tree and renders the result with `render_ansi.py`. It needs tmux and Python with Pillow.

## License

MIT © 2026 Threadbull LLC. See [LICENSE](LICENSE).

## Credits

Inspired by **Norton Change Directory (NCD)** from Peter Norton's Norton Utilities for MS-DOS.
