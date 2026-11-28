#include "Fonts/FontMeasure.h"

namespace StationDelivery {
using namespace StoryPilot;

void TerminalSpacing(const FStoryAssets& S)
{
 auto* Tree = S.Screen->WidgetTree.Get();
 auto Frame = [&](const TCHAR* Name, double Width, double Y, double Height)
 {
  auto* Slot = MenuCursorFinish::Slot(Tree, Name);
  Slot->SetPosition({Slot->GetPosition().X, Y});
  Slot->SetSize({Width, Height});
 };
 Frame(TEXT("RecordStatusPanel"), 910, 465, 231);
 Frame(TEXT("StoryArchiveDetail"), 872, 477, 151);
 for (const auto* Name : {TEXT("StorySOSHelp"), TEXT("StorySOSDelegate"), TEXT("StorySOSLocal")})
 {
  auto* Slot = MenuCursorFinish::Slot(Tree, Name);
  Frame(Name, Slot->GetSize().X, 633, 51);
 }
 Frame(TEXT("DocumentTitle"), 586, 91, 34);
 Frame(TEXT("FinaleReportStatus"), 856, 221, 258);
 for (const auto* Name : {TEXT("FinaleRequestHelp"), TEXT("FinaleCloseReport")})
 {
  auto* Slot = MenuCursorFinish::Slot(Tree, Name);
  Frame(Name, Slot->GetSize().X, 502, 64);
 }

 auto* InboxRow = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Computer/WBP_TerminalEntry"));
 CastChecked<USizeBox>(InboxRow->WidgetTree->FindWidget(TEXT("RowSize")))->SetHeightOverride(76.f);
 auto* LineHeight = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("LineHeightPercentage"));
 auto* WrapWidth = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"));
 const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
 for (auto* UI : {S.Screen, InboxRow})
 {
  TArray<UWidget*> Widgets;
  UI->WidgetTree->GetAllWidgets(Widgets);
  for (auto* Widget : Widgets)
   if (auto* Caption = Cast<UTextBlock>(Widget))
   {
    auto Font = Caption->Font;
    Font.LetterSpacing = 18;
    LineHeight->SetPropertyValue_InContainer(Caption, Caption->GetAutoWrapText() ? 1.23f : 1.08f);
    auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
    if (auto* Button = Cast<UButton>(Widget->GetParent())) Slot = Cast<UCanvasPanelSlot>(Button->Slot);
    if (Slot && !Caption->GetAutoWrapText() && !Caption->GetText().IsEmpty())
    {
     const double Available = Slot->GetSize().X - 14.;
     if (Available > 24.)
      while (Font.Size > 13 && Measure->Measure(Caption->GetText(), Font).X > Available)
       --Font.Size;
    }
    Caption->SetFont(Font);
   }
 }
 const auto Body = [&](const TCHAR* Name, float Width)
 {
  auto* Text = CastChecked<UTextBlock>(Tree->FindWidget(Name));
  Text->SetAutoWrapText(true);
  WrapWidth->SetPropertyValue_InContainer(Text, Width);
  LineHeight->SetPropertyValue_InContainer(Text, 1.23f);
 };
 Body(TEXT("DocumentTitle"), 570.f);
 Body(TEXT("DocumentBody"), 568.f);
 Body(TEXT("StoryArchiveDetail"), 854.f);
 Body(TEXT("FinaleReportStatus"), 830.f);
 for (auto* UI : {S.Screen, InboxRow})
 {
  Compile(UI);
  Save(UI);
 }
 StationLiveRevision::EditText(Graph(S.Manager, TEXT("RefreshStoryArchive")), TEXT(" | "), TEXT("   ·   "));
}

