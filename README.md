# GitFiend CLI

A terminal version of GitFiend, written in Pithy. See [docs/plan.md](docs/plan.md).

```
pithy build --release
cd some/repo && path/to/gitfiend
```

## Keys

| View | Keys |
| --- | --- |
| Log | `j`/`k` move, `enter` open a commit or the changes row, `s` changes, `b` branches, `n` new branch at the commit, `i` rebase the commits after it interactively, `r` reload, `q` quit |
| Log and branches | `f` fetch, `p` pull, `P` push (setting an upstream the first time) |
| Branches | `enter` check out, `n` new branch, `d` delete, `m` merge into the current branch, `r` rebase the current branch onto it, `o` show in the log, `esc` back |
| Changes | `space` leave out a file or hunk, or put it back, `a`/`u` put back or leave out all, `tab` switch to hunks, `m` write the message (`esc` when done), `c` commit; after a stopped merge or rebase, `C` continue and `A` abort |

When the working tree has changes, they are a row above the commits, with a line to the commit `HEAD` is on. It is selected and opened like a commit; `n` there makes a branch at `HEAD` that takes the changes along.

Nothing needs staging: a commit takes every change in the working tree, new files included, except what is left out in the changes view, as whole files (`[ ]`) or single hunks (`[-]` for a file partly left out). What is left out is kept until the file is no longer changed. Git's index is set to match only when committing, so anything staged some other way is replaced by the changes view's choice. After a stopped merge or rebase, the commit takes every change.

The changes have a message, as a commit does: the first entry of their list. What is written there is kept in the git directory, so it survives quitting, until `c` commits with it. With no message, `c` opens the message for writing; `esc`, then `c` again, commits.

The top bar shows the branch `HEAD` is on and its upstream, with `↑` the commits to push and `↓` the commits to pull, as of the last fetch.

Fetch, pull, push, merge, rebase and commit hand the terminal to git, so passwords, `$EDITOR` and hooks work as they do in a shell.
