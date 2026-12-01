// Authors the optional Mod Hub page, local save and world entry points.

// Short labels and legend descriptions match the runtime's integer identifiers.
struct FPresetText
{
    const TCHAR* EnglishName;
    const TCHAR* ChineseName;
    const TCHAR* EnglishDescription;
    const TCHAR* ChineseDescription;
};
constexpr FPresetText PresetText[] = {
    {TEXT("Original"), TEXT("原版"), TEXT("Use original effects"), TEXT("使用原版特效")},
    {TEXT("Balanced"), TEXT("均衡"), TEXT("Disable impact particle lights"), TEXT("关闭命中粒子灯光")},
    {TEXT("Performance"), TEXT("性能"), TEXT("Disable impact particle lights and rocket flight lights"), TEXT("关闭命中粒子灯光、火箭弹飞行灯光")},
    {TEXT("Performance+"), TEXT("性能+"), TEXT("Disable impact particle lights and rocket flight lights, and reduce particle effects"), TEXT("关闭命中粒子灯光、火箭弹飞行灯光，减少粒子特效")},
    {TEXT("Max FPS"), TEXT("极致帧率"), TEXT("Disable impact particle lights and rocket flight lights, greatly reduce particle effects, and remove flight effects"),
        TEXT("关闭命中粒子灯光、火箭弹飞行灯光，大幅减少粒子特效、移除飞行特效")},
    {TEXT("iGPU"), TEXT("我是核显"), TEXT("No effects, cylindrical rockets"), TEXT("无特效，圆柱火箭弹")},
};
static_assert(UE_ARRAY_COUNT(PresetText) == IntegratedPreset + 1, "The slider must list every runtime preset.");
// Widget members for selection, presentation, and the active language.
constexpr TCHAR SliderField[] = TEXT("PresetSlider");
constexpr TCHAR TrackField[] = TEXT("PresetTrack");
constexpr TCHAR DraggingField[] = TEXT("bDraggingPreset");
constexpr TCHAR SaveFailureField[] = TEXT("SaveFailure");
constexpr TCHAR ChineseCopyField[] = TEXT("bChinesePresetCopy");
constexpr TCHAR LanguagePollFunction[] = TEXT("CheckPresetLanguage");
// Panel copy and selection colors shared by the preview and the generated graph.
constexpr TCHAR EnglishTitle[] = TEXT("Plasma Burster FPS Optimization");
constexpr TCHAR ChineseTitle[] = TEXT("贯穿爆破帧数优化");
const FLinearColor PresetAccent(1.f, 0.57f, 0.13f);
const FLinearColor PresetMuted(0.65f, 0.63f, 0.58f);
// Hub actors and interface packages come from the optional installed framework.
constexpr TCHAR HubClassPath[] = TEXT("/Game/ModHub/Mod_ModHub.Mod_ModHub_C");
constexpr TCHAR RegistrarPath[] = TEXT("/Game/PlasmaBursterPerformance/BP_PBMHub.BP_PBMHub_C");
constexpr TCHAR HubClassField[] = TEXT("PBMOptionalHubClass");
constexpr TCHAR HubPollEvent[] = TEXT("FindPBMHub");

// Resolves the editor interface by the exact path provided by the live Mod Hub.
UClass* HubInterface(const TCHAR* Name)
{
    const auto Path = FString::Printf(TEXT("/Game/_ModHub/%s.%s_C"), Name, Name);
    auto* Interface = LoadClass<UInterface>(nullptr, *Path);
    checkf(Interface, TEXT("Missing Mod Hub editor interface %s"), *Path);
    return Interface;
}

// Retrieves the result of a Mod Hub interface graph implemented by this asset.
UK2Node_FunctionResult* HubResult(UBlueprint* Blueprint, const TCHAR* Name)
{
    for (const auto& Interface : Blueprint->ImplementedInterfaces)
    {
        for (auto* Graph : Interface.Graphs)
        {
            if (Graph->GetFName() != FName(Name)) { continue; }
            TArray<UK2Node_FunctionResult*> Results;
            Graph->GetNodesOfClass(Results);
            if (Results.Num()) { return Results[0]; }
        }
    }
    checkf(false, TEXT("Missing Hub result %s"), Name);
    return nullptr;
}

// Sets a text default through the K2 schema.
void TextDefault(UEdGraphNode* Node, const TCHAR* Name, const TCHAR* Text)
{
    GetDefault<UEdGraphSchema_K2>()->TrySetDefaultText(*Pin(Node, Name), FText::FromString(Text));
}

