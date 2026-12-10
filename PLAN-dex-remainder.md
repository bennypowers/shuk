# PLAN: Dex remainder (small; opportunistic)

Status: migration DONE (de15485: libdex 1.2.1 wrap/meson/manifest; 9c685b0:
dl-worker on dex_scheduler_spawnv). This file covers only what's left, and
most of it should stay dormant.

## Deliberately NOT backported (do not revisit unless forced)

- `26757eb` / `b31e41f` (application.c BzWeakRef + spawnv conversions):
  conflicts with the fork's shuk_track_weak/shuk_weak_release conventions
  across a heavily diverged application.c. Zero user-visible benefit.
- `682e63b` (hooks.c spawnv): fork has no hooks.c.
- `126fd99` (dex-utils bz_future_thenv/catchv/finallyv): only useful with the
  above conversions.
- `b009124` DexLimiter usages in async-texture/entry-cache-manager: reverted
  upstream in a4c4882. NOTE: upstream STILL uses dex_limiter_run in
  bz-io.c/global io, bz-application.c:1469 and bz-content-provider.c — if a
  future needed backport touches those areas, DexLimiter is available to us
  now (Dex 1.2.1) and can be backported hunk-wise.

## Trigger-based work

When a future backport fails to apply because it expects
`dex_scheduler_spawnv`/`BzWeakRef`/`bz_future_thenv` at a call site:
1. Backport just that hunk, adapted to fork naming/conventions.
2. If dex-utils helpers are needed, port 126fd99's dex-utils.c/h as
   src/dex-utils.c/h with shuk_future_* naming (self-contained, +250 lines).

## Verification for any future spawnv work

- `ninja -C builddir && meson test -C builddir` (23 tests).
- For dl-worker-style subprocess changes: pipe a real (ss) variant request
  through the binary with stdin held open (see 9c685b0's verification).