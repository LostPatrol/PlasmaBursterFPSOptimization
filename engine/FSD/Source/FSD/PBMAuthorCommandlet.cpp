// Authors the client settings and applies each preset to the stock visual components.
#include "PBMAuthorCommandlet.h"

#include "AssetRegistry/AssetRegistryState.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/LightComponent.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "K2Node_CallFunction.h"
#include "K2Node_ClassDynamicCast.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_MakeStruct.h"
#include "K2Node_MakeArray.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Particles/ParticleSystemComponent.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FSD, "FSD");

namespace
{
// The volume of the stock impact uses this uniform scale factor.
constexpr TCHAR ImpactScale[] = TEXT("0.2");
// Package mount and local save identity shared by the runtime and menu.
constexpr TCHAR Mount[] = TEXT("/Game/PlasmaBursterPerformance/");
constexpr TCHAR SaveSlot[] = TEXT("Mods/PlasmaBursterPerformance_v1");
constexpr TCHAR PresetField[] = TEXT("Preset");
// Fresh settings start at Performance. Keep the save class's historical serialization default.
constexpr int32 DefaultPreset = 2;
constexpr TCHAR LegacySavePreset[] = TEXT("1");
// Each package is replaced with the corresponding cooked particle variant during packaging.
constexpr const TCHAR* ImpactNames[] = {
    TEXT("P_PBM_NoLight"), TEXT("P_PBM_Trimmed"), TEXT("P_PBM_Max")
};
// The additional assets used only by the integrated graphics preset.
constexpr int32 IntegratedPreset = 5;
constexpr TCHAR CylinderMeshName[] = TEXT("SM_PBM_Cylinder");
constexpr TCHAR CylinderMaterialName[] = TEXT("M_PBM_Cylinder");

// Locates an expected K2 pin by its reflected name.
UEdGraphPin* Pin(UEdGraphNode* Node, const TCHAR* Name)
{
    auto* Found = Node->FindPin(Name);
    checkf(Found, TEXT("Missing pin %s in %s"), Name, *Node->GetName());
    return Found;
}

// Connects pins using the engine's normal graph type checks.
void Wire(UEdGraphPin* From, UEdGraphPin* To)
{
    checkf(GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(From, To), TEXT("Cannot connect %s to %s"),
        *From->PinName.ToString(), *To->PinName.ToString());
}

// Connects an output to one named input.
void Wire(UEdGraphPin* From, UEdGraphNode* To, const TCHAR* Name) { Wire(From, Pin(To, Name)); }

// Adds an authoring node and places it in the editor graph.
template<class T> T* Node(UEdGraph* Graph)
{
    auto* Item = NewObject<T>(Graph);
    Graph->AddNode(Item, false, false);
    Item->CreateNewGuid();
    Item->NodePosX = (Graph->Nodes.Num() % 6) * 340;
    Item->NodePosY = (Graph->Nodes.Num() / 6) * 230;
    return Item;
}

// Adds a call to a reflected engine or generated function.
UK2Node_CallFunction* Call(UEdGraph* Graph, UClass* Class, const TCHAR* Name, UEdGraphPin* Exec = nullptr)
{
    const auto* Function = Class->FindFunctionByName(Name);
    checkf(Function, TEXT("Missing function %s.%s"), *Class->GetName(), Name);
    auto* Item = Node<UK2Node_CallFunction>(Graph);
    Item->SetFromFunction(Function);
    Item->AllocateDefaultPins();
    if (Exec) { Wire(Exec, Item, TEXT("execute")); }
    return Item;
}

// Makes the standard Blueprint object, integer, or struct pin type.
FEdGraphPinType Type(FName Category, UObject* Subtype = nullptr)
{
    FEdGraphPinType Result;
    Result.PinCategory = Category;
    Result.PinSubCategoryObject = Subtype;
    return Result;
}

// Creates a Blueprint from an engine class for this package's own mount.
UBlueprint* MakeBlueprint(UClass* Parent, const TCHAR* Name, EBlueprintType Kind = BPTYPE_Normal)
{
    const auto Path = FString(Mount) + Name;
    auto* Package = CreatePackage(*Path);
    return FKismetEditorUtilities::CreateBlueprint(Parent, Package, Name, Kind, UBlueprint::StaticClass(),
        UBlueprintGeneratedClass::StaticClass(), TEXT("PBMAuthor"));
}

// Saves the generated asset in the existing engine project's content tree.
void Save(UObject* Object)
{
    auto* Package = Object->GetOutermost();
    Package->MarkPackageDirty();
    const auto Path = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
    check(UPackage::SavePackage(Package, Object, RF_Public | RF_Standalone, *Path));
}

#include "PBMCylinder.inl"

// Compiles a graph before exposing its generated class to callers.
UClass* Compile(UBlueprint* Blueprint)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    checkf(Blueprint->Status != BS_Error && Blueprint->GeneratedClass, TEXT("Compile failed for %s"), *Blueprint->GetName());
    return Blueprint->GeneratedClass;
}

