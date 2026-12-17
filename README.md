# Pithygit

A terminal version of GitFiend, written in Pithy. See [docs/plan.md](docs/plan.md).

## Install

With [Rust](https://rustup.rs) 1.99 or later, a C compiler (`cc`) and git:

```
cargo install --git https://github.com/GitFiend/pithygit --locked
cd some/repo && pgit
```

This also fetches and builds the Pithy compiler, which is only used for the build and is not installed. To update, run it again. Windows is not supported.

## Develop

Working on pgit needs the Pithy compiler itself, at the `rev` in [Cargo.toml](Cargo.toml) or later:

```
cargo install --git https://github.com/GitFiend/pithy.git --rev <rev> --locked pithy
```

Then, in this repository:

```
pithy build --release   # makes ./pgit
pithy test app          # and git, graph, hl, term
pithy install           # puts pgit in ~/.local/bin
```

`cargo build --release` works here too, and makes `target/release/pgit`.

## Keys

| View | Keys |
| --- | --- |
| Log | `j`/`k` move, `enter` open a commit or the changes row, `s` changes, `b` branches, `t` all files at the commit, `n` new branch at the commit, `i` rebase the commits after it interactively, `r` reload, `q` quit |
| Log and branches | `f` fetch, `p` pull, `P` push (setting an upstream the first time) |
| Branches | `enter` check out, `n` new branch, `d` delete, `m` merge into the current branch, `r` rebase the current branch onto it, `o` show in the log, `esc` back |
| Commit | `j`/`k` file, `space`/`b` page, `J`/`K` line, `t` all files at the commit, `esc` back |
| Files | `j`/`k` move, `enter` open a directory, or on a narrow screen show a file, `space`/`b` page, `J`/`K` line, `g`/`G` top and bottom, `esc` up a directory |
| Changes | `space` leave out a file or hunk, or put it back, `a`/`u` put back or leave out all, `tab` switch to hunks, `m` write the message (`esc` when done), `c` commit; after a stopped merge or rebase, `C` continue and `A` abort |

The bottom bar shows the keys that fit. `?` or `F1`, or the `≡` button at its right, opens a menu of every action in the view; `j`/`k` and `enter` pick one, or press its key. The keys on the bar and the menu's items can be clicked or tapped. Every view has a button at the bar's left, `‹` and where it goes (`‹ commits`, `‹ files`, `‹ done`), which does what `esc` does: back one step. In the log it is `‹ quit`. Questions have `yes` and `no` buttons.

Some terminals on phones and tablets, such as Rex, send swipes as scrolling and do not send taps. Until pgit sees a click or a tap, with its release, a swipe that starts on a button (a key on the bar, `‹`, `≡`, a menu item, `yes` or `no`) presses it, and the rest of that swipe does nothing. To see what a terminal sends, run with `PGIT_INPUT_LOG=path`, which writes the bytes read to that file.

Below 100 columns, the commit and changes views show either their list of files or a file's diff, across the screen. `enter` in a commit, or `tab` in the changes, shows the diff, as does a tap on the file already selected; `esc` goes back to the list. Diffs there show one line number, without `+` or `-`, and hunk headings are cut to where they start and the code they are in. The diff of a commit, or of the changes, is every file's, one after another, each under a heading: scrolling goes on from one file to the next, and the file selected is the one at the top. In a commit, `j`/`k` go to the next or previous file's heading; in the changes' hunks, they go on from a file's last hunk to the next file's first, and the hunk selected follows scrolling. At any width, a diff line too long for its pane wraps, at a space when there is one, with its line numbers on its first row only.

The files view lists every file as it was at the commit selected in the log, or at `HEAD` from the changes row, one directory at a time, directories first, and shows the file selected with its line numbers, highlighted. A tap on a directory opens it; the button at the bar's left goes up one, and from the top back to the log, or to the commit when `t` was pressed there. Below 100 columns it shows the list or a file, as the commit view does, and there `j`/`k` go to the next or previous file in the directory. Binary files, submodules and files over 1 MB are not shown.

When the working tree has changes, they are a row above the commits, with a line to the commit `HEAD` is on. It is selected and opened like a commit; `n` there makes a branch at `HEAD` that takes the changes along.

Nothing needs staging: a commit takes every change in the working tree, new files included, except what is left out in the changes view, as whole files (`[ ]`) or single hunks (`[-]` for a file partly left out). What is left out is kept until the file is no longer changed. Git's index is set to match only when committing, so anything staged some other way is replaced by the changes view's choice. After a stopped merge or rebase, the commit takes every change.

When pgit starts with changes in the working tree, it opens on them, showing their diff on a narrow screen; `‹ commits` goes to the log.

The changes have a message, as a commit does: the first entry of their list. What is written there is kept in the git directory, so it survives quitting, until `c` commits with it. With no message, `c` opens the message for writing; `esc`, then `c` again, commits.

Changes made elsewhere show up by themselves, keeping the place on screen: the repository is loaded again every 3 seconds, or every 10 while the terminal does not have the focus, less often when loading is slow, and on switching to pgit's window or tab. The terminal has to report focus for the last, and to slow down without it: most do, and tmux does with `set -g focus-events on`.

The top bar shows the branch `HEAD` is on and its upstream, with `↑` the commits to push and `↓` the commits to pull, as of the last fetch.

The branches view shows two comparisons. Beside a branch's upstream (`→ origin`) are the commits to push and pull, as in the top bar, or `not pushed` when it has none. The column on the right is against the branch `HEAD` is on: `↑` the commits the branch has that the current one lacks, `↓` those it lacks, and `=` when they are at the same commit. That column needs git 2.41 or later, and is left out without it.

Fetch, pull, push, merge, rebase and commit hand the terminal to git, so passwords, `$EDITOR` and hooks work as they do in a shell.

Git asks for a password on the terminal, not in a window, unless `core.askPass` or `GIT_ASKPASS` is set. What is typed is remembered by the `credential.helper` in git's configuration. With none set, pgit has git use one that is installed: Git Credential Manager, or else the keyring (`git-credential-libsecret`, or `git-credential-osxkeychain` on a Mac), with `git-credential-oauth` for signing in with a browser if that is there. With no keyring, git keeps the password in memory for 8 hours, also after pgit quits. Git's configuration is not changed.