// Uses the game's current language when opening or refreshing the page.
UEdGraphPin* Chinese(UEdGraph* Graph)
{
    auto* Language = Call(Graph, UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentLanguage"));
    auto* Prefix = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"));
    Wire(Pin(Language, TEXT("ReturnValue")), Prefix, TEXT("SourceString"));
    Pin(Prefix, TEXT("InPrefix"))->DefaultValue = TEXT("zh");
    return Pin(Prefix, TEXT("ReturnValue"));
}

// Updates a widget label in either English or Simplified Chinese.
UEdGraphPin* SetLabel(UEdGraph* Graph, UEdGraphPin* Exec, const TCHAR* Widget, UEdGraphPin* IsChinese,
    const TCHAR* English, const TCHAR* Simplified)
{
    auto* Choose = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("SelectString"));
    Pin(Choose, TEXT("A"))->DefaultValue = Simplified;
    Pin(Choose, TEXT("B"))->DefaultValue = English;
    Wire(IsChinese, Choose, TEXT("bPickA"));
    auto* ToText = Call(Graph, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"));
    Wire(Pin(Choose, TEXT("ReturnValue")), ToText, TEXT("InString"));
    auto* Set = Call(Graph, UTextBlock::StaticClass(), TEXT("SetText"), Exec);
    Wire(Read(Graph, Widget), Set, TEXT("self"));
    Wire(Pin(ToText, TEXT("ReturnValue")), Set, TEXT("InText"));
    return Pin(Set, TEXT("then"));
}

// Creates an editable widget member with legible text over the Hub background.
UTextBlock* Label(UWidgetTree* Tree, const TCHAR* Name, const TCHAR* Text, int32 Size)
{
    auto* Item = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Item->bIsVariable = true;
    Item->SetText(FText::FromString(Text));
    auto Font = Item->Font;
    Font.Size = Size;
    Item->SetFont(Font);
    Item->SetAutoWrapText(true);
    Item->SetColorAndOpacity(FSlateColor(FLinearColor(0.94f, 0.92f, 1.0f)));
    return Item;
}

// Formats one legend row with the punctuation used by its language.
FString LegendLine(const TCHAR* Name, const TCHAR* Description, bool ChineseCopy)
{
    return FString(Name) + (ChineseCopy ? TEXT("：") : TEXT(": ")) + Description;
}

// Keeps every stop centered in an equal fraction of the card at any width.
float StopPosition(int32 Index)
{
    return (Index + 0.5f) / UE_ARRAY_COUNT(PresetText);
}

// Builds a compact slider card with a filled rail and a caption at every stop.
void BuildSlider(UWidgetTree* Tree, UVerticalBox* Root)
{
    constexpr float CardWidth = 820.f; // Leaves room for the two longest English labels.
    constexpr float CardHeight = 88.f; // Includes room for the rail, markers and labels.
    constexpr float SliderTop = 3.f; // Places the thumb just below the card's upper padding.
    constexpr float ThumbWidth = 18.f; // Sets the half-thumb extension at both ends.
    constexpr float ThumbHeight = 26.f; // Centers the rail vertically on the handle.
    constexpr float RailHeight = 6.f; // Keeps the fill visually secondary to the thumb.
    constexpr float MarkTop = 30.f; // The markers sit between the track and their labels.
    constexpr float LabelTop = 43.f; // Leaves a small gap below each marker.

    auto* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
    Size->SetWidthOverride(CardWidth);
    Size->SetHeightOverride(CardHeight);
    auto* Card = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
    Card->SetBrush(FSlateColorBrush(FLinearColor(0.031f, 0.032f, 0.031f)));
    Card->SetPadding(FMargin(8.f, 8.f));
    auto* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
    Card->AddChild(Canvas);
    Size->AddChild(Card);
    auto* CardSlot = Root->AddChildToVerticalBox(Size);
    CardSlot->SetPadding(FMargin(12.f, 10.f, 12.f, 14.f));
    CardSlot->SetHorizontalAlignment(HAlign_Left);

    const FAnchors RailAnchors(StopPosition(0), 0.f, StopPosition(IntegratedPreset), 0.f);
    auto* Track = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TrackField);
    Track->bIsVariable = true;
    Track->SetVisibility(ESlateVisibility::HitTestInvisible);
    Track->WidgetStyle.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.105f, 0.103f, 0.092f)));
    Track->WidgetStyle.SetFillImage(FSlateColorBrush(FLinearColor::White));
    Track->BorderPadding = FVector2D::ZeroVector;
    Track->SetFillColorAndOpacity(PresetAccent);
    Track->SetPercent(static_cast<float>(DefaultPreset) / IntegratedPreset);
    auto* TrackSlot = Canvas->AddChildToCanvas(Track);
    TrackSlot->SetAnchors(RailAnchors);
    TrackSlot->SetOffsets(FMargin(0.f, SliderTop + (ThumbHeight - RailHeight) * 0.5f, 0.f, RailHeight));

    auto* Slider = Tree->ConstructWidget<USlider>(USlider::StaticClass(), SliderField);
    Slider->bIsVariable = true;
    Slider->SetMaxValue(static_cast<float>(IntegratedPreset));
    Slider->SetStepSize(1.f);
    Slider->SetValue(static_cast<float>(DefaultPreset));
    Slider->SetIndentHandle(false);
    Slider->RequiresControllerLock = false;
    // Keep absolute pointer positioning; the value handler snaps to the nearest preset.
    Slider->MouseUsesStep = false;
    Slider->SetSliderBarColor(FLinearColor::Transparent);
    Slider->SetSliderHandleColor(PresetAccent);
    for (auto* Brush : {&Slider->WidgetStyle.NormalThumbImage, &Slider->WidgetStyle.HoveredThumbImage,
        &Slider->WidgetStyle.DisabledThumbImage})
    {
        Brush->ImageSize = FVector2D(ThumbWidth, ThumbHeight);
    }
    auto* SliderSlot = Canvas->AddChildToCanvas(Slider);
    SliderSlot->SetAnchors(RailAnchors);
    // Slate puts the center of each end stop half a thumb inside the control.
    SliderSlot->SetOffsets(FMargin(-ThumbWidth * 0.5f, SliderTop, -ThumbWidth * 0.5f, ThumbHeight));

    for (int32 Index = 0; Index <= IntegratedPreset; ++Index)
    {
        const FAnchors StopAnchor(StopPosition(Index), 0.f);
        const auto MarkName = FString::Printf(TEXT("PresetMark%d"), Index);
        auto* Mark = Tree->ConstructWidget<UImage>(UImage::StaticClass(), *MarkName);
        Mark->bIsVariable = true;
        Mark->SetVisibility(ESlateVisibility::HitTestInvisible);
        Mark->SetBrush(FSlateColorBrush(FLinearColor::White));
        Mark->SetColorAndOpacity(Index == DefaultPreset ? PresetAccent : PresetMuted);
        auto* MarkSlot = Canvas->AddChildToCanvas(Mark);
        MarkSlot->SetAnchors(StopAnchor);
        MarkSlot->SetAlignment(FVector2D(0.5f, 0.f));
        MarkSlot->SetOffsets(FMargin(0.f, MarkTop, 3.f, 6.f));

        const auto LabelName = FString::Printf(TEXT("PresetStop%d"), Index);
        auto* StopLabel = Label(Tree, *LabelName, PresetText[Index].EnglishName, 14);
        auto CaptionFont = StopLabel->Font;
        CaptionFont.TypefaceFontName = TEXT("Regular");
        StopLabel->SetFont(CaptionFont);
        StopLabel->SetJustification(ETextJustify::Center);
        StopLabel->SetAutoWrapText(false);
        StopLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
        StopLabel->SetColorAndOpacity(FSlateColor(Index == DefaultPreset ? PresetAccent : PresetMuted));
        auto* LabelSlot = Canvas->AddChildToCanvas(StopLabel);
        LabelSlot->SetAnchors(StopAnchor);
        LabelSlot->SetAlignment(FVector2D(0.5f, 0.f));
        LabelSlot->SetAutoSize(true);
        LabelSlot->SetPosition(FVector2D(0.f, LabelTop));
    }
}

