# Night lights files

Night mode finds most of a route's lights by itself: street lamps and tunnel fittings (a pool of light on the road and
a glow at the lamp), floodlit billboards (fixtures under the board, aimed up at it), neon and LED signs (a halo), lit
windows and shop fronts. A night lights file changes that for one place: it adds lights, moves, recolours or removes
found ones, and says what a texture is at night. The files change only what is drawn at night; by day nothing is read.

## Where the files are

One file per place: `<region>/<place>.lights`, where the place is the route's folder without its version, so
`TRACKS/US/C2_V1` and `TRACKS/US/C2_V2` both use `US/C2.lights` (the versions of a place share the same world, so one
file serves both; a line can be kept to one version with `only=`). The files are layered: every one found for the
place is applied, each over the lights as the ones before it left them, in this order:

1. the port's own: the `lights/` folder of the install (macOS: inside the app, `Contents/Resources/lights`);
2. the active mods' `[lights]` folders ([mod-format.md](mod-format.md) "[lights]"), the lowest priority first, so a
   mod higher in the load order goes over a lower one;
3. the player's own: `lights/` in the user data folder (beside `pc_settings.ini`).

So a player's or a mod's file can change or remove a light the port's file added, as well as the lights the port finds
by itself.

## The format

Plain text, one change per line. `#` starts a comment. The first line should be `# b3lights 1`.

```
# b3lights 1
add lamp  pos=123.4,8.2,-560.1 height=7.5 colour=sodium
add flood pos=10,2,30 aim=0,0.7,0.7 size=6 cone=7,17
add glow  pos=5,9,7 colour=0.2,0.6,1 half=1.2
add strip a=0,6,0 b=0,6,40 face=0,-1,0 colour=tunnel range=8
add rect  c=3,4,5 u=1,0,0 v=0,1,0 face=0,0,1 colour=white range=6
change lamp @123.4,8.2,-560.1 colour=white gain=0.7
remove flood @98,7.9,-501.3
texture KS_shop3 = shopfront
```

Positions are world coordinates in metres, as the game has them. Directions (`dir`, `aim`, `face`) need not be of
length 1. Colours are `r,g,b` (1 is the surface's daytime colour; above 1 lights brighter) or one of `sodium` (orange
street lamps), `white` (warm white town lamps), `tunnel` (cool white fittings), `warm` (floodlights).

