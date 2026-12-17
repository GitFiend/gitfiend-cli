# Pithygit plan

Nov 26, 2026

A stripped-down GitFiend that runs as a TUI, written in [Pithy](../../pithy) to dogfood the language. The GUI app in `../gitfiend3` is the reference for behaviour and for logic worth porting, such as the commit graph and hunk handling.

## What we start from

- **Pithy** has `extern fn`, `extern type`, `ptr[T]` (including `mut out: ptr[ptr[T]]` out-parameters), `cstr`, `unsafe`, `.c` files that belong to a package, and `link "name"` through pkg-config. `examples/drift/rl` in the Pithy repo is a working binding to raylib. Missing so far: callbacks through `extern fn` types (phase 5 step 5) and threads (phase 8).
- **gitfiend3's core** is about 16.7k lines of Rust. It uses gix in 12 files and `run_git` in 12, and syntect with two-face for highlighting. It parsed git's command-line output until Aug 2026, then moved most queries to gix (`3748c34`, `1f1e869`, `91d72ab`).
- **This machine** has libgit2 1.9.7, tree-sitter 0.26 and git 2.56.

## Architecture

### Git: the command line first, libgit2 for hot spots, no gix

gix would need a Rust shim, which tests little of Pithy. The git command line fits best:

- **Few processes per refresh.**
  - `git status --porcelain=v2 --branch -z` gives the branch, ahead/behind counts and file states in one call.
  - `git for-each-ref --format=...` gives every ref.
  - `git log --format=%H%x00%P%x00...` gives the commits and can stream, so the first screen appears before the log finishes.
- **Parsing NUL-separated bytes** is the kind of code Pithy should be good at.
- **Actions hand the terminal to git.** For fetch, push, rebase and commit, the TUI suspends, runs `git`, and resumes. Git handles credential prompts, `$EDITOR` and hooks, so of gitfiend3's `credentials.rs` (962 lines) only the choice of a credential helper is needed, in `git/credentials.pithy`.
- **Committing part of the changes** writes a patch of each hunk to take and runs `git apply --cached`. As in gitfiend3, every change is in the next commit unless it is left out, and the index is only set to match when committing.

If refresh is too slow on large repositories, bind libgit2 for those queries only. It has callback-free paths for what we need: `git_revwalk` for history, `git_status_list_new` for status, and `git_patch_from_diff` with `git_patch_get_hunk` and `git_patch_get_line_in_hunk` for diffs.

### Concurrency: one thread and a `poll()` loop

The event loop polls stdin, a self-pipe written by the SIGWINCH handler, and the stdout pipes of running git processes. Long work runs as child processes whose output is read in pieces. This fits Pithy's isolated-thread model and does not wait on phase 8. The one CPU-heavy part, highlighting, works lazily on the visible lines plus a margin.

### TUI: written in Pithy over a thin C layer

- **C glue**, about 100 lines in the package's `.c` file:
  - raw mode with `tcgetattr`/`tcsetattr`, kept in C because `struct termios` differs by platform;
  - terminal size with `ioctl(TIOCGWINSZ)`;
  - the SIGWINCH handler and self-pipe;
  - `poll`, and non-blocking `read`/`write` on file descriptors.
- **In Pithy:**
  - **Rendering:** a cell buffer, a front/back diff, and ANSI output (truecolor, alternate screen, synchronized output).
  - **Input:** an escape-sequence parser for keys, SGR mouse and bracketed paste.
  - **Text width:** a Unicode width table.
  - **Widgets:** a small immediate-mode set: list, scroll view, split panes, text input. The frame is rebuilt from state on every event and the buffer is diffed, as in egui.

### Syntax highlighting, in two stages

- **Stage A, in Pithy:** a token-level highlighter for keywords, strings, comments and numbers, driven by a table of languages. Cheap, and most of the value in a diff view.
- **Stage B, tree-sitter through C:** vendor each grammar's `parser.c` as package `.c` files, ship `highlights.scm`, and use `ts_parser_parse_string` with `ts_query_cursor_next_capture`. No callbacks needed.
- **Not syntect's model:** it needs an Oniguruma regex engine and a `.sublime-syntax` interpreter.