// Resolves the same local settings actor opened by the projectile.
UK2Node_CallFunction* FindPageSettings(UEdGraph* Graph, UEdGraphPin* Exec, UClass* LibraryClass)
{
    auto* Find = Call(Graph, LibraryClass, TEXT("FindSettings"), Exec);
    Wire(Self(Graph), Find, TEXT("Context"));
    return Find;
}

// Snaps the thumb and updates the rail fill and highlighted stop.
void BuildShowPreset(UBlueprint* Blueprint)
{
    auto* Entry = Function(Blueprint, TEXT("ShowPreset"));
    auto* Index = Entry->CreateUserDefinedPin(TEXT("Index"), Type(UEdGraphSchema_K2::PC_Int), EGPD_Output);
    auto* Graph = Entry->GetGraph();
    auto* Set = Call(Graph, USlider::StaticClass(), TEXT("SetValue"), Pin(Entry, TEXT("then")));
    Wire(Read(Graph, SliderField), Set, TEXT("self"));
    Wire(Index, Set, TEXT("InValue"));
    auto* Percent = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"));
    Wire(Index, Percent, TEXT("A"));
    Pin(Percent, TEXT("B"))->DefaultValue = FString::FromInt(IntegratedPreset);
    auto* Fill = Call(Graph, UProgressBar::StaticClass(), TEXT("SetPercent"), Pin(Set, TEXT("then")));
    Wire(Read(Graph, TrackField), Fill, TEXT("self"));
    Wire(Pin(Percent, TEXT("ReturnValue")), Fill, TEXT("InPercent"));
    auto* At = Pin(Fill, TEXT("then"));
    for (int32 Stop = 0; Stop <= IntegratedPreset; ++Stop)
    {
        auto* Choose = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("SelectColor"));
        Pin(Choose, TEXT("A"))->DefaultValue = PresetAccent.ToString();
        Pin(Choose, TEXT("B"))->DefaultValue = PresetMuted.ToString();
        Wire(ComparePreset(Graph, Index, TEXT("EqualEqual_IntInt"), Stop), Choose, TEXT("bPickA"));
        auto* Color = Pin(Choose, TEXT("ReturnValue"));
        const auto MarkName = FString::Printf(TEXT("PresetMark%d"), Stop);
        auto* Mark = Call(Graph, UImage::StaticClass(), TEXT("SetColorAndOpacity"), At);
        Wire(Read(Graph, *MarkName), Mark, TEXT("self"));
        Wire(Color, Mark, TEXT("InColorAndOpacity"));

        auto* Slate = Node<UK2Node_MakeStruct>(Graph);
        Slate->StructType = FSlateColor::StaticStruct();
        Slate->AllocateDefaultPins();
        Wire(Color, Slate, TEXT("SpecifiedColor"));
        const auto LabelName = FString::Printf(TEXT("PresetStop%d"), Stop);
        auto* Caption = Call(Graph, UTextBlock::StaticClass(), TEXT("SetColorAndOpacity"), Pin(Mark, TEXT("then")));
        Wire(Read(Graph, *LabelName), Caption, TEXT("self"));
        Wire(Pin(Slate, TEXT("SlateColor")), Caption, TEXT("InColorAndOpacity"));
        At = Pin(Caption, TEXT("then"));
    }
}