// Adds one typed member with a cookable default value.
void Member(UBlueprint* Blueprint, const TCHAR* Name, const FEdGraphPinType& PinType, const TCHAR* Default = TEXT(""))
{
    if (FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, Name) == INDEX_NONE)
    {
        check(FBlueprintEditorUtils::AddMemberVariable(Blueprint, Name, PinType, Default));
    }
}

// Starts an independently callable Blueprint function graph.
UK2Node_FunctionEntry* Function(UBlueprint* Blueprint, const TCHAR* Name)
{
    auto* Graph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, Name, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    FBlueprintEditorUtils::AddFunctionGraph(Blueprint, Graph, true, static_cast<UClass*>(nullptr));
    TArray<UK2Node_FunctionEntry*> Entries;
    Graph->GetNodesOfClass(Entries);
    check(Entries.Num() == 1);
    return Entries[0];
}

// Creates a reflected event override on a Blueprint graph.
UK2Node_Event* Event(UEdGraph* Graph, UClass* Owner, const TCHAR* Name)
{
    auto* Item = Node<UK2Node_Event>(Graph);
    Item->EventReference.SetExternalMember(Name, Owner);
    Item->bOverrideFunction = true;
    Item->AllocateDefaultPins();
    return Item;
}

// Runs a locally spawned actor's normal startup event.
UK2Node_Event* BeginPlay(UEdGraph* Graph) { return Event(Graph, AActor::StaticClass(), TEXT("ReceiveBeginPlay")); }

// Returns the Blueprint's current actor, widget, or object.
UEdGraphPin* Self(UEdGraph* Graph)
{
    auto* Item = Node<UK2Node_Self>(Graph);
    Item->AllocateDefaultPins();
    return Pin(Item, TEXT("self"));
}

// Uses a typed cast without adding an execution branch.
UEdGraphPin* Cast(UEdGraph* Graph, UEdGraphPin* Object, UClass* Class)
{
    auto* Item = Node<UK2Node_DynamicCast>(Graph);
    Item->TargetType = Class;
    Item->SetPurity(true);
    Item->AllocateDefaultPins();
    Wire(Object, Item->GetCastSourcePin());
    return Item->GetCastResultPin();
}

// Reads a local member or a field on a typed target.
UEdGraphPin* Read(UEdGraph* Graph, const TCHAR* Name, UClass* Class = nullptr, UEdGraphPin* Target = nullptr)
{
    auto* Item = Node<UK2Node_VariableGet>(Graph);
    if (Class) { Item->VariableReference.SetExternalMember(Name, Class); }
    else { Item->VariableReference.SetSelfMember(Name); }
    Item->AllocateDefaultPins();
    if (Target) { Wire(Target, Item, TEXT("self")); }
    return Pin(Item, Name);
}

// Writes one local or external Blueprint field.
UEdGraphPin* Write(UEdGraph* Graph, UEdGraphPin* Exec, const TCHAR* Name, UEdGraphPin* Value,
    UClass* Class = nullptr, UEdGraphPin* Target = nullptr)
{
    auto* Item = Node<UK2Node_VariableSet>(Graph);
    if (Class) { Item->VariableReference.SetExternalMember(Name, Class); }
    else { Item->VariableReference.SetSelfMember(Name); }
    Item->AllocateDefaultPins();
    Wire(Exec, Item, TEXT("execute"));
    Wire(Value, Item, Name);
    if (Target) { Wire(Target, Item, TEXT("self")); }
    return Pin(Item, TEXT("then"));
}

