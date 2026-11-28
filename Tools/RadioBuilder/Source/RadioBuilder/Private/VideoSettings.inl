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

UEdGraphPin* AsDouble(UEdGraph* G, UEdGraphPin* Int)
{
 auto* Convert = Call(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToDouble"));
 Link(Int, Pin(Convert, TEXT("InInt")));
 return Pin(Convert, TEXT("ReturnValue"));
}

void FitSlotLabels(UWidgetBlueprint* Menu)
{
 auto* Tree = Menu->WidgetTree.Get();
 for (int32 Index = 1; Index <= 3; ++Index)
 {
  const FString Name = FString::Printf(TEXT("Slot%d"), Index);
  auto* Button = CastChecked<UButton>(Tree->FindWidget(*Name));
  auto* Caption = CastChecked<UTextBlock>(Tree->FindWidget(*(Name + TEXT("_Text"))));
  Caption->SetAutoWrapText(false);
  FindFProperty<FFloatProperty>(Caption->GetClass(), TEXT("WrapTextAt"))->SetPropertyValue_InContainer(Caption, 0.f);
  Button->SetClipping(EWidgetClipping::ClipToBoundsAlways);
  if (Cast<UScaleBox>(Caption->GetParent())) continue;
  Caption->RemoveFromParent();
  auto* Fit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), *(Name + TEXT("_TextFit")));
  Fit->SetStretch(EStretch::ScaleToFit);
  Fit->SetStretchDirection(EStretchDirection::DownOnly);
  Fit->SetVisibility(ESlateVisibility::HitTestInvisible);
  Fit->SetContent(Caption);
  auto* FitSlot = CastChecked<UScaleBoxSlot>(Caption->Slot);
  FitSlot->SetHorizontalAlignment(HAlign_Left);
  FitSlot->SetVerticalAlignment(VAlign_Center);
  auto* Padding = CastChecked<UButtonSlot>(Button->AddChild(Fit));
  Padding->SetPadding(FMargin(18.f, 8.f));
  Padding->SetHorizontalAlignment(HAlign_Fill);
  Padding->SetVerticalAlignment(VAlign_Fill);
 }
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

void StyleCombo(UComboBoxString* Combo)
{
 const FSlateColor Text(FLinearColor(.88f, .93f, .98f));
 const FSlateColor Selected(FLinearColor(.95f, .99f, 1.f));
 const FSlateColorBrush Panel(FLinearColor(.028f, .045f, .070f));
 const FSlateColorBrush Hover(FLinearColor(.085f, .155f, .216f));
 const FSlateColorBrush Active(FLinearColor(.105f, .206f, .273f));
 Combo->ForegroundColor = Text;
 auto& Button = Combo->WidgetStyle.ComboButtonStyle;
 Button.SetMenuBorderBrush(Panel);
 Button.ButtonStyle.SetNormal(Panel).SetHovered(Hover).SetPressed(Active)
  .SetNormalForeground(Text).SetHoveredForeground(Selected).SetPressedForeground(Selected);
 Combo->ItemStyle.SetUseParentRowBrush(false)
  .SetEvenRowBackgroundBrush(Panel).SetOddRowBackgroundBrush(Panel)
  .SetEvenRowBackgroundHoveredBrush(Hover).SetOddRowBackgroundHoveredBrush(Hover)
  .SetActiveBrush(Active).SetActiveHoveredBrush(Active)
  .SetInactiveBrush(Active).SetInactiveHoveredBrush(Hover)
  .SetSelectorFocusedBrush(Active).SetTextColor(Text).SetSelectedTextColor(Selected);
}

void StylePublishedSettings(UWidgetBlueprint* Menu)
{
 auto* Tree = Menu->WidgetTree.Get();
 for (const auto* Name : {TEXT("VideoMode"), TEXT("VideoResolution"), TEXT("VideoAntialiasing")})
  if (auto* Combo = Cast<UComboBoxString>(Tree->FindWidget(Name))) StyleCombo(Combo);

 TArray<UWidget*> Widgets;
 Tree->GetAllWidgets(Widgets);
 for (auto* Widget : Widgets)
  if (auto* Caption = Cast<UTextBlock>(Widget))
  {
   const FString Text = Caption->GetText().ToString();
   if (Text == TEXT("Изменения применяются сразу") ||
       Text == TEXT("Звук и субтитры меняются сразу") ||
       Text == TEXT("Звук и субтитры применяются сразу"))
    Tree->RemoveWidget(Caption);
  }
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
  Combo->ContentPadding = FMargin(13, 5);
  Combo->MaxListHeight = 330.f;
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
 if (!Tree->FindWidget(TEXT("VideoFullscreenHint")))
 {
  auto* Hint = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VideoFullscreenHint"));
  auto Font = Template->Font;
  Font.Size = 24;
  Hint->SetFont(Font);
  Hint->SetColorAndOpacity(Template->ColorAndOpacity);
  Hint->SetText(FText::FromString(TEXT("В полном экране меняется разрешение 3D")));
  Place(Hint, {880, 852}, {830, 44});
 }
 FitSlotLabels(Menu);
 StylePublishedSettings(Menu);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Menu);
}