// Updates the entire page using the active language without changing the selection.
void BuildLanguageRefresh(UBlueprint* Blueprint)
{
    auto* Entry = Function(Blueprint, TEXT("RefreshPresetCopy"));
    auto* Graph = Entry->GetGraph();
    auto* At = Write(Graph, Pin(Entry, TEXT("then")), ChineseCopyField, Chinese(Graph));
    auto* IsChinese = Read(Graph, ChineseCopyField);
    At = SetLabel(Graph, At, TEXT("Title"), IsChinese, EnglishTitle, ChineseTitle);
    At = SetLabel(Graph, At, SaveFailureField, IsChinese,
        TEXT("Applied for this session. Settings could not be saved."), TEXT("已在当前会话生效，设置未能保存。"));
    for (int32 Index = 0; Index <= IntegratedPreset; ++Index)
    {
        const auto Stop = FString::Printf(TEXT("PresetStop%d"), Index);
        const auto Name = FString::Printf(TEXT("PresetLegend%d"), Index);
        const auto& Text = PresetText[Index];
        At = SetLabel(Graph, At, *Stop, IsChinese, Text.EnglishName, Text.ChineseName);
        At = SetLabel(Graph, At, *Name, IsChinese, *LegendLine(Text.EnglishName, Text.EnglishDescription, false),
            *LegendLine(Text.ChineseName, Text.ChineseDescription, true));
    }
}

// Refreshes copy only after a switch between the two supported language groups.
void BuildLanguagePoll(UBlueprint* Blueprint)
{
    auto* Entry = Function(Blueprint, LanguagePollFunction);
    auto* Graph = Entry->GetGraph();
    auto* Changed = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_BoolBool"));
    Wire(Chinese(Graph), Changed, TEXT("A"));
    Wire(Read(Graph, ChineseCopyField), Changed, TEXT("B"));
    auto* Check = Branch(Graph, Pin(Entry, TEXT("then")), Pin(Changed, TEXT("ReturnValue")));
    Call(Graph, Blueprint->GeneratedClass, TEXT("RefreshPresetCopy"), Pin(Check, TEXT("then")));
}

// Restores the saved slider position and current language on page open.
void BuildRefresh(UBlueprint* Blueprint, UClass* LibraryClass, UClass* SettingsClass)
{
    auto* Entry = Function(Blueprint, TEXT("RefreshPresets"));
    auto* Graph = Entry->GetGraph();
    auto* Find = FindPageSettings(Graph, Pin(Entry, TEXT("then")), LibraryClass);
    auto* Current = Read(Graph, PresetField, SettingsClass, Pin(Find, TEXT("Settings")));
    auto* Copy = Call(Graph, Blueprint->GeneratedClass, TEXT("RefreshPresetCopy"), Pin(Find, TEXT("then")));
    Wire(Current, Call(Graph, Blueprint->GeneratedClass, TEXT("ShowPreset"), Pin(Copy, TEXT("then"))), TEXT("Index"));
}

