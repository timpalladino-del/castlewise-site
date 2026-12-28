# Ink Run for Unreal Engine

The whole game in C++ for Unreal Engine 5.9, with its art prepared in Blender. It has everything the Unity
version has: three lanes, jump and slide, trams, signs, barriers and gaps, coins, magnet and dash, three chapters,
the Smudge Crew chase, the rival gang cameo, the kaiju's shadow, story captions, crash strips, the revive page,
results, daily missions, the wardrobe, saves and paced ads.

## Run it

```
Tools/setup.sh          # compile the C++ and import the art
Tools/setup.sh play     # ...and open the game
```

Needs Unreal 5.9 and, on a Mac, Xcode. Set `UE_ROOT` if the engine is not in `/Users/Shared/Epic Games/UE_5.9`.
Imported assets are not in git; `setup.sh` makes them again from `ArtSource/` whenever you need them.

Swipe, or use the arrow keys. Enter or Space presses a page's main button, Escape pauses.

## How it is put together

| Folder | What it is |
|---|---|
| `Source/InkRun/Sim` | The game itself in plain C++17: rules, track, animation, camera, pages, saves. No Unreal types. |
| `Source/InkRun/Game` | The Unreal layer: moves meshes, draws the pages with Slate, plays sounds, saves, takes touches. |
| `Tools/build_art.py` | The Blender step. Straightens and cleans the models, draws ink lines and outlines into the mesh, exports FBX. |
| `Content/Python/ink_build_content.py` | The import step. Builds the ink material and checks every mesh's size and axes against Blender's. |
| `Tests` | Rules tests, soak runs and the picture tour. |

Things worth changing: `Tuning` in `Sim/InkTypes.h` (speeds, jump, ads), `Sim/InkPatterns.cpp` (obstacle layouts),
`Sim/InkStory.cpp` (all words, chapter colours, outfits), `Sim/InkHud.cpp` (page layouts).

## Check it without the engine

```
Tools/check.sh           # strict compile, 2,500 checks, eight hours of simulated play
Tools/check.sh preview   # renders thirteen moments with Blender into Saved/Preview
```

`Tools/setup.sh tour` makes the same thirteen pictures in Unreal, from the same seed, into `Saved/InkTour`.

## Not connected yet

- **Ads and purchases** use built-in stand-ins that succeed after a pause. Real networks plug in through `IAdService`
  in `Sim/InkGame.h`; the starter bundle needs a store purchase before it grants anything in a release build.
- **Store setup**: bundle identifiers, signing and icons are not filled in.

Fonts are Bangers and Patrick Hand, both under the SIL Open Font License; the licences sit beside them.