void Build()
{
 auto* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 auto* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 AddWidgets(Menu);
 Declare(Menu, {TEXT("SyncVideoSettings"), TEXT("ApplyVideoSettings"), TEXT("MigrateExclusiveFullscreen")});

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
  Def(WindowMode, TEXT("InFullscreenMode"), Fullscreen ? TEXT("WindowedFullscreen") : TEXT("Windowed"));
  auto* SetResolution = Flow(G, Path, SettingsClass, TEXT("SetScreenResolution"), Settings);
  auto* Resolution = Pin(SetResolution, TEXT("Resolution"));
  Schema->SplitPin(Resolution, false);
  check(Resolution->SubPins.Num() == 2);
  TArray<UEdGraphPin*> Pixels;
  for (int32 Axis = 0; Axis < 2; ++Axis)
  {
   auto* Convert = Call(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"));
   Link(Pin(Split, Axis == 0 ? TEXT("LeftS") : TEXT("RightS")), Pin(Convert, TEXT("InString")));
   Pixels.Add(Pin(Convert, TEXT("ReturnValue")));
   Link(Pixels.Last(), Resolution->SubPins[Axis]);
  }
  auto* Scale = Flow(G, Path, SettingsClass, TEXT("SetResolutionScaleValueEx"), Settings);
  if (Fullscreen)
  {
   // The window, pointer and UMG use desktop pixels. Only the 3D scene scales.
   auto* DesktopSize = GetValue(G, SettingsClass, TEXT("GetDesktopResolution"), Settings);
   Schema->SplitPin(DesktopSize, false);
   check(DesktopSize->SubPins.Num() == 2);
   auto* FitWidth = Op(G, TEXT("Divide_DoubleDouble"), AsDouble(G, Pixels[0]), AsDouble(G, DesktopSize->SubPins[0]));
   auto* FitHeight = Op(G, TEXT("Divide_DoubleDouble"), AsDouble(G, Pixels[1]), AsDouble(G, DesktopSize->SubPins[1]));
   auto* Percent = Op(G, TEXT("Multiply_DoubleDouble"), Op(G, TEXT("FMin"), FitWidth, FitHeight), nullptr, TEXT("100"));
   Link(Clamp(G, Percent, TEXT("25"), TEXT("100")), Pin(Scale, TEXT("NewScaleValue")));
  }
  else Def(Scale, TEXT("NewScaleValue"), TEXT("100"));
  auto* Apply = Flow(G, Path, SettingsClass, TEXT("ApplySettings"), Settings);
  Def(Apply, TEXT("bCheckForCommandLineOverrides"), TEXT("false"));
  Flow(G, Path, SettingsClass, TEXT("ConfirmVideoMode"), Settings);
  Flow(G, Path, SettingsClass, TEXT("SaveSettings"), Settings);
 }

 G = Reset(Menu, TEXT("MigrateExclusiveFullscreen"), Exec);
 Settings = Pin(Flow(G, Exec, SettingsClass, TEXT("GetGameUserSettings")), TEXT("ReturnValue"));
 Exec = Pin(Branch(G, Exec, Valid(G, Settings)), TEXT("then"));
 Mode = GetValue(G, SettingsClass, TEXT("GetFullscreenMode"), Settings);
 Exec = Pin(Branch(G, Exec, Op(G, TEXT("EqualEqual_ByteByte"), Mode, nullptr, TEXT("0"))), TEXT("then"));
 Invoke(Menu, G, Exec, TEXT("SyncVideoSettings"));
 Invoke(Menu, G, Exec, TEXT("ApplyVideoSettings"));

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
 G = Graph(Manager, TEXT("InitializeUI"));
 check(G);
 UK2Node_CallFunction* AddToViewport = nullptr;
 bool HasMigration = false;
 for (UEdGraphNode* N : G->Nodes)
  if (auto* Function = Cast<UK2Node_CallFunction>(N))
  {
   if (Function->GetFunctionName() == TEXT("AddToViewport")) AddToViewport = Function;
   HasMigration |= Function->GetFunctionName() == TEXT("MigrateExclusiveFullscreen");
  }
 if (!HasMigration)
 {
  check(AddToViewport);
  Exec = Pin(AddToViewport, TEXT("then"));
  const auto Linked = Exec->LinkedTo;
  Exec->BreakAllPinLinks();
  Flow(G, Exec, Menu->GeneratedClass, TEXT("MigrateExclusiveFullscreen"), V(G, TEXT("View")));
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
