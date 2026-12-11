# Loot beam filters

In VR Settings > Interface > Loot beams:

- **Loot beams**: overall brightness and unique, set, rare and rune filters.
- **Magic finds**: independent blue jewel, small charm, large charm and grand charm switches; blue beams.
- **Socketed bases**: the Filter card has item types on the left (body armor, weapons, helms, shields) and tiers on the right (Normal, Exceptional, Elite). An item must match both. All tiers start enabled to preserve existing choices; item types start off. Runewords and magic-or-higher items do not qualify. Gray beams.
- **Runewords only**: optional checkbox in the Socketed bases filter, off by default. Requires the base type and exact socket count to match an enabled native runeword recipe, including inherited item types and exclusions. Combines with the selected item types AND tiers; all controls remain editable. No selected types or tiers means no socketed-base matches. Does not check rune ownership or season eligibility.
- **Sought-after bases**: a separate, default-off filter for normal/superior **zero-socket** bases below. Ethereal versions also qualify. Independent of socketed types/tiers.
- **Class gear**: turn On and use Filter to select any combination of the eight classes. Classes start off. Highlights white/gray and blue equipment for the selected classes, regardless of which character you are playing. White/gray gets a gray beam; magic gets blue. Runewords excluded. Independent of socketed types/tiers.

Press the **?** button beside Sought-after bases to choose tiers and see the complete matching list and rules in-game. Close or press outside to return; Apply saves your selections.

## Sought-after shortlist

Monarch; Thresher, Giant Thresher, Colossus Voulge, Cryptic Axe, Great Poleaxe, Mancatcher, Scythe, Partizan; Grand Matron Bow, Matriarchal Bow; Phase Blade, Berserker Axe, Crystal Sword, Broad Sword; Flail; War Scepter, Divine Scepter, Caduceus; Mage Plate, Dusk Shroud, Great Hauberk, Sacred Armor, Archon Plate; Bone Visage, Demonhead, Diadem.

Also includes every Paladin shield base with **positive resistance to all four elements**, as requested. No 30/40 resistance cutoff. Inferior bases are excluded from this shortlist. The filter is a base shortlist, not an appraisal: it does not require staffmods, enhanced defense/damage, a particular socket outcome or ethereal status.

## Class gear

| Character | Equipment |
| --- | --- |
| Amazon | Amazon bows, spears and javelins |
| Sorceress | Orbs and staves |
| Necromancer | Wands and heads |
| Paladin | Scepters and Paladin shields |
| Barbarian | Barbarian helms |
| Druid | Pelts |
| Assassin | Claws |
| Warlock | Grimoires |

Use **Apply** to save for the current character. Profiles use the validated character name, class and game data bank. Other characters start with their own defaults. The socketed-base brightness also scales gray beams from the new filters; Magic finds brightness scales blue beams. Both multiply overall brightness.

The existing distance, occlusion and nearest-eight beam limit remain. Multiplayer reports require matching protocol v6 on host and client. Clients send their selected class filters to the host; the farming character's class does not restrict those choices.

Item categories and tiers are resolved from the active SDK data bank and cached by revision. Tier-column detection checks two complete item families; unknown tiers do not qualify for socketed beams. No game assets or extracted tables are distributed.

Sought-after bases have separate Normal / Exceptional / Elite toggles in the `?` panel alongside the full list. All three default on; the master toggle remains off by default. These choices are saved per character and do not use the socketed-base tiers. Ethereal versions of listed bases remain eligible.
