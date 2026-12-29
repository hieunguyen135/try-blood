# try — a Blood implementation

An inline fuzzy picker for short-lived project directories, based on [tobi/try-cli](https://github.com/tobi/try-cli/tree/1a0bc44). Blood handles workspace operations directly. The optional shell hook does one thing: change the caller’s directory. No `eval`, shell scripts or subprocess shell are involved in normal workspace operations. Git is needed for clones and worktrees.

## Get started

Built with [Blood](https://github.com/anomalyco/blood) 0.0.23 (`304e45c1`), Clang and `just` on x86-64 Linux. Put `blood` on PATH or set `BLOOD` to its absolute path. Run `just build` from this directory for a size-optimized native release (`--opt z --lto full`). `./try` immediately opens the picker, even without a hook. `./try --help` lists the commands.

To have `try` change directories in the current shell, run **one** of these:

```sh
source <(./try init bash)  # Bash
source <(./try init zsh)   # Zsh
./try init fish | source   # Fish
```

For persistent use, put the binary on PATH and add the corresponding line without `./` to your shell configuration. `init` prints the function; it never edits a file. The generated hook pins the executable and root to absolute paths. Set a custom root with `try init zsh ~/scratch`, or pass `--path DIR` to any invocation. The default is `~/src/tries`. `try init [path]` infers the shell from `SHELL`.

## Commands

```sh
try                          # fuzzy picker, most recent first
try redis                    # start with a query
try cd new                   # search for a reserved word like “new”
try new two words            # create YYYY-MM-DD-two-words and enter it
try list                     # ranked directory names, one per line
try list redis | head -5     # ordinary pipelines work with the hook
try rename two-words demo    # preserve the date prefix and enter the result
try remove demo              # requires typing YES to confirm
try https://github.com/user/repo.git
try clone git@github.com:user/repo.git demo
try . feature                # shorthand for try worktree feature
try worktree ./repo feature  # explicit Git repository
```

`rename` and `remove` require an exact directory name or a unique suffix after `YYYY-MM-DD-`. They never act on the highest fuzzy match. If ambiguous, use the full name from `try list`. Rename will not replace an existing target. New names allow ASCII letters, numbers, underscores, dots, spaces and hyphens. Spaces and repeated hyphens become one hyphen.

Clones use `YYYY-MM-DD-owner-repo` or `YYYY-MM-DD-name`. Local paths work with `clone`. Worktrees get a numeric suffix on collision. Outside a Git repository `try . feature` creates a plain dated directory. `try ./repo worktree feature` is also supported.

## Picker

Navigate with arrows, Ctrl-P/N or Ctrl-K/J at end of input. Ctrl-A/E, Ctrl-B/F, Ctrl-W, Ctrl-U, Ctrl-K, Delete and Backspace edit the field. Enter visits a match and updates its mtime, or creates the dated directory shown on the new row. Ctrl-R renames the selection. A date prefix is prefilled; Ctrl-U clears it.

Ctrl-D toggles deletion marks. Enter opens a confirmation for the visible marked rows. **Typing `YES` and pressing Enter permanently removes those directories and their contents.** A marked directory symlink is unlinked, not traversed. Esc or Ctrl-C backs out of a dialog, clears marks, then cancels. Set `NO_COLOR` or pass `--no-colors` to disable styling.

The picker uses `/dev/tty` and up to 16 rows of the normal screen. It redraws from its starting line instead of jumping to the top left or switching to an alternate buffer. Resize, fragmented UTF-8 and escape sequences, bracketed paste, and terminal restoration are handled in `terminal.blood` and `keys.blood`.

## Navigation protocol

`operations.blood` turns typed requests into filesystem operations and Git argument vectors. Outcomes are `Done`, `Navigate(path)`, `Cancelled` or `Failed(message)`. Only the CLI adapter knows which shell channel to use.

- Without a hook, successful navigation prints the absolute destination on stdout. The executable cannot change its parent's working directory.
- With `--cd-fd=N` (an open writable descriptor, N ≥ 3), only a successful navigation writes a single newline-terminated absolute path to that descriptor. No navigation means no bytes. `list`, help and version stay on stdout. Diagnostics go to stderr. Paths containing line breaks or ASCII control characters are rejected.
- `hook.blood` uses FD 3. Bash and Zsh save stdout on FD 4 for the duration of the call. Fish pipes FD 3 directly to `read`. The shell only performs a quoted `cd` after a successful exit with a nonempty path. Git children do not inherit the navigation descriptor.
- Explicit `try exec` is the old script-printing interface in `legacy.blood`. It can create the root, but does not perform the requested action. The hook never calls it. The new command names remain ordinary search terms in this compatibility mode.

## Portable build

`try.com` is a single Cosmopolitan Actually Portable Executable containing both x86-64 and AArch64 code. Use `./try.com` in place of `./try`, including `source <(./try.com init bash)`. Git is still needed for Git operations. On Unix without an APE handler, launch from a shell (`sh ./try.com --help`); direct `execve` from a non-shell program may report `ENOEXEC`. Cosmopolitan can extract its loader to `$TMPDIR` or `$HOME` on first launch. No global installation is required here.

Build on Linux with Blood 0.0.23, Clang and LLD 23, Bash, GNU utilities, ripgrep, and the unpacked Cosmopolitan 5.1.0 toolchain (download and checksum in `cosmo.sh`):

```sh
export COSMOCC=/path/to/cosmocc/bin/cosmocc
just ape             # build and exercise try.com
just arm             # test that same file via qemu-aarch64 -cpu cortex-a53
just cosmo           # optional static Linux x86-64 ELF: try-cosmo
```

`main` selects `provide { Backend }`. The `Files`, `System` and `TerminalHost` services in `platform.blood` isolate filesystem operations, executable discovery, spawning, and the terminal. The linear console must be consumed during cleanup. `native.blood` provides standard Blood layers. `ape/build.sh` stages the same application with `ape/portable.blood.in` instead, adding the Cosmo FFI allowlist only in the temporary package. The C code bridges platform layouts and APIs; selection, naming, confirmation, Git arguments, and navigation remain in Blood.

The build merges release Blood LLVM IR with LLD and optimizes for size (`-Oz`) once per architecture. The APE links Cosmopolitan’s `-mtiny` runtime, trading runtime tracing and some throughput for size. It compiles generic Blood LLVM IR for each architecture, adapts thread-local storage (including preserving x86 flags and reserving ARM registers), and remaps generated runtime calls before linking. This is tied to the compiler ABI: review the IR, runtime map and TLS handling when changing compiler versions. Both Cosmopolitan outputs use the same provider. Neither depends on the native Linux terminal backend.

Tested on Linux x86-64 and Linux AArch64 under QEMU user emulation. This is not evidence of native ARM hardware, macOS, BSD or Windows compatibility. A Wine smoke test stalled at startup; do not rely on Windows support. The hooks target Bash, Zsh and Fish, not PowerShell. Named time zones use the host zone database when available, otherwise Cosmopolitan's embedded subset.

## Verification

`just verify` runs Blood check, lint, release tests and build, local Git and shell integration, and real pseudo-terminal tests (requires `uv` and Python 3.11+). Bash is required; Zsh and Fish are exercised when installed. Tests use private temporary roots and local repositories. `just stress` adds development tests, 4,096 seeds per generated property in release, and separate complete and 128-seed runs for ASan, UBSan and both guard-page directions. Blood's `--seeds` selects only parameterized tests. `just verify-all` combines these with both Cosmopolitan builds and ARM emulation; set `QEMU_ARM` to override `qemu-aarch64`.

- `picker_verification.blood` checks production `press` against bounded expectations: 1,168 transitions from 73 browser states, 1,555 delete edit prefixes and 259 rename edit prefixes. Both submit and both cancel keys are checked at every prefix.
- `property_tests.blood` generates fragmented and malformed input, names, queries, catalogs, viewport sizes and confirmations. `files_tests.blood` uses `provide` with `std.sys.MemFs` and a recording process layer to exercise real workspace logic without executing Git.
- The integration suite checks shell quoting, FD isolation, Git, collisions, symlinks and dates. PTYs cover navigation, paste, resize, cancellation, signals, cursor visibility, no screen switching and exact terminal restoration. Under QEMU direct invocations exercise ARM; a generated hook correctly pins the real binary and re-enters the host architecture.

These are tests and bounded model checks, not an unbounded proof. Native sanitizer runs do not instrument the Cosmopolitan executable. Filesystem preflight checks are not transactions; use a trusted workspace root, not one an attacker can modify concurrently.

For deterministic playback without a terminal:

```sh
./try exec --path /tmp/tries --and-keys 'demo,ENTER'
TRY_WIDTH=72 TRY_HEIGHT=14 ./try exec --path /tmp/tries --no-colors --and-exit
```

`--and-exit` renders to stderr and cancels. Only a redirected, colored snapshot begins with ANSI cursor-home for standalone replay. Live rendering stays inline. Injected keys can be comma-separated symbolic names, literal text, `TYPE=...` or raw key bytes.

The separate C-era compatibility suite is `tobi/try` commit `7e80ab47a26397616a71c20d8678b413c3ab0b38`. Run from this directory with a temporary HOME:

```sh
suite=/path/to/try/spec/tests/runner.sh
home=$(mktemp -d)
HOME=$home bash "$suite" "$PWD/try.com"
HOME=$home bash "$suite" "qemu-aarch64 -cpu cortex-a53 ${COSMOCC%/*}/ape-aarch64.elf $PWD/try.com"
```
