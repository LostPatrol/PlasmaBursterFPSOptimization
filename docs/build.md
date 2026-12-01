<!-- Build and source map for the Plasma Burster FPS Optimization Pak. -->
# Building the mod

Use Windows with PowerShell 7.4 or later, Node.js on `PATH`, Unreal Engine 4.27.2, and a Visual Studio C++ toolchain and Windows SDK compatible with your Unreal installation. The build uses the stock Pak from an installed Steam copy of Deep Rock Galactic. The reference Steam build is `26107973`.

Run the build from the repository root.

```powershell
pwsh -NoProfile -File scripts/Build-Mod.ps1
```

The script looks up the game in Steam's Windows installation entry and defaults to the standard Epic Games installation path for UE 4.27. For custom paths, pass the stock Pak and the Unreal Engine installation directory explicitly.

```powershell
pwsh -NoProfile -File scripts/Build-Mod.ps1 `
    -StockPak 'D:/SteamLibrary/steamapps/common/Deep Rock Galactic/FSD/Content/Paks/FSD-WindowsNoEditor.pak' `
    -EngineRoot 'D:/Epic Games/UE_4.27'
```

The first build downloads and caches the pinned [UAssetAPI 1.1.0 release](https://github.com/atenfyr/UAssetAPI/releases/tag/v1.1.0) and three [Mod Hub editor interfaces](https://github.com/trumank/drg-mods/tree/d6ff9fac56abf15937a01824332aa970232768f6/Content/_ModHub). You can supply your own copy of `UAssetAPI.dll` with `-UAssetApiDll`.

The script cooks and verifies `dist/PlasmaBursterPerformance_P.pak`. For a MintCat installation ZIP, archive that single Pak at the root of the ZIP. Intermediate assets and build logs are under `agent/codex/work/`.

## Source layout

- `engine/FSD/Source/FSD/PBMAuthorCommandlet.cpp` authors the preset and settings Blueprints. `PBMModHub.inl` defines the configuration page, and `PBMCylinder.inl` authors the iGPU missile mesh and material.
- `scripts/build-particles.cjs` generates the impact effect variants from the locally installed game's particle package.
- `scripts/Patch-Projectile.ps1` adds the preset call to the stock Plasma Burster projectile. `scripts/Build-Mod.ps1` coordinates extraction, authoring, cooking, and packaging.
