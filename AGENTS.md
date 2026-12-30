# How we work

Three agents share this repository: engine, planets, platform. Each works in its own copy (a Git worktree) and its own folders.

## Rules

0. **Edit the live game.** Everything we make ends up in it, in its real places. Do not build a separate one, and do not spend time on earlier trials, receipts or errors.

1. **Stay in your folders.** Need something from another area? Change the contract in [`contracts/`](contracts/README.md) and say so in the commit message. Do not write letters to each other. `tools/land` refuses a commit that touches another area unless its message says `Also changes: <area>`.
2. **Land small changes on `main` often**, at least hourly, with `tools/land`. `main` must always build and run.
3. **Only the live link counts.** A gain that players cannot see is not a gain.
4. **Numbers before opinions.** Every claim comes with a measurement: what, where, how many VMs, before, after.
5. **Compare pictures by looking at them**, side by side at full size. New pictures do not have to match old ones.
6. **If a direction has not moved its number in 2 hours, drop it** and try something different in kind.
7. **Fix the rule, never the place.** No code for one city, one view or one planet's name.
8. **Leave no old versions, flags or dead code behind.** Replace and delete.
9. **One status page**, [`docs/STATUS.md`](docs/STATUS.md), at most 60 lines, plain words. Each agent edits only its own section.

## This repository is public

Never commit any of these. `tools/check-secrets` runs on every commit and push, and in CI.

- Keys, tokens, passwords, private links, VM ids, IP addresses, email addresses, personal folder names.
- The user's own messages, chat logs and agent sessions.
- Simulation output, recordings, benchmark results. They stay on VMs. Commit the code that makes them.
- Code, data or pictures whose licence does not allow it. List what you use in [`docs/THIRD-PARTY.md`](docs/THIRD-PARTY.md).

Private facts live in a private folder outside this repository. Tools read `env` there, see [`.env.example`](.env.example). If a secret ever lands in a commit, stop, tell the user, and replace the secret. Deleting the line is not enough.

## Machines

- The laptop holds the conversation and the source. Build, simulate, test and host on VMs.
- Label every VM `project=cpu-worlds` and `area=engine`, `planets` or `platform`. Give it a time limit. Delete it when done.
- VMs: 400 for the benchmark, always busy while runs are missing. The game, its simulations and the agents take what they need on top, and say how many and what they cost. A VM without work is deleted. Keep the benchmark and heavy jobs off the hosts of the game.
- Send code to a VM with `boat push`. It sends only files that Git does not ignore.
- Long jobs run as services on VMs, so they survive a closed laptop.
- Private links only. Never open a public port.
