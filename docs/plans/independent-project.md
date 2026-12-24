# Plan: make this an independent project

Status: agreed by the owner on 2026-12-23. Step 1 is written. The rest is on hold until the owner says to continue.

This file is the working plan. The last step of the roadmap removes it: the lasting record goes to `README.md`,
`CREDITS.md`, `CLAUDE.md` and the wiki.

## Goal

This repository stops being a fork that follows
[`rtl-airband/RTLSDR-Airband`](https://github.com/rtl-airband/RTLSDR-Airband) and becomes its own project, with its own
direction, documentation and releases. It always credits the original project and its authors.

The project keeps the name **RTLSDR-Airband**.

What users have today keeps working. These do not change:

- the program name `rtl_airband`, its install path and its service files
- configuration files and the control socket protocol
- metric names
- the `Features:` line of `rtl_airband -v`, including the word `fork`. rtl-airband-panel looks for that word to recognize
  this project's builds

Not in scope: rewriting code to replace upstream's work, changing the license, or rewriting git history.

## Where things stand

Checked on 2026-12-23 against upstream `main` at `040caa6`.

- This repository has every upstream commit, plus 139 of its own (merges included). The split starts from a clean point.
- The code difference is already large: 85 files, about 21,000 lines added and 800 removed.
- `CLAUDE.md` still says that the value of the repository is staying close to upstream. That rule goes away.
- The README, wiki, sample configurations, service file and issue templates send users to upstream for the manual,
  downloads or help.
- The GitHub copy is still marked as a fork of upstream, so a pull request opened there goes to upstream by default.

## Credit

Credit is a permanent rule of the project, not a one-time edit.

1. The top of the README and the wiki home page say that the project is based on RTLSDR-Airband, with a link to upstream.
2. A new `CREDITS.md` gives the history and the people:

   | Who | Part |
   |---|---|
   | Wong Man Hang (microtony) | Original author, 2014 |
   | Tomasz Lemiech (szpajder) | Maintainer and main author, copyright 2015-2022 |
   | charlie-foxtrot and `rtl-airband` | Later maintainer, copyright 2022 onward; the upstream project |
   | Everyone in upstream's thank-you list and git history | Contributions, testing |
   | yegors | `post_write_script` and `min_rx_seconds` |
   | Authors of the bundled code | `gpu_fft`, `rtl-sdr`, the Iris CMake module |

3. The existing thank-you list stays in the README, marked as upstream's own words.
4. The full git history stays, so each commit keeps its author.
5. Existing copyright lines are never removed. New ones are added beside them.
6. `CLAUDE.md` states these rules, so that later changes follow them.

## License

The code is under the GNU GPL, version 2 or any later version. The original authors hold copyright on their parts, so
the project stays under that license. This is a reading of the license text, not legal advice.

| Requirement | Today | Plan |
|---|---|---|
| Keep notices and ship the license (section 1) | Met. No upstream copyright line was removed | Keep |
| Changed files say that they were changed, and when (section 2a) | Was missing. Step 1 adds a dated notice to all 29 changed files that are not documents; `CREDITS.md` and the README cover the documents | Keep the dates current |
| The whole work stays under the GPL (section 2b) | Met | Keep |
| Binaries come with their source (section 3) | rtl-airband-panel releases include a source archive | Check it again at the first release after the split |

Smaller gaps, also closed in step 1:

- 14 files written here had a license notice but no copyright line.
- 9 files written here named only charlie-foxtrot as the copyright holder. Every commit to them is the owner's, so the
  owner's line is added. The existing line stays.
- `src/CMakeModules/FindRTLSDR.cmake` is from the Iris Project under the GNU LGPL, version 3 or later. It only helps the
  build find a library. The README's list of bundled code left it out.

## Name

No licensing conflict was found with keeping the name.

- The GPL has no rule about project names, and the repository has no trademark notice or naming policy.
- A web search found no trademark for "RTLSDR-Airband". It was not a full search of trademark registers. "RTL-SDR Blog" is
  registered, but that registration claims no right to "RTL-SDR" alone.
- There is precedent: upstream itself separated from `microtony/RTLSDR-Airband` at version 5.0.0 and kept the name.

The cost of the same name is confusion about which project someone has. The GPL's preamble makes the same point: people
should know that a modified version is not the original. So the README, wiki home page, releases and issue templates say
"jschmall/RTLSDR-Airband" and state that upstream does not maintain or support it.

## After the split

### Upstream changes

Upstream is still active, and its fixes are useful.

- Stop merging all of upstream `main`.
- Look at new upstream commits before each minor release. Take the useful ones one at a time with `git cherry-pick -x`,
  which keeps the author and records the source commit.
- Keep the `upstream` remote, for fetching only.
- Code here may move, be renamed or be removed without regard to merge conflicts with upstream. Picks become harder over
  time, and that is accepted.

### Wiki

The wiki stays, with all of upstream's pages and their history, and becomes this project's own manual. It grows from there.

- It already contains every commit of upstream's wiki, plus this project's own pages (checked on 2026-12-23).
- Upstream's rule that Claude only suggests wiki text and a person makes the edit does not apply here. Claude edits this
  wiki directly as part of a change.
- Upstream's own wiki is still never edited from here.
- The home page credits the original authors, because most of the manual is their work.
- Pages that describe upstream's downloads or container images change to this project's. Images that load from upstream's
  wiki load from this one instead; the files are already here.
- After the split, useful changes to upstream's wiki are taken one at a time, like code.

### Versions

- The first independent release is **v8.0.0**. It marks the split. It must not break a configuration file, and its release
  notes say so.
- After that, version numbers follow this project only. They no longer have to stay above upstream's.
- The two projects can then use the same number for different code. That has happened already (`v5.3.0`, `v6.3.0`,
  `v6.3.1`), and the `Features:` line tells them apart.
- `CHANGELOG.md` stopped on 2026-07-23. Bring it up to date and keep it so.

### Change records

`FORK-DELTA.md` keeps its file name and item numbers, because code comments refer to them. It stays as the record of what
differs from upstream at the split. Changes made after v8.0.0 go to `CHANGELOG.md`, and design notes go beside the code or
to `docs/`.

### Automatic checks

The GitHub workflows came from upstream and have never run here. One needs upstream's own Raspberry Pi hardware, and one
creates version tags, which only the owner does here. Remove those two. Keep the others until checks run on Forgejo.

**Do this before the GitHub copy is separated.** GitHub treats workflows in forks more strictly, so separating could start
them. The container workflow would then publish images on each update of `main` and once a day.

## Roadmap

Steps 0 to 2 are this pull request. Each later step is its own pull request, except the owner's steps.

- [x] 0. This plan
- [x] 1. **Credit and license.** `CREDITS.md`, README opening and license section, change notices,
      missing copyright lines, credit rules in `CLAUDE.md`. Needs a test build before merge
- [ ] 2. **Direction.** Rewrite the fork rules in `CLAUDE.md`; label `FORK-DELTA.md` as the record at the split
- [ ] 3. **Links and help.** Service file, sample configurations, issue templates and build messages point to this project.
      Links that credit upstream or explain history stay
- [ ] 4. **Wiki.** Keep the original pages and make it this project's manual: credit on the home page, install steps,
      images, and "fork-only" labels reworded
- [ ] 5. **Workflows.** Remove the two that do not apply; decide on the container images
- [ ] 6. **Release.** Changelog, build and tests, trial on one low-priority SDR. Then the owner creates `v8.0.0`
- [ ] 7. **GitHub (owner).** Separate the GitHub copy from upstream, see below
- [ ] 8. **rtl-airband-panel.** Update its wording and its bundled version. Remove this plan

Steps 1 to 5 change comments, text and settings, not how the program behaves. Step 1 touches C++ files, so it needs one
build before merge. Builds wait until the owner says that the build machine is ready.

### Broadcastify Calls (PR 34)

That work does not depend on this plan, and either can merge first. Both edit `README.md` and `FORK-DELTA.md`, so the second
one to merge may need small conflict fixes. If Calls is ready before v8.0.0 it uses item 62 as planned.

### Separating the GitHub copy (step 7)

GitHub offers "Leave fork network" in the repository settings, under "Danger Zone". See
[GitHub's description](https://docs.github.com/en/pull-requests/how-tos/work-with-forks/detaching-a-fork).

- It cannot be undone.
- Commits stay. Issues, pull requests, the wiki, stars and watchers on GitHub are lost. The Forgejo copies are not affected.
- Pull requests opened there then go to this project, not upstream.
- Afterwards, check that the Forgejo mirror still updates `main`, tags and the wiki, that it still leaves work branches out,
  and that rtl-airband-panel can still fetch its bundled source.

## Decisions

| Topic | Decision | By |
|---|---|---|
| Name | Keep RTLSDR-Airband | Owner, 2026-12-23 |
| Credit to the original project | Always | Owner, 2026-12-23 |
| Upstream changes | Take useful ones one at a time | Owner, 2026-12-23 |
| Wiki | Keep the original and add to it; Claude may edit it directly | Owner, 2026-12-23 |
| First independent version | v8.0.0, with no breaking change | Owner, 2026-12-23 |
| GitHub copy | Separate it, after steps 1 to 6 | Owner, 2026-12-23 |
