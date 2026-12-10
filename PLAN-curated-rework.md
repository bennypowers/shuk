# PLAN: Curated system rework (+ bge library port)

Status: DONE except item 12 (#1823 home-page sections, decide separately)
and 4844406 (article custom tile hook — DEFERRED, needs the hooks-dialog
cluster + entry_group_new_for_single_entry + new app-tile API the fork
lacks). All sessions landed on backport-upstream-2; build + tests green.
- S1: f7e3da4, ec018e1, a49ef15
- S2: 34b59f9, 5fdfeee, 4f28107, 4995540 (carousel sync: 317825e/9265b62/1430a76)
- S3: 89a9c02 (Phase C rework, incl. b1a31ce), 9ef3770, 81575b3, 523f094,
  1ec3948, 0cdac9e (Phase D)
- 5ae18cb N/A (fork metainfo has its own screenshots)
- Phase D discovery: 6 of the 11 "quickies" (e02bdcc, 5768798, b5db4e7,
  f0e36af, 8787145, 18e35a0) are ancestors of b1a31ce — their curated-file
  changes came with the Phase C adoption; only hunks in non-adopted files
  (window.blp, style.css, application.c, full-view, main-config) needed
  separate application.
Est. effort:
2-4 sessions. LARGEST cluster — blocked on porting the `bge/` (Bazaar GTK
Extensions) library first.

Session 1 findings:
- Fork lacks src/bz-animation.c AND src/bz-carousel.c (never had the
  upstream pre-move files), so move-commits can't be cherry-picked.
  bge/ was vendored at target states instead (squashed, noted in commit
  messages). Animation squashed through 82ab3a9; carousel through e8c1e42
  (which folds in 9dfa48a-era bge changes — 9dfa48a itself only touched src/).
- gtk 4.22.1 risk cleared: GNOME 50 runtime ships gtk4 4.22.5 (system SDK
  too). 07430a3 applied as-is.
- Wiring per 465af33: subdir('bge') root meson, bge_dep in shuk_deps,
  bge_init() in main.c. libbge-0.1.so builds; no src consumer yet.

Session 2 findings:
- Fork's shuk-markdown-render.c verified byte-identical to upstream
  1e67bb0~1 modulo renames — no fork patches lost when replaced.
- bge synced to 6f37572~1 wholesale (markdown series + interleaved
  non-wdgt fixes); wdgt/bge-demo excluded per plan (bge.h/libbge.c/
  meson.build adapted). gtksourceview-5 5.20 + md4c both available
  (system & GNOME 50 SDK); no manifest changes.
- Upstream markdown *feature* commits split across the rework boundary:
  tables (75cdd21) + no-wrap (4a1ef8c) land AFTER 6f37572 → they are
  Phase D material, not A.5 prereqs. 6144b01/e2047f9 touch the
  appstream-description-render chain (329bbc1 #874 rework) the fork
  lacks — separate cluster, still deferred.
- 9f24b74 (remove BzInhibitedScrollable) N/A — fork never had it.
- Fork's reduced-motion featured-carousel backport (e433bde) is NOT
  superseded: bge-animation only checks gtk-enable-animations. Kept.
- Ported src/shuk-template-callbacks (is_gt et al.) — needed by the new
  featured-carousel blp, likely by Phase C blps too.
- Fork's featured carousel keeps its group-clicked signal API
  (apps-page/flathub-page consumers); upstream switched to a
  window.show-group action the fork lacks.

Session 3 findings:
- Phase C applied as a b1a31ce tree-state adoption with renames, per plan.
  Fork adaptations for missing window GAction layer: curated-view gains
  group-selected (restored) + group-install; section-view relays tile
  clicks/rich-tile installs via dynamic-list bind-widget; window wires
  group-install to try_transact; shuk_window_bulk_install is a minimal
  fork stand-in (single AdwAlertDialog confirm over all group entries).
- shuk-article screenshot clicks adapted to the fork's pre-rework
  screenshot-page API (no captions); upstream 93cf1bd reworked that
  cluster — candidate for a separate backport.
- css: per-config `css:` YAML blocks stop working (upstream removed the
  property in the rework; fork 8b54d45 had restored it — regression is
  upstream-intended).
- Fork's curated-view.blp keeps its own `title: _("Browser")` stack-page
  title (fork drift, preserved).
- 4844406 deferred (hooks cluster). #1823 home-page sections left for a
  separate decision.
- TODO before deploy: `just build-flatpak` (gresource staleness check)
  + UI pass over articles/banners/rich list-types + Install All.

## Goal

Upstream reworked the curated (Flathub editorial) pages in 6f37572 (#1655,
47 files, +2850/-878): declarative article/section/row model, markdown
rendering improvements, featured-carousel-view extraction, and Flathub
curated sections on the home page (#1823). The rework is built on the `bge/`
widget library, which the fork does not have at all.

## Current state

- Fork: curated files at the PRE-rework structure (shuk-curated-view,
  shuk-section-view, shuk-row-view, shuk-featured-carousel on AdwCarousel,
  shuk-markdown-render at src/ not bge/). No `bge/` directory. No wdgt system.
- Upstream: `bge/` = 17 files (animation, carousel, markdown-render, wdgt
  widget-format, marshalers). Featured carousel switched to BgeCarousel
  (9dfa48a). Global progress bar was remade on wdgt (bb25876, #1358) — fork
  still has the pre-wdgt 664-line shuk-global-progress.c.

## Dependency graph (what must land before 6f37572)

Phase A — bge library core (only what the rework needs; NOT the whole lib):
1. `465af33` Init BGE + `b8c3f42` missed files + `ef23b9b` year fix — create
   bge/ build scaffolding (meson subproject dir, marshalers, version macros).
2. `73422b7`, `5670e7b`, `2e909b6`, `82ab3a9` — bge animation (DexFuture /
   DexCancellable integration; fork is on Dex 1.2.1 already, OK).
3. `394dcb2`, `a8606d8`, `f1e3722`, `cab7087`, `372a988`, `8ed498f`, `bb73bff`,
   `40461d0`, `7c80e95`, `e8c1e42` — BgeCarousel widget.
4. `07430a3` require gtk 4.22.1 — CHECK: GNOME 50 runtime gtk version; fork
   meson may need the same bump.
5. `1e67bb0`, `2d3bb3f`, `feb2253`, `b40c657` — BgeMarkdownRender (init +
   fixes). This moves/replaces src/shuk-markdown-render.c.
   - Also needs markdown feature commits it builds on: `75cdd21` tables
     (#1687), `4a1ef8c` no-wrap tables (#1697), `6144b01` links (#1238),
     `377b239` dark/light, `0e5e4ef` bind-inline-uri, `9f4b8ee` images.
   - NOTE: e2047f9 (code/em spacing) was skipped earlier as not-applicable;
     it becomes applicable once BgeMarkdownRender exists — fold it in here.
6. wdgt system (`89e86d5` ... `bb25876` progress remake): OPTIONAL — only
   needed if we also want the wdgt-based global progress bar. Defer; the
   rework itself doesn't need wdgt. EXCLUDE bge-demo from the port.

Phase B — carousel migration:
7. `9dfa48a` FeaturedCarousel: switch to BgeCarousel from AdwCarousel
   (`abfff5f1` cleanup after).
8. `9f24b74` remove BzInhibitedScrollable (if fork has an equivalent).

Phase C — the rework itself:
9. `6f37572` Rework Curated System (#1655) — the 47-file commit; lands
   bz-curated-view/section-view/row-view rework + bz-featured-carousel-view
   + bz-global-net additions + curated-config-schema changes + docs/example.yaml.
10. `b1a31ce` SectionView: fix compiler warnings.

Phase D — follow-ups (each small):
11. `e02bdcc` hollow curated icon (#1656), `5768798` margins (#1657),
    `b5db4e7` markdown fixes (#1659), `f0e36af` example config in dev builds
    (#1660), `8787145` article aspect ratios (#1661), `18e35a0` vendor start
    page (#1673), `f628b7e` empty-provider guard (#1718), `27e9cf9` gradient
    banners (#1726), `4844406` article custom tile hook (#1703),
    `5ae18cb` strings (#1831), `e80cfd6` curated focus fix (#1843).
12. `10869ca` Flathub curated sections on home page (#1823) — biggest
    follow-up (+703); decide separately whether the fork wants it.

## Fork-specific conflicts

- Fork's shuk-markdown-render.c has fork drift (md4c MD_SPAN_INS/etc. switch
  warnings pre-exist) — Phase A.5 replaces it wholesale; verify fork-only
  patches first.
- Fork's featured carousel received backport e433bde (reduced motion, =
  upstream 05b4267) — check it survives the BgeCarousel switch or is
  superseded upstream.
- Fork curated config schema (curated-config-schema.xml) drifted; 6f37572
  changes the schema — reconcile, don't overwrite blindly.
- Naming: bge/ keeps upstream names (bge_*) or rename to shuk_? RECOMMENDATION:
  keep upstream names for bge/ to minimize future backport friction (like
  dl-worker.c kept its bare name).

## Steps

Session 1: Phase A scaffolding + animation + carousel (items 1-4), build green.
Session 2: Phase A.5 markdown + Phase B (items 5-8), build green, UI-smoke
  featured carousel + any markdown surfaces (descriptions).
Session 3: Phase C (9-10) + Phase D quickies (11).
Session 4 (optional): #1823 home-page sections (12) + wdgt progress bar.

Each item: adapt hashes to shuk naming where files are per-file renamed,
`ninja` + `meson test` + commit. 6f37572 should be applied as a directory-level
replace of the curated files, not hunk-by-hunk.

## Test plan

- meson tests after each step (no curated-specific tests exist).
- Manual: curated page renders articles/sections/images; markdown tables and
  code blocks render with correct spacing; featured carousel animates,
  reduced-motion respected; empty-provider case shows no crash.
- Needs a curated config with real content — upstream docs/example.yaml (lands
  in 6f37572) doubles as the test fixture; f0e36af loads it in dev builds.

## Risks / rollback

- Highest-risk cluster: touches markdown rendering app-wide (descriptions,
  curated, dialogs). Keep Phase A.5 isolated so it can be reverted alone.
- gtk 4.22.1 requirement (07430a3): if GNOME 50 runtime gtk is older, this
  blocks; verify first thing in session 1.
- Phases are independently revertible; do not merge phases into one commit.