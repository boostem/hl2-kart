# HUD style guide

The look and layout of the race HUD. Every HUD element, and the menus and screens that show race information, follow
this page. Change this page and `tools/hud_mock.py` together.

![16:9 mock](images/hud-mock-16x9.png)

[21:9 mock](images/hud-mock-21x9.png), [4:3 mock](images/hud-mock-4x3.png). The mocks show every element at once to
check the layout; in a race the banner, wrong-way warning, incoming warning and split only show at their moments.
Redraw them with:

```sh
tools/setup_venv.sh                             # once, for Pillow
tools/venv/bin/python tools/hud_mock.py         # writes docs/images/hud-mock-*.png
```

`--guides` adds each element's box, `--height 480` (or any other) renders at another resolution, `--background FILE`
draws over a screenshot of your own. The script fails if an element draws outside its box or two boxes overlap.

## Units

All sizes are in the engine's **proportional units**: the screen is **480 units high** at any resolution, so 1 unit is
0.208% of the screen height (2.25 px at 1080p). `HudLayout.res` and proportional scheme fonts use them as they are.
In code, scale with `scheme()->GetProportionalScaledValueEx()`. No pixel sizes anywhere in the HUD.

The width follows the aspect: 640 units at 4:3, 853 at 16:9, 1138 at 21:9. Elements therefore anchor to an edge or to
the centre, never to an absolute x. The screen margin is **16 units**.

## Palette

Five colours. Nothing on the HUD uses another one.

| Scheme colour | RGB | Used for |
| --- | --- | --- |
| `KartInk` | 16 20 28 | Outlines, panel backgrounds, empty bars |
| `KartWhite` | 255 255 255 | Numbers and ordinary text |
| `KartAmber` | 255 176 0 | Labels, announcements, the local player, the item frame, drift tier 2, speed bar overdrive |
| `KartBlue` | 70 180 255 | Boost, drift tier 1, a split ahead of your best |
| `KartMagenta` | 255 60 180 | Danger (wrong way, incoming item), drift tier 3, a split behind your best, DNF |

Transparency is only for backgrounds, never for text or icons: a panel is ink at 60% (alpha 153), the results panel
ink at 85% (alpha 217), and an empty bar is ink with white at 25% over it (alpha 64). Dimmed text does not read on a
bright map; make less important text smaller instead.

The only other colours on screen are the karts' own on the minimap dots.

## Outline rule

**Every glyph, bar, icon, arrow and minimap line has a solid ink outline.** There is no drop shadow.

- Large text (tall 32 units or more) and shapes: outline 0.4% of the screen height (4 px at 1080p, 3 px at 720p).
- Smaller text: 0.25% of the screen height (3 px at 1080p, 2 px at 720p).
- Never less than 1 px.

Text on an 85% ink panel (the results screen) is the exception and needs no outline.

VGUI's `"outline"` font flag is 1 px at every resolution, so the HUD code draws the outline itself: the string in
`KartInk` at 8 offsets on a circle of that radius (16 for large text), then once in its colour. Fonts must not be
`"additive"`: additive ink draws nothing, and additive white disappears against a bright sky.

## Fonts

| Role | Face (`"name"` in the scheme) | File under `game/mod_hl2mp/resource/` | Weight | Licence |
| --- | --- | --- | --- | --- |
| Display | `Lilita One` | `LilitaOne-Regular.ttf` | 0 | SIL OFL 1.1 (`LilitaOne-OFL.txt`) |
| Text | `PT Sans Narrow` | `PT_Sans-Narrow-Web-Bold.ttf` | 700 | SIL OFL 1.1 (`PTSansNarrow-OFL.txt`) |

Both are registered in `resource/ClientScheme.res` (`CustomFontFiles`) and listed in [`CREDITS.md`](../CREDITS.md).
The fallback in each font entry stays `DejaVu Sans Bold`.

- Display is for numbers and words read at a glance; text is for labels, times and lists. Display text and labels are
  upper case.
- PT Sans Narrow's digits all have the same width, so times don't jitter. Lilita One's don't: a number that changes
  while you watch it (the speed, the countdown) is drawn digit by digit, centred in cells as wide as the widest digit.

### Sizes

`tall` is the VGUI font height. Capitals and digits come out about 0.62 × tall in Lilita One and 0.54 × tall in PT Sans
Narrow; if the engine draws them more than a unit or two off that, tune `tall`, not the layout.

| Scheme font | Face | `tall` | % of screen height | Used for |
| --- | --- | --- | --- | --- |
| `KartDisplayGiant` | Display | 128 | 26.7 | Countdown 3, 2, 1, GO! |
| `KartDisplayPosition` | Display | 112 | 23.3 | Position number |
| `KartDisplayLarge` | Display | 48 | 10.0 | Banner, speed, ordinal suffix |
| `KartDisplayMedium` | Display | 40 | 8.3 | Lap number, wrong way, results title |
| `KartDisplaySmall` | Display | 24 | 5.0 | Item uses, split, incoming warning |
| `KartTextLarge` | Text | 24 | 5.0 | Racer count, status line under the banner |
| `KartTextMedium` | Text | 18 | 3.75 | Lap label, race times, results rows |
| `KartTextSmall` | Text | 16 | 3.3 | Speed unit, meter labels, use hint |

