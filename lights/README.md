# Night lights

Hand-made changes to night mode's lights, one file per place: `<region>/<place>.lights` (for example `US/C2.lights`
for both versions of that city route). The port finds most lights by itself (street lamps, floodlit billboards, neon
signs, lit windows); these files add lights, move or recolour found ones, remove wrong ones, and set what a texture
is at night. They change only what is drawn at night.

The files here are the first layer: a mod's `[lights]` folder and your own `lights` folder (in the user data folder)
are applied on top of them, so your own file can change or remove any light these add, as well as the ones the port
finds by itself. The format is in [docs/modding/night-lights.md](../docs/modding/night-lights.md).
