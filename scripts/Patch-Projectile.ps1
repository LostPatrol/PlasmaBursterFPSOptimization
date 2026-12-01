# Adds a once-per-instance presentation call to the stock Plasma Burster class.
using namespace UAssetAPI
using namespace UAssetAPI.UnrealTypes
using namespace UAssetAPI.FieldTypes
using namespace UAssetAPI.Kismet.Bytecode
using namespace UAssetAPI.Kismet.Bytecode.Expressions

param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Library,
    [Parameter(Mandatory)][string]$Output,
    [Parameter(Mandatory)][string]$UAssetApiDll
)

$ErrorActionPreference = 'Stop'
Add-Type -Path $UAssetApiDll

# The new bool is local and skips subsequent per-frame Blueprint calls.
$fieldName = 'PBMPerformanceApplied'
$libraryPath = '/Game/PlasmaBursterPerformance/BPL_PBMPerformance'
$libraryClassName = 'BPL_PBMPerformance_C'
$projectileClass = 'PRJ_MicroMissile_PlasmaBurster_C'
$engineVersion = [EngineVersion]::VER_UE4_27
$package = [UAsset]::new($Source, $engineVersion)
$compiled = [UAsset]::new($Library, $engineVersion)

if (!$package.VerifyBinaryEquality()) { throw 'The stock projectile did not round-trip through UAssetAPI.' }

# Returns a real package index without rewriting any pre-existing import.
function AddImport([string]$ClassPackage, [string]$ClassName, [FPackageIndex]$Outer, [string]$Name) {
    $package.Imports.Add([Import]::new($ClassPackage, $ClassName, $Outer, $Name, $false, $package))
    return [FPackageIndex]::new(-$package.Imports.Count)
}

# Constructs the field-path expression UE uses for a reflected actor property.
function InstanceField([FPackageIndex]$Owner, [string]$Name) {
    $path = [FFieldPath]::new()
    $path.Path = @([FName]::new($package, $Name, 0))
    $path.ResolvedOwner = $Owner
    $pointer = [KismetPropertyPointer]::new()
    $pointer.New = $path
    $read = [EX_InstanceVariable]::new()
    $read.Variable = $pointer
    return $read
}

# Makes the static Blueprint library call with the cooked function's real parameter order.
function ApplyCall([FPackageIndex]$DefaultObject, [FPackageIndex]$Function, [string[]]$Names) {
    $arguments = [KismetExpression[]]@(foreach ($name in $Names) {
        if ($name -in @('Context', '__WorldContext')) { [EX_Self]::new() }
        elseif ($visualFields.ContainsKey($name)) { InstanceField $parentIndex $visualFields[$name] }
        elseif ($name -ceq 'AttachedMesh') { InstanceField $ownerIndex 'SM_HandGrenade_I' }
        else { throw "Unexpected ApplyPreset parameter $name." }
    })
    $invoke = [EX_FinalFunction]::new()
    $invoke.StackNode = $Function
    $invoke.Parameters = $arguments
    $target = [EX_ObjectConst]::new()
    $target.Value = $DefaultObject
    $call = [EX_Context]::new()
    $call.ObjectExpression = $target
    $call.RValuePointer = (InstanceField $ownerIndex $fieldName).Variable
    $call.ContextExpression = $invoke
    $call.Offset = $invoke.GetSize($package)
    return $call
}

# Keeps retrying a missing local context and dispatches the original Ubergraph unchanged.
function AttachPrologue($Export, [FPackageIndex]$Owner, $Call) {
    $read = InstanceField $Owner $fieldName
    $condition = [EX_JumpIfNot]::new()
    $condition.BooleanExpression = $read
    $skip = [EX_Jump]::new()
    $write = [EX_LetBool]::new()
    $write.VariableExpression = InstanceField $Owner $fieldName
    $write.AssignmentExpression = $Call

    $condition.CodeOffset = $condition.GetSize($package) + $skip.GetSize($package)
    $skip.CodeOffset = $condition.CodeOffset + $write.GetSize($package)
    $Export.ScriptBytecode = [KismetExpression[]](@($condition, $skip, $write) + @($Export.ScriptBytecode))
    $Export.ScriptBytecodeSize += $skip.CodeOffset
}

