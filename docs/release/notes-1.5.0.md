# Burnout 3 native 1.5.0 (release notes)

World Tour opens up to the EXTRAS: traffic and traffic checking in its races, your custom and prototype cars in its
events, and a choice to let races with extras count towards your progress. The launcher gets a **Get Mods** page, and
there are new options for the rivals' paint, headlight damage and the orbit camera. Night mode (still experimental)
gets hand-made lights on every route. Plus fixes for crashes reported on GitHub (Team Crush, custom cars, multiplayer
results, HD packs, Direct3D 12 on AMD), the text in other languages, Crash Nav's map, custom music, and an evenly paced
frame limit on high-refresh screens.

## Fixed

- **Team Crush: no crash when player 2's Crashbreaker goes off.** In split-screen Crash modes (Team Crush, Double
  Impact) the game closed when the second player set off a Crashbreaker. (Issue #28.)
- **The right text in every imported language.** Every European disc's text has one message more than the US disc's,
  and from that point on the game showed the text before the right one: on Crash Nav the B button read "Steer into
  rivals to score Aftertouch Takedowns", an event's line read "Incompatible game...", a class label was off by one, and
  DRIVER DETAILS > REWARDS listed the wrong entries. All of these now match English, in every language. (Issue #25.)
- **Custom cars from a car.ini no longer crash the race start.** A car file taken from another car (a prototype's,
  another game's) brings that car's engine sound, which the sound files of the car it replaces don't have. Such a car
  now gets that car's engine sound instead. (Issue #38.)
- **Custom music: no hitch after a crash.** When the crash camera ended and your MP3 song carried on, the game could
  pause for a moment, longer the further into the song (up to a fifth of a second). Picking a long song up where it was
  now takes the same short time anywhere in it. (Issue #34.)
- **Custom music: menu songs start from their beginning.** With FAST LOADING and hidden SAVE SCREENS, a custom song that
  started on the way back to the menus after an event lost its first seconds; it now waits for the loading screen to
  end. (Issue #30.)
- **MULTIPLAYER RACE no longer crashes at the results.** After a two-player split-screen race, the game froze and
  quit as the RACE RESULTS page came up: the port read one value on that page wider than the original game does and
  looked up a text that does not exist. The results page now comes up as it should. (Issue #40.)
- **No crash loading the next race with an HD texture pack.** In a Grand Prix (or any event of several races) with an
  HD pack, loading the next race could crash the game (seen on Linux with an NVIDIA card) because the graphics driver
  ran out of room for the textures being uploaded between two frames. The game now lets the driver free its finished
  uploads during a long load, and an upload that still fails leaves out that one model instead of crashing.
  (Issue #32.)
- **Direct3D 12: no crash in races on some AMD cards.** With GRAPHICS API: Direct3D 12, the graphics driver of some
  older AMD Radeon cards crashed in a race. The game's draws now fill the graphics library's tables in a way that
  never runs past their end; pictures are unchanged. (Issue #29.)
- **Crash Nav's camera icon.** On a Crash location's map, the camera icon at the end of the route (where the crash
  junction is) was drawn as a grey square. It shows again. (Issue #19.)
- **Custom and BETA cars race rivals of their own class.** In SINGLE EVENT a custom or BETA car's rivals were always
  Compacts; they are now cars of the class of the car it replaces (a Muscle-based car races Muscles, and so on).
- **CAR STATS for custom, BETA and traffic cars.** On SELECT CAR their bars showed the previous car's values; they now
  show the stats of the car each one is based on.
- **The chase camera no longer ends up inside a large traffic vehicle.** Driving the motorhome (and other long traffic
  vehicles at a wide FIELD OF VIEW) put the camera inside the vehicle; the camera now stays behind it at every field of
  view. The game's own cars are drawn exactly as before.
- **TRAFFIC CHECK's wrecks are cleared.** A car you checked (and the ones it wrecked) stayed on the road until your next
  crash, for laps; now such a wreck is cleared 5 seconds on, once it is far from every player.
- **Rain by day on some NVIDIA cards.** The graphics driver could give up on the GPU at the start of a race with rain by
  day, leaving the last picture on screen while the race went on. Three ways the renderer used Vulkan against its rules
  (uploading HD textures' smallest mipmaps, building mipmaps of non-square textures, and the bloom reading a picture
  while drawing it) are fixed; the game looks the same. If it still happens on your card, GRAPHICS API: Direct3D 12 is
  the way round it, and please tell us. (Issue #22.)
- **Custom and BETA cars race with their own model.** A car mod or prototype made from a game car's file could show
  its own model on SELECT CAR but race as the game's car it was made from (seen with several BETA cars, e.g. Coupe
  Type 1, Dominator Compact, Euro Circuit Racer). It now races, replays and appears in photo mode as itself, and SELECT
  CAR's big model shows it too.
- **Night: no more see-through buildings, trees and flags.** At night, lit windows and the sky could show through
  trees, cut-out facades, flags and open garage walls in front of them, so buildings looked speckled and flags
  vanished; they're solid now. Reflective glass windows also light as whole panes instead of blotches.
- **Night: no daylight through the chevron boards, and more street lamps lit.** At night the see-through parts of
  some boards (the chevron arrows by Downtown's bridge, for example) showed the daytime picture behind them; they're
  dark now. The tall lamp posts of Riviera, Coastal Dream, Alpine Expressway and Continental Run were never lit (on
  Riviera 18 lamps were found, now 242); Alpine Expressway no longer starts in the dark.
- **A higher chase camera for traffic vehicles and heavyweights.** Driving the taxi, a big rig or a heavyweight, the
  camera sat on or under the roof (the taxi's sign blocked the road ahead) and dropped back when boosting. It now stays
  above the vehicle's roof, boost included. The game's own cars are unchanged.
- **Bus and heavyweight wheels no longer turn sideways.** On high-refresh screens the city bus's wheels (and the
  heavyweights') flickered sideways between frames; they turn as they should now.
- **No crash when the PC is short of threads.** Under heavy load or low memory, a crash's sparks (and a few other
  effects) could make the game quit when Windows refused to start a helper thread; that work now runs on the game's
  own thread instead, at worst as a brief hitch.
- **Crash Nav with MENU LAYOUT: Edges.** With the menus laid out to the screen's edges, Crash Nav's map fell apart in
  three strips with bars between them, its route and icons off the map, the map spilling under the event list, and a
  location's box apart from its medal (at every wide screen shape, the Steam Deck's included). The map now stays whole
  in its window. Other menus under Edges keep their lists and labels next to what they belong to (the settings and
  junction lists, a table's label) instead of pushing them to the left edge, and the
  selection marker stays on what it marks (Signature Takedowns, Postcards and Crash Headlines included). The default (Panels) and 4:3 are unchanged. (Issue #25.)
- **HD texture packs: the car's underside and broken glass.** A pack's underside, cracked-glass and smashed-glass
  textures never loaded (the pack names them after the copy the game makes of them); they now do.
- **Mod cars whose sound files don't match no longer crash the race start.** A car mod whose model names engine sounds
  its sound bank doesn't hold crashed the game when the race began (also with some community car packs); the port now
  plays another sound from that car's bank and says so in the log.
- **RIVALS' CARS Mixed really mixes the rivals.** Each rival now comes from a different series (Compact, Muscle,
  Coupe, Sports and Super, and Heavyweights once you have unlocked one), and a series you have no car in yet still races
  its cars. Before, Mixed only used the series you had unlocked cars in, so on a new save most rivals were the car you
  picked. Replays recorded with the old Mixed play as they were recorded.
- **Text that fits in every language.** A few long descriptions on the PC SETTINGS page were cut off in French, German,
  Spanish and other languages (and one in English); they fit now.
- **Skid marks meet the wheels.** On high-refresh screens (and with LATENCY low) the car was drawn between the game's
  ticks but its skid marks were not, so in a drift the marks ended short of the tyres. Their newest ends now move with
  the car. (Issue #23.)

## New

- **Get Mods** (the launcher's new page): a list of mods the port's maintainer has checked. **Install** downloads one
  from GitHub, checks it is exactly the file that was checked (a file that differs is refused and nothing is written)
  and installs it, off; **Update** appears when a newer version is listed. A mod that contains code is asked about
  first. **Online list: Off** keeps to the list that came with your version.
- **Set up for custom cars without a car.ini.** A car file in a folder of its own (as some packs ship their extra cars)
  or loose in the custom cars folder now gets **Set up** on the launcher's Game Data page: it picks the game's car
  closest to it (by its engine sound, then its body) as the car it replaces, asks, and writes the car.ini for you.
- **RIVAL PAINT** (SETTINGS > CAR > RIVALS): **Schemes** paints the other racers' cars in liveries from a list of colour
  schemes, a different one for each, the same on a track every time. **Game** (the default) keeps the game's paint.
  (Issue #35.)
- **HEADLIGHT DAMAGE** (SETTINGS > CAR > CAR LOOK; off by default): your headlights flicker, then go out one by one as
  your car's health falls (Road Rage, where the game keeps a health). Drawn only. (Issue #37.)
- **ORBIT RETURN** (SETTINGS > DISPLAY > CAMERA): after you turn the view with the orbit camera, **Eased** (the
  default, as before) waits a moment and eases back behind the car, **Quick** swings straight back, **Instant** is
  there at once. (Issue #36.)

## New in EXTRAS

- **EXTRAS COUNT FOR PROGRESS** (SETTINGS > EXTRAS > PROGRESS; off by default, as before). On, races with an extra that
  changes gameplay (SELECT OPTIONS' rows, MORE RIVALS, HEAVYWEIGHTS, MIRROR MODE, the PARTY MODES, TRAFFIC CHECK, a
  gameplay-changing mod, ...) count like the game's own races: your totals, unlocks and records, with your ghosts and
  best times in the usual folders. Races in a custom, BETA or traffic car still keep their records apart (your save
  cannot name such a car) but count towards your totals and unlocks.
- **Traffic and traffic checking in World Tour** (SETTINGS > EXTRAS > WORLD TOUR). **TRAFFIC IN WORLD TOUR** (Off,
  Light, Normal, Busy, Heavy or Extreme; Normal is the game's) and **TRAFFIC CHECK IN WORLD TOUR** (Off, Revenge or
  Extreme) give World Tour's races and Face-Offs the same traffic and traffic checking as SINGLE EVENT's SELECT OPTIONS
  rows; a Grand Prix keeps one setting for all its races. Crash events, Special Events and events that give you a car
  are left as they are. Your World Tour progress and records count as usual with them.
- **Your custom and prototype cars in World Tour** (SETTINGS > EXTRAS > SELECT CAR > **EXTRA CARS IN WORLD TOUR**, off
  by default; shown with CUSTOM CARS or BETA CARS on). Each of those cars is offered in World Tour's events of its
  class (a Compact-based car in the Compact events, and so on), after the class's own cars and always available. Your
  World Tour progress counts as usual; the records and your ghosts and best times are kept apart, and nothing of the
  car is stored in your save. About 20 extra cars fit SELECT CAR at once: in a class with more, the first ones in folder
  order are offered.

## Changed

- **Races with a custom or BETA car count towards your profile.** In SINGLE EVENT, as in World Tour, they now add to
  your totals and unlocks. Their best times and ghosts are still kept apart, and nothing of the car is stored in your
  save.
- **Closer to the PS2's look** (issue #24). The PS2 ORIGINAL preset now draws the game's full boost blur (the other
  presets keep half of it), and a new **HUD FILTER** row (SETTINGS > DISPLAY > LAYOUT) draws the HUD smoothly as the
  PS2 does (Game; PS2 ORIGINAL sets it) or crisp (Sharp, the default). The Enhanced car reflections (the HIGH and ULTRA
  default) are softer, with a smaller sun glint and darker glass, and only on the surfaces the game itself makes
  reflective. If you were already on PS2 ORIGINAL, pick it again to take the new values.
- **FINISH CAMERA: Set pieces follows the car.** With DRAW DISTANCE on Whole track (the default), the twelve set-piece
  angles after a race now travel with your car and stay aimed at it, pulling in when a wall, tree or rail would hide
  it. With DRAW DISTANCE on PS2 they watch the finish line as before.
- **STICK DEAD ZONE** (SETTINGS > CONTROLS > DRIVING): how far the stick moves before the car steers, 0 to 50 %;
  24 % is the original. It changes driving only: the menus and cameras keep the original zone.
- **TRAFFIC: Extreme is busier**: five times the game's traffic (it was three), with no slow motion in dense traffic.
  Replays made with the old Extreme play as they were recorded.
- **An evenly paced frame limit.** The limits the port picks itself (FRAME RATE LIMIT: Auto on a processor with 4
  threads or fewer, and the hold while the game is behind) now follow your display: 72 on a 144 Hz screen, 55 on
  165 Hz, 60 on 60, 120 and 240 Hz, so every frame is shown for the same time, with VSYNC on or off. A number you choose
  is kept as you chose it. (Issue #15.)
- **Night lights from files** (for mod makers, with EXTRAS > EXPERIMENTAL > NIGHT): night mode's lamps and glows, with
  their aim, cone and colour, can be added or changed by light files, from the port, a mod or your own folder. Without a
  file nothing changes.
- **The launcher's status lines in your language.** Its language, DJ and training-video import lines now follow the
  launcher's language like the rest of its text.

## Night (experimental)

- **Hand-made lights on every route.** All 19 places, both directions, have their street lamps, windows, signs and
  tunnel lights placed and tuned by hand. They come as light files, which a mod or your own folder can change.
- **Lamp heads light up as lamps.** Street-lamp heads glow as lit fittings in their own colour, and painted strip
  lights (car park ceilings, tunnel panels) glow as clean, even strips.
- **ROAD ARROWS AT NIGHT** (SETTINGS > GRAPHICS > LIGHTING): the road-closure boards' chasing arrows glow at night
  (Glow, the default) or look as by day.
- **WINDOW LIGHT COLOUR** (SETTINGS > GRAPHICS > LIGHTING): the lit windows' colour at night: As set (each
  building's own), Warm, Neutral, Cool or Mixed.
- **Signs at night.** The FINISH and CHECK signs keep their colours, road signs no longer light up as bright
  rectangles, and a row of road-closure boards no longer blooms into one wall of light.
- **Rain at night** no longer has an orange haze: the sky and the wet road are a darker, cooler grey.

## Performance

- **Fewer stutters on slower PCs.** When the game keeps running late (a slow processor with many cars on screen), the
  sound now keeps a bigger buffer instead of cutting out; it shrinks again once the game keeps up. The sound itself is
  unchanged. (Issue #15.)
- **No hitch at the race start from a game folder.** Playing from an extracted game folder (not a disc image), the
  start of a race no longer stalls while the rivals' and traffic's files are found.
- **The sound takes less work.** The game's sound mixing does the same work in fewer steps; the sound is exactly the
  same.
- **Macs with Apple silicon** (and Linux on ARM) get the last part of 1.4.0's faster vector maths, the four-lane form
  that took about a tenth off the game's own work on PCs. The game plays exactly the same.

## Known limits

- **Night and rain are experimental:** still being finished, so expect bugs: it isn't perfect yet. Being fixed for the
  next update: in the distance, the light from street lamps and headlights appears late (it fills in as you get
  closer), and there is a slight haze in the distance at night. Feedback, suggestions and help with
  night mode are very welcome.
- **The Signature Takedown's flash** is still being looked into. (Issue #17.)
- **Races with 6 or 7 rivals:** the 6th and 7th rival drive the same cars as two of the others, in another paint, and
  start behind the grid. Single Event Race only.
- **DRIVER LABELS:** on the US disc the rivals are named DRIVER1 to DRIVER5, as the game names them.
- **Manual gears:** first and reverse still come by themselves from neutral, and the game picks the gear when your car
  is put back on the road.
- **Windows, TRIGGER RUMBLE:** it changes how the game reads controllers. If a controller behaves differently with it
  on, turn it off and tell us.
- On Crash Nav's SELECT LOCATION, the highlighted location's icon flashes and then fades while its popup and cross-hair
  mark the place: that is the original game's own behaviour.

## Coming in a later update

- **Night and rain**, finished and faster.
- **Online play.**

## Thanks

Many of the new options grew from ideas in the community's mods for the game. The README's Acknowledgements and the
launcher's Credits name their authors and what each inspired.

## Issues closed

- **#25** The menus glitching on Crash Nav with MENU LAYOUT Edges (seen on a Steam Deck), and the wrong text in
  Italian (every imported language).
- **#28** Team Crush closing when player 2 used the Crashbreaker.
- **#29** Direct3D 12 crashing in races on some AMD cards.
- **#30** A custom song losing its first seconds on the way back to the menus.
- **#32** A crash loading the next race of a Grand Prix with an HD texture pack.
- **#34** A pause after a crash with a custom song playing.
- **#35** Colour schemes for the rivals' cars (RIVAL PAINT).
- **#36** The orbit camera's delay before it returns (ORBIT RETURN).
- **#37** Headlights that go out as the car is damaged (HEADLIGHT DAMAGE).
- **#38** Custom cars set up with a car.ini crashing at the race's start.
- **#40** MULTIPLAYER RACE crashing at the results.
- **#19** Crash Nav's camera icon on a Crash location's map.
- **#23** Skid marks not lining up with the wheels on high-refresh screens.

Improved: **#22** Rain by day freezing the picture on some NVIDIA cards (likely fixed; confirmation awaited). **#15** Frame rate on high-refresh screens with FRAME RATE LIMIT Auto (an evenly paced 72 on 144 Hz).