void RadioDetents(const FStoryAssets& S, USoundWave* Click)
{
 constexpr auto Function = TEXT("PlayKnobDetent");
 if (Graph(S.Radio, Function)) return;
 auto* Radio = S.Radio;
 auto* Audio = StationSound::AddLoop(Radio, TEXT("KnobDetentAudio"), Click, .60f, false);
 Audio->bAllowSpatialization = true;
 Audio->AttenuationSettings = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Story/Audio/Station/SA_StationMechanism"));
 check(Audio->AttenuationSettings);
 Variable(Radio, TEXT("KnobTravel"), StationBuild::Real(), TEXT("0"));
 Declare(Radio, {Function});

 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(Radio, Function, Exec);
 auto* Delta = Entry(G)->CreateUserDefinedPin(TEXT("Steps"), StationBuild::Real(), EGPD_Output);
 Exec = Pin(Branch(G, Exec, Op(G, TEXT("Greater_DoubleDouble"), Delta, nullptr, TEXT("0.000001"))), TEXT("then"));
 Assign(G, Exec, TEXT("KnobTravel"), Clamp(G, Op(G, TEXT("Add_DoubleDouble"), V(G, TEXT("KnobTravel")), Delta), TEXT("0"), TEXT("2")));
 auto* Component = V(G, TEXT("KnobDetentAudio"));
 auto* Ready = And(G, Op(G, TEXT("GreaterEqual_DoubleDouble"), V(G, TEXT("KnobTravel")), nullptr, TEXT("1")),
  Not(G, StoryFinale::Arg(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), Component)));
 Exec = Pin(Branch(G, Exec, Ready), TEXT("then"));
 Assign(G, Exec, TEXT("KnobTravel"), Op(G, TEXT("Subtract_DoubleDouble"), V(G, TEXT("KnobTravel")), nullptr, TEXT("1")));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Play"), Component);
 BlueprintReadability::Layout(*G, true);
 Compile(Radio);

 struct FKnob { const TCHAR* FunctionName; const TCHAR* Value; const TCHAR* Scale; const TCHAR* Mode; };
 const FKnob Knobs[] = {
  {TEXT("ApplyFrequencyDrag"), TEXT("FineFrequencyKHz"), TEXT("0.4"), TEXT("1")},
  {TEXT("ApplyFilterDrag"), TEXT("Filter"), TEXT("55.56"), TEXT("2")},
  {TEXT("ApplyVolumeDrag"), TEXT("Volume"), TEXT("55.56"), TEXT("3")}
 };
 for (const auto& Knob : Knobs)
 {
  G = Graph(Radio, Knob.FunctionName);
  check(G);
  auto* Store = LatestShiftIntegration::FindStore(G, Knob.Value);
  auto* Value = Pin(Store, Knob.Value);
  check(Value->LinkedTo.Num() == 1);
  auto* Then = Pin(Store, TEXT("execute"));
  Exec = UnlinkInput(Then);
  auto* Active = Branch(G, Exec, Eq(G, V(G, TEXT("DragMode")), Knob.Mode));
  Exec = Pin(Active, TEXT("then"));
  auto* Movement = Abs(G, Op(G, TEXT("Subtract_DoubleDouble"), Value->LinkedTo[0], V(G, Knob.Value)));
  auto* Tick = CallTo(G, Exec, Radio, Function, Self(G));
  Link(Op(G, TEXT("Multiply_DoubleDouble"), Movement, nullptr, Knob.Scale), Pin(Tick, TEXT("Steps")));
  Link(Exec, Then);
  Link(Pin(Active, TEXT("else")), Then);
  BlueprintReadability::Layout(*G, true);
 }
 TArray<UEdGraph*> Graphs;
 Radio->GetAllGraphs(Graphs);
 for (auto* Graph : Graphs)
 {
  const auto Nodes = Graph->Nodes;
  for (auto Node : Nodes)
   if (auto* Existing = Cast<UK2Node_CallFunction>(Node))
    if (auto* Sound = Existing->FindPin(TEXT("Sound")); Sound && Sound->DefaultObject == Click)
    {
     auto* Start = Pin(Existing, TEXT("execute"));
     auto* Next = Pin(Existing, TEXT("then"));
     Exec = UnlinkInput(Start);
     const auto Tail = Next->LinkedTo;
     Next->BreakAllPinLinks();
     Assign(Graph, Exec, TEXT("KnobTravel"), nullptr, TEXT("0"));
     for (auto* End : Tail) Link(Exec, End);
     FBlueprintEditorUtils::RemoveNode(Radio, Existing, true);
     BlueprintReadability::Layout(*Graph, true);
    }
 }
 Compile(Radio);
 Save(Radio);
}