# Resolves inherited SCS components directly in the actual projectile instance.
$visualFields = @{
    Explosion = 'ProjectileExplosion'
    DistanceLight = 'Light_DistanceIndicator'
    TailLight = 'Light_Exhaust'
    FuelLight = 'UnstableFuelMixIndicator'
    Trail = 'Particle_Trail'
    Exhaust = 'Particle_Exhaust'
    FastExhaust = 'Particle_Exhaust_HighVelocity'
    RocketMesh = 'MeshRocket'
}
$parentIndex = @(for ($i = 0; $i -lt $package.Imports.Count; $i++) {
    if ($package.Imports[$i].ObjectName.ToString() -ceq 'PRJ_MicroMissile_C') { [FPackageIndex]::new(-$i - 1) }
})[0]
$class = $package.Exports | Where-Object { $_.ObjectName.ToString() -ceq $projectileClass }
$ownerIndex = [FPackageIndex]::new($package.Exports.IndexOf($class) + 1)
if (!$parentIndex -or !$class -or $ownerIndex.Index -le 0) { throw 'Stock Plasma Burster class was not found.' }

$boolean = [FBoolProperty]::new()
$boolean.SerializedType = [FName]::new($package, 'BoolProperty', 0)
$boolean.Name = [FName]::new($package, $fieldName, 0)
$boolean.RepNotifyFunc = [FName]::new($package, 'None', 0)
$boolean.Flags = 'RF_Public, RF_LoadCompleted'
$boolean.ArrayDim = 'TArray'
$boolean.ElementSize = 1
$boolean.PropertyFlags = 'CPF_Transient'
$boolean.FieldSize = 1
$boolean.ByteMask = 1
$boolean.FieldMask = 255
$boolean.NativeBool = $true
$boolean.Value = $false
$class.LoadedProperties = [UAssetAPI.FieldTypes.FProperty[]](@($class.LoadedProperties) + $boolean)

$importPackage = AddImport '/Script/CoreUObject' 'Package' ([FPackageIndex]::new(0)) $libraryPath
$importClass = AddImport '/Script/Engine' 'BlueprintGeneratedClass' $importPackage $libraryClassName
$importFunction = AddImport '/Script/CoreUObject' 'Function' $importClass 'ApplyPreset'
$importDefault = AddImport $libraryPath $libraryClassName $importPackage "Default__$libraryClassName"
$signature = $compiled.Exports | Where-Object { $_.ObjectName.ToString() -ceq 'ApplyPreset' }
$parameters = @($signature.LoadedProperties | Where-Object { $_.PropertyFlags.ToString() -match '\bCPF_Parm\b' -and $_.PropertyFlags.ToString() -notmatch '\bCPF_ReturnParm\b' } |
    ForEach-Object { $_.Name.ToString() })
if (@($parameters | Where-Object { $_ -ne '__WorldContext' }).Count -ne ($visualFields.Count + 2)) { throw 'Unexpected cooked ApplyPreset signature.' }

# A collision before the first Actor tick still uses the requested local preset.
$hooks = @($package.Exports | Where-Object {
    $_.ObjectName.ToString() -in @('ReceiveTick', 'OnPenetrated') -or
    $_.ObjectName.ToString() -match '^BndEvt__.*OnProjectile(?:Bounce|Stop)Delegate__DelegateSignature$'
})
if ($hooks.Count -ne 4) { throw 'Expected the four stock event wrappers.' }
foreach ($hook in $hooks) {
    if (@($hook.ScriptBytecode | Where-Object { $_ -is [EX_Jump] -or $_ -is [EX_JumpIfNot] }).Count) {
        throw "Unexpected jump in stock wrapper $($hook.ObjectName)."
    }
    AttachPrologue $hook $ownerIndex (ApplyCall $importDefault $importFunction $parameters)
}

$null = New-Item -ItemType Directory -Force -Path (Split-Path $Output -Parent)
$package.Write($Output)
$reloaded = [UAsset]::new($Output, $engineVersion)
if (!$reloaded.VerifyBinaryEquality()) { throw 'The patched projectile failed binary re-read verification.' }
Write-Host ('Applied a local preset prologue to {0} wrappers using {1}' -f $hooks.Count, ($parameters -join ', '))
