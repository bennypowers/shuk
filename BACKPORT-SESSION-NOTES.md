# Backport session notes (untracked — delete when done)

Session 8: daemon + auto-updater cluster, SESSION 2 (auto-updater)
DONE — PLAN COMPLETE. Landed 48e9853..774cccd (8 commits). Verified
in the sandbox: worker gating ("already checked today" /
"auto-update is disabled"), daemon idle-exit (auto-update off) and
resident-when-idle (auto-update on), D-Bus activation via renamed
dev.bennypowers.Shuk.SearchProvider.service. Notes: step 8 (0bdc47b)
really belongs after 421294e upstream — plan order was wrong, fixed
by doing it there; prefs dialog now takes ShukStateInfo (upstream
shape) for the hide-auto-update-options blueprint binding; update
worker updates system AND user installations so prefer-user-
installation needs no special-casing; portal RequestBackground on
toggle (sandboxed builds) vs ~/.config/autostart/shuk-autostart.desktop
from gresource (native builds, 12a291b). Skipped: b9ca32b/307770fb
(no updates-card in fork), 0eeb006 (transaction-notification
subsystem on diverged transaction manager — future candidate).
OWED (manual): prefs UI look-and-feel pass, RequestBackground portal
dialog on toggle, stale-update notification (needs network cut or
aged refs to simulate), Orca announcements for the new rows.

Session 7: daemon + auto-updater cluster, SESSION 1 (foundation +
daemon) DONE. Landed 4d70e04..012b0eb (6 commits, tag
pre-daemon-autoupdater = b48a969 rollback point). Steps 1-3 squashed
(worker lands merged into main binary per plan option); step 8
(0bdc47b idle-exit) deferred to session 2 — upstream merged it after
421294e and it reads the auto-update gsetting that commit introduces.
Fork bugs found en route: (a) shuk_dup_root_cache_dir fell back to
"Shuk" when no GApplication is default → refresh worker wrote to
<cache>/Shuk and refreshed entries were invisible (fixed to the app
id, like upstream); (b) fork entry-group get_model() holds
unique-id STRINGS, not entries — search-index eligibility simplified
to removable==0 && eol==NULL since the fork only ever creates groups
for APPLICATION entries; (c) cold-start activation raced init —
ported upstream ready_to_open_files, open_appstream now a fiber,
open_flatpakref awaits it too; (d) open_flatpakref data stored a
strong ref but released via shuk_weak_release (g_free on a live
GObject) — fixed. Verified end-to-end in the sandbox: daemon owns
*.SearchProvider, shell-search D-Bus answers with the app closed
(GetInitialResultSet 15 hits for "firefox", metas incl. gicon),
ActivateResult cold-starts `shuk appstream:<id>` cleanly, headless
--no-window mode works, quit action asks daemon to quit. Session 2 =
items 9-14 (auto-updater) + step 8; audit fork's update dialog/menu
structures first (shuk-update-dialog.c predates upstream's update
card), then re-evaluate 05f12f3. Note: fork's systemd user unit
BusName corrected to *.SearchProvider (upstream left it stale).

Session 6: curated rework COMPLETE (sessions 3-4 of PLAN-curated-rework.md).
Phase C = 89a9c02 (b1a31ce tree adoption, 49 files); Phase D = 9ef3770,
81575b3, 523f094, 1ec3948, 0cdac9e. Deferred: 4844406 article custom tile
hook (needs hooks-dialog cluster + entry_group_new_for_single_entry +
app-tile icon-override API), #1823 home-page curated sections (separate
decision). Key adaptations: curated-view group-selected/group-install
signals replace upstream's window GActions; minimal shuk_window_bulk_install
stand-in; article screenshots use the fork's old screenshot-page API
(upstream 93cf1bd rework = future candidate). Per-config css: YAML blocks
now inert (upstream dropped the property). Six "Phase D quickies" were
b1a31ce ancestors — only their non-adopted-file hunks needed separate
application. OWED: just build-flatpak + UI pass (articles, banners,
rich tiles, Install All) before deploy.

Session 5: curated rework, sessions 1-2 of PLAN-curated-rework.md — Phase A
DONE (f7e3da4, ec018e1, a49ef15, 34b59f9, 5fdfeee, 4f28107 on
backport-upstream-2; build+tests green, blueprint compiles). Fork lacked
upstream pre-move files (bz-animation, bz-carousel), so bge/ vendored at
target states with squashed history. gtk risk cleared (GNOME 50 = 4.22.5).
bge synced to 6f37572~1 minus wdgt/demo. Tables (75cdd21/4a1ef8c) turn out
to be post-rework → Phase D. Description-renderer link fixes (6144b01,
e2047f9) need the #874 chain fork lacks — still deferred. OWED before
Phase C: UI smoke (featured carousel + curated markdown). Next: session 3
= Phase C (6f37572 directory-level replace + b1a31ce) + Phase D quickies.

Session 4: 2026-12-10. Search UI rework (BzSearchBar cluster) — DONE.