// Branches on a completed pure expression.
UK2Node_IfThenElse* Branch(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Condition)
{
    auto* Item = Node<UK2Node_IfThenElse>(Graph);
    Item->AllocateDefaultPins();
    Wire(Exec, Item, TEXT("execute"));
    Wire(Condition, Item, TEXT("Condition"));
    return Item;
}

// Tests a World-owned actor or local SaveGame object.
UEdGraphPin* Valid(UEdGraph* Graph, UEdGraphPin* Object)
{
    auto* Item = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"));
    Wire(Object, Item, TEXT("Object"));
    return Pin(Item, TEXT("ReturnValue"));
}

// Does not write to disk on startup. An absent or unreadable file uses the class default.
UClass* SettingsActor(UClass* SaveClass)
{
    auto* Blueprint = MakeBlueprint(AActor::StaticClass(), TEXT("BP_PBMSettings"));
    Member(Blueprint, PresetField, Type(UEdGraphSchema_K2::PC_Int), *FString::FromInt(DefaultPreset));
    auto* Graph = Blueprint->UbergraphPages[0];
    auto* Exists = Call(Graph, UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"), Pin(BeginPlay(Graph), TEXT("then")));
    Pin(Exists, TEXT("SlotName"))->DefaultValue = SaveSlot;
    auto* HasFile = Branch(Graph, Pin(Exists, TEXT("then")), Pin(Exists, TEXT("ReturnValue")));
    auto* Load = Call(Graph, UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"), Pin(HasFile, TEXT("then")));
    Pin(Load, TEXT("SlotName"))->DefaultValue = SaveSlot;
    auto* Settings = Cast(Graph, Pin(Load, TEXT("ReturnValue")), SaveClass);
    auto* IsReady = Branch(Graph, Pin(Load, TEXT("then")), Valid(Graph, Settings));
    auto* Clamp = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Clamp"));
    Wire(Read(Graph, PresetField, SaveClass, Settings), Clamp, TEXT("Value"));
    Pin(Clamp, TEXT("Max"))->DefaultValue = FString::FromInt(IntegratedPreset);
    Write(Graph, Pin(IsReady, TEXT("then")), PresetField, Pin(Clamp, TEXT("ReturnValue")));
    auto* Class = Compile(Blueprint);
    Save(Blueprint);
    return Class;
}

// Connects the outgoing value of the local-world settings resolver.
void SettingsResult(UK2Node_FunctionResult* Item, UEdGraphPin* Exec, UEdGraphPin* Value)
{
    Wire(Exec, Item, TEXT("execute"));
    Wire(Value, Item, TEXT("Settings"));
}

// Caches the preference on a nonreplicated actor in the calling projectile's world.
void BuildFindSettings(UBlueprint* Library, UClass* SettingsClass)
{
    auto* Entry = Function(Library, TEXT("FindSettings"));
    auto* Graph = Entry->GetGraph();
    auto* Context = Entry->CreateUserDefinedPin(TEXT("Context"), Type(UEdGraphSchema_K2::PC_Object, UObject::StaticClass()), EGPD_Output);
    auto* Find = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), Pin(Entry, TEXT("then")));
    Wire(Context, Find, TEXT("WorldContextObject"));
    Pin(Find, TEXT("ActorClass"))->DefaultObject = SettingsClass;
    auto* Existing = Cast(Graph, Pin(Find, TEXT("ReturnValue")), SettingsClass);
    auto* HasActor = Branch(Graph, Pin(Find, TEXT("then")), Valid(Graph, Existing));
    auto* Result = FBlueprintEditorUtils::FindOrCreateFunctionResultNode(Entry);
    Result->CreateUserDefinedPin(TEXT("Settings"), Type(UEdGraphSchema_K2::PC_Object, SettingsClass), EGPD_Input);
    SettingsResult(Result, Pin(HasActor, TEXT("then")), Existing);

    auto* Spawn = Call(Graph, UGameplayStatics::StaticClass(), TEXT("BeginDeferredActorSpawnFromClass"), Pin(HasActor, TEXT("else")));
    Wire(Context, Spawn, TEXT("WorldContextObject"));
    Pin(Spawn, TEXT("ActorClass"))->DefaultObject = SettingsClass;
    Pin(Spawn, TEXT("CollisionHandlingOverride"))->DefaultValue = TEXT("AlwaysSpawn");
    auto* Transform = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"));
    Wire(Pin(Transform, TEXT("ReturnValue")), Spawn, TEXT("SpawnTransform"));
    auto* Finish = Call(Graph, UGameplayStatics::StaticClass(), TEXT("FinishSpawningActor"), Pin(Spawn, TEXT("then")));
    Wire(Pin(Spawn, TEXT("ReturnValue")), Finish, TEXT("Actor"));
    Wire(Pin(Transform, TEXT("ReturnValue")), Finish, TEXT("SpawnTransform"));
    auto* SpawnResult = Node<UK2Node_FunctionResult>(Graph);
    SpawnResult->FunctionReference = Result->FunctionReference;
    SpawnResult->AllocateDefaultPins();
    if (!SpawnResult->FindPin(TEXT("Settings")))
    {
        SpawnResult->CreateUserDefinedPin(TEXT("Settings"), Type(UEdGraphSchema_K2::PC_Object, SettingsClass), EGPD_Input);
    }
    SettingsResult(SpawnResult, Pin(Finish, TEXT("then")), Cast(Graph, Pin(Finish, TEXT("ReturnValue")), SettingsClass));
}