// Writes a committed change or retries a previous save failure.
void BuildSelect(UBlueprint* Blueprint, UClass* LibraryClass, UClass* SettingsClass, UClass* SaveClass)
{
    auto* Entry = Function(Blueprint, TEXT("SelectPreset"));
    auto* Value = Entry->CreateUserDefinedPin(TEXT("Index"), Type(UEdGraphSchema_K2::PC_Int), EGPD_Output);
    auto* Graph = Entry->GetGraph();
    auto* Find = FindPageSettings(Graph, Pin(Entry, TEXT("then")), LibraryClass);
    auto* Settings = Pin(Find, TEXT("Settings"));
    auto* Ready = Branch(Graph, Pin(Find, TEXT("then")), Valid(Graph, Settings));
    auto* Changed = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"));
    Wire(Value, Changed, TEXT("A"));
    Wire(Read(Graph, PresetField, SettingsClass, Settings), Changed, TEXT("B"));
    auto* Failed = Call(Graph, UWidget::StaticClass(), TEXT("IsVisible"));
    Wire(Read(Graph, SaveFailureField), Failed, TEXT("self"));
    auto* ShouldSave = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"));
    Wire(Pin(Changed, TEXT("ReturnValue")), ShouldSave, TEXT("A"));
    Wire(Pin(Failed, TEXT("ReturnValue")), ShouldSave, TEXT("B"));
    auto* Commit = Branch(Graph, Pin(Ready, TEXT("then")), Pin(ShouldSave, TEXT("ReturnValue")));
    auto* Set = Write(Graph, Pin(Commit, TEXT("then")), PresetField, Value, SettingsClass, Settings);
    auto* Create = Call(Graph, UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), Set);
    Pin(Create, TEXT("SaveGameClass"))->DefaultObject = SaveClass;
    auto* SaveObject = Cast(Graph, Pin(Create, TEXT("ReturnValue")), SaveClass);
    auto* Stored = Write(Graph, Pin(Create, TEXT("then")), PresetField, Value, SaveClass, SaveObject);
    auto* SaveDisk = Call(Graph, UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"), Stored);
    Pin(SaveDisk, TEXT("SlotName"))->DefaultValue = SaveSlot;
    Wire(SaveObject, SaveDisk, TEXT("SaveGameObject"));
    auto* Saved = Branch(Graph, Pin(SaveDisk, TEXT("then")), Pin(SaveDisk, TEXT("ReturnValue")));
    for (const bool Success : {true, false})
    {
        auto* Show = Call(Graph, UWidget::StaticClass(), TEXT("SetVisibility"), Pin(Saved, Success ? TEXT("then") : TEXT("else")));
        Wire(Read(Graph, SaveFailureField), Show, TEXT("self"));
        Pin(Show, TEXT("InVisibility"))->DefaultValue = Success ? TEXT("Collapsed") : TEXT("SelfHitTestInvisible");
    }
}

// Binds a native USlider delegate on the generated page.
UK2Node_ComponentBoundEvent* SliderEvent(UEdGraph* Graph, UClass* PageClass, const TCHAR* Delegate)
{
    auto* Handler = Node<UK2Node_ComponentBoundEvent>(Graph);
    Handler->InitializeComponentBoundEventParams(FindFProperty<FObjectProperty>(PageClass, SliderField),
        FindFProperty<FMulticastDelegateProperty>(USlider::StaticClass(), Delegate));
    Handler->AllocateDefaultPins();
    return Handler;
}

// Changes capture state for deferred pointer saves.
UEdGraphPin* SetDragging(UEdGraph* Graph, UEdGraphPin* Exec, bool Dragging)
{
    auto* Set = Node<UK2Node_VariableSet>(Graph);
    Set->VariableReference.SetSelfMember(DraggingField);
    Set->AllocateDefaultPins();
    Wire(Exec, Set, TEXT("execute"));
    Pin(Set, DraggingField)->DefaultValue = Dragging ? TEXT("true") : TEXT("false");
    return Pin(Set, TEXT("then"));
}

// Converts the thumb value to the nearest discrete preset.
UEdGraphPin* RoundPreset(UEdGraph* Graph, UEdGraphPin* Value)
{
    auto* Round = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Round"));
    Wire(Value, Round, TEXT("A"));
    return Pin(Round, TEXT("ReturnValue"));
}

// Previews pointer movement immediately and commits it once on capture end.
void BuildSliderEvents(UEdGraph* Graph, UClass* PageClass)
{
    SetDragging(Graph, Pin(SliderEvent(Graph, PageClass, TEXT("OnMouseCaptureBegin")), TEXT("then")), true);
    auto* End = SliderEvent(Graph, PageClass, TEXT("OnMouseCaptureEnd"));
    auto* WasDragging = Branch(Graph, Pin(End, TEXT("then")), Read(Graph, DraggingField));
    auto* Released = SetDragging(Graph, Pin(WasDragging, TEXT("then")), false);
    auto* Current = Call(Graph, USlider::StaticClass(), TEXT("GetValue"));
    Wire(Read(Graph, SliderField), Current, TEXT("self"));
    Wire(RoundPreset(Graph, Pin(Current, TEXT("ReturnValue"))),
        Call(Graph, PageClass, TEXT("SelectPreset"), Released), TEXT("Index"));

    auto* Move = SliderEvent(Graph, PageClass, TEXT("OnValueChanged"));
    auto* Index = RoundPreset(Graph, Pin(Move, TEXT("Value")));
    auto* Preview = Call(Graph, PageClass, TEXT("ShowPreset"), Pin(Move, TEXT("then")));
    Wire(Index, Preview, TEXT("Index"));
    // Keyboard and gamepad changes arrive without pointer capture.
    auto* Dragging = Branch(Graph, Pin(Preview, TEXT("then")), Read(Graph, DraggingField));
    Wire(Index, Call(Graph, PageClass, TEXT("SelectPreset"), Pin(Dragging, TEXT("else"))), TEXT("Index"));
}

