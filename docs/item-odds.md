# Tuning the item odds

What an item box gives depends on the kart's race position. The odds are in
[`game/mod_hl2mp/scripts/kart_items.txt`](../game/mod_hl2mp/scripts/kart_items.txt), so changing them needs no build.

## The file

One block per item, with a weight for each position band:

```
"KartItems"
{
	"hubcap"
	{
		"leader"	"30"
		"front"		"35"
		"middle"	"35"
		"back"		"10"
	}
	// ... oil_slick, nitro_can, seeker, buffer
}
```

| Band | Karts |
|---|---|
| `leader` | 1st place |
| `front`, `middle`, `back` | the rest of the field in thirds; last place is always `back` |

An item's chance in a band is its weight divided by the sum of all weights in that band. The shipped bands each add up to
100, so the weights read as percentages, but they don't have to. When the position is unknown or fewer than 2 karts
race, every item is equally likely and the file isn't used. The number of uses per item (the Nitro Can's 1 to 3) is not
in the file: it is in the item table in `src/game/shared/hl2mp/kart_items.cpp`.

The file must list every item with all four bands. Weights are whole numbers from 0 (never) to 100000, and each band
needs at least one above 0. If the file is missing or breaks a rule, the server prints a warning that says what is wrong
and uses the built-in odds (the same table in `kart_items.cpp`) for every item:

```
[kart] scripts/kart_items.txt: "seeker" has no "back" weight. Using the built-in item odds.
```

## Trying a change

The server reads the file at map start. On a running map:

```
sv_cheats 1
kart_items_reload     // re-reads the file
kart_item_dump        // shows the weights and percentages in use, and where they came from
```

Both run on the server: the listen server host's console, the dedicated server's console or `rcon`.

In a checkout, edit `game/mod_hl2mp/scripts/kart_items.txt`. In an installed `hl2kart` folder, updating the mod replaces
`scripts/kart_items.txt`, so put your version in `custom/<any name>/scripts/kart_items.txt` instead: it wins over the
shipped file and is kept. Restart the game after adding the folder.
