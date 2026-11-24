#include "Components/ComboBoxString.h"
#include "Brushes/SlateColorBrush.h"
#include "GameFramework/GameUserSettings.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_MacroInstance.h"

namespace VideoSettings {
using namespace ReceiverUpgrade;
using MenuBuild::Join;

UEdGraphPin* GetValue(UEdGraph* Graph, UClass* Class, const TCHAR* Name, UEdGraphPin* Object)
{
 auto* Node = Call(Graph, Class, Name);
 Link(Object, Pin(Node, TEXT("self")));
 return Pin(Node, TEXT("ReturnValue"));
}

void ConnectSelection(UEdGraph* Graph, UEdGraphPin*& Exec, const TCHAR* Name, UEdGraphPin* Value)
{
 auto* Select = Flow(Graph, Exec, UComboBoxString::StaticClass(), TEXT("SetSelectedOption"), V(Graph, Name));
 Link(Value, Pin(Select, TEXT("Option")));
}

UEdGraphPin* ResolutionText(UEdGraph* G, UEdGraphPin* Point)
{
 Schema->SplitPin(Point, false);
 check(Point->SubPins.Num() == 2);
 auto* X = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 auto* Y = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
 Link(Point->SubPins[0], Pin(X, TEXT("InInt")));
 Link(Point->SubPins[1], Pin(Y, TEXT("InInt")));
 return Join(G, Join(G, Pin(X, TEXT("ReturnValue")), nullptr, TEXT("×")), Pin(Y, TEXT("ReturnValue")));
}

void AddResolution(UEdGraph* G, UEdGraphPin*& Exec, UEdGraphPin* Option)
{
 auto* Choices = V(G, TEXT("VideoResolution"));
 auto* Find = Flow(G, Exec, UComboBoxString::StaticClass(), TEXT("FindOptionIndex"), Choices);
 Link(Option, Pin(Find, TEXT("Option")));
 auto* Select = Node<UK2Node_ExecutionSequence>(G);
 Select->AllocateDefaultPins();
 Link(Exec, Pin(Select, TEXT("execute")));
 auto* Missing = Branch(G, Select->GetThenPinGivenIndex(0),
   Op(G, TEXT("Less_IntInt"), Pin(Find, TEXT("ReturnValue")), nullptr, TEXT("0")));
 auto* AddPath = Pin(Missing, TEXT("then"));
 auto* Add = Flow(G, AddPath, UComboBoxString::StaticClass(), TEXT("AddOption"), Choices);
 Link(Option, Pin(Add, TEXT("Option")));
 Exec = Select->GetThenPinGivenIndex(1);
}

void AddWidgets(UWidgetBlueprint* Menu)
{
 auto* Tree = Menu->WidgetTree.Get();
 auto* Back = CastChecked<UButton>(Tree->FindWidget(TEXT("SettingsBack")));
 auto* Canvas = CastChecked<UCanvasPanel>(Back->GetParent());
 auto* Template = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("SubtitleOption")));
 auto Place = [&](UWidget* Widget, FVector2D Origin, FVector2D Size)
 {
  MenuCursorFinish::SetRect(Canvas->AddChildToCanvas(Widget), Origin, Size);
 };
 for (const auto& Row : {TPair<const TCHAR*, const TCHAR*>(TEXT("VideoMode"), TEXT("Режим")),
                          {TEXT("VideoResolution"), TEXT("Разрешение")}})
 {
  const bool Mode = FCString::Strcmp(Row.Key, TEXT("VideoMode")) == 0;
  const double Y = Mode ? 552 : 664;
  auto Font = Template->Font;
  Font.Size = 34;
  const auto LabelName = FString(Row.Key) + TEXT("Label");
  auto* Label = Cast<UTextBlock>(Tree->FindWidget(*LabelName));
  if (!Label)
  {
   Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *LabelName);
   Place(Label, {845, Y + 7}, {325, 62});
  }
  Label->SetText(FText::FromString(Row.Value));
  Label->SetFont(Font);
  Label->SetColorAndOpacity(Template->ColorAndOpacity);
  auto* Combo = Cast<UComboBoxString>(Tree->FindWidget(Row.Key));
  if (!Combo)
  {
   Combo = Tree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), Row.Key);
   Place(Combo, {1175, Y}, {470, 68});
  }
  Combo->bIsVariable = true;
  Combo->Font = Font;
  Combo->ForegroundColor = FSlateColor(FLinearColor(.91, .94, .99));
  Combo->ContentPadding = FMargin(13, 5);
  Combo->MaxListHeight = 330.f;
  auto& Style = Combo->WidgetStyle.ComboButtonStyle;
  Style.ButtonStyle.SetNormal(FSlateColorBrush(FLinearColor(.042, .065, .105)));
  Style.ButtonStyle.SetHovered(FSlateColorBrush(FLinearColor(.077, .115, .172)));
  Style.ButtonStyle.SetPressed(FSlateColorBrush(FLinearColor(.1, .15, .22)));
  Style.SetMenuBorderBrush(FSlateColorBrush(FLinearColor(.042, .065, .105)));
 }
 if (!Tree->FindWidget(TEXT("VideoApply")))
 {
  auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("VideoApply"));
  Button->bIsVariable = true;
  Button->SetStyle(Back->WidgetStyle);
  auto* TextBlock = Tree->ConstructWidget<UTextBlock>();
  TextBlock->SetText(FText::FromString(TEXT("Применить экран")));
  auto Font = Template->Font;
  Font.Size = 34;
  TextBlock->SetFont(Font);
  TextBlock->SetColorAndOpacity(Template->ColorAndOpacity);
  Button->AddChild(TextBlock);
  Place(Button, {1160, 765}, {490, 72});
 }
 Tree->ForEachWidget([](UWidget* Widget)
 {
  if (auto* Caption = Cast<UTextBlock>(Widget))
   if (Caption->GetText().ToString() == TEXT("Изменения применяются сразу"))
    Caption->SetText(FText::FromString(TEXT("Звук и субтитры меняются сразу")));
 });
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Menu);
}