// Places a real asset import in the Blueprint. The build substitutes the cooked variant.
UParticleSystem* Placeholder(const TCHAR* Name)
{
    auto* Package = CreatePackage(*(FString(Mount) + Name));
    if (auto* Existing = LoadObject<UParticleSystem>(Package, Name, nullptr, LOAD_NoWarn)) { return Existing; }
    auto* Particle = NewObject<UParticleSystem>(Package, Name, RF_Public | RF_Standalone);
    Save(Particle);
    return Particle;
}

// Replaces or clears the impact particle template while preserving the stock scale.
UEdGraphPin* SetImpact(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Component, UParticleSystem* Particle)
{
    auto* Effect = Node<UK2Node_MakeStruct>(Graph);
    Effect->StructType = FScaledEffect::StaticStruct();
    Effect->AllocateDefaultPins();
    Pin(Effect, TEXT("ParticleSystem"))->DefaultObject = Particle;
    Pin(Effect, TEXT("Scale"))->DefaultValue = ImpactScale;
    return Write(Graph, Exec, TEXT("ExplosionEffect"), Pin(Effect, TEXT("ScaledEffect")), UProjectileExplosion::StaticClass(), Component);
}

// Builds a comparison against a single preset identifier.
UEdGraphPin* ComparePreset(UEdGraph* Graph, UEdGraphPin* Preset, const TCHAR* FunctionName, int32 Value)
{
    auto* Compare = Call(Graph, UKismetMathLibrary::StaticClass(), FunctionName);
    Wire(Preset, Compare, TEXT("A"));
    Pin(Compare, TEXT("B"))->DefaultValue = FString::FromInt(Value);
    return Pin(Compare, TEXT("ReturnValue"));
}