Also fixed (found while smoke-testing, pre-existing, reproduced on
9c685b0): e8a70a2 — startup SIGSEGV in the batched entry-cache revival
in shuk-application.c init_fiber (backport of upstream 6362c91 had two
porting errors: iterator outliving the unref'd table, and a missing
batch-termination break). Every launch was crashing; the old instance
only survived because the freed memory happened to look valid. Worth
checking whether session-3's other dex restructures dropped upstream
guards the same way.

Landed 2c9481e..4b9a808 (7 commits, see PLAN-search-ui.md header for the
full story). Key findings for future sessions:

- The fork's shuk-search-* files were byte-identical (modulo renames) to
  upstream 840c3c3 — the fork never diverged in them, so upstream states can
  be adopted wholesale without re-applying fork patches.
- shuk.gresource.xml is easy to forget when renaming/adding src files: the
  native builddir can mask staleness; `just build-flatpak` is the real check.
- po/*.po reference comments still say bz-search-widget.*; they refresh on
  the next pot regeneration (translation workflow), no action needed.
- Skipped deliberately: search filter popover cluster (bb4ac62 et al.),
  97f8652 lazy widgets (bge dependency), style-only 13116bc/9a124a0,
  d499389 (no fork library-page search).
- Deployed 0.5.11 (vcs=4b9a808); manual UI pass (focus semantics, Orca
  announcements) still owed.

Session 3: 2026-07-27. Runtime bump, branch migration, Dex migration.

## Landed

| Commit | What |
|---|---|
| 55d6337→(amended to 50) | runtime 49 → **50** (51 drops libappstream from the runtime entirely; 50 matches upstream #1278) |
| de15485 | **libdex 1.2.1 migration**: wrap 1.0.0→1.2.1, meson >= 1.2.0, libdex module added to flatpak manifest (GNOME 50 runtime ships Dex 1.0) |
| 9c685b0 | dl-worker rewritten on `dex_scheduler_spawnv` (backport af91e21), fork's URL/path validation kept; verified with a real download |
| (deploy) | app now on **main** branch only; `master` branch install removed; rebuilt & verified `--version` = 9c685b0 |

## Dex cluster: partially done, deliberately

Done: the migration itself (Dex 1.2 available everywhere) + dl-worker conversion.
Skipped, with reasons:
- `682e63b` hooks.c — fork has no hooks.c (only the .txt hook schemas)
- `26757eb`/`b31e41f` application.c — introduces `BzWeakRef` replacing the
  fork's `shuk_track_weak`/`shuk_weak_release` conventions across a heavily
  diverged application.c; zero user-visible benefit, high regression risk.
  Cherry-pick individual hunks later only if a needed backport demands them.
- `126fd99` dex-utils (`bz_future_thenv` etc.) — only useful with the above.
- `b009124`'s DexLimiter usages — reverted upstream in a4c4882; never backport.

## Remaining clusters: dependency analysis (for planning future sessions)

1. **Curated rework** (6f375726 #1655 + #1823 + follow-ups, 47 files/+2850):
   blocked on prerequisite chains the fork lacks — bge/bge-markdown-render
   (fork still has src/shuk-markdown-render.c at the old location), the
   BgeCarousel widget series (#394dcb27, #9dfa48a5, #40461d04...), markdown
   tables (#1687, #1697). Order: sync bge/markdown/carousel architecture
   first, then the rework, then follow-ups (e80cfd6, 18e35a0, 27e9cf9,
   e02bdcc, 5768798, 8787145).
2. **Daemon + auto-updater** (3dd1497 #1732, 617da43, 421294e #1739,
   af74932 #1807, 0bdc47b, 5122ace, 88b8f9e, 12a291b #1829): new subsystems
   (daemon process, update-worker, refresh-worker merge); depends on the
   search-index work landing with #1732. Self-contained but large (+1800).
3. **Search UI rework** (BzSearchBar 31631936 + focus/a11y cluster,
   search-page rename 0570d6fd): fork has old shuk-search-widget; medium.
   Doable standalone; good candidate for the next session.

## Still true from earlier sessions

- First run after any deploy wipes the entry cache once (new CACHE_VERSION).
- Manifest carries `separate-locales: false` (flatpak-builder locale-migration
  EXDEV workaround, needed on 1.4.10 AND 1.4.12 on btrfs).
- `BACKPORT-SESSION-NOTES.md` intentionally untracked.
## Addendum (post-parallel-session)

The daemon+auto-updater cluster and the curated rework (incl. bge/ port) were
landed by a parallel session (commits 20f7c05..f910589), superseding
PLAN-daemon-autoupdater.md and PLAN-curated-rework.md — both are done; the
PLAN files remain only as historical records of the commit chains.

52b7006 ported the remaining branding: "Welcome to Bazaar" -> "Welcome to
Shuk" in docs/example.yaml (loaded in dev builds), the demo carousel's
upstream appid, and stale "Bazaar GTK Extensions" comments/pkg-config
description. Attribution strings kept deliberately.
