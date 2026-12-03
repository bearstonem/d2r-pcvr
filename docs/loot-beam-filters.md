# Loot beam filters

In VR Settings > Interface > Labels:

- **Loot beams** controls overall brightness and the existing unique, set, rare and rune filters.
- **Magic finds** has independent switches for blue jewels, small charms, large charms and grand charms. Matching magic-quality items have blue beams.
- **Socketed bases** has independent switches for body armor, weapons, helms and shields. Turn on any combination, or all four. Matching inferior, normal and superior socketed items have gray beams. Ethereal bases are included; completed runewords and magic-or-higher items are excluded. Class-specific helms and shields are included.

All eight new switches default to Off. Each group has a brightness slider, multiplied by overall loot beam brightness.

Use Apply while playing the character to save its filters. Profiles are keyed by the validated character name, class and game data bank in the existing INI. Switching characters reloads that character's choices; an old pending save cannot write into another character's profile. Existing rarity/rune preferences remain the fallback for characters without overrides. The new filters start Off for each character.

The existing distance, occlusion and nearest-eight beam limit remain. Multiplayer loot reports require matching protocol versions on host and client; an older peer fails closed rather than misreading new categories.
