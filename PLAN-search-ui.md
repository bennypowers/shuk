# PLAN: Search UI rework (BzSearchBar cluster)

Status: DONE (2026-12-10, session 4). Landed as 2c9481e..4b9a808 (7 commits).
Deviations from the plan below, in bold where relevant:

- The plan assumed the fork's search widget was near `0570d6f^`; actually the
  fork's copy is a pure rename of `840c3c3` (#715) with zero fork-local
  changes (verified by normalized diff). Upstream has ~10 intermediate
  commits (pills #1125, verified-filter #848, install refactor #1190, debug
  info, popover #1373) that the chain commits sit on top of. Instead of
  replaying those, the chain was applied *adapted to the fork's own
  structure*: rename done on fork files, BzSearchBar ported as self-contained
  final state (incl. b20805b/62c3972 bar fixes), no popover/pills.
- d499389 (library-page announcement): N/A — fork has no library page with
  its own search bar; noted in 8e37e21.
- 13116bc + 9a124a0 (style/formatting): skipped — formatting-only churn
  against upstream file shape the fork doesn't have.
- 5934202 + a58dac5 combined into 04986f4 (same function, fork keeps its
  search-debounce gsetting gate).
- Found + fixed: shuk.gresource.xml wasn't updated by the rename (native
  builddir masked it with stale generated resources; flatpak build caught
  it) — 4b9a808.
- Deployed + smoke-tested: `just build-flatpak`, app runs, version 0.5.11
  (vcs=4b9a808), no template/resource errors. Manual UI pass (focus/typing/
  Orca announcement) still owed by user.

Est. effort was ~4-8h; actual well under that due to the zero-divergence
finding.

---

Original plan below.

## Goal

Bring the fork's search UI up to upstream's post-rework state: a dedicated
`BzSearchBar` widget, correct focus semantics (grab-focus selects text, no
double-focus), screen-reader announcements of result counts, and the
search-page naming/structure. User-visible: smoother typing, better a11y,
fewer focus bugs.

## Current state

- Fork: `src/shuk-search-widget.c/h/blp` (794 lines, pre-rename "SearchWidget"),
  `src/shuk-search-engine.c/h` (559 lines), plus `shuk-search-result.txt`.
- Upstream renamed SearchWidget -> SearchPage (0570d6f, #1314) and later
  extracted the bar into `bz-search-bar.c/h/blp` (3163193).
- Fork has no `bz-search-bar`, no SearchPage, no search-filter popover.

## Commit chain (in order; skip any already in fork)

Core (must, in order):
1. `0570d6f` Rename search-widget to search-page (#1314) — mechanical rename;
   decide: adopt upstream names (bz-search-page) mapped to shuk-search-page,
   or keep fork names and only restructure. Renaming is cleaner for future
   backports.
2. `3163193` ui: Introduce BzSearchBar (+475 lines, new widget) — self-contained;
   port as shuk-search-bar.
3. `5c9be58` search-page: Replace search bar box with BzSearchBar
4. `5ea92e9` search-page: Override gtk_widget_grab_focus
5. `b20805b` search-bar: Fix double focus when focusing into search bar
6. `62c3972` search-bar: Override focus to focus using search text
7. `45b1d87` search-page: Announce number of search results to screen reader
8. `d499389` library-page: Announce number of search results (needs library page
   parity check — fork has shuk-installed-page/flathub-page instead)
9. `3aff9ae` style: Tweak search bar CSS padding
10. `a58dac5` Change search delay back to 300 (#1707)
11. `5934202` Don't have a timeout for clearing search text (#1715)
12. `a2547e2` SearchPage: fix grab focus selecting all text
13. `13116bc` + `9a124a0` SearchPage style/formatting cleanups

Optional / later (do NOT block on these):
- `bb4ac62` Search filter popover (#1373) + `1c0ce32` mobile filter (#1593) +
  `74887e8`/`bd3faeb` cleanup — bigger feature; separate decision.
- `97f8652` reduce UI hitches when typing (#1644) — depends on bz-lazy-wdgt.h
  (bge); SKIP unless bge cluster lands (see PLAN-curated-rework.md).
- `012f83f`, `43f9b5b`, `6aa4634` focus fixes on tiles/pages — check relevance
  after the core lands; some may already be moot.

## Fork-specific conflicts

- Fork's `shuk-search-widget.c` has fork-local changes since the rename point
  (diff vs `0570d6f^:src/bz-search-widget.c` before starting; re-apply any
  fork-only patches onto the new structure).
- `shuk-search-engine.c` — check upstream `bz-search-engine.c` drift since
  fork's sync; engine changes are independent of the bar rework.
- GNOME Shell search provider (`shuk-gnome-shell-search-provider.c`) is
  REWRITTEN by the daemon cluster (PLAN-daemon-autoupdater.md) — do not invest
  in search-provider work here.

## Steps

1. Diff fork search files vs upstream at `0570d6f^`; list fork-only changes.
2. Land rename (0570d6f) with shuk- naming; build + test.
3. Port BzSearchBar (3163193) as new files; wire into window; build + test.
4. Apply commits 3-13 one at a time (each: cherry-pick-with-adaptation,
   `ninja -C builddir`, `meson test -C builddir`, commit).
5. Manual UI test pass (see below), fix fallout.

## Test plan

- Build + `meson test` after every commit (23 tests; no search-specific tests
  upstream, so manual):
  - Type in search: no double-focus flash; Esc/blur behavior sane.
  - Click into bar with text present: text selected (grab-focus).
  - Orca/screen-reader: result count announced (hard to verify headless —
    ask user or use accerciser).
  - Rapid typing: no hitches/regressions vs current.
- `flatpak run dev.bennypowers.Shuk/x86_64/main` smoke after deploy.

## Risks / rollback

- Risk: focus/a11y commits interact with fork's window (recently changed by
  b26a141 backport — full view is now per-navigation; search page is separate,
  low interaction). Rollback = revert individual commits; each is small.
- Do NOT interleave with daemon cluster (search provider rewrite) — order
  matters: search UI first, daemon later.