| Line | Keys |
|---|---|
| `add lamp` | `pos` (the lamp's lens, needed), `height` (over the ground it lights: the pool's size; default 6), `colour` (default `white`), `gain` (1), `scale` (the pool's size x this, 1), `dir` (the pool's axis, default straight down), `cone` (its inner and outer half angle in degrees; default the lamps' own), `lens` (a rectangular head: its length and depth in metres, e.g. `1.2,0.4`; default none, a round lamp), `along` (the lens' long side, e.g. the arm's direction) |
| `add flood` | `pos` and `aim` (needed), `size` (the height of what it lights, m; default 6), `cone` (default 7,17), `colour` (default the floodlights' warm white), `gain` |
| `add glow` | `pos` (needed), `colour` (default white), `half` (the halo's half size, m; default 1), `gain` |
| `add strip` | `a`, `b` (its ends, needed), `face` (the side it lights; default down), `colour`, `gain`, `range` (how far it lights, m; default 6) |
| `add rect` | `c` (its centre), `u`, `v` (half its extent along each side, as vectors; needed), `face` (default the side of u x v), `colour`, `gain`, `range` |
| `change <kind> @x,y,z` | a found lamp, flood or glow at that position (within 1 m): any of its kind's keys above |
| `remove <kind> @x,y,z` | a found lamp, flood or glow at that position (within 1 m) |
| `texture <name> = <kind>` | what a texture is at night on this place: `bright` (its bright texels glow), `panel` (a backlit panel: all of it glows), `board` (a billboard lit by floodlights), `windows` (a facade: some windows lit), `shopfront`, `neon` (a neon or LED sign: lit texels and a halo), `reflect` (a reflective road sign), `none`. `<prefix>* = neon`: every texture whose name starts so |

Any line may end in `only=V1` (or `V2`): that version of the place only. A `change` or `remove` line names a light by
where it was before that file's lines ran (a line that moves a light does not change what the lines after it name), and
each light takes one such line of a file at most (a second one is left out). Any light may carry a `label`: what it is,
free text (`label="street lamp"`, `label=billboard`; in double quotes when it has spaces). The game does not use it
(only its log shows it with a line left out); it is there to keep a file readable and to sort lights by. A `change` or `remove` line whose light is not
there (the port's own finding moved on, or the line was made for the other version) is left out and written to the
log, never applied to another light. A line the port does not understand is left out with its line number in the log.

Strips and rects are long lights (a tunnel's strip lighting, a lit panel): they light from their nearest point, and
each counts as two of the lamps a frame lights near the camera (32 on HIGH and ULTRA, 8 on MEDIUM, with at most 16 long
lights).

A lamp with a `lens` lights from the point of its head nearest each surface, so its pool is drawn out along the head
(a long street-lamp head gives a long pool), and its glow is the head's rectangle instead of a round spot.

Lamp heads: a texture line's `heads=u0,v0,u1,v1;...` marks the parts of the texture that are lamp heads (the globe of
a lamp post, the tubes of a fitting). The track's geometry in each part is grouped into pieces (1.5 m apart) and each
piece gets one lamp, just under it, aimed down; the port's own lamp scan then leaves that texture alone, so no head gets
two. `light=beam` gives the pool of light without the glow ball (`light=globe`, the default, both); `lampcolour=` a
preset (sodium, white, warm, ...) or r,g,b. `aim=down` (the default) hangs each lamp under its piece aiming down;
`aim=up` puts it on top aiming up (an uplight); `aim=manual` starts them down and each is aimed by hand with its own
`change lamp @... dir=` line (the editor writes it when one is aimed). These lamps are the file's own: `generated off` keeps them, and a `change`
or `remove` line can still move or drop one. `heads=none` gives the texture back to the port's scan. Example:
`texture Chgo_GrnLpst_03 = default heads=0.215,0.234,0.405,0.371 lampcolour=sodium`.

A `light=beam` head aimed up or down (`aim=up`, or the default down) glows only on its faces turned that way, seen from
where you are: a floodlight under a sign, shining up at it, glows on its lens and not on its housing's underside when
both share the texture's spot. With `aim=up` its lamp sits on top of the piece and aims at the nearest board above it (a large face within 6 m, turned
towards the lamp): the sign it is under is lit; with none in reach it lights straight up. A globe
head, or one aimed by hand, glows on every face.

A head may have a shape, as a window can: `:e` after its rectangle makes it an ellipse filling the rectangle, `:a` an
arch (`heads=0.0229,0.1404,0.1035,0.2219:e` for a round lamp). The head then glows in that shape; its lamps are found
in the rectangle as before. A head without a shape stays a rectangle.

A lamp painted on a larger face (round ceiling lights on a canopy's one big face) has no geometry of its own inside its
rectangle. For such a head -- one of the first two on its texture with no face of the texture inside it -- the lamps go
where the head's centre lies on the texture's faces: one at each place (each repeat of the texture over a face; lamps at
least 0.5 m apart), 0.1 m out from the face and aimed along its normal (down from a ceiling, from any face within 60
degrees of level). The head glows over its own rectangle (or shape) there. A head with geometry inside it is found as
before. Geometry inside it means faces that fit the rectangle: a large face (2 m or more across) whose UVs run far past
it, such as a car park ceiling tiled with one texture over big faces, does not count even when its middle happens to
fall inside the rectangle, so tubes painted on such a ceiling light on every repeat of the texture. On such large faces
the rectangle glows evenly in the lamp's colour, a little softer than a fixture so it does not burn out to white, only
where it shows on the face; a fixture modelled as faces of its own keeps its look. Where a texture's lights are painted on large faces in some places and have faces of their own in others, the
port cannot tell them apart from a head whose texture also covers poles and walls; `lamps=painted` on the texture's line
places its lamps only where a head's centre lies on the texture's faces (each repeat), its own faces still glowing but
making no lamp and going through none of the fitting rules (`lamps=pieces`, the default, as above). Use it for lights
painted along long faces, such as tunnel light panels whose faces run across the texture. Example, a tunnel's red ceiling lights:
`texture R_tunnel2 = default heads=0.0000,0.4000,0.0500,0.5800 lampcolour=1,0.12,0.1 lamps=painted`.

With three or more heads on a texture, a head after the first two that is small beside them (under a quarter of the
smaller one's area) is an add-on: a part of a lamp (a lens, the piece under a head) that glows only where it touches a
head of the first two and makes no lamp of its own. A head about as large as the first two is a head of its own.

A post's foot often shares its head's spot of the texture (a ring at the foot drawn with the globes' texels). Such a
piece -- one whose top is more than 1.5 m below the bottom of the highest piece of the same post (pieces whose middles
are 1.5 m or less apart across) -- neither glows nor places the lamp: the lamp hangs under the head, not the foot.

Generated lights: `generated off` removes the lights the port finds on its own -- the street lamps, the billboards'
floodlights and the neon / LED halos -- so that only the lights the files add remain (a file that lights a place by
hand). `generated lamps off`, `generated floods off`, `generated halos off` (or a list, `generated lamps,halos off`)
remove only those kinds; `only=V1` limits it to one direction. Lights added by an earlier file (the port's own, a mod's)
are kept; the windows and the textures' lines are not affected.

Distant lamps: a place's `farglow` line sets how its distant lamps look --
`farglow near=0.35 far=0.2 pools=1`: their glow at 300 m (`near`, the share of the full glow) and at the far end
(`far`, 1.5 km away), and the far pools (`pools`, 0..1: the lamps past the near pools, out to 400 m, lighting the road
under them as the near ones do; 0 none). Any of the three may be left out (the port's values: 0.35, 0.2, 1).

Windows by hand: a texture line of a windows texture also takes `lit=` (the share of its windows lit, 0..1; the game's
0.42), `tint=` (warm, neutral, cool, mixed -- the game's -- or r,g,b), `level=` (brightness, x), `seed=` (another
choice of lit windows; 0 the game's own) and `grid=columns,rows` (the windows per texture repeat), or the windows
drawn by hand, `rects=u0,v0,u1,v1;...` (up to 64 rectangles in the texture's 0..1 UV square, each one window lit
exactly over its rectangle; a texture with rects is lit as windows and its grid is not used). A `cells` line sets
single windows: `cells <texture> block=x,y,z face=N|E|S|W at=column,row size=w,h bits=<hex>` -- the 25 m block of
the world they are in, the face's facing, the first window as the texture's grid counts them (with rects: column =
the texture repeat's column x 64 + the rectangle's number from 0, row = the repeat's row), and 2 bits a window
(0 the game's pattern, 1 dark, 2 lit), row by row. The night lights editor writes these; by hand only to read them.

Limits (a file from a mod is read with care): a file over 1 MB is not read; at most 4096 lines of each kind (the rest
left out, with one line in the log), 1024 texture lines; positions within 100 km of the world's origin, gains and
scales up to 16, sizes up to 200 m, ranges up to 100 m, heights up to 500 m, colours up to 16; a value out of its
range, or not a number, leaves its line out.

## Checking a file

`B3_NIGHT=1` starts a race at night whatever the setting. The log (`[b3night] lights file ...`) shows which file was
read and how many lines were applied, and each line left out. `B3_NIGHT_LIGHT_FILES_DIR=<folder>` adds that folder's
file as the last layer; `B3_NIGHT_LIGHT_FILES=0` reads no file. `B3_NIGHT_LAMPLIST=1` prints every lamp the port found, with its position.