void Build()
{
 auto* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 auto* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 AddWidgets(Menu);
 Declare(Menu, {TEXT("SyncVideoSettings"), TEXT("ApplyVideoSettings")});

 const auto SettingsClass = UGameUserSettings::StaticClass();
 const auto ComboClass = UComboBoxString::StaticClass();
 UEdGraphPin* Exec;
 auto* G = Reset(Menu, TEXT("SyncVideoSettings"), Exec);
 auto* Settings = Pin(Flow(G, Exec, SettingsClass, TEXT("GetGameUserSettings")), TEXT("ReturnValue"));
 Exec = Pin(Branch(G, Exec, Valid(G, Settings)), TEXT("then"));
 auto* ModeOptions = V(G, TEXT("VideoMode"));
 Flow(G, Exec, ComboClass, TEXT("ClearOptions"), ModeOptions);
 for (const auto* Choice : {TEXT("Оконный"), TEXT("Полноэкранный")})
  Def(Flow(G, Exec, ComboClass, TEXT("AddOption"), ModeOptions), TEXT("Option"), Choice);
 auto* Mode = GetValue(G, SettingsClass, TEXT("GetFullscreenMode"), Settings);
 auto* ModeIsWindowed = Op(G, TEXT("EqualEqual_ByteByte"), Mode, nullptr, TEXT("2"));
 auto* PickMode = Call(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"));
 Def(PickMode, TEXT("A"), TEXT("0"));
 Def(PickMode, TEXT("B"), TEXT("1"));
 Link(ModeIsWindowed, Pin(PickMode, TEXT("bPickA")));
 auto* SelectMode = Flow(G, Exec, ComboClass, TEXT("SetSelectedIndex"), ModeOptions);
 Link(Pin(PickMode, TEXT("ReturnValue")), Pin(SelectMode, TEXT("Index")));
 Flow(G, Exec, ComboClass, TEXT("ClearOptions"), V(G, TEXT("VideoResolution")));
 auto* Desktop = ResolutionText(G, GetValue(G, SettingsClass, TEXT("GetDesktopResolution"), Settings));
 auto* Current = ResolutionText(G, GetValue(G, SettingsClass, TEXT("GetScreenResolution"), Settings));
 AddResolution(G, Exec, Current);
 AddResolution(G, Exec, Desktop);
 auto* Available = Flow(G, Exec, UKismetSystemLibrary::StaticClass(), TEXT("GetSupportedFullscreenResolutions"));
 auto* Macros = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
 check(Macros);
 auto* Each = Node<UK2Node_MacroInstance>(G);
 auto* ForEach = Macros->MacroGraphs.FindByPredicate([](const UEdGraph* Graph) {return Graph->GetFName() == TEXT("ForEachLoop");});
 check(ForEach);
 Each->SetMacroGraph(*ForEach);
 Each->AllocateDefaultPins();
 Link(Exec, Pin(Each, TEXT("Exec")));
 Link(Pin(Available, TEXT("Resolutions")), Pin(Each, TEXT("Array")));
 auto* Item = Pin(Each, TEXT("LoopBody"));
 auto* Point = Pin(Each, TEXT("Array Element"));
 AddResolution(G, Item, ResolutionText(G, Point));
 Exec = Pin(Each, TEXT("Completed"));
 ConnectSelection(G, Exec, TEXT("VideoResolution"), Current);

 G = Reset(Menu, TEXT("ApplyVideoSettings"), Exec);
 Settings = Pin(Flow(G, Exec, SettingsClass, TEXT("GetGameUserSettings")), TEXT("ReturnValue"));
 Exec = Pin(Branch(G, Exec, Valid(G, Settings)), TEXT("then"));
 auto* Selected = GetValue(G, ComboClass, TEXT("GetSelectedOption"), V(G, TEXT("VideoResolution")));
 auto* Split = Flow(G, Exec, UKismetStringLibrary::StaticClass(), TEXT("Split"));
 Link(Selected, Pin(Split, TEXT("SourceString")));
 Def(Split, TEXT("InStr"), TEXT("×"));
 Exec = Pin(Branch(G, Exec, Pin(Split, TEXT("ReturnValue"))), TEXT("then"));
 auto* Value = GetValue(G, ComboClass, TEXT("GetSelectedIndex"), V(G, TEXT("VideoMode")));
 auto* BranchMode = Branch(G, Exec, Op(G, TEXT("EqualEqual_IntInt"), Value, nullptr, TEXT("1")));
 for (const bool Fullscreen : {true, false})
 {
  auto* Path = Pin(BranchMode, Fullscreen ? TEXT("then") : TEXT("else"));
  auto* WindowMode = Flow(G, Path, SettingsClass, TEXT("SetFullscreenMode"), Settings);
  Def(WindowMode, TEXT("InFullscreenMode"), Fullscreen ? TEXT("Fullscreen") : TEXT("Windowed"));
  auto* SetResolution = Flow(G, Path, SettingsClass, TEXT("SetScreenResolution"), Settings);
  auto* Resolution = Pin(SetResolution, TEXT("Resolution"));
  Schema->SplitPin(Resolution, false);
  check(Resolution->SubPins.Num() == 2);
  for (int32 Axis = 0; Axis < 2; ++Axis)
  {
   auto* Convert = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"));
   Link(Pin(Split, Axis == 0 ? TEXT("LeftS") : TEXT("RightS")), Pin(Convert, TEXT("InString")));
   Link(Pin(Convert, TEXT("ReturnValue")), Resolution->SubPins[Axis]);
  }
  auto* Apply = Flow(G, Path, SettingsClass, TEXT("ApplyResolutionSettings"), Settings);
  Def(Apply, TEXT("bCheckForCommandLineOverrides"), TEXT("false"));
  Flow(G, Path, SettingsClass, TEXT("ConfirmVideoMode"), Settings);
  Flow(G, Path, SettingsClass, TEXT("SaveSettings"), Settings);
 }

 auto* EventGraph = Events(Menu);
 auto* Bound = EventGraph->Nodes.FindByPredicate([](const UEdGraphNode* N)
 {
  auto* Event = Cast<UK2Node_ComponentBoundEvent>(N);
  return Event && Event->ComponentPropertyName == TEXT("VideoApply");
 });
 if (!Bound)
 {
  auto* Click = Node<UK2Node_ComponentBoundEvent>(EventGraph);
  Click->InitializeComponentBoundEventParams(FindFProperty<FObjectProperty>(Menu->SkeletonGeneratedClass, TEXT("VideoApply")),
    FindFProperty<FMulticastDelegateProperty>(UButton::StaticClass(), TEXT("OnClicked")));
  Click->AllocateDefaultPins();
  auto* Out = Pin(Click, TEXT("then"));
  Invoke(Menu, EventGraph, Out, TEXT("ApplyVideoSettings"));
 }
 Compile(Menu);
 G = Graph(Manager, TEXT("OpenSettings"));
 check(G);
 if (!G->Nodes.ContainsByPredicate([](const UEdGraphNode* N)
 {
  const auto* CallNode = Cast<UK2Node_CallFunction>(N);
  return CallNode && CallNode->GetFunctionName() == TEXT("SyncVideoSettings");
 }))
 {
  auto* Start = Pin(Entry(G), TEXT("then"));
  const auto Linked = Start->LinkedTo;
  Start->BreakAllPinLinks();
  Exec = Start;
  Flow(G, Exec, Menu->GeneratedClass, TEXT("SyncVideoSettings"), V(G, TEXT("View")));
  for (auto* Next : Linked) Link(Exec, Next);
 }
 for (auto* BP : {static_cast<UBlueprint*>(Menu), Manager})
 {
  Compile(BP);
  DeskControlsFinish::SaveAsset(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("VIDEO SETTINGS SAVED"));
}
}