void MailGate(const FStoryAssets& S)
{
 constexpr auto NeedMail = TEXT("RequiresShutdownMail");
 if (Graph(S.Manager, NeedMail)) return;
 auto* Root = CastChecked<UCanvasPanel>(S.Menu->WidgetTree->RootWidget);
 auto* Prompt = TerminalIntegration::Label(S.Menu, Root, TEXT("ShutdownMailPrompt"),
  TEXT("Откройте почту и прочитайте приказ базы"), 17, 0, 0, 610, 50);
 Prompt->SetColorAndOpacity(FSlateColor(FLinearColor(.87, .91, .83, 1)));
 Prompt->SetJustification(ETextJustify::Right);
 Prompt->SetVisibility(ESlateVisibility::Collapsed);
 auto* PromptSlot = CastChecked<UCanvasPanelSlot>(Prompt->Slot);
 PromptSlot->SetAnchors(FAnchors(1, 0));
 PromptSlot->SetAlignment({1, 0});
 PromptSlot->SetPosition({-84, 39});
 PromptSlot->SetZOrder(76);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(S.Menu);
 Compile(S.Menu);
 Save(S.Menu);

 Declare(S.Manager, {NeedMail});
 UEdGraphPin* Exec = nullptr;
 auto* G = Reset(S.Manager, NeedMail, Exec);
 auto* Required = Branch(G, Exec, And(G, V(G, TEXT("FinaleReportClosed")), Not(G, V(G, TEXT("FinaleCompleted")))));
 auto Bool = Type(UEdGraphSchema_K2::PC_Boolean);
 InteractionRefactor::Return(G, Pin(Required, TEXT("else")), NeedMail, Bool, nullptr, TEXT("false"));
 Exec = Pin(Required, TEXT("then"));
 auto* Terminal = Actor(G, Exec, S.Monitor);
 auto* Present = Branch(G, Exec, Valid(G, Terminal));
 InteractionRefactor::Return(G, Pin(Present, TEXT("else")), NeedMail, Bool, nullptr, TEXT("true"));
 Exec = Pin(Present, TEXT("then"));
 auto* Read = CallTo(G, Exec, S.Monitor, TEXT("HasReadShutdownOrder"), Terminal);
 InteractionRefactor::Return(G, Exec, NeedMail, Bool, Not(G, Pin(Read, TEXT("ReturnValue"))));
 BlueprintReadability::Layout(*G, true);
 Compile(S.Manager);

 for (const auto* Name : {TEXT("FinalRadioPower"), TEXT("BeginFinale")})
 {
  G = Graph(S.Manager, Name);
  UEdGraphPin* Original = nullptr;
  Exec = After(Pin(Entry(G), TEXT("then")), Original);
  auto* Pending = CallTo(G, Exec, S.Manager, NeedMail, Self(G));
  Link(Pin(Branch(G, Exec, Pin(Pending, TEXT("ReturnValue"))), TEXT("else")), Original);
  BlueprintReadability::Layout(*G, true);
 }

 G = Graph(S.Radio, TEXT("TogglePower"));
 UEdGraphPin* Original = nullptr;
 Exec = After(Pin(Entry(G), TEXT("then")), Original);
 auto* Manager = Actor(G, Exec, S.Manager);
 auto* CanCheck = Branch(G, Exec, And(G, Valid(G, Manager), V(G, TEXT("Powered"))));
 Link(Pin(CanCheck, TEXT("else")), Original);
 Exec = Pin(CanCheck, TEXT("then"));
 auto* Pending = CallTo(G, Exec, S.Manager, NeedMail, Manager);
 Link(Pin(Branch(G, Exec, Pin(Pending, TEXT("ReturnValue"))), TEXT("else")), Original);
 BlueprintReadability::Layout(*G, true);
 Compile(S.Radio);
 Save(S.Radio);

 G = Graph(S.Manager, TEXT("RefreshMailBadge"));
 auto* EntryExec = Pin(Entry(G), TEXT("then"));
 Exec = After(EntryExec, Original);
 auto* Steps = Node<UK2Node_ExecutionSequence>(G);
 Steps->AllocateDefaultPins();
 Link(Exec, Pin(Steps, TEXT("execute")));
 Link(Steps->GetThenPinGivenIndex(0), Original);
 auto* View = V(G, TEXT("View"));
 Exec = Pin(Branch(G, Steps->GetThenPinGivenIndex(1), Valid(G, View)), TEXT("then"));
 Pending = CallTo(G, Exec, S.Manager, NeedMail, Self(G));
 auto* InRoom = And(G, V(G, TEXT("InGame")),
  Ext(G, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(G)));
 WidgetVisibility(G, Exec, Ext(G, S.Menu->GeneratedClass, TEXT("ShutdownMailPrompt"), View),
  And(G, InRoom, Pin(Pending, TEXT("ReturnValue"))), TEXT("HitTestInvisible"));
 BlueprintReadability::Layout(*G, true);
}

