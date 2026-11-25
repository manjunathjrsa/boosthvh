# Weapon-aware head/body targeting

Built into `Release/Compitator_Ware.cpl`, startup `DEFENSE v5.6`.

The changes apply to Scout, Deagle, AK-47 and other weapons through the engine's
weapon-data identity. No guessed weapon offsets, universal accuracy numbers,
new cooldowns, auto-scope or movement automation were added.

## Fixed

- `Headshot_Only 0` no longer silently forces extrapolated shots to body aim.
  Record and extrapolated targeting use the same `Body_Aim` policy.
- Every body policy now respects the effective head-only rule, including
  `Body_Aim 1`. The existing server body-kill detection can still change the
  effective head-only rule; that behavior was not redesigned here.
- Extrapolated body shots target a transformed stomach hitbox center, with
  chest as fallback, rather than assuming bone zero is a usable body point.
- Registered head/body damage statistics and the head-failure threshold are
  separated by weapon definition and opponent. Scout outcomes cannot set the
  Deagle or AK-47 preference. The cache holds up to 32 weapon definitions per
  server; when full, additional definitions use the existing fallback policy.
- A head attempt landing on the body counts as a head failure for the new
  weapon-specific fallback threshold. A body hit does not reset it; a kill or
  head hit does. Old global counters remain for diagnostics/fallback.
- Body attempts no longer train the head-yaw resolver table or reinforce head
  angle memory. Matched head attempts retain the existing learning behavior.
- `WEAPON EVENT` logs report the weapon named by a received local fire event.
  `SHOT COMMAND` logs include engine weapon-data identity and head/body intent.
  The fire event is not automatically attributed to a particular queued shot.

## Settings and limits

`Headshot_Only 0` permits body damage; it does not mean forced body aim.
`Body_Aim 0` prefers head with the existing allowed fallbacks, `1` selects body,
`2` selects body after `Body_Aim_Misses` head failures, and `3` learns the higher
damage choice (default). Existing lethal-body checks remain on the record path.
Adaptive damage learning uses confirmed record-shot feedback, not extrapolated
misses or unknown outcomes, to avoid confusing path errors with hitbox choice.
The prior and chance thresholds have not been tuned from authoritative Scout,
Deagle or AK-47 A/B data. Live weapon-specific gains remain unverified.

## Validation

- Release Win32 build.
- `tests/weapon_aim_policy.cpp`: all head-only/body-policy combinations,
  weapon/opponent isolation, threshold behavior, head-aimed body contacts,
  kill reset, bounded history and lifecycle reset.
- Existing prediction timing, distribution and calibration regressions.

These are targeting/learning correctness changes. They do not establish a
percentage gain in headshots, kills or survival against the recorded players.