// Hides one light without using the hidden-in-game bit changed by the stock blink code.
UEdGraphPin* HideLight(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Component)
{
    auto* Hide = Call(Graph, USceneComponent::StaticClass(), TEXT("SetVisibility"), Exec);
    Wire(Component, Hide, TEXT("self"));
    Pin(Hide, TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
    return Pin(Hide, TEXT("then"));
}

// Removes the template so activation by the stock flight logic cannot emit the effect.
UEdGraphPin* ClearTemplate(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Component)
{
    auto* Clear = Call(Graph, UParticleSystemComponent::StaticClass(), TEXT("SetTemplate"), Exec);
    Wire(Component, Clear, TEXT("self"));
    return Pin(Clear, TEXT("then"));
}

// Keeps the stock rocket transform and clears the auxiliary mesh's render geometry.
void SetCylinder(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* RocketMesh, UEdGraphPin* AttachedMesh, UStaticMesh* Cylinder)
{
    auto* Material = Call(Graph, UMeshComponent::StaticClass(), TEXT("SetMaterial"), Exec);
    Wire(RocketMesh, Material, TEXT("self"));
    // Clear the inherited slot-zero override to use the material owned by the cylinder.
    Pin(Material, TEXT("ElementIndex"))->DefaultValue = TEXT("0");
    auto* Body = Call(Graph, UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), Pin(Material, TEXT("then")));
    Wire(RocketMesh, Body, TEXT("self"));
    Pin(Body, TEXT("NewMesh"))->DefaultObject = Cylinder;
    auto* RemoveAuxiliary = Call(Graph, UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), Pin(Body, TEXT("then")));
    Wire(AttachedMesh, RemoveAuxiliary, TEXT("self"));
}