void Score(const FStoryAssets& S, USoundWave* Menu, USoundWave* Ending)
{
 StationSound::MenuLoop(S, Menu);
 if (StationBuild::SCS(S.Manager, TEXT("EndingMusic"))) return;
 auto* Music = StationSound::AddLoop(S.Manager, TEXT("EndingMusic"), Ending, .52f, false);
 Music->bIsUISound = true;
 Compile(S.Manager);

 auto* G = Graph(S.Manager, TEXT("BeginFinale"));
 auto* Start = Pin(LatestShiftIntegration::FindStore(G, TEXT("FinaleRunning")), TEXT("then"));
 UEdGraphPin* Original = nullptr;
 auto* Exec = After(Start, Original);
 auto* OnlyBad = Branch(G, Exec, Eq(G, V(G, TEXT("FinaleEnding")), TEXT("2")));
 Exec = Pin(OnlyBad, TEXT("then"));
 Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Play"), V(G, TEXT("EndingMusic")));
 Link(Exec, Original);
 Link(Pin(OnlyBad, TEXT("else")), Original);
 BlueprintReadability::Layout(*G, true);

 for (const auto* Function : {TEXT("ReturnMainMenu"), TEXT("ResetDeskExtras")})
 {
  G = Graph(S.Manager, Function);
  Exec = After(Pin(Entry(G), TEXT("then")), Original);
  Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("Stop"), V(G, TEXT("EndingMusic")));
  Link(Exec, Original);
  BlueprintReadability::Layout(*G, true);
 }
 G = Graph(S.Manager, TEXT("ApplyPreferences"));
 auto* MenuVolume = LatestShiftIntegration::FindCall(G, TEXT("SetVolumeMultiplier"));
 Exec = Pin(MenuVolume, TEXT("then"));
 const auto Tail = Exec->LinkedTo;
 Exec->BreakAllPinLinks();
 auto* Prefs = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_UserPreferences"));
 auto* Volume = Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), V(G, TEXT("Prefs")));
 auto* Apply = Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), V(G, TEXT("EndingMusic")));
 Link(Op(G, TEXT("Multiply_DoubleDouble"), Volume, nullptr, TEXT(".52")), Pin(Apply, TEXT("NewVolumeMultiplier")));
 for (auto* Next : Tail) Link(Exec, Next);
 BlueprintReadability::Layout(*G, true);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("StationDeliveryAudio="), Source));
 const FStoryAssets S;
 StationSettingsPolish::CassetteRack(S, FString());
 Compile(S.Menu);
 Save(S.Menu);
 StationFinish::RestCurve(TEXT("CV_StandOffset"), false);
 TerminalSpacing(S);
 RadioDetents(S, StationSound::Import(Source, TEXT("RadioTumbler"), false));
 MailGate(S);
 Score(S, StationSound::Import(Source, TEXT("MenuMusic"), true), StationSound::Import(Source, TEXT("FinaleMusic"), false));
 Compile(S.Manager);
 Save(S.Manager);
 UE_LOG(LogTemp, Display, TEXT("STATION DELIVERY COMPLETE"));
}
}
