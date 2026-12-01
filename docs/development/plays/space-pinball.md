<p align="right">
  <a href="space-pinball.zh_CN.md">简体中文</a> · <strong>English</strong>
</p>

# Space Pinball Play Design

Landscape dual-flipper pinball for AI Passport with layered tables, portals, pause, resume-after-power-loss, high scores, and a sound toggle (default off). No Bluetooth gamepad in this version.

## Display and controls

- Hold the device landscape. Logical UI is 320×240 via `lv_display_set_rotation(..., 90)` after `bsp_lvgl_init()`.
- Build all UI after rotation. Round-corner masking must use the logical resolution.
- UP = left flipper, DOWN = right flipper.
- Short OK: launch if the ball is cradled; otherwise pause / resume.
- Long OK: return to the main menu.

## Tables and portals

Three tables shown one at a time: Surface, Orbit, Core (distinct palette).

- Bumpers and score targets on each table.
- A portal sends the ball to the next higher table.
- Missing the ball on a higher table drops it to the table below without losing a life.
- Missing on Surface costs one life (three lives per game).
- Clearing the table objective opens a stable portal; finishing Core enters a short endless scoring round, then the result screen.

## Difficulty

Easy / Normal / Hard change ball speed, flipper width, and portal size. Default Normal.

## Persistence

- NVS save: difficulty, score, lives, table index, objective progress, ball pose/velocity, paused flag, sound flag.
- Power cycle resumes that run.
- Game over or “New game” clears the run save.
- High-score list: top 8 by score (then table reached, then harder difficulty). Menu “Records” to view; optional clear with confirm. New game does not clear the list.

## Audio

- Sound defaults to **off**. Menu row toggles on/off with OK; persisted in NVS.
- When on: short synthesized tones for flipper, bumper, score, portal, life lost, pause (worker task, never in the button callback).

## Out of scope

Bluetooth gamepad, Wi-Fi, cloud, photo assets, multiball.
