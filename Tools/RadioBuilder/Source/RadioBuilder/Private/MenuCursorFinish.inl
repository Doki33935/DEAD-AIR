namespace MenuCursorFinish {
using namespace ReceiverUpgrade;

UCanvasPanelSlot* Slot(UWidgetTree* Tree, const TCHAR* Name)
{
 return CastChecked<UCanvasPanelSlot>(Tree->FindWidget(Name)->Slot);
}

void SetRect(UCanvasPanelSlot* Layout, FVector2D Origin, FVector2D Size)
{
 Layout->SetPosition(Origin);
 Layout->SetSize(Size);
}

void CenterFrame(UScaleBox* Frame)
{
 auto* Layout = CastChecked<UScaleBoxSlot>(Frame->GetContentSlot());
 Layout->SetHorizontalAlignment(HAlign_Center);
 Layout->SetVerticalAlignment(VAlign_Center);
}

void BuildMenu()
{
 auto* Menu = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/WBP_StationMenu"));
 UWidgetTree* Tree = Menu->WidgetTree;
 auto* Viewport = CastChecked<UCanvasPanel>(Tree->RootWidget);
 auto* Modal = CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("Modal")));
 if (Modal->GetParent() != Viewport)
 {
  Modal->RemoveFromParent();
  InstrumentPresentation::FillCanvas(Viewport, Modal, 3);
  auto* Content = InstrumentPresentation::MenuFrame(Tree, Modal, TEXT("DialogContent"), EStretch::ScaleToFit, 4);
  for (const auto* Name : {TEXT("DialogTitleText"), TEXT("Confirm"), TEXT("Cancel")})
   InstrumentPresentation::MoveCanvasChild(Content, Tree->FindWidget(Name));
 }
 auto* DialogContent = Tree->FindWidget(TEXT("DialogContent"));
 CenterFrame(CastChecked<UScaleBox>(DialogContent->GetParent()->GetParent()));
 for (const auto* Name : {TEXT("ModalBlocker"), TEXT("ModalDim")})
 {
  auto* Layout = Slot(Tree, Name);
  Layout->SetAnchors(FAnchors(0, 0, 1, 1));
  Layout->SetOffsets(FMargin(0));
 }
 auto* Strip = Slot(Tree, TEXT("ModalStrip"));
 Strip->SetAnchors(FAnchors(0, .3055556, 1, .6944444));
 Strip->SetOffsets(FMargin(0));
 auto* Title = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("DialogTitleText")));
 auto DialogFont = Title->Font;
 DialogFont.Size = 64;
 Title->SetFont(DialogFont);
 Title->SetJustification(ETextJustify::Center);
 Title->SetAutoWrapText(false);
 FindFProperty<FFloatProperty>(Title->GetClass(), TEXT("WrapTextAt"))->SetPropertyValue_InContainer(Title, 1480.f);
 SetRect(Slot(Tree, TEXT("DialogTitleText")), {150, 366}, {1620, 240});
 SetRect(Slot(Tree, TEXT("Confirm")), {488, 624}, {450, 90});
 SetRect(Slot(Tree, TEXT("Cancel")), {982, 624}, {450, 90});

 auto* Pages = CastChecked<UWidgetSwitcher>(Tree->FindWidget(TEXT("Pages")));
 CenterFrame(CastChecked<UScaleBox>(Pages->GetChildAt(1)));
 auto* Panel = CastChecked<UImage>(Tree->FindWidget(TEXT("Panel_1")));
 Panel->SetBrushTintColor(FSlateColor(FLinearColor(.018f, .028f, .046f, .97f)));
 SetRect(Slot(Tree, TEXT("Panel_1")), {620, 127}, {680, 826});
 auto* PauseTitle = CastChecked<UTextBlock>(Tree->FindWidget(TEXT("PauseTitle")));
 PauseTitle->SetText(FText::FromString(TEXT("Пауза")));
 PauseTitle->SetJustification(ETextJustify::Center);
 SetRect(Slot(Tree, TEXT("PauseTitle")), {660, 172}, {600, 100});
 int32 RowY = 294;
 for (const auto* Name : {TEXT("PauseResume"), TEXT("PauseSave"), TEXT("PauseLoad"),
                          TEXT("PauseSettings"), TEXT("PauseMain"), TEXT("PauseExit")})
 {
  auto* Button = CastChecked<UButton>(Tree->FindWidget(Name));
  auto* Content = CastChecked<UTextBlock>(Button->GetContent());
  Content->SetJustification(ETextJustify::Center);
  CastChecked<UButtonSlot>(Content->Slot)->SetHorizontalAlignment(HAlign_Center);
  SetRect(Slot(Tree, Name), {668., double(RowY)}, {584, 86});
  RowY += 96;
 }
 auto* Subtitles = Slot(Tree, TEXT("SubtitleOption"));
 auto* Checkbox = Slot(Tree, TEXT("SubtitlesCheck"));
 const auto OldCheck = Checkbox->GetPosition();
 Checkbox->SetPosition({OldCheck.X, Subtitles->GetPosition().Y + (Subtitles->GetSize().Y - Checkbox->GetSize().Y) * .5});

 auto* Backdrop = Tree->FindWidget(TEXT("MenuCoverArt"));
 auto* Shade = Cast<UImage>(Tree->FindWidget(TEXT("PauseShade")));
 if (!Shade)
 {
  Shade = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PauseShade"));
  Shade->SetColorAndOpacity(FLinearColor(0, 0, 0, .48f));
  Shade->SetVisibility(ESlateVisibility::Collapsed);
  InstrumentPresentation::FillCanvas(CastChecked<UCanvasPanel>(Pages->GetParent()), Shade, 0);
 }
 Backdrop->bIsVariable = true;
 Shade->bIsVariable = true;
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Menu);
 Compile(Menu);
 DeskControlsFinish::SaveAsset(Menu);

 auto* Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/BP_MenuManager"));
 UEdGraphPin* Exec;
 auto* G = Reset(Manager, TEXT("ShowMenuCursor"), Exec);
 auto* Player = PC(G);
 auto* Pause = Branch(G, Exec, V(G, TEXT("InGame")));
 for (const bool InGame : {true, false})
 {
  auto* Path = Pin(Pause, InGame ? TEXT("then") : TEXT("else"));
  auto SetLayer = [&](const TCHAR* Name, const TCHAR* Visibility)
  {
   auto* Widget = Ext(G, Menu->GeneratedClass, Name, V(G, TEXT("View")));
   Def(Flow(G, Path, UWidget::StaticClass(), TEXT("SetVisibility"), Widget), TEXT("InVisibility"), Visibility);
  };
  SetLayer(TEXT("MenuCoverArt"), InGame ? TEXT("Collapsed") : TEXT("HitTestInvisible"));
  SetLayer(TEXT("PauseShade"), InGame ? TEXT("HitTestInvisible") : TEXT("Collapsed"));
  auto* Hidden = Op(G, TEXT("Not_PreBool"), Ext(G, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), Player));
  Path = Pin(Branch(G, Path, Hidden), TEXT("then"));
  MenuBuild::Put(G, Path, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), Player, nullptr, TEXT("true"));
  auto* Input = Flow(G, Path, UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"));
  Link(Player, Pin(Input, TEXT("PlayerController")));
  Def(Input, TEXT("InMouseLockMode"), TEXT("DoNotLock"));
  Def(Input, TEXT("bHideCursorDuringCapture"), TEXT("false"));
 }
 Compile(Manager);
 DeskControlsFinish::SaveAsset(Manager);
}