## Layout

`xpos` and `ypos` are `HudLayout.res` values: a plain number is from the left or top, `r` back from the right or bottom,
`c` from the centre.

| Element | `HudLayout.res` entry | Anchor | `xpos` | `ypos` | `wide` | `tall` |
| --- | --- | --- | --- | --- | --- | --- |
| Item slot | `KartItemSlot` | top left | `16` | `16` | 96 | 82 |
| Lap counter | `KartLapCounter` | top right | `r160` | `16` | 144 | 40 |
| Race timer and split | `KartTimer` | top right, under the lap | `r160` | `60` | 144 | 78 |
| Minimap | `KartMinimap` | right edge, middle | `r136` | `c-60` | 120 | 120 |
| Position | `KartPosition` | bottom left | `16` | `r112` | 176 | 112 |
| Speedometer and meters | `KartSpeedo` | bottom right | `r184` | `r120` | 168 | 104 |
| Banner | `KartBanner` | centre top | `c-160` | `64` | 320 | 128 |
| Wrong way | `KartWrongWay` | centre | `c-160` | `c-24` | 320 | 48 |
| Incoming warning | `KartIncoming` | centre bottom | `c-110` | `r52` | 220 | 36 |
| Results | `resource/ui/KartResults.res` | centre | `c-200` | `80` | 400 | 320 |

Offsets below are from the element's top left.

- **Item slot.** A 64 × 64 ink panel at the left of the element with a 2 unit amber frame, 4 unit corners and the icon
  inset 8. Uses left ("x3", `KartDisplaySmall`) inside its bottom right corner. The use hint (`KartTextSmall`, white)
  under it, left-aligned, at y 66. Empty: the panel with the empty-slot icon.
- **Lap counter.** Right-aligned: "2/3" (`KartDisplayMedium`, amber on the last lap) with "LAP" (`KartTextMedium`,
  amber) 6 units to its left, on the same baseline.
- **Race timer.** Three right-aligned rows 18 apart, `KartTextMedium`: TOTAL, LAP, BEST. Amber labels end 6 units left
  of the widest time, white times end at the right edge.
- **Split.** Inside the timer, right-aligned at y 54, `KartDisplaySmall`: "-0.231" in blue or "+0.412" in magenta, for
  two seconds after crossing the line.
- **Minimap.** No panel. The track as a 5 unit white line with the finish line in amber; karts as 7 unit dots in their
  colours; the local kart a 10 unit dot with an amber ring, drawn last.
- **Position.** The number (`KartDisplayPosition`, white) at the left, its baseline on the screen margin (16 units above
  the bottom of the screen). The ordinal suffix (`KartDisplayLarge`) after it, level with the top of the digit.
  "/ 8" (`KartTextLarge`) after the number, on its baseline.
- **Speedometer.** The speed (`KartDisplayLarge`, white, fixed digit cells) right-aligned at y 0, "KM/H"
  (`KartTextSmall`, amber) left of it on its baseline. Speed bar at y 54, the full width, white, amber in overdrive.
  "DRIFT" at y 68 with its bar at y 72, "BOOST" at y 86 with its bar at y 90; the labels take 46 units and bars are
  8 tall. The drift bar is blue, amber or magenta by tier with white ticks at tiers 1 and 2; the boost bar is blue.
  A label takes its bar's colour while the bar is filling, otherwise white.
- **Banner.** One line centred on the element's middle (y 128 on screen). "FINAL LAP", "LAP 2", "FINISH", "2ND PLACE"
  in `KartDisplayLarge` amber; countdown and "GO!" in `KartDisplayGiant` amber; "DID NOT FINISH" magenta. The waiting
  status line ("WAITING FOR PLAYERS (1/2)", "GET READY") is `KartTextLarge` white in the same place.
- **Wrong way.** "WRONG WAY" (`KartDisplayMedium`, magenta) centred, a 40 unit U-turn arrow 8 units from each end.
  Blinks as `KartWrongWayFlash` does now.
- **Incoming warning.** A magenta warning triangle and the text (`KartDisplaySmall`, magenta), centred as one group.
- **Results.** Ink panel at 85%. Title (`KartDisplayMedium`, amber) at y 8, status line (`KartTextMedium`, white) at
  y 52, then the list from y 80: rows `KartTextMedium`, line spacing 22, headers and the local player's row amber,
  others white, DNF magenta.

While the results panel is open the rest of the race HUD is hidden. Before the race and after finishing, elements with
nothing to show are hidden, as now.

Other screens with race text (scoreboard, chat, loading screen, menus) use the same two faces and five colours.

## What each existing element has to change

Current state on the left of each arrow. Code is under `src/game/client/hl2mp/`, data under `game/mod_hl2mp/`.