// Creates the visual-only entry point used from the original projectile's event wrappers.
void BuildApply(UBlueprint* Library, UClass* SettingsClass, UStaticMesh* Cylinder)
{
    auto* Entry = Function(Library, TEXT("ApplyPreset"));
    auto* Graph = Entry->GetGraph();
    auto* Done = FBlueprintEditorUtils::FindOrCreateFunctionResultNode(Entry);
    auto* Applied = Done->CreateUserDefinedPin(TEXT("ReturnValue"), Type(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
    Applied->DefaultValue = TEXT("true");
    auto* Retry = Node<UK2Node_FunctionResult>(Graph);
    Retry->FunctionReference = Done->FunctionReference;
    Retry->AllocateDefaultPins();
    if (!Retry->FindPin(TEXT("ReturnValue")))
    {
        Retry->CreateUserDefinedPin(TEXT("ReturnValue"), Type(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
    }
    Pin(Retry, TEXT("ReturnValue"))->DefaultValue = TEXT("false");
    // Registers a typed object argument on the cooked entry point.
    const auto Input = [&](const TCHAR* Name, UClass* Class) {
        return Entry->CreateUserDefinedPin(Name, Type(UEdGraphSchema_K2::PC_Object, Class), EGPD_Output);
    };
    auto* Context = Input(TEXT("Context"), UObject::StaticClass());
    auto* Explosion = Input(TEXT("Explosion"), UProjectileExplosion::StaticClass());
    auto* Distance = Input(TEXT("DistanceLight"), USceneComponent::StaticClass());
    auto* Tail = Input(TEXT("TailLight"), USceneComponent::StaticClass());
    auto* Fuel = Input(TEXT("FuelLight"), USceneComponent::StaticClass());
    auto* Trail = Input(TEXT("Trail"), UParticleSystemComponent::StaticClass());
    auto* Exhaust = Input(TEXT("Exhaust"), UParticleSystemComponent::StaticClass());
    auto* FastExhaust = Input(TEXT("FastExhaust"), UParticleSystemComponent::StaticClass());
    auto* RocketMesh = Input(TEXT("RocketMesh"), UStaticMeshComponent::StaticClass());
    auto* AttachedMesh = Input(TEXT("AttachedMesh"), UStaticMeshComponent::StaticClass());

    auto* Dedicated = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsDedicatedServer"));
    Wire(Context, Dedicated, TEXT("WorldContextObject"));
    auto* HasRenderer = Branch(Graph, Pin(Entry, TEXT("then")), Pin(Dedicated, TEXT("ReturnValue")));
    Wire(Pin(HasRenderer, TEXT("then")), Done, TEXT("execute"));
    auto* HasExplosion = Branch(Graph, Pin(HasRenderer, TEXT("else")), Valid(Graph, Explosion));
    Wire(Pin(HasExplosion, TEXT("else")), Retry, TEXT("execute"));
    auto* Find = Call(Graph, Library->GeneratedClass, TEXT("FindSettings"), Pin(HasExplosion, TEXT("then")));
    Wire(Context, Find, TEXT("Context"));
    auto* Settings = Pin(Find, TEXT("Settings"));
    auto* Ready = Branch(Graph, Pin(Find, TEXT("then")), Valid(Graph, Settings));
    Wire(Pin(Ready, TEXT("else")), Retry, TEXT("execute"));
    auto* Preset = Read(Graph, PresetField, SettingsClass, Settings);
    auto* UseMod = Branch(Graph, Pin(Ready, TEXT("then")), ComparePreset(Graph, Preset, TEXT("GreaterEqual_IntInt"), 1));
    Wire(Pin(UseMod, TEXT("else")), Done, TEXT("execute"));
    auto* Effects = Node<UK2Node_ExecutionSequence>(Graph);
    Effects->AllocateDefaultPins();
    Wire(Pin(UseMod, TEXT("then")), Effects, TEXT("execute"));

    auto* Integrated = Branch(Graph, Pin(Effects, TEXT("then_0")),
        ComparePreset(Graph, Preset, TEXT("EqualEqual_IntInt"), IntegratedPreset));
    auto* NoImpact = SetImpact(Graph, Pin(Integrated, TEXT("then")), Explosion, nullptr);
    SetCylinder(Graph, NoImpact, RocketMesh, AttachedMesh, Cylinder);

    auto* At = Pin(Integrated, TEXT("else"));
    for (int32 Mode = 4; Mode >= 3; --Mode)
    {
        auto* Choice = Branch(Graph, At, ComparePreset(Graph, Preset, TEXT("EqualEqual_IntInt"), Mode));
        SetImpact(Graph, Pin(Choice, TEXT("then")), Explosion, Placeholder(ImpactNames[Mode - 2]));
        At = Pin(Choice, TEXT("else"));
    }
    SetImpact(Graph, At, Explosion, Placeholder(ImpactNames[0]));

    auto* NoDistance = Branch(Graph, Pin(Effects, TEXT("then_1")), ComparePreset(Graph, Preset, TEXT("GreaterEqual_IntInt"), 2));
    auto* CleanFlight = Branch(Graph, HideLight(Graph, Pin(NoDistance, TEXT("then")), Distance),
        ComparePreset(Graph, Preset, TEXT("GreaterEqual_IntInt"), 4));
    auto* Off = HideLight(Graph, Pin(CleanFlight, TEXT("then")), Tail);
    Off = HideLight(Graph, Off, Fuel);
    Off = ClearTemplate(Graph, Off, Trail);
    Off = ClearTemplate(Graph, Off, Exhaust);
    ClearTemplate(Graph, Off, FastExhaust);
    Effects->AddInputPin();
    Wire(Pin(Effects, TEXT("then_2")), Done, TEXT("execute"));
}

#include "PBMModHub.inl"
}

int32 UPBMAuthorCommandlet::Main(const FString& Params)
{
    FString RegistryInput;
    FString RegistryOutput;
    if (FParse::Value(*Params, TEXT("RegistryInput="), RegistryInput)
        && FParse::Value(*Params, TEXT("RegistryOutput="), RegistryOutput))
    {
        return WriteRegistry(RegistryInput, RegistryOutput) ? 0 : 1;
    }
    auto* SaveGame = MakeBlueprint(USaveGame::StaticClass(), TEXT("SG_PBMSettings"));
    Member(SaveGame, PresetField, Type(UEdGraphSchema_K2::PC_Int), LegacySavePreset);
    auto* SaveClass = Compile(SaveGame);
    Save(SaveGame);
    auto* SettingsClass = SettingsActor(SaveClass);

    auto* Library = MakeBlueprint(UBlueprintFunctionLibrary::StaticClass(), TEXT("BPL_PBMPerformance"), BPTYPE_FunctionLibrary);
    BuildFindSettings(Library, SettingsClass);
    Compile(Library);
    BuildApply(Library, SettingsClass, BuildCylinder());
    auto* LibraryClass = Compile(Library);
    Save(Library);
    if (!FParse::Param(*Params, TEXT("RuntimeOnly"))) { BuildHub(LibraryClass, SettingsClass, SaveClass); }
    UE_LOG(LogTemp, Display, TEXT("PBM_ASSETS_GENERATED"));
    return 0;
}