void BuildCamera()
{
 auto* Rig = LoadObject<UBlueprint>(nullptr, TEXT("/Game/StationIntegration/BP_DeskWorkstationRig"));
 Variable(Rig, TEXT("LookFractionX"), StationBuild::Real(), TEXT("0.5"));
 Variable(Rig, TEXT("LookFractionY"), StationBuild::Real(), TEXT("0.5"));
 Declare(Rig, {TEXT("SampleMouseLook")});
 UEdGraphPin* Exec;
 auto* Sample = Reset(Rig, TEXT("SampleMouseLook"), Exec);
 auto* Desk = Op(Sample, TEXT("EqualEqual_IntInt"), V(Sample, TEXT("CameraMode")), nullptr, TEXT("0"));
 auto* Stable = Op(Sample, TEXT("Not_PreBool"), V(Sample, TEXT("Transitioning")));
 auto* Playing = Ext(Sample, APlayerController::StaticClass(), TEXT("bEnableClickEvents"), PC(Sample));
 auto* Ready = Op(Sample, TEXT("BooleanAND"), Op(Sample, TEXT("BooleanAND"), Desk, Stable), Playing);
 Exec = Pin(Branch(Sample, Exec, Ready), TEXT("then"));
 auto* Delta = Flow(Sample, Exec, APlayerController::StaticClass(), TEXT("GetInputMouseDelta"), PC(Sample));
 auto Integrate = [&](const TCHAR* Axis, const TCHAR* Output, const TCHAR* Sensitivity)
 {
  auto* Change = Op(Sample, TEXT("Multiply_DoubleDouble"), Pin(Delta, Output), nullptr, Sensitivity);
  auto* Value = Clamp(Sample, Op(Sample, TEXT("Add_DoubleDouble"), V(Sample, Axis), Change), TEXT("0"), TEXT("1"));
  Assign(Sample, Exec, Axis, Value);
 };
 // GetInputMouseDelta applies the 0.07 axis sensitivity in DefaultInput.ini.
 Integrate(TEXT("LookFractionX"), TEXT("DeltaX"), TEXT("0.02143"));
 Integrate(TEXT("LookFractionY"), TEXT("DeltaY"), TEXT("-0.02143"));

 auto* ResetView = Graph(Rig, TEXT("ResetRoomTurn"));
 Exec = Pin(Entry(ResetView), TEXT("then"));
 if (CastChecked<UK2Node_VariableSet>(Exec->LinkedTo[0]->GetOwningNode())->GetVarName() != TEXT("LookFractionX"))
 {
  const auto Downstream = Exec->LinkedTo;
  Exec->BreakAllPinLinks();
  Assign(ResetView, Exec, TEXT("LookFractionX"), nullptr, TEXT("0.5"));
  Assign(ResetView, Exec, TEXT("LookFractionY"), nullptr, TEXT("0.5"));
  for (auto* Next : Downstream) Link(Exec, Next);
 }

 for (auto* Name : {TEXT("UpdateDeskLook"), TEXT("UpdateRoomTurn")})
 {
  auto* G = Graph(Rig, Name);
  UK2Node_CallFunction* Cursor = nullptr;
  UK2Node_CallFunction* Size = nullptr;
  for (auto Node : G->Nodes)
  {
   auto* Func = Cast<UK2Node_CallFunction>(Node);
   if (!Func) continue;
   if (Func->GetFunctionName() == TEXT("GetMousePosition")) Cursor = Func;
   if (Func->GetFunctionName() == TEXT("GetViewportSize")) Size = Func;
  }
  if (!Cursor) continue;
  check(Size);
  auto ReplaceAxis = [&](const TCHAR* Old, const TCHAR* Axis, const TCHAR* Dimension)
  {
   auto* Out = Pin(Cursor, Old);
   const auto Users = Out->LinkedTo;
   if (Users.IsEmpty()) return;
   Out->BreakAllPinLinks();
   auto* Convert = Call(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToDouble"));
   Link(Pin(Size, Dimension), Pin(Convert, TEXT("InInt")));
   auto* Coordinate = Op(G, TEXT("Multiply_DoubleDouble"), V(G, Axis), Pin(Convert, TEXT("ReturnValue")));
   for (auto* User : Users) Link(Coordinate, User);
  };
  ReplaceAxis(TEXT("LocationX"), TEXT("LookFractionX"), TEXT("SizeX"));
  ReplaceAxis(TEXT("LocationY"), TEXT("LookFractionY"), TEXT("SizeY"));
  TArray<UEdGraphPin*> Previous, Next;
  if (auto* Input = Cursor->FindPin(TEXT("execute")))
  {
   Previous = Input->LinkedTo;
   Next = Pin(Cursor, TEXT("then"))->LinkedTo;
  }
  auto* Available = Pin(Cursor, TEXT("ReturnValue"));
  const auto AvailabilityTests = Available->LinkedTo;
  FBlueprintEditorUtils::RemoveNode(Rig, Cursor, true);
  for (auto* User : AvailabilityTests) Schema->TrySetDefaultValue(*User, TEXT("true"));
  for (auto* EntryPin : Previous)
   for (auto* NextPin : Next) Link(EntryPin, NextPin);
  if (G->GetFName() == TEXT("UpdateDeskLook")) Append(Rig, G, TEXT("SampleMouseLook"));
 }
 Compile(Rig);
 DeskControlsFinish::SaveAsset(Rig);
 auto* Controller = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_OperatorController"));
 InteractionRefactor::CameraRig = Rig;
 InteractionRefactor::CursorModes(Controller);
 Compile(Controller);
 DeskControlsFinish::SaveAsset(Controller);
}

void BuildTerminal()
{
 auto* Screen = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/WBP_Screen"));
 UWidgetTree* Tree = Screen->WidgetTree;
 for (const auto* Name : {TEXT("Mail"), TEXT("Journal"), TEXT("Records")})
 {
  const FString Icon(Name);
  auto* Hit = Slot(Tree, *(Icon + TEXT("Icon")));
  const auto Origin = Hit->GetPosition();
  const FVector2D Padding(10, 8);
  // The wider invisible button includes the artwork and its native text label.
  if (Hit->GetSize().X < 170)
  {
   SetRect(Hit, Origin - Padding, {170, 161});
   for (const auto* Role : {TEXT("Image"), TEXT("Caption")})
   {
    auto* Visual = Slot(Tree, *(Icon + Role));
    Visual->SetPosition(Visual->GetPosition() + Padding);
   }
  }
  Tree->FindWidget(*(Icon + TEXT("IconCanvas")))->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
  for (const auto* Role : {TEXT("Image"), TEXT("Caption")})
   Tree->FindWidget(*(Icon + Role))->SetVisibility(ESlateVisibility::HitTestInvisible);
 }
 Compile(Screen);
 DeskControlsFinish::SaveAsset(Screen);
}

void BuildRadio()
{
 for (const auto* Role : {TEXT("Albedo"), TEXT("Normal"), TEXT("Roughness")})
 {
  auto* Texture = LoadObject<UTexture2D>(nullptr, *(FString(WinterPass::ArtistFolder) + TEXT("T_Radio") + Role));
  check(Texture);
  Texture->Filter = TF_Default;
  Texture->LODBias = 0;
  Texture->NeverStream = true;
  Texture->PostEditChange();
  DeskControlsFinish::SaveAsset(Texture);
  UE_LOG(LogTemp, Display, TEXT("RADIO MAP %s %dx%d"), Role, Texture->GetSizeX(), Texture->GetSizeY());
 }
 auto* Knobs = LoadObject<UMaterial>(nullptr, TEXT("/Game/RoomArt/ArtistFinish/M_RadioKnobsArtist"));
 check(Knobs);
 auto* Roughness = CastChecked<UMaterialExpressionCustom>(Knobs->Roughness.Expression);
 for (const auto& Input : Roughness->Inputs)
  if (Input.InputName == TEXT("Minimum")) CastChecked<UMaterialExpressionConstant>(Input.Input.Expression)->R = .49f;
 auto* Specular = Cast<UMaterialExpressionConstant>(Knobs->Specular.Expression);
 if (!Specular)
 {
  Specular = WinterPass::Number(Knobs, .32f);
  Knobs->Specular.Connect(0, Specular);
 }
 Specular->R = .32f;
 auto* Normal = Cast<UMaterialExpressionCustom>(Knobs->Normal.Expression);
 if (!Normal)
 {
  Normal = WinterPass::Expression<UMaterialExpressionCustom>(Knobs);
  Normal->OutputType = CMOT_Float3;
  Normal->Code = TEXT("return normalize(float3(Detail.xy * 0.65, Detail.z));");
  WinterPass::Input(Normal, TEXT("Detail"), Knobs->Normal.Expression);
  Knobs->Normal.Connect(0, Normal);
 }
 WinterPass::Finish(Knobs);

 for (const auto* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  bool Found = false;
  for (TActorIterator<APointLight> It(World); It; ++It)
  {
   if (It->GetActorLabel() != TEXT("ROOM — tiny desk lamp")) continue;
   UPointLightComponent* Bulb = It->PointLightComponent;
   Bulb->SetSourceRadius(2.6f);
   Bulb->SetSoftSourceRadius(1.8f);
   Bulb->SetShadowBias(.35f);
   Bulb->SetShadowSlopeBias(.38f);
   Bulb->MarkPackageDirty();
   Found = true;
   break;
  }
  check(Found);
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 }
}

void Build()
{
 BuildMenu();
 BuildCamera();
 BuildTerminal();
 BuildRadio();
 UE_LOG(LogTemp, Display, TEXT("MENU CURSOR FINISH COMPLETE"));
}
}
