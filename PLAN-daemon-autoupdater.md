# PLAN: Daemon + auto-updater cluster

Status: COMPLETE 2026-12-10. Session 1 (foundation + daemon) =
4d70e04..012b0eb; session 2 (auto-updater) = 48e9853..774cccd, both on
backport-upstream-2; rollback tag `pre-daemon-autoupdater` at b48a969.
Session 2 verified: auto-update toggle + gsettings plumbing, worker
daily-check gating ("already checked today" / "auto-update is
disabled" via G_MESSAGES_DEBUG), daemon idle-exit with auto-update
off, daemon stays resident with auto-update on, D-Bus activation via
the renamed *.SearchProvider.service file. Deviations: step 8 moved
after 421294e (its real upstream position — it reads the auto-update
gsetting); prefs dialog now takes ShukStateInfo (needed for the
hide-auto-update-options binding); update worker updates BOTH system
and user installations (covers prefer-user-installation without
special-casing); 05f12f3 ported (--no-window message); b9ca32b /
307770fb N/A (no updates-card in fork); 0eeb006 deferred (separate
transaction-notification subsystem on the fork's diverged transaction
manager). Manual verification still owed: prefs UI look-and-feel,
RequestBackground portal dialog on toggle, stale-update notification
(hard to simulate without cutting network/power).

Session 1 detail: steps 1-3 squashed into one commit (worker lands
merged into the main binary, per the plan's own "skip straight to 3"
option); fork bugs found + fixed en route (91ecffc, 012b0eb):
refresh worker resolved the cache dir to a bogus `cache/Shuk` (no
default GApplication); search-index eligibility type-confused the
group's unique-id model; appstream:/flatpakref opens raced init
(ported upstream's ready_to_open_files); open_flatpakref data
released a strong ref via shuk_weak_release.

Est. effort: 1-2 sessions. Self-contained but large (+1800 lines, two
new subsystems). Must land AFTER PLAN-search-ui.md. *(landed)*

## Goal

Upstream split long-running work out of the GUI into a daemon process
(3dd1497, #1732): the daemon owns the search index (GNOME Shell search via
the daemon instead of an in-process provider), background refresh, and later
an auto-updater (421294e, #1739) with stale-update notifications (af74932,
#1807). User-visible: shell search works while the app is closed, apps
update automatically, fewer GUI-process stalls.

## Current state

- Fork: everything in-process. `shuk-gnome-shell-search-provider.c` implements
  the provider inside the app (upstream DELETED this file in 3dd1497).
  `shuk-update-dialog.c` exists (manual updates only). No daemon, no
  update-worker, no refresh-worker, no search-index.
- Already backported from this cluster's orbit (do NOT redo): 1f0d1c2/8fde159
  (CACHE_VERSION), 6362c91 (batched enumeration), c0d729f8 (main.c prints).

## Commit chain (in order)

Foundation:
1. `b9a7650` Refresh entries with a subprocess (#1438) — first split of
   refresh work; CHECK if fork still needs this once the daemon lands (it
   may be superseded — evaluate skipping straight to 3).
2. `df57f74` refresh worker writes correct installed status (#1496) — only if
   step 1 is taken.
3. `617da43` Merge refresh worker with main app binary + `41d89ed` remove
   unused state — consolidates the worker into the main binary.
4. `3b7e41e` Add timeout for startup refreshes + `8693a17` merge (#1740).

Daemon:
5. `3dd1497` Add daemon process (#1732) — THE big one (+1216/-564): new
   bazaar-daemon.c (553), search-index.c/h (336/67), search-index-write.c/h;
   deletes bz-gnome-shell-search-provider.c/h; rewires D-Bus service,
   desktop file, search-provider.ini, meson.
6. `3fa54de` Implement method launch search properly (#1733) — depends on 5.
7. `6bf1f60` bazaar-daemon: check malloc rv (#1734).
8. `0bdc47b` Exit daemon on idle when no bg update is off (#1744).

Auto-updater:
9. `421294e` Add an auto updater (#1739) — update-worker.c/h (+386) on top of
   the daemon; settings keys; autostart plumbing.
10. `5122ace` Request auto start when turning on auto-updates (#1780).
11. `88b8f9e` Main config option to hide auto-update options (#1773).
12. `74f4d8d` Move auto-updates notice out of a menu button (#1792).
13. `af74932` Stale updates notification via update-worker (#1807).
14. `12a291b` Make autostart work outside the Flatpak sandbox (#1829).

Related, evaluate individually:
- `0eeb006` Handle background transactions better (#1795), `b9ca32b` version
  number in update row, `8fde159` DONE, `307770fb` open updates card <3
  updates, `05f12f3` (skipped earlier — RE-EVALUATE: its "--no-window only
  works with bazaar-daemon" message becomes meaningful once the daemon exists).

## Fork-specific conflicts

- App ID / D-Bus names: every touched data file is namespaced
  (dev.bennypowers.Shuk vs io.github.kolunmi.Bazaar) — mechanical but
  pervasive; do a pass over data/ + meson for the rename map first.
- Fork's `shuk-gnome-shell-search-provider.c` has fork drift vs upstream's
  deleted version — diff before deleting; port any fork-only tweaks into
  search-index.c.
- Fork's update flow (shuk-update-dialog.c, update check in
  enumerate/refresh paths) predates upstream's update-worker; steps 9-14
  assume upstream's update card/menu structures — audit fork equivalents
  (shuk-apps-page? window update_button) before step 9.
- Autostart (#1829) adds bazaar-autostart.desktop + gresource — rename to
  shuk-autostart.desktop.
- Prefer-user-installation setting (fork-only) interacts with auto-updates:
  decide whether the auto-updater installs user or system (probably follow
  the same get_preferred_installation() logic).

## Steps

Session 1: items 1-8 (daemon + refresh consolidation). Verify:
  - `flatpak run dev.bennypowers.Shuk/x86_64/main` starts daemon on login of
    the session (D-Bus activatable), app still functions.
  - GNOME Shell overview search works with app CLOSED (the payoff).
  - `busctl --user list | grep -i shuk` shows the service.
Session 2: items 9-14 (auto-updater). Verify:
  - Toggle auto-updates in preferences; autostart requested.
  - Simulate stale update (age an installed ref) -> notification appears.
  - Disable bg updates -> daemon exits on idle (journalctl/ps).

## Test plan

- meson tests + build after each commit.
- Daemon lifecycle: start/stop/idle-exit observed via `ps`/D-Bus.
- Search provider: krunner + GNOME Shell queries return results with app closed.
- D-Bus service files validate (`shuk:Validate schema file` test covers gschema;
  add manual dbus-launch smoke).
- Rollback: each session's commits are revertible as a group; the daemon is
  additive except for the search-provider deletion (keep a branch tag before
  step 5 for easy recovery).

## Risks

- D-Bus/service/desktop renames are error-prone; do them in one dedicated
  commit per file group.
- Auto-updater executes installs unattended — conservative default OFF, and
  verify the fork's prefer-user logic routes transactions correctly.
- Do not start this cluster before PLAN-search-ui.md lands (provider rewrite
  would conflict with search-widget churn).