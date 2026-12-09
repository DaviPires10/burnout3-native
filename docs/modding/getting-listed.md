# Getting a mod on the GET MODS list

The launcher's **Get Mods** page lists mods that players can install with one press. The list is the port's own file,
[`mods/catalogue.ini`](../../mods/catalogue.ini), and only the port's maintainer edits it. A mod is listed at one
version: the maintainer has looked at that version, and the launcher installs exactly the file that was looked at.

## How to ask

Open an issue on the port's repository ("Mod for the list: <your mod>") with:

- a link to the mod's repository or page, and to the **GitHub release** you want listed;
- its licence (the release must let the port point players to it);
- for a code mod: its source (the maintainer builds or reads it before listing it);
- whether it changes gameplay (its `mod.ini` says so: [mod-format.md](mod-format.md)).

What the release needs:

- **One `.zip` (or `.b3mod`) per system**, attached to a GitHub release as an asset. One archive that holds the
  libraries of several systems is fine: the list then names the same file for each of them. A system you do not build
  for is left out of the list (its players see "No download for this system").
- The archive is a normal mod archive ([getting-started.md](getting-started.md), "To share a mod"): `mod.ini` at its
  top or in its one top folder, no links, nothing outside the mod's folder.
- Its `mod.ini` has the **same id and version** as the release you ask to have listed. The launcher refuses a download
  whose `mod.ini` names another id or version, or another kind (data, Lua or code) than the list says, or that changes
  gameplay when the list says it does not.
- **Never replace a release's file in place.** A new version is a new release; ask for the list to be updated to it.

## What the hash means

Each download in the list carries its **SHA-256**: a fingerprint of the exact file the maintainer checked
(`sha256sum <file>` prints it; GitHub shows it as the asset's digest). When a player presses Install, the launcher
downloads the file from GitHub over HTTPS (from github.com and GitHub's own file servers only; a redirect anywhere else
is refused before it is followed), computes its SHA-256 and compares it with the list **before it unpacks anything**.
If they differ, the file was damaged on the way or changed after it was checked, and the launcher refuses it: nothing
is written.

The list itself is signed with the port's release key (the key one-click updates are checked with): a launcher uses
the list it reads from the repository only with a valid signature, and otherwise the list that came with its release.

So a listed mod cannot change under its players: an author who replaces a release's file breaks its install until the
list is updated, and a new version reaches players only once the maintainer has looked at it.

The hash says the file is the one that was checked. It is not a promise about what the mod does: a code mod runs as a
program on the player's PC, and the launcher still asks before it installs one and again before its code first runs.

## What the list holds

One `[mod]` section per mod (the file's header lists every key):

```ini
[mod]
id = my-mod                 # its mod.ini id
name = My Mod
author = you
version = 1.2               # its mod.ini version
kind = code                 # data, lua or code
gameplay = no               # yes: its records are kept apart
licence = CC0-1.0
page = https://github.com/you/my-mod
description = One line players see on the Get Mods page.
windows = https://github.com/you/my-mod/releases/download/v1.2/my-mod-1.2.zip
windows_sha256 = <64 hex digits>
linux = https://github.com/you/my-mod/releases/download/v1.2/my-mod-1.2.zip
linux_sha256 = <64 hex digits>
```

The launcher reads the list from the repository's main branch when its Get Mods page opens (players can turn that
off: **Online list: Off** on the page), and otherwise uses the copy that came with their version of the port. It shows
**Update** when the list names a newer version than the installed `mod.ini` (versions compared part by part, so 1.10 is
newer than 1.9). An update replaces the mod's folder and keeps its place in the load order and its on / off switch.

## Installing a mod that is not listed

Players can still install any mod with **Add mod...** on the Mods page, or **Install from file...** on the Get Mods
page: the same safe unpack and `mod.ini` check, but no hash to check it against, so only from people they trust.