### Shared

- `kart_hud_base.cpp/.h`: add the helpers every element needs: outlined text (with left, centre and right alignment),
  fixed-cell digits, ink panel with frame, outlined bar. Delete the temporary `CKartHudTest` element and `kart_hud_test`,
  and its `KartHudTest` entry in `scripts/HudLayout.res`.
- `resource/ClientScheme.res` colours: add `KartInk`, `KartBlue`, `KartMagenta`; `KartPanelBg` 0 0 0 110 → 16 20 28 153.
  Remove `KartAmberDim`, `KartWhiteDim`, `KartRed`, `KartGreen` and `KartTier1`-`3` once no code or `.res` reads them
  (tiers 1, 2, 3 are `KartBlue`, `KartAmber`, `KartMagenta`).
- `resource/ClientScheme.res` fonts: `KartHudLarge` (HalfLife2), `KartHudMedium` (HL2MP) and `KartHudSmall` (GorDIN),
  all additive → the eight non-additive fonts in [Sizes](#sizes).

### `kart_hud_item.cpp` (item slot)

- Top centre (`c-48`, `12`, 96 × 92) → top left, see the table. The box and hint are centred in the panel → left-aligned.
- `box_size` 72 → 64. Frame dim amber → solid amber; it still flashes white when the roulette lands.
- Icons are tinted amber, white or dim → drawn untinted with their own palette colours and outline (new art, ticket
  "HUD art").
- "x3": HL2MP face, white → `KartDisplaySmall`. Hint: centred dim white GorDIN → left-aligned white `KartTextSmall`.

### `kart_hud_race.cpp`, lap counter

- Top left (`16`, `12`, 120 × 36) → top right. Left-aligned "LAP 2/3" → right-aligned.
- "LAP" HL2MP face → `KartTextMedium` amber; the lap and total in HalfLife2 numerals and HL2MP → "2/3" in one piece in
  `KartDisplayMedium`.
- New: flash on a new lap (amber, 0.6 s).

### `kart_hud_race.cpp`, timer

- `r156`, `12`, 140 × 48 → `r160`, `60`, 144 × 78, under the lap counter.
- GorDIN 14, dim amber labels → `KartTextMedium`, solid amber labels, row height 18.
- New: the split row. The best-lap flash of the BEST row stays.

### `kart_hud_race.cpp`, position

- `ypos` `r72`, 120 × 56 → `r112`, 176 × 112. The number goes from HalfLife2 40 to `KartDisplayPosition` 112, the
  suffix to `KartDisplayLarge`, the racer count from dim GorDIN to white `KartTextLarge`.
- `KartPositionPulse`: the additive `Blur` passes do nothing without an additive font → flash amber and hop 6 units up
  and back (`scripts/HudAnimations.txt`: replace `Blur` with an offset).

### `kart_hud_speedo.cpp` (speed, drift, boost)

- `r176`, `r104`, 160 × 88 → `r184`, `r120`, 168 × 104. `bar_tall` 6 → 8, `label_wide` 44 → 46; rows as above.
- Speed: HalfLife2 numerals → `KartDisplayLarge` in fixed digit cells. Labels dim amber GorDIN → `KartTextSmall`.
- Boost bar and label amber → blue. Tier colours as above. Bars get the ink outline; ticks 1 px → 2 px scaled.

### `kart_hud_banner.cpp`, banner

- `ypos` `100`, 320 × 48 → `64`, 320 × 128.
- Countdown digits HalfLife2 40 → `KartDisplayGiant` (also "GO!"); other banners HL2MP 24 → `KartDisplayLarge`; status
  line GorDIN 14 → `KartTextLarge`. "DID NOT FINISH" amber → magenta.
- The `KartBannerShow`, `Hold` and `Count` animations stay.

### `kart_hud_banner.cpp`, wrong way

- `c-120`, `160` (from the top), 240 × 40 → `c-160`, `c-24`, 320 × 48: the screen centre.
- HL2MP 24 in `KartRed` → `KartDisplayMedium` in magenta. The arrows are unoutlined rectangles → outlined, 40 units.

### `kart_hud_results.cpp` and `resource/ui/KartResults.res`

- `c-180`, `80`, 360 × 300, the 43% black scheme panel → `c-200`, `80`, 400 × 320, ink at 85%.
- Title `KartHudMedium` → `KartDisplayMedium`; status `KartHudSmall` in `KartWhiteDim` → `KartTextMedium` white; rows
  `KartHudSmall` → `KartTextMedium`, `linespacing` 18 → 22; `StatusLabel` to y 52, `ResultsList` to y 80.
- Karts still racing and DNF rows are dim → white and magenta.
- New: hide the other race HUD elements while the panel is open (today the banner overlaps it).

## Elements still to be built

The minimap, the split, the incoming warning and the icon art have their own tickets; they use the anchors, sizes and
colours above. The stock HL2DM elements that mean nothing in a race stay hidden in kart mode.
