# Power Slug Regrowth

Power slugs you collect grow back where they were, after a time you choose.

- **First load:** the first time a save loads with this mod, every power slug you collected before comes back. This includes blue, yellow and purple slugs.
- **After that:** a collected slug disappears as usual. It grows back after **Regrowth time (minutes)** of play time. That setting is a slider in the Mods menu (main menu or pause menu), from 1 to 600 minutes, and the default is 60. Changing it also affects slugs that are already growing back.
- Slugs in areas you are not near grow back as soon as you get close. The object scanner finds them again once their time is up.
- Slugs that players dropped from their inventory are not affected.

## How it works

- When you collect a slug, the mod keeps the slug in the world, empty and hidden, instead of letting the game destroy it. The save remembers when you collected it.
- Slugs collected before you installed the mod are listed in the save as "destroyed". When an area loads, the mod removes slugs from that list before the game applies it.

## Notes

- Removing the mod later: slugs that were collected while the mod was installed stay in the save as empty pickups.
- Works in multiplayer and on Windows dedicated servers. Regrowth timers run on the host.

## Changelog

- **1.1.0:** Multiplayer and Windows dedicated servers. Players who join now always see slugs disappear and grow back.
- **1.0.1:** The regrowth time can now be changed from the pause menu too, not only from the main menu.
- **1.0.0:** First release.