// Schedules a reflected no-argument function on a world-owned object.
UEdGraphPin* Schedule(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Target, const TCHAR* Name, const TCHAR* Seconds, bool Loop = false)
{
    auto* Timer = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), Exec);
    Wire(Target, Timer, TEXT("Object"));
    Pin(Timer, TEXT("FunctionName"))->DefaultValue = Name;
    Pin(Timer, TEXT("Time"))->DefaultValue = Seconds;
    Pin(Timer, TEXT("bLooping"))->DefaultValue = Loop ? TEXT("true") : TEXT("false");
    return Pin(Timer, TEXT("then"));
}

// Stops a timer started by function name on the corresponding object.
UEdGraphPin* ClearSchedule(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Target, const TCHAR* Name)
{
    auto* Clear = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), Exec);
    Wire(Target, Clear, TEXT("Object"));
    Pin(Clear, TEXT("FunctionName"))->DefaultValue = Name;
    return Pin(Clear, TEXT("then"));
}

// Reuses the same low-frequency language timer across page opens and closes.
void BuildPageLifecycle(UEdGraph* Graph, UClass* PageClass, UClass* Interface)
{
    constexpr TCHAR PollInterval[] = TEXT("0.5"); // Checks are limited to the visible page.
    auto* Owner = Self(Graph);
    // Both framework navigation and Slate construction can make the page visible.
    const auto Open = [&](UClass* Class, const TCHAR* Name) {
        auto* Refresh = Call(Graph, PageClass, TEXT("RefreshPresets"), Pin(Event(Graph, Class, Name), TEXT("then")));
        Schedule(Graph, Pin(Refresh, TEXT("then")), Owner, LanguagePollFunction, PollInterval, true);
    };
    Open(UUserWidget::StaticClass(), TEXT("Construct"));
    Open(Interface, TEXT("HubPageOpened"));
    ClearSchedule(Graph, Pin(Event(Graph, Interface, TEXT("HubPageClosed")), TEXT("then")), Owner, LanguagePollFunction);
    ClearSchedule(Graph, Pin(Event(Graph, UUserWidget::StaticClass(), TEXT("Destruct")), TEXT("then")), Owner, LanguagePollFunction);
}

