// Builds the four Cascade templates derived from the user's stock hit effect.
const fs = require("node:fs");
const path = require("node:path");

// Cooked names match the import references emitted by the Unreal authoring project.
const stockName = "P_ButcherRounds";
const stockPath = "/Game/WeaponsNTools/MicroMissileLauncher/Particles/" + stockName;
const ownedPath = "/Game/PlasmaBursterPerformance/";
// The reduced tail preserves the first part of the stock fade.
const stockTail = 2.7;
const trimmedTail = 2.15;
const fadeStart = 1.9;
const alphaSamples = 32;
// A small camera-facing marker remains readable at the stock 0.2 effect scale.
const markerSeconds = 0.12;
const markerSize = 48;
const markerColor = [45, 4, 65];

// Retrieves an exported module or particle system by its stable stock name.
function object(asset, name) {
  const entry = asset.Exports.find(candidate => candidate.ObjectName === name);
  if (!entry) throw new Error("Missing export " + name);
  return entry;
}

// Retrieves a property in a cooked struct or object export.
function field(properties, name) {
  const entry = properties.find(candidate => candidate.Name === name);
  if (!entry) throw new Error("Missing property " + name);
  return entry;
}

// Looks up the one-based export reference used inside the original package.
function index(asset, name) {
  return asset.Exports.indexOf(object(asset, name)) + 1;
}

// Keeps the emitting sparks and removes their light at every light-bearing LOD.
function disableLight(asset) {
  const light = index(asset, "ParticleModuleLight_2");
  for (const entry of asset.Exports.filter(item => item.ObjectName.startsWith("ParticleLODLevel_"))) {
    const modules = field(entry.Data, "Modules");
    modules.Value = modules.Value.filter(reference => reference.Value !== light);
  }
}

// Updates the burst count shared across an emitter's three LODs.
function setBurst(asset, module, count) {
  const burst = field(object(asset, module).Data, "BurstList").Value[0];
  field(burst.Value, "Count").Value = count;
}

// Sets every compiled lookup-table value in a scalar distribution.
function setScalar(distribution, value) {
  for (const entry of distribution) {
    if (entry.Name === "MinValue" || entry.Name === "MaxValue") entry.Value = value;
  }
  for (const entry of field(field(distribution, "Table").Value, "Values").Value) entry.Value = value;
}

// Writes a constant vector without changing the serialized distribution layout.
function setVector(distribution, values) {
  for (const entry of distribution) {
    if (entry.Name === "MinValueVec" || entry.Name === "MaxValueVec") {
      const vector = entry.Value[0].Value;
      [vector.X, vector.Y, vector.Z] = values;
    }
    if (entry.Name === "MinValue" || entry.Name === "MaxValue") entry.Value = Math.max(...values);
  }
  const samples = field(field(distribution, "Table").Value, "Values").Value;
  samples.forEach((entry, position) => { entry.Value = values[position % 3]; });
}

// Sets the long spark lifetime and optionally preserves the previous early fade.
function setLongSpark(asset, seconds, preserveFade) {
  setScalar(field(object(asset, "ParticleModuleLifetime_0").Data, "Lifetime").Value, seconds);
  if (!preserveFade) return;

  const color = object(asset, "ParticleModuleColorOverLife_1").Data;
  const rgb = field(field(color, "ColorOverLife").Value, "Table").Value;
  field(rgb, "TimeScale").Value *= seconds / stockTail;
  field(rgb, "TimeBias").Value *= stockTail / seconds;

  const alpha = field(field(color, "AlphaOverLife").Value, "Table").Value;
  const values = field(alpha, "Values");
  const sample = values.Value[0];
  field(alpha, "TimeScale").Value = alphaSamples - 1;
  field(alpha, "EntryCount").Value = alphaSamples;
  values.Value = Array.from({ length: alphaSamples }, (_, offset) => {
    const age = seconds * offset / (alphaSamples - 1);
    const original = 1 - age / stockTail;
    const fade = Math.min(1, (seconds - age) / (seconds - fadeStart));
    const opacity = original * fade;
    return { ...sample, Name: String(offset), Value: opacity === 0 ? "+0" : opacity };
  });
}

// Replaces the stock beam burst with one local, short, camera-facing flash.
function makeHitMarker(asset) {
  const emitter = object(asset, "ParticleSpriteEmitter_3");
  const kept = ["ParticleModuleLifetime_1", "ParticleModuleColorOverLife_2", "ParticleModuleSize_1"].map(item => index(asset, item));
  for (const ref of field(emitter.Data, "LODLevels").Value) {
    const lod = asset.Exports[ref.Value - 1];
    const modules = field(lod.Data, "Modules");
    modules.Value = modules.Value.filter(module => kept.includes(module.Value));
    field(lod.Data, "PeakActiveParticles").Value = 1;
  }
  const required = object(asset, "ParticleModuleRequired_1").Data;
  field(required, "ScreenAlignment").EnumValue = "PSA_Square";
  if (!asset.NameMap.includes("PSA_Square")) asset.NameMap.push("PSA_Square");
  setBurst(asset, "ParticleModuleSpawn_1", 1);
  setScalar(field(object(asset, "ParticleModuleLifetime_1").Data, "Lifetime").Value, markerSeconds);
  setVector(field(object(asset, "ParticleModuleSize_1").Data, "StartSize").Value, [markerSize, markerSize, markerSize]);
  const color = object(asset, "ParticleModuleColorOverLife_2").Data;
  setVector(field(color, "ColorOverLife").Value, markerColor);
}

// Clones existing data into its own package namespace before applying the preset.
function writeVariant(stock, destination, name, change) {
  const asset = JSON.parse(JSON.stringify(stock, (_, value) => {
    if (value === stockName) return name;
    return value === stockPath ? ownedPath + name : value;
  }));
  disableLight(asset);
  change(asset);
  fs.writeFileSync(path.join(destination, name + ".json"), JSON.stringify(asset));
}

const [, , source, destination] = process.argv;
const stock = JSON.parse(fs.readFileSync(source, "utf8").replace(/^\uFEFF/, ""));
fs.mkdirSync(destination, { recursive: true });
writeVariant(stock, destination, "P_PBM_NoLight", () => {});
writeVariant(stock, destination, "P_PBM_Trimmed", asset => {
  setBurst(asset, "ParticleModuleSpawn_3", 20);
  setLongSpark(asset, trimmedTail, true);
});
writeVariant(stock, destination, "P_PBM_Max", asset => {
  setBurst(asset, "ParticleModuleSpawn_3", 15);
  setBurst(asset, "ParticleModuleSpawn_7", 5);
  setLongSpark(asset, stockTail / 2, false);
  makeHitMarker(asset);
});
