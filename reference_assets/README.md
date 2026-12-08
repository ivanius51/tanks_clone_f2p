# Art sources and preparation scripts

Nothing here ships with the game: `TanksClone/Resources/` holds only what the game loads.

| Folder | Content |
|---|---|
| `art/`, `art_hd/`, `art_fullhd/` | source pictures of the sprite atlases |
| `art_ref/`, `assets_src/` | reference textures the tile and forest scripts start from |
| `tools/` | generators and packers; they write into `TanksClone/Resources/` |

Usual commands, from the repository root:

```powershell
reference_assets\tools\art.ps1 -Action Pack
reference_assets\tools\art.ps1 -Action Check
```

The release build's own shrinking step stays with the build scripts: `TanksClone/tools/pack_media.py`.
Other folders kept here (music, sounds, images) are ignored by git.