// Creates the compact six-stop slider and the read-only preset legend.
UClass* Page(UClass* LibraryClass, UClass* SettingsClass, UClass* SaveClass)
{
    constexpr TCHAR PageName[] = TEXT("WBP_PBMSettings"); // Owned widget package.
    auto* Blueprint = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(UUserWidget::StaticClass(),
        CreatePackage(*(FString(Mount) + PageName)), PageName, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    auto* Interface = HubInterface(TEXT("IHubPageWidget"));
    check(FBlueprintEditorUtils::ImplementNewInterface(Blueprint, Interface->GetFName()));
    TextDefault(HubResult(Blueprint, TEXT("GetPageInfo")), TEXT("PageName"), TEXT("Presets"));
    Pin(HubResult(Blueprint, TEXT("GetContainerMode")), TEXT("bStretchToContainer"))->DefaultValue = TEXT("true");
    auto* Tree = Blueprint->WidgetTree;
    auto* Scroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("PresetScroll"));
    auto* Root = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Presets"));
    Tree->RootWidget = Scroll;
    Scroll->AddChild(Root);
    Root->AddChildToVerticalBox(Label(Tree, TEXT("Title"), EnglishTitle, 24))->SetPadding(FMargin(12, 10, 12, 0));
    BuildSlider(Tree, Root);
    for (int32 Index = 0; Index <= IntegratedPreset; ++Index)
    {
        const auto Name = FString::Printf(TEXT("PresetLegend%d"), Index);
        const auto& Text = PresetText[Index];
        auto* Row = Label(Tree, *Name, *LegendLine(Text.EnglishName, Text.EnglishDescription, false), 16);
        Root->AddChildToVerticalBox(Row)->SetPadding(FMargin(12, 3, 12, 3));
    }
    auto* Failure = Label(Tree, SaveFailureField, TEXT(""), 15);
    Failure->SetVisibility(ESlateVisibility::Collapsed);
    Root->AddChildToVerticalBox(Failure)->SetPadding(FMargin(12, 6, 12, 6));
    Member(Blueprint, DraggingField, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    Member(Blueprint, ChineseCopyField, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    Compile(Blueprint);
    BuildShowPreset(Blueprint);
    BuildLanguageRefresh(Blueprint);
    Compile(Blueprint);
    BuildLanguagePoll(Blueprint);
    BuildRefresh(Blueprint, LibraryClass, SettingsClass);
    BuildSelect(Blueprint, LibraryClass, SettingsClass, SaveClass);
    auto* PageClass = Compile(Blueprint);

    auto* Graph = Blueprint->UbergraphPages[0];
    BuildPageLifecycle(Graph, PageClass, Interface);
    BuildSliderEvents(Graph, PageClass);
    PageClass = Compile(Blueprint);
    Save(Blueprint);
    return PageClass;
}

// Registers one cached settings widget with the real Mod Hub interface.
void BuildRegistrar(UClass* PageClass)
{
    constexpr TCHAR PageField[] = TEXT("SettingsPage"); // Retained for this world only.
    auto* Blueprint = MakeBlueprint(AActor::StaticClass(), TEXT("BP_PBMHub"));
    Member(Blueprint, PageField, Type(UEdGraphSchema_K2::PC_Object, PageClass));
    check(FBlueprintEditorUtils::ImplementNewInterface(Blueprint, HubInterface(TEXT("IHubMod"))->GetFName()));
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    auto* Meta = HubResult(Blueprint, TEXT("GetModInfo"));
    TextDefault(Meta, TEXT("ModName"), TEXT("Plasma Burster FPS Optimization"));
    TextDefault(Meta, TEXT("ModAuthor"), TEXT("LostPatrol"));
    TextDefault(Meta, TEXT("ModVersion"), TEXT("1.0.1"));
    auto* Pages = HubResult(Blueprint, TEXT("GetModPages"));
    auto* Graph = Pages->GetGraph();
    TArray<UK2Node_FunctionEntry*> Entries;
    Graph->GetNodesOfClass(Entries);
    check(Entries.Num() == 1);
    auto* Enter = Pin(Entries[0], TEXT("then"));
    Enter->BreakAllPinLinks();
    auto* Cached = Read(Graph, PageField);
    auto* Exists = Branch(Graph, Enter, Valid(Graph, Cached));
    Wire(Pin(Exists, TEXT("then")), Pages, TEXT("execute"));
    auto* Create = Call(Graph, UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), Pin(Exists, TEXT("else")));
    Pin(Create, TEXT("WidgetType"))->DefaultObject = PageClass;
    auto* Player = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"));
    Wire(Pin(Player, TEXT("ReturnValue")), Create, TEXT("OwningPlayer"));
    auto* Stored = Write(Graph, Pin(Create, TEXT("then")), PageField, Cast(Graph, Pin(Create, TEXT("ReturnValue")), PageClass));
    Wire(Stored, Pages, TEXT("execute"));
    auto* Array = Node<UK2Node_MakeArray>(Graph);
    Array->AllocateDefaultPins();
    Wire(Pin(Array, TEXT("Array")), Pages, TEXT("HubPages"));
    Wire(Cached, Array, TEXT("[0]"));
    Compile(Blueprint);
    Save(Blueprint);
}

// Loads a Blueprint class on demand without creating a hard dependency on the Hub.
UEdGraphPin* LoadActorClass(UEdGraph* Graph, UEdGraphPin* Exec, const TCHAR* Path, UEdGraphPin*& Next)
{
    auto* SoftPath = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftClassPath"));
    Pin(SoftPath, TEXT("PathString"))->DefaultValue = Path;
    auto* Reference = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftClassPathToSoftClassRef"));
    Wire(Pin(SoftPath, TEXT("ReturnValue")), Reference, TEXT("SoftClassPath"));
    auto* Load = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("LoadClassAsset_Blocking"), Exec);
    Wire(Pin(Reference, TEXT("ReturnValue")), Load, TEXT("AssetClass"));
    auto* CastClass = Node<UK2Node_ClassDynamicCast>(Graph);
    CastClass->TargetType = AActor::StaticClass();
    CastClass->SetPurity(true);
    CastClass->AllocateDefaultPins();
    Wire(Pin(Load, TEXT("ReturnValue")), CastClass->GetCastSourcePin());
    Next = Pin(Load, TEXT("then"));
    return CastClass->GetCastResultPin();
}

