# Ink Run for Unreal Engine

A three-lane street runner in C++ for Unreal Engine 5.9, with its art prepared in Blender: jump and slide, trams,
gates, barriers and roadworks, coins, magnet and power sprint, three chapters (noon, sundown, neon night), the
Smudge Crew chase, swipe hints for newcomers, revive and results pages, daily missions, outfits, saves and paced ads.

## Run it

```
Tools/setup.sh          # compile the C++ and import the art
Tools/setup.sh play     # ...and open the game
Tools/setup.sh tour     # ...and take the pictures of the tour into Saved/InkTour
Tools/setup.sh film 20  # ...and let it play itself for 20 seconds, saving every frame to Saved/InkFilm
```

Needs Unreal 5.9 and, on a Mac, Xcode. Set `UE_ROOT` if the engine is not in `/Users/Shared/Epic Games/UE_5.9`.
Imported assets are not in git; `setup.sh` makes them again from `ArtSource/` whenever you need them.

Swipe, or use the arrow keys. Enter or Space presses a page's main button, Escape pauses.

## How it is put together

| Folder | What it is |
|---|---|
| `Source/InkRun/Sim` | The game itself in plain C++17: rules, track, street, character motion, camera, effects, light, pages, saves. No Unreal types. |
| `Source/InkRun/Game` | The Unreal layer: moves meshes and bones, sets the lights, draws the pages with Slate, plays sounds, saves, takes touches. |
| `ArtSource/Polished` | The models and painted sheets the art starts from. |
| `Tools/build_hero.py`, `build_world.py`, `build_lights.py` | The Blender steps: rig the two characters, build the street and export it to `ArtSource/World`, paint which windows are lit at night. |
| `Content/Python/ink_build_content.py` | The import step. Builds the materials and checks every mesh's size against Blender's. |
| `Tests` | Rules tests, soak runs and the picture tour. |

Things worth changing: `Tuning` in `Sim/InkTypes.h` (speeds, jump, ads), `Sim/InkPatterns.cpp` (obstacle layouts),
`Sim/InkStory.cpp` (all words, chapter light, outfit colours), `Sim/InkHud.cpp` (page layouts).

## Check it without the engine

```
Tools/check.sh           # strict compile, about 4,000 checks, eight hours of simulated play
Tools/check.sh preview   # renders seventeen moments with Blender into Saved/Preview
```

`Tools/setup.sh tour` makes the first thirteen of those in Unreal, from the same seed, into `Saved/InkTour`.

## Not connected yet

- **Ads and purchases** use built-in stand-ins that succeed after a pause. Real networks plug in through `IAdService`
  in `Sim/InkGame.h`; the starter bundle needs a store purchase before it grants anything in a release build.
- **The boss fight** exists as a rendered film (`Tools/boss_*.py`), not yet as something to play.
- **Store setup**: bundle identifiers, signing and icons are not filled in.

Fonts are Bangers and Patrick Hand, both under the SIL Open Font License; the licences sit beside them.