### Escape hatch

gitfiend-core could be wrapped in a Rust `staticlib` with a flat C API and linked from Pithy. It works but defeats the purpose, so it is kept for a specific blocker only.

## Gaps to fill in Pithy

Roughly in the order the app will hit them. They are fixed in Pithy as they come up, not worked around in the app.

1. **Non-trapping UTF-8 conversion** (done: `b.try_utf8()`, `b.utf8_lossy()`). `b.utf8()` and `c.from_cstr` trap on bad bytes, and git output (paths, Latin-1 commit messages, binary-ish diffs) will hit this immediately. Something like `string.from_utf8(bytes): Option[String]` plus a lossy version.
2. **Processes and file descriptors** (done, in `os`: `spawn`, `run`, `wait`, `kill`, `read`, `write`, `close`, `poll`): spawn with pipes (`posix_spawn`), `waitpid`, `poll`, raw descriptor reads and writes.
3. **`Vec[u8]` helpers:** split on a byte, find a byte, parse integers from bytes. Git parsing stays in bytes until display.
4. **Code point decoding and display width** in `string`.
5. **Directory listing and `stat`,** so that `.git` mtimes can decide when to refresh.
6. **Found while building `term`, and fixed in Pithy:** a trap ran no cleanup, so it left the terminal raw and its message unseen (now a package's C side registers `pithy_on_trap`), and strings had no escape for ESC (now `\x1b`, up to `\x7f`).
7. **Found in step 3, not fixed yet:** `()` is not a pattern, so `Result.Ok(()) =>` must be written `Result.Ok(_) =>`; there are no tuples, so a function giving two things needs a struct or two functions.
8. **Found in step 5, fixed in Pithy:** `assert(false)` did not count as leaving a block, so a `let ... else` needed a `return` after it. Now a block also leaves through `assert(false)`, a call of a function that returns `never` (such as `os.exit`), and `while true` with no `break`; a line after one that leaves is an error.
9. **Found in step 6, not fixed yet:** a `match` used as a value takes its type from its first arm, so `Result.Ok(())` there cannot get its error type from a later `Result.Err(e)` and needs `let r: Result[(), String] =`; `Option` has no `unwrap_or`, so a default needs a `match` or a helper; `String` has `trim` but no `trim_start`.
10. **Later:** callbacks (phase 5 step 5) and threads (phase 8). Neither blocks the first version.

## Layout

One module, with packages:

| Package | Holds |
| --- | --- |
| `term` | C glue, event loop, cell buffer and renderer, input parser |
| `tui` | Widgets and layout |
| `git` | Running git, and the parsers for its output |
| `hl` | Syntax highlighting |
| `app` | Views, state and key bindings |

## Steps

1. [x] `pithy.mod` and the package skeleton. Packages are added as they get code; `term` and `demo` exist so far.
2. [x] `term` and a demo: raw mode, resize, key echo, a scrolling list. Tests the C glue and the event loop.
   - [x] A test runner in Pithy (`pithy test`, `@test`, `assert`, `assert_eq`), and tests for `term`: `pithy test term`.
3. [x] Process spawning and `from_utf8` in Pithy's std; a streaming `git log` list with a commit graph in box-drawing characters, ported from gitfiend3.
4. [x] Commit diff view with the Stage A highlighter.
5. [x] Status view: leave out files and hunks from the next commit, which takes everything else; commit through `$EDITOR`.
6. [x] Branches and refs; fetch, push and rebase by handing the terminal to git.
7. [x] Files view: browse the tree of `HEAD` or any commit with `git ls-tree -r -l` and read a file with `git cat-file blob`, in the commit view's list and line viewer.
8. [ ] Measure. Bind libgit2 for slow queries, or add tree-sitter, only where clearly needed.