// Starts on each local game world and waits for the Hub's own initializer.
void BuildInitializers()
{
    auto* Rig = MakeBlueprint(AActor::StaticClass(), TEXT("InitSpacerig"));
    Member(Rig, HubClassField, Type(UEdGraphSchema_K2::PC_Class, AActor::StaticClass()));
    Compile(Rig);
    auto* Graph = Rig->UbergraphPages[0];
    auto* Owner = Self(Graph);
    UEdGraphPin* AfterLoad = nullptr;
    auto* Class = LoadActorClass(Graph, Pin(BeginPlay(Graph), TEXT("then")), HubClassPath, AfterLoad);
    auto* ClassValid = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValidClass"));
    Wire(Class, ClassValid, TEXT("Class"));
    auto* Available = Branch(Graph, AfterLoad, Pin(ClassValid, TEXT("ReturnValue")));
    auto* SavedClass = Write(Graph, Pin(Available, TEXT("then")), HubClassField, Class);
    Schedule(Graph, SavedClass, Owner, HubPollEvent, TEXT("1.0"), true);

    auto* Poll = Node<UK2Node_CustomEvent>(Graph);
    Poll->CustomFunctionName = HubPollEvent;
    Poll->AllocateDefaultPins();
    auto* Find = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), Pin(Poll, TEXT("then")));
    Wire(Read(Graph, HubClassField), Find, TEXT("ActorClass"));
    auto* Hub = Pin(Find, TEXT("ReturnValue"));
    auto* Found = Branch(Graph, Pin(Find, TEXT("then")), Valid(Graph, Hub));
    auto* Player = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"));
    auto* LocalPlayer = Branch(Graph, Pin(Found, TEXT("then")), Valid(Graph, Pin(Player, TEXT("ReturnValue"))));
    auto* Clear = ClearSchedule(Graph, Pin(LocalPlayer, TEXT("then")), Owner, HubPollEvent);
    auto* Registrar = LoadActorClass(Graph, Clear, RegistrarPath, AfterLoad);
    auto* Search = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), AfterLoad);
    Wire(Registrar, Search, TEXT("ActorClass"));
    auto* Existing = Branch(Graph, Pin(Search, TEXT("then")), Valid(Graph, Pin(Search, TEXT("ReturnValue"))));
    auto* Spawn = Call(Graph, UGameplayStatics::StaticClass(), TEXT("BeginDeferredActorSpawnFromClass"), Pin(Existing, TEXT("else")));
    Wire(Registrar, Spawn, TEXT("ActorClass"));
    Pin(Spawn, TEXT("CollisionHandlingOverride"))->DefaultValue = TEXT("AlwaysSpawn");
    auto* Transform = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"));
    Wire(Pin(Transform, TEXT("ReturnValue")), Spawn, TEXT("SpawnTransform"));
    auto* Finish = Call(Graph, UGameplayStatics::StaticClass(), TEXT("FinishSpawningActor"), Pin(Spawn, TEXT("then")));
    Wire(Pin(Spawn, TEXT("ReturnValue")), Finish, TEXT("Actor"));
    Wire(Pin(Transform, TEXT("ReturnValue")), Finish, TEXT("SpawnTransform"));
    auto* Refresh = Schedule(Graph, Pin(Finish, TEXT("then")), Hub, TEXT("SearchForMods"), TEXT("0.05"));
    Schedule(Graph, Refresh, Hub, TEXT("RefreshPages"), TEXT("0.15"));
    auto* RigClass = Compile(Rig);
    Save(Rig);
    auto* Cave = MakeBlueprint(RigClass, TEXT("InitCave"));
    Compile(Cave);
    Save(Cave);
}

// Generates the Mod Hub assets only for the complete build.
void BuildHub(UClass* Library, UClass* Settings, UClass* SaveClass)
{
    BuildRegistrar(Page(Library, Settings, SaveClass));
    BuildInitializers();
}

// Preserves the loader registry entries owned by this Pak.
bool WriteRegistry(const FString& Input, const FString& Output)
{
    TUniquePtr<FArchive> Source(IFileManager::Get().CreateFileReader(*Input));
    FAssetRegistryState Registry;
    if (!Source || !Registry.Load(*Source)) { return false; }
    TSet<FName> Packages;
    for (const auto* Name : {TEXT("InitSpacerig"), TEXT("InitCave"), TEXT("BP_PBMHub"), TEXT("WBP_PBMSettings"),
        TEXT("BPL_PBMPerformance"), TEXT("BP_PBMSettings"), TEXT("SG_PBMSettings"), CylinderMeshName, CylinderMaterialName})
    {
        Packages.Add(FName(*(FString(Mount) + Name)));
    }
    for (const auto* Name : ImpactNames) { Packages.Add(FName(*(FString(Mount) + Name))); }
    FAssetRegistrySerializationOptions Options;
    Options.bSerializeAssetRegistry = true;
    Options.bSerializePackageData = true;
    Registry.PruneAssetData(Packages, {}, Options);
    TUniquePtr<FArchive> Destination(IFileManager::Get().CreateFileWriter(*Output));
    return Destination && Registry.GetNumAssets() >= Packages.Num() && Registry.Save(*Destination, Options);
}
