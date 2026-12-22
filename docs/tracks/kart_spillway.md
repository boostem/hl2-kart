# kart_spillway: track design

The mod's first full race track: a lap over, down, through and back up a mountain dam at golden hour. This is the design
the map tickets build from. Nothing here has been built or driven yet: lap times and speeds come from a simple simulation,
and frame rates are targets. Numbers like #161 are tickets on the project board, not GitHub issues.

- [Layout](#layout): plan, height profile, control points
- [Sectors](#sectors): what happens where, items, boosts, respawns
- [The shortcut](#the-final-lap-shortcut)
- [Sight lines](#sight-lines)
- [Budgets](#budgets)
- [Assets](#assets)
- [Checks](#checks)

| | |
| --- | --- |
| Lap | 50,100 units, about 77 s flat out; drift boosts and items take off a few seconds, slower bots add 5-10 s |
| Laps | 3 |
| Direction | Clockwise from above |
| Height | 1,816 units, from the dam crest (z 1304) down to the afterbay road (z -512) |
| Look | Concrete, rust and wet rock under a low golden sun; teal shadows; neon arrows and red warning lights |
| Set piece | On the final lap the spillway gates open, water comes down the channel and a jump across it becomes a shortcut |

## Layout

![The track from above](../images/kart_spillway_plan.png)

![Height and speed along the lap](../images/kart_spillway_profile.png)

`assets_src/maps/kart_spillway_layout.py` holds the layout as data and is the source of every table marked "generated"
below, and of both images. The map script should import its lists and `sample()` (the road every 16 units) instead of
copying numbers. After a change:

```sh
python3 assets_src/maps/kart_spillway_layout.py          # run the checks
python3 assets_src/maps/kart_spillway_layout.py --write  # and redraw the images and these tables (needs matplotlib)
```

How the numbers are meant:

- `z` is the road surface on the centre line. `s` is the distance along the lap from the finish line.
- Width is wall to wall. Bank is in degrees around the centre line, positive when the right-hand side is lower.
- The centre line is a Catmull-Rom curve with chord-length parameters in x and y. Height, width and bank use a monotone
  cubic, so level stretches stay level.
- **C14 is a hard edge**: the road bends there by 16 degrees at one brush edge. Rounded off, it would not throw a kart
  ([mapping guide](../mapping-guide.md), "Slopes, banks and jumps", added by #114).

<details>
<summary>Control points (generated)</summary>

<!-- layout:control -->

| Point | s | x | y | z | Width | Bank | Sector |
| --- | --- | --- | --- | --- | --- | --- | --- |
| C00 | 0 | -3900 | 4371 | 1280 | 768 | 0 | 1 Dam crest |
| C01 | 505 | -3406 | 4476 | 1280 | 768 | 0 | 1 Dam crest |
| C02 | 1011 | -2911 | 4581 | 1280 | 768 | 0 | 1 Dam crest |
| C03 | 1849 | -2087 | 4731 | 1280 | 768 | 0 | 1 Dam crest |
| C04 | 2687 | -1255 | 4831 | 1280 | 768 | 0 | 1 Dam crest |
| C05 | 3524 | -419 | 4881 | 1280 | 768 | 0 | 1 Dam crest |
| C06 | 4363 | 419 | 4881 | 1280 | 768 | 0 | 1 Dam crest |
| C07 | 5200 | 1255 | 4831 | 1280 | 768 | 0 | 1 Dam crest |
| C08 | 6038 | 2087 | 4731 | 1280 | 768 | 0 | 1 Dam crest |
| C09 | 6876 | 2911 | 4581 | 1280 | 768 | 0 | 1 Dam crest |
| C10 | 7845 | 3856 | 4380 | 1280 | 704 | 6 | 2 East abutment tunnel |
| C11 | 8408 | 4340 | 4100 | 1280 | 672 | 12 | 2 East abutment tunnel |
| C12 | 8972 | 4565 | 3588 | 1280 | 640 | 6 | 2 East abutment tunnel |
| C13 | 9866 | 4652 | 2701 | 1296 | 640 | 0 | 3 The Plunge |
| C14 | 10116 | 4677 | 2452 | 1304 | 640 | 0 | 3 The Plunge |
| C15 | 10776 | 4740 | 1815 | 1144 | 608 | 0 | 3 The Plunge |
| C16 | 11690 | 4827 | 928 | 944 | 608 | 3 | 3 The Plunge |
| C17 | 12149 | 4912 | 480 | 888 | 608 | 3 | 3 The Plunge |
| C18 | 13234 | 5203 | -555 | 752 | 576 | 5 | 3 The Plunge |
| C19 | 13589 | 5265 | -903 | 720 | 608 | 10 | 3 The Plunge |
| C20 | 13943 | 5258 | -1255 | 680 | 640 | 5 | 3 The Plunge |
| C21 | 14960 | 5139 | -2250 | 528 | 704 | 12.5 | 4 Quarry Bowl |
| C22 | 15371 | 4995 | -2632 | 496 | 704 | 25 | 4 Quarry Bowl |
| C23 | 15782 | 4691 | -2902 | 472 | 704 | 25 | 4 Quarry Bowl |
| C24 | 16194 | 4295 | -3000 | 440 | 704 | 25 | 4 Quarry Bowl |
| C25 | 16771 | 3743 | -2871 | 400 | 704 | 25 | 4 Quarry Bowl |
| C26 | 17247 | 3429 | -2523 | 360 | 704 | 25 | 4 Quarry Bowl |
| C27 | 17719 | 3348 | -2062 | 328 | 704 | 12.5 | 4 Quarry Bowl |
| C28 | 18222 | 3400 | -1565 | 280 | 608 | 0 | 5 East shore |
| C29 | 18921 | 3471 | -876 | 184 | 576 | -2.5 | 5 East shore |
| C30 | 19479 | 3478 | -324 | 104 | 576 | -2.5 | 5 East shore |
| C31 | 19985 | 3438 | 175 | 32 | 576 | 0 | 5 East shore |
| C32 | 21045 | 3353 | 1220 | -120 | 576 | 0 | 5 East shore |
| C33 | 21550 | 3313 | 1718 | -192 | 576 | -4 | 6 Turbine hall |
| C34 | 21974 | 3178 | 2114 | -248 | 576 | -8 | 6 Turbine hall |
| C35 | 22401 | 2871 | 2397 | -312 | 576 | -8 | 6 Turbine hall |
| C36 | 22824 | 2466 | 2500 | -368 | 640 | -4 | 6 Turbine hall |
| C37 | 23723 | 1574 | 2500 | -464 | 640 | 0 | 6 Turbine hall |
| C38 | 24616 | 682 | 2500 | -496 | 640 | 0 | 6 Turbine hall |
| C39 | 25507 | -209 | 2500 | -512 | 640 | 0 | 6 Turbine hall |
| C40 | 26401 | -1101 | 2500 | -512 | 640 | -4 | 6 Turbine hall |
| C41 | 26729 | -1419 | 2423 | -512 | 608 | -8 | 7 Waterside |
| C42 | 27059 | -1668 | 2211 | -512 | 608 | -8 | 7 Waterside |
| C43 | 27388 | -1792 | 1908 | -512 | 576 | -4 | 7 Waterside |
| C44 | 28087 | -1900 | 1219 | -512 | 576 | 0 | 7 Waterside |
| C45 | 28409 | -1933 | 899 | -512 | 576 | 0 | 7 Waterside |
| C46 | 28939 | -1918 | 370 | -512 | 576 | 0 | 8 Spillway bridge |
| C47 | 29237 | -1852 | 80 | -512 | 576 | 0 | 8 Spillway bridge |
| C48 | 29536 | -1694 | -173 | -512 | 576 | 0 | 8 Spillway bridge |
| C49 | 30168 | -1276 | -645 | -480 | 544 | 0 | 8 Spillway bridge |
| C50 | 30494 | -1108 | -922 | -464 | 512 | 0 | 8 Spillway bridge |
| C51 | 30819 | -1050 | -1241 | -448 | 512 | 0 | 8 Spillway bridge |
| C52 | 31320 | -1050 | -1741 | -448 | 512 | 0 | 8 Spillway bridge |
| C53 | 31980 | -1050 | -2400 | -480 | 576 | 4 | 8 Spillway bridge |
| C54 | 32449 | -1171 | -2850 | -496 | 640 | 8 | 8 Spillway bridge |
| C55 | 32920 | -1500 | -3179 | -504 | 640 | 8 | 8 Spillway bridge |
| C56 | 33388 | -1950 | -3300 | -512 | 640 | 4 | 8 Spillway bridge |
| C57 | 34266 | -2822 | -3300 | -440 | 576 | 0 | 9 Switchbacks |
| C58 | 35148 | -3695 | -3300 | -312 | 608 | 0 | 9 Switchbacks |
| C59 | 36029 | -4568 | -3300 | -192 | 608 | 0 | 9 Switchbacks |
| C60 | 36913 | -5440 | -3300 | -64 | 640 | 6 | 9 Switchbacks |
| C61 | 37257 | -5770 | -3212 | -36 | 640 | 12 | 9 Switchbacks |
| C62 | 37604 | -6012 | -2970 | -4 | 640 | 12 | 9 Switchbacks |
| C63 | 37951 | -6100 | -2640 | 32 | 640 | 12 | 9 Switchbacks |
| C64 | 38298 | -6012 | -2310 | 64 | 640 | 12 | 9 Switchbacks |
| C65 | 38646 | -5770 | -2068 | 100 | 640 | 12 | 9 Switchbacks |
| C66 | 38991 | -5440 | -1980 | 136 | 640 | 6 | 9 Switchbacks |
| C67 | 39833 | -4610 | -1980 | 256 | 640 | -6 | 9 Switchbacks |
| C68 | 40182 | -4275 | -1890 | 284 | 640 | -12 | 9 Switchbacks |
| C69 | 40534 | -4030 | -1645 | 316 | 640 | -12 | 9 Switchbacks |
| C70 | 40886 | -3940 | -1310 | 352 | 640 | -12 | 9 Switchbacks |
| C71 | 41238 | -4030 | -975 | 384 | 640 | -12 | 9 Switchbacks |
| C72 | 41590 | -4275 | -730 | 416 | 640 | -12 | 9 Switchbacks |
| C73 | 41940 | -4610 | -640 | 448 | 640 | -6 | 9 Switchbacks |
| C74 | 42887 | -5540 | -640 | 608 | 576 | 5 | 10 West wall climb |
| C75 | 43287 | -5920 | -538 | 664 | 576 | 10 | 10 West wall climb |
| C76 | 43687 | -6198 | -260 | 712 | 576 | 10 | 10 West wall climb |
| C77 | 44088 | -6300 | 120 | 776 | 576 | 5 | 10 West wall climb |
| C78 | 45070 | -6300 | 1084 | 952 | 576 | 0 | 10 West wall climb |
| C79 | 46127 | -6300 | 2128 | 1120 | 576 | 0 | 10 West wall climb |
| C80 | 47181 | -6300 | 3173 | 1240 | 640 | 6 | 11 West abutment tunnel |
| C81 | 47565 | -6214 | 3545 | 1256 | 672 | 12 | 11 West abutment tunnel |
| C82 | 47950 | -5973 | 3842 | 1264 | 672 | 12 | 11 West abutment tunnel |
| C83 | 48334 | -5627 | 4004 | 1280 | 704 | 6 | 11 West abutment tunnel |

<!-- /layout -->

</details>

## Sectors

Generated from the simulation. Speeds are units per second on the centre line with the boost pads, without drift boosts.
"Longest view" and "road in view" are worked out in plan from the walls drawn in the image ([Sight lines](#sight-lines)).

<!-- layout:sectors -->

| Sector | s | z | Speed | Seconds | Longest view | Road in view |
| --- | --- | --- | --- | --- | --- | --- |
| 1 Dam crest | 0-7,845 | 1280 to 1280 | 631-650 | 12.1 | 11,718 | 11,518 |
| 2 East abutment tunnel | 7,845-9,866 | 1280 to 1296 | 600-910 | 3.1 | 10,925 | 14,590 |
| 3 The Plunge (cliff road) | 9,866-14,960 | 1296 to 528 | 651-910 | 7.1 | 10,503 | 18,429 |
| 4 Quarry Bowl (banked hairpin) | 14,960-18,222 | 528 to 280 | 621-675 | 5.1 | 10,605 | 13,822 |
| 5 East shore | 18,222-21,550 | 280 to -192 | 662-687 | 4.9 | 11,710 | 16,893 |
| 6 Turbine hall | 21,550-26,729 | -192 to -512 | 599-910 | 7.4 | 7,672 | 11,518 |
| 7 Waterside | 26,729-28,939 | -512 to -512 | 599-650 | 3.5 | 11,042 | 14,078 |
| 8 Spillway bridge | 28,939-34,266 | -512 to -440 | 594-910 | 8.1 | 10,351 | 16,125 |
| 9 Switchbacks | 34,266-42,887 | -440 to 608 | 572-910 | 14.2 | 12,101 | 16,381 |
| 10 West wall climb | 42,887-47,181 | 608 to 1240 | 568-910 | 6.4 | 8,093 | 13,566 |
| 11 West abutment tunnel | 47,181-50,104 | 1240 to 1280 | 596-650 | 4.6 | 13,931 | 16,637 |

<!-- /layout -->

**1 Dam crest.** The start: a straight 768-unit road that bends gently with the arch of the dam, so the far end only comes
into view halfway. Reservoir on the left behind a 48-unit parapet; grandstands on the right, one at the line and one past
the spillway gates. The gate houses stand beside the road at s 700-1,350, with the channel passing underneath. Leader
screen above the road at s 1,900. Item row 1 comes about 5 s after GO, when the pack has spread out.

**2 East abutment tunnel.** A 72-degree right-hander in a rock tunnel, banked 12 degrees, flat out on the outside or a short
drift on the inside. The rock starts at C09, 950 units before the bend, and runs 250 units past the lip of the Plunge. It has to be this
long: with a shorter tunnel both water levels show at once from inside it.

**3 The Plunge.** Boost pad 1 lies 450 units before the lip, still in the tunnel. A boosted kart takes off in the dark, flies out
of the mouth into the open valley and lands about 790 units on, down a 14-degree slope, with 2,500 to spare before the first real
bend. Keep 384 of headroom over the lip. An unboosted kart stays on the road. Then comes a cliff road with a left-right sweep, rock on
the left and a rock spine on the right.

**4 Quarry Bowl.** A 180-degree right-hander around an old quarry, 704 wide and banked 25 degrees. Wide enough for two lines:
low and short, or high with a long drift. Quarry walls close it in. Item row 2 is on the way out.

**5 East shore.** Downhill along the afterbay with the evening sun on the water. A fast stretch for using items.

**6 Turbine hall.** The cliff swallows the road in a left-hander, and the hall opens after it: 1,216 wide, 656 high, the
road in the middle and four turbine sets spinning behind glass on each side. Wet floor, light strips, boost pad 2 on the
straight, a leader screen on the end wall. The pad's boost has run out before the tight
left-hander at the end.

**7 Waterside.** Out into the light at water level, 128 units above the afterbay. Item row 3 comes just before the fork.

**8 Spillway bridge.** The road swings left over the water, crosses the channel's mouth on a truss bridge (512 wide, the
narrowest point) and turns right for the climb. The shortcut goes straight on. Boost pad 3 rewards a clean exit.

**9 Switchbacks.** Through a cut in the ridge, then two hairpins, right and left, with a centre-line radius of about 660. Banked 12
degrees; made for a drift boost each. Retaining walls hold the upper legs. Item row 4 follows the second one, the hardest
corner of the lap.

**10 West wall climb.** One more right-hander and a straight 9-degree climb with boost pad 4.

**11 West abutment tunnel.** A 78-degree right-hander in a tunnel, 640 opening to 704, that ends on the dam with the crowd
in front. The grid stands on the last 608 units before the line.

### Features

<!-- layout:features -->

| Feature | Placed at | s | x, y, z |
| --- | --- | --- | --- |
| Item row 1, 5 boxes | C04 +0 | 2687 | -1254, 4831, 1280 |
| Item row 2, 4 boxes | C27 +300 | 18019 | 3371, -1771, 302 |
| Item row 3, 4 boxes | C44 +200 | 28287 | -1923, 1024, -512 |
| Item row 4, 4 boxes | C73 +300 | 42240 | -4899, -625, 491 |
| Boost pad 1 | C13 -200 | 9666 | 4639, 2904, 1291 |
| Boost pad 2 | C37 -300 | 23423 | 1876, 2511, -440 |
| Boost pad 3 | C56 +100 | 33488 | -2043, -3313, -511 |
| Boost pad 4 | C78 -300 | 44770 | -6311, 796, 901 |
| Shortcut boost pad | shortcut |  | -1900, -1130, -512 |
| Shortcut gate | shortcut |  | -1900, -900, -512 |
| Roofed: east abutment | C09 +0 to C14 +250 | 6876-10366 | 2914, 4580, 1280 to 4701, 2211, 1243 |
| Roofed: turbine hall | C33 +0 to C41 +0 | 21550-26729 | 3313, 1717, -192 to -1421, 2422, -512 |
| Roofed: west cut | C57 +150 to C58 +150 | 34416-35298 | -2966, -3300, -423 to -3836, -3300, -292 |
| Roofed: west abutment | C80 -400 to C83 +300 | 46781-48634 | -6325, 2771, 1204 to -5346, 4103, 1280 |

<!-- /layout -->

- **Boost pads** are 256 long and 256 wide, on the racing line. The pad model is 128 x 96, so lay it 2 by 3.
- **Item boxes** spread over the road with 96 units free at each wall.
- **Grid**: two columns 96 apart, four rows 128 apart, the first row 160 behind the line, `grid` 0 on the right (the inside
  of the first corner).

### Checkpoints

Lines from wall to wall, 512 high. Checkpoints 21, 22 and 23 span the main road and the shortcut in one trigger, so both
routes pass them all.

<details>
<summary>Checkpoint positions (generated)</summary>

<!-- layout:checkpoints -->

| Checkpoint | Placed at | s | Centre x, y |
| --- | --- | --- | --- |
| 1 | C02 +440 | 1451 | -2474, 4666 |
| 2 | C04 +210 | 2897 | -1047, 4848 |
| 3 | C05 +820 | 4344 | 408, 4881 |
| 4 | C07 +590 | 5790 | 1842, 4766 |
| 5 | C09 +360 | 7236 | 3261, 4525 |
| 6 | C11 +280 | 8688 | 4477, 3860 |
| 7 | C14 +20 | 10136 | 4680, 2427 |
| 8 | C15 +810 | 11586 | 4812, 1033 |
| 9 | C17 +880 | 13029 | 5154, -351 |
| 10 | C20 +530 | 14473 | 5226, -1782 |
| 11 | C23 +140 | 15922 | 4566, -2953 |
| 12 | C26 +120 | 17367 | 3386, -2404 |
| 13 | C28 +600 | 18822 | 3465, -967 |
| 14 | C31 +280 | 20265 | 3415, 455 |
| 15 | C33 +160 | 21710 | 3277, 1871 |
| 16 | C36 +340 | 23164 | 2130, 2522 |
| 17 | C37 +890 | 24613 | 678, 2500 |
| 18 | C39 +550 | 26057 | -761, 2522 |
| 19 | C43 +120 | 27508 | -1826, 1785 |
| 20 | C46 -150 | 28789 | -1934, 513 |
| 21 (both roads) | C49 +230 | 30398 | -1513, -855 |
| 22 (both roads) | C53 +0 | 31980 | -1456, -2427 |
| 23 (both roads) | C55 +230 | 33150 | -1970, -3229 |
| 24 | C57 +430 | 34696 | -3251, -3300 |
| 25 | C59 +70 | 36099 | -4644, -3301 |
| 26 | C61 +250 | 37507 | -5961, -3044 |
| 27 | C65 +260 | 38906 | -5523, -1995 |
| 28 | C68 +130 | 40312 | -4170, -1813 |
| 29 | C72 +140 | 41730 | -4412, -678 |
| 30 | C74 +190 | 43077 | -5729, -606 |
| 31 | C77 +490 | 44578 | -6322, 608 |
| 32 | C78 +830 | 45900 | -6300, 1900 |
| 33 | C80 +120 | 47301 | -6281, 3295 |
| 34 | C83 +370 | 48704 | -5269, 4125 |

<!-- /layout -->

</details>

Give each one a `respawn_target` on the centre line, 24 above the road, facing along it. Exceptions:

| Checkpoint | Respawn at | Why |
| --- | --- | --- |
| 7 | C13, facing down the road | The checkpoint is on the slope behind the lip |
| 21 | C50, on the main road | Its centre is between the two roads, and a kart that missed the jump should not get a second try |
| 22 | C53, on the main road | Its centre is between the two roads |
| 23 | C55, on the main road | The same |

### Respawn zones

| Zone | Covers | Catches |
| --- | --- | --- |
| Afterbay and channel | The whole water surface at z -640, and the channel under the gap | A missed jump, a fall off the bridge or the shore |
| Reservoir | The water surface at z 1088 | A kart over the crest parapet |
| Plunge ledge | x 4050-4300, y 1300-2200, below z 700 | A kart thrown over the rail after the tunnel, before it lands on the shore road |
| `kill_z` | -704 | Anything the zones miss |

Rails and walls are 48-128 high with player clip up to 512 above the road, except along the shore and the jump, where
falling in is part of the track.

### Bots

`kart_path_node` spacing of 400, or 160 in corners, gives about 160 nodes. Starting values for `speed_scale`: 1 everywhere,
0.9 in the hall's exit (C40-C43) and 0.85 in both hairpins (C60-C65, C67-C72). `drift` at C10, C21, C59, C67 and C80.
Bots stay on the main road.

## The final-lap shortcut

<!-- layout:shortcut -->

| Point | x | y | z | Width |
| --- | --- | --- | --- | --- |
| X0 | -1918 | 370 | -512 | 576 |
| X1 | -1900 | 0 | -512 | 448 |
| X2 | -1900 | -640 | -512 | 384 |
| X3 | -1900 | -1244 | -512 | 384 |
| X4 | -1900 | -1500 | -448 | 384 |
| X5 | -1900 | -2140 | -496 | 512 |
| X6 | -1900 | -2560 | -496 | 512 |
| X7 | -2090 | -3060 | -500 | 512 |
| X8 | -2560 | -3290 | -470 | 576 |
| X9 | -2822 | -3300 | -440 | 576 |

<!-- /layout -->

The road forks at C46. Until the final lap a red-lit bulkhead gate in the gatehouse closes the straight-on lane. When the
leader starts the final lap the gate lifts, and behind it are a boost pad, a ramp (64 up over 256) and a 640-unit gap over
the running channel.

- **Reward**: about 1.6 s, measured 3,000 units after the merge. It skips boost pad 3.
- **Risk**: the ramp is 384 wide. With the pad a kart flies about 850 units; at normal top speed about 490, which falls short.
  Missing the pad, or being hit on the way, means the water and a respawn on the main road: roughly 4 s lost.
- **Warning**: arrows on the road before the fork, a siren and turning red lights when the gate opens, and a closed gate that reads
  as a wall from C45.

What the map needs from `kart_race_manager` (outputs from #122); the set-piece ticket (#164) completes this table:

| Output | Target | Effect |
| --- | --- | --- |
| `OnFinalLap` | `shortcut_gate` (`func_door`, moves up) | `Open` |
| `OnFinalLap` | `spill_gate_1`..`3` (`func_door`), `spill_water` (`func_brush`), `spill_spray`, `spill_roar`, `spill_siren` | Gates lift, water and spray on, sound on |
| `OnRaceReset` | The same | Everything closed and off |

The gates close only on `OnRaceReset`, so a gate can't come down on a kart in the race.

## Sight lines

Source hides nothing behind terrain by itself: displacements don't block vis, and a wall only hides what is behind it when
it reaches the skybox. So the map is a set of rooms. Each has its own skybox ceiling, and the brown lines in the plan are
solid world brushes (nodraw cores inside the cliffs, skybox brushes on top) from the ground to that ceiling.

| Room | Sectors | Ceiling z | Closed off by |
| --- | --- | --- | --- |
| Crest | 1, end of 11 | 2560 | Skybox wall on the downstream parapet and behind the grandstands; both abutment tunnels |
| Valley | 3, 4, 5, 7, 8 | 2048 | The dam, the ridge west of the spillway channel, the tunnels and the west cut |
| Turbine hall | 6 | 144 | Its own roof; the corner at each end |
| Climb | 9, 10 | 2048 | The same ridge, the west cut and the west tunnel |

- **The dam's skybox wall** is the most important one. From the crest you see sky and the 3D skybox's valley over the
  parapet, not the real valley. From below, the dam ends at its parapet with sky above.
- **It also keeps the two water levels apart.** The engine renders reflections for one water height at a time, and
  no spot on the road sees both the reservoir and the afterbay (the script checks this).
- **Inside the valley**, a rock spine (x 4,300, y -1,700 to 1,300) hides the shore road from most of the cliff road, and
  the quarry rim (x 2,900) hides the bowl from the water. Between the tunnel mouth and the spine the view is open on
  purpose: this is the postcard view in mid-air, and the most expensive spot on the map.
- **Hint brushes** go at every tunnel mouth, across the bowl's two openings and at the ends of the spine. Areaportals go
  in the hall's two portals.
- **The west cut is short and straight**, so a slice of the switchbacks shows through it from the merge. If that costs too
  much, bend it; there is room to the south.
- **Fog** starts at 3,000 and reaches 60% at 12,000, warm grey-gold. The longest view is under 14,000 units and
  the far plane is at 28,377, so nothing gets clipped. If the valley is too slow, set `farz` to 12,000 with full fog before it.

"Road in view" in the sector table counts road within straight sight in plan, ignoring height. It is a
worst case at one spot in the sector, usually a tunnel mouth.

## Budgets

"Limit" is the constant in `src/public/bspfile.h` or `const.h`. The compile tools come from the Windows SDK depot and may be
built with lower limits, so the budgets leave a wide margin (older Source tools stop at 8,192 brushes and 2,048 displacements).

| What | Budget | Limit | Where it goes |
| --- | --- | --- | --- |
| Brushes, all | 6,000 | 32,768 | Road about 270 pieces, each up to 2 prisms, 2 kerbs and 2 walls: 1,650. Dam and buttresses 500, hall 900, gates and bridge 500, cliff cores and shell 400, stands and pits 300, the rest spare |
| World brushes that cut vis | 1,200 | - | Road slab, dam, cliff cores, hall shell. Kerbs, ribs, pipes, rails, buttresses: `func_detail` |
| Displacements | 480, at most 700 | 32,768 | 360 at power 3 (512-unit tiles beside the road, cliffs), 120 at power 2 (1,024-unit tiles out of reach). None at power 4 |
| Static props | 900 placed, 250 drawn at once | - | Trees and rocks 400, rails and tyre walls 200, hall 120, stands and pits 80, signs and lamps 100 |
| Entities with an edict at map load | 600 | 2,048 | About 260 for the race (nodes, checkpoints, targets, grid, boxes, pads), the rest set pieces, sprites and sounds |
| Cubemaps | 100 | 1,024 | One per 512 units of road at 32 px; 8 at 128 px (hall, waterside, crest) |
| Overlays | 150 | 8,192 | Grid, lines, arrows, skid marks; at most 64 faces each |
| Lightmap data | 6 MB each for LDR and HDR | 16 MB | See below |
| BSP file | 40 MB | 95 MB (#148) | Geometry and vis 10, lighting 12, cubemaps about 15, prop lighting and packed files 3 |

Lightmap scales, in units per luxel:

| Surface | Scale |
| --- | --- |
| Road under grandstands, bridge trusses and the hall's windows, where shadows show | 8 |
| Other road, kerbs, walls beside the road | 16 |
| Dam face, hall walls and ceiling | 32 |
| Terrain beside the road | 32 |
| Terrain and cliffs out of reach | 64 |

### Frame rate

Target: **100 fps or more at 1920 x 1080 with 8 karts** on a mid-range PC (six-core CPU, GTX 1660 or RX 5600 class), high
settings, HDR, 4x MSAA. The engine is usually held back by the CPU, so draw calls matter more than triangles. Check at these spots:

| Spot | Where | Triangles | What costs most there |
| --- | --- | --- | --- |
| 1 Grid | C00 | 200,000 | 8 karts, grandstand, leader screen |
| 2 Plunge, at the tunnel mouth | C14 +250 | 250,000 | The whole valley |
| 3 Bowl | C24 | 150,000 | Terrain |
| 4 Hall | C38 | 200,000 | Moving turbines, lights, leader screen |
| 5 Waterside | C44 | 250,000, reflection included | Reflective water |
| 6 First hairpin | C62 | 150,000 | Terrain, trees |

Rules that keep it there:

- The reflective water and a leader screen each draw the scene again. They never share a room.
- Props fade: small ones at 2,000 units, trees and rocks at 5,000. Stands, masts and the bridge don't.
- One `env_projectedtexture` at most, in the hall. Lamps are baked lights with sprites.
- Trees only within 1,500 units of the road. Farther ones belong to the 3D skybox.

If a spot misses its target, the order to cut is: prop fade distances, reflections outside sector 7, `farz`, tree count.

## Assets

Valve paths were checked against the SDK's VPKs. "Ticket" is who makes or imports it; **new** marks things that no asset ticket lists
yet.

### Materials

| Need | Used for | Source | Ticket |
| --- | --- | --- | --- |
| Asphalt clean, worn, wet | Road; wet in the hall and on the bridge approach | `kart/world/` | #103 |
| Kerb red-white, lane lines, start grid, chequer | Corners, finish | `kart/world/` | #103 |
| Road arrows, skid marks | Fork, braking zones | Arrows **new** (script-drawn overlay); `decals/decal_skidmark01` | #163 |
| Concrete wall, slab, stained | Dam, hall, retaining walls | `kart/world/` | #103 |
| Cliff rock; rock-grass and grass-dirt blends | Cliffs, terrain | `kart/world/`; stopgap `nature/blendrockgrass004a`, `nature/blendcliffgrass001a` | #103 |
| Gravel | Run-off at the fork and the merge | `kart/world/` | #103 |
| Painted and rusty metal, chain-link | Gates, bridge, rails, fences | `kart/world/` | #103 |
| Glass | Turbine bays | `glass/glasswindow070a` or similar | #161 |
| Afterbay water | Reflective showcase | `nature/water_coast01` (always reflective; ignores `water_lod_control`) | #160 |
| Afterbay water with a cheap distance | The same look, cheap far away, for the optimisation pass | **new**: a `kart/world/` copy of the idea without `$forceexpensive` | #160, #167 |
| Reservoir water | Crest | `nature/water_canals_cheap001` (always cheap, cubemap reflections) | #160 |
| Running water | Channel on the final lap | **new**: scrolling translucent material | #164 |
| Boost chevrons, neon arrows, warning stripes | Pads, corners, gate | `kart/world/`, with material proxies | #164 |
| Leader screen | Crest, hall | `dev/dev_tvmonitornonoise` | #164 |
| Colour correction | Whole map | A `.raw` table: warm highlights, teal shadows | #147, #162 |

### Props

| Need | Count | Source | Ticket |
| --- | --- | --- | --- |
| Grandstand, 2 sizes; pit tent or garage | 6; 4 | Imported | #104 |
| Sign gantry for a 768-unit road | 1 | Imported (the present gantry clears only 464) | #104 |
| Start lights, tyre walls, arrow and hazard signs, boost pad | 2; 60; 30; 30 | Dressing kit | done |
| Guard rail straight and curve, jersey barrier | 120 | Imported | #104 |
| Flags, banner line, billboard with 3 skins | 30; 8 | Imported | #104 |
| Floodlight tower, camera tower, cones | 8; 3; 30 | Imported | #104 |
| Trees and shrubs | 220 | Imported, or `models/props_foliage/tree_poplar_01.mdl`, `tree_cliff_01a.mdl`, `shrub_01a.mdl` | #104 |
| Rocks and cliff pieces | 180 | Imported, or `models/props_wasteland/rockgranite01a.mdl`, `rockcliff_cluster02a.mdl` | #104 |
| Pipes, tanks, cage lights | 90 | `models/props_pipes/`, `models/props_wasteland/coolingtank01.mdl`, `models/props_c17/light_cagelight02_on.mdl` | #163 |
| Turbine set: casing, shaft, spinning rotor | 8 | Brushes (`func_detail`, `func_rotating`); a model would look better: **new** | #161, #164 |
| Spillway gate, bridge truss | 3; 1 | Brushes; `models/props_c17/truss02a.mdl` for detail | #161 |
| Crane or cable car in the background | 1 | `models/props_wasteland/` or brushes | #164 |

### Sky and light

| Need | Source | Ticket |
| --- | --- | --- |
| `skybox/kart_sunset`, LDR and HDR | `belfast_sunset_puresky` (H1 in the asset survey, #94) | #98 |
| Sun | From the west-south-west, 12-15 degrees high. It lights the dam's face and the afterbay, and throws the grandstands' shadows across the crest. Turn the sky so its sun matches | #162 |
| 3D skybox | Mountain range, upper valley, far shore of the reservoir and the river going south, at 1/16 in the room at x 9,216-13,312 | #162 |

### Sounds

| Need | Where | Source (`sound/ambient/`) | Ticket |
| --- | --- | --- | --- |
| Wind, open and gusty | Crest, Plunge | `wind/wind_rooftop1.wav`, `wind/wind_med1.wav` | #165 |
| Machine hum | Hall | `machines/thumper_amb.wav`, `machines/spin_loop.wav` | #165 |
| Tunnel air | Three tunnels, west cut | `atmosphere/tunnel1.wav`, `wind/wind_tunnel1.wav` | #165 |
| Lapping water, gulls | East shore, waterside | `water/lake_water.wav`, `levels/coast/seagulls_ambient1.wav` | #165 |
| Spillway roar and spray | Channel, final lap | `levels/canals/dam_water_loop2.wav`, `water/water_spray1.wav` | #165 |
| Gate moving and stopping, siren | Final lap | `machines/floodgate_move_short1.wav`, `machines/floodgate_stop1.wav`, `alarms/city_siren_loop2.wav` | #164 |
| Crowd loop and cheer | Grandstands | S17 in the asset survey; Valve has none | #165 |
| Race music and its faster version | Whole race | M2 Pure Raceway or M3 Fever Stadium | #101, #102 |

### Showcase list

Where each feature the ticket asks for is used:

| Feature | Where |
| --- | --- |
| HDR, tonemapping, bloom | Every tunnel exit; best at the Plunge and the west tunnel's mouth |
| 3D skybox | North and south of the crest, over the valley's rims |
| Displacement terrain with blends | Valley, bowl, climb |
| Reflective water | Afterbay, from sectors 5, 7 and 8 |
| Cubemaps | Wet hall floor, kart paint everywhere |
| Colour correction, fog | Whole map |
| Static prop lighting | Grandstands, bridge, trees |
| Leader screens (`func_monitor`) | Crest at s 1,900, hall's west end wall |
| Final-lap set piece | Spillway channel |
| Soundscapes | 6 zones: crest, tunnels, valley cliffs, hall, waterside, climb |
| Animated materials | Boost pads, neon arrows on both hairpins and the bowl, running water |

## Checks

Against [the mapping guide's track rules](../mapping-guide.md#3-track-rules) and the engine's limits (generated; the
script exits with an error when one fails):

<!-- layout:checks -->

| Check | Value | Rule | Result |
| --- | --- | --- | --- |
| Lap length | 50,104 units | - | ok |
| Flying lap, centre line, no drift boosts or items | 76.5 s | 60-90 s | ok |
| Road width | 512-768 | 512-768 | ok |
| Tightest corner (centre line radius) | 502 at s 37,226 | 500 or more: a kart at 650 turns in 532, and racing lines are wider | ok |
| Steepest climb / descent | 10.7 / 14.3 degrees | under 20 (no speed trap uphill) | ok |
| Steepest bank | 25 degrees, at most 15 more within 500 units | 45 or less, grows from flat over 500 | ok |
| Plunge lip | bends 16 degrees, 910 units/s off the pad | 5 or more, above 700 | ok |
| Plunge flight off the pad | 790 units, no bend tighter than 3000 for 3312 | lands 400 or more before the next bend | ok |
| Spillway jump, 640-unit gap | 490 without the pad, 847 with it | pad clears by 20%, 650 falls short | ok |
| 34 checkpoints | 1169-1609 apart | about 1500 | ok |
| Heading against the checkpoint line | 63 degrees at most (after checkpoint 28) | under 100: no false wrong way | ok |
| Checkpoints the shortcut passes | 21, 22, 23 | all of them span both roads | ok |
| Shortcut | 4,280 units against 5,327, saves 1.6 s | 1-3 s | ok |
| Closest two parts of the lap | 653 between edges, 184 in height (s 36,986 and 38,906) | never overlap | ok |
| Item rows | 4, 5, 4, 4, 4 boxes | 3-5 boxes, a few per lap | ok |
| Grid | 608 units deep behind the line | straight, level, outside the tunnel | ok |
| Lowest road edge above the afterbay | 86 units | 64 or more | ok |
| Road inside the room | 966 units to the nearest shell wall | 512 or more | ok |
| Road clear of the sight-blocking walls | 29 units at the closest, s 8,447 | 16 or more | ok |
| Places that see both water levels | 0 | none | ok |
| Map extents, shell and 3D skybox room | +-13,376 | +-16,384 | ok |
| Room diagonal | 20,249 | 28,377: the engine's default far plane | ok |

<!-- /layout -->

Rules the script can't check, for the map tickets:

- [ ] One `kart_race_manager` (`laps` 3, `kill_z` -704) and one `kart_finish` at C00.
- [ ] Every checkpoint reaches both walls and stands 512 high. At the Plunge a boosted kart is less than 200 above the road.
- [ ] A `kart_respawn_zone` in each pit of the table above.
- [ ] The playable room and the 3D skybox room are both sealed, and nothing is outside +-16,384.

The layout depends on two pull requests that are still open: PR #77 (ticket #114) for hills, banked corners and the Plunge
jump, and PR #79 (ticket #122) for the final-lap outputs and the leader camera.

How the simulation works: a kart on the centre line at full throttle, with the slope speeds from PR #77, 8% lost while
steering fully (PR #81) and the pads' 1.4 x boost for 1 s. It knows no traffic, racing line or mistakes.
