namespace StationSoundRevision {
using namespace StoryPilot;

void EditAudio(const FString& Source, const TCHAR* Name)
{
 auto* Wave = Sound(Name);
 const float Duration = Wave->Duration;
 const auto Virtualization = Wave->VirtualizationMode;
 const float Volume = Wave->Volume;
 auto* Task = NewObject<UAssetImportTask>();
 Task->Filename = Source / (FString(TEXT("SW_")) + Name + TEXT(".wav"));
 Task->DestinationPath = TEXT("/Game/Story/Audio");
 Task->bAutomated = true;
 Task->bReplaceExisting = true;
 check(FPaths::FileExists(Task->Filename));
 FAssetToolsModule::GetModule().Get().ImportAssetTasks({Task});
 check(FMath::IsNearlyEqual(Wave->Duration, Duration, .025f));
 Wave->bLooping = false;
 Wave->Volume = Volume;
 Wave->VirtualizationMode = Virtualization;
 Wave->PostEditChange();
 Save(Wave);
}

void SOS(const FStoryAssets& S)
{
 constexpr auto Manual = TEXT("StorySOSManualRecording");
 constexpr auto ManualTake = TEXT("StorySOSRecordedByPlayer");
 Variable(S.Manager, Manual, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 for (auto* BP : {S.Manager, S.Checkpoint})
  Variable(BP, ManualTake, Type(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
 Compile(S.Checkpoint);
 Compile(S.Manager);

 auto* G = Graph(S.Manager, TEXT("ToggleStoryRecording"));
 auto* Guard = CastChecked<UK2Node_IfThenElse>(Pin(Entry(G), TEXT("then"))->LinkedTo[0]->GetOwningNode());
 auto* Condition = Pin(Guard, TEXT("Condition"));
 Link(And(G, UnlinkInput(Condition), Not(G, V(G, TEXT("StoryRecording")))), Condition);
 auto* Exec = Pin(Guard, TEXT("then"));
 auto* Obsolete = Exec->LinkedTo[0]->GetOwningNode();
 FBlueprintEditorUtils::RemoveNode(S.Manager, Obsolete, true);
 auto* Tuned = Branch(G, Exec, IsTuned(S, G, TEXT("153450")));
 Exec = Pin(Tuned, TEXT("then"));
 auto* Toggle = Branch(G, Exec, V(G, Manual));
 Exec = Pin(Toggle, TEXT("then"));
 Assign(G, Exec, Manual, nullptr, TEXT("false"));
 Notice(G, Exec, TEXT("Ручная запись остановлена."));
 Exec = Pin(Toggle, TEXT("else"));
 Assign(G, Exec, Manual, nullptr, TEXT("true"));
 Assign(G, Exec, TEXT("StorySource"), nullptr, TEXT("1"));
 Notice(G, Exec, TEXT("Запись эфира · 153,450 МГц"));
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("StartStationSOS"));
 StationLiveRevision::EditText(G, TEXT("Входящий SOS на 153,450 МГц. Идёт автоматическая запись."),
  TEXT("Входящий вызов · 153,450 МГц"));

 G = Graph(S.Manager, TEXT("WatchSOSArchive"));
 auto* Capture = LatestShiftIntegration::FindStore(G, TEXT("StorySOSCaptured"));
 auto* Archive = LatestShiftIntegration::FindCall(G, TEXT("ThoughtAfterSOS"));
 auto* Refresh = CastChecked<UK2Node_CallFunction>(Pin(Archive, TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 Obsolete = Pin(Refresh, TEXT("execute"))->LinkedTo[0]->GetOwningNode();
 FBlueprintEditorUtils::RemoveNode(S.Manager, Obsolete, true);
 Exec = Pin(Capture, TEXT("then"));
 Assign(G, Exec, ManualTake, V(G, Manual));
 Assign(G, Exec, Manual, nullptr, TEXT("false"));
 Assign(G, Exec, TEXT("StoryStatus"), Text(G, LabelChoice(G, V(G, ManualTake),
  TEXT("Вызов SOS записан."), TEXT("Входящий SOS сохранён автоматически."))));
 Link(Exec, Pin(Refresh, TEXT("execute")));
 auto* Restart = LatestShiftIntegration::FindCall(G, TEXT("SetStoryProgram"));
 UEdGraphPin* Tail = nullptr;
 Exec = After(Pin(Restart, TEXT("then")), Tail);
 Assign(G, Exec, Manual, nullptr, TEXT("false"));
 Link(Exec, Tail);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("RefreshStoryArchive"));
 for (auto Node : G->Nodes)
  if (auto* C = Cast<UK2Node_CallFunction>(Node); C && C->GetFunctionName() == TEXT("SelectString") &&
      Pin(C, TEXT("A"))->DefaultValue == TEXT("Стоп записи"))
  {
   auto* Input = Pin(C, TEXT("bPickA"));
   Link(Or(G, UnlinkInput(Input), V(G, Manual)), Input);
   break;
  }
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("CaptureDeskExtras"));
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* DataValid = Branch(G, Exec, Valid(G, V(G, TEXT("Data"))));
 Exec = Pin(DataValid, TEXT("then"));
 Put(G, Exec, S.Checkpoint->GeneratedClass, ManualTake, V(G, TEXT("Data")), V(G, ManualTake));
 Link(Exec, Tail);
 Link(Pin(DataValid, TEXT("else")), Tail);
 BlueprintReadability::Layout(*G, true);
 for (const auto* Name : {TEXT("ResetDeskExtras"), TEXT("RestoreWorkstation"), TEXT("WakeStory")})
 {
  G = Graph(S.Manager, Name);
  Exec = After(Pin(Entry(G), TEXT("then")), Tail);
  Assign(G, Exec, Manual, nullptr, TEXT("false"));
  if (FCString::Strcmp(Name, TEXT("WakeStory")))
  {
   const bool Restore = !FCString::Strcmp(Name, TEXT("RestoreWorkstation"));
   Assign(G, Exec, ManualTake, Restore ? Ext(G, S.Checkpoint->GeneratedClass, ManualTake, V(G, TEXT("Data"))) : nullptr,
    Restore ? nullptr : TEXT("false"));
  }
  Link(Exec, Tail);
  BlueprintReadability::Layout(*G, true);
 }
}

void SlotStyles(const FStoryAssets& S)
{
 auto* Tree = S.Menu->WidgetTree.Get();
 // Both source screens contain painted rows aligned to the original three-slot layout.
 // Keep the heading in the project's artwork and let the four live widgets draw every slot.
 constexpr double HeadingHeight = 193.0;
 for (const auto* Name : {TEXT("SlotArtwork"), TEXT("LoadArtwork")})
 {
  auto* Artwork = CastChecked<UImage>(Tree->FindWidget(Name));
  auto* Slot = CastChecked<UCanvasPanelSlot>(Artwork->Slot);
  Slot->SetAnchors(FAnchors(0, 0));
  Slot->SetAlignment(FVector2D::ZeroVector);
  MenuCursorFinish::SetRect(Slot, FVector2D::ZeroVector, FVector2D(1920.0, HeadingHeight));
  FSlateBrush Brush = Artwork->Brush;
  Brush.SetUVRegion(FBox2D(FVector2D::ZeroVector, FVector2D(1.0, HeadingHeight / 1080.0)));
  Artwork->SetBrush(Brush);
 }
 auto Style = [](FLinearColor Color) { return FSlateColorBrush(Color); };
 for (const auto* Name : {TEXT("SlotAuto"), TEXT("Slot1"), TEXT("Slot2"), TEXT("Slot3")})
 {
  auto* Button = CastChecked<UButton>(Tree->FindWidget(Name));
  FButtonStyle Surface = Button->WidgetStyle;
  Surface.SetNormal(Style(FLinearColor(.023f, .030f, .031f)));
  Surface.SetHovered(Style(FLinearColor(.041f, .056f, .054f)));
  Surface.SetPressed(Style(FLinearColor(.017f, .023f, .023f)));
  Surface.SetDisabled(Style(FLinearColor(.023f, .030f, .031f)));
  Button->SetColorAndOpacity(FLinearColor::White);
  Button->SetBackgroundColor(FLinearColor::White);
  Button->SetStyle(Surface);
 }
}

void AudioTransitions(const FStoryAssets& S, const FString& Source)
{
 auto* G = Events(S.Bed);
 auto* Fade = LatestShiftIntegration::FindCall(G, TEXT("StartCameraFade"));
 auto* Bed = StationSound::Import(Source, TEXT("BedSettle"), false);
 StationSound::PlayAfter(G, Fade, Bed, false);
 BlueprintReadability::Layout(*G, true);

 auto* Background = StationSound::Import(Source, TEXT("GameplayMusic"), true);
 Background->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
 Save(Background);
 auto* Ending = StationSound::Import(Source, TEXT("FinaleMusic"), true);
 Ending->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
 Save(Ending);

 G = Graph(S.Manager, TEXT("TrackFinaleTape"));
 const auto TapeNodes = G->Nodes;
 for (auto Node : TapeNodes)
  if (auto* Set = Cast<UK2Node_VariableSet>(Node); Set && Set->GetVarName() == TEXT("StoryStatus"))
  {
   auto* Input = Pin(Set, TEXT("execute"));
   auto* Exec = UnlinkInput(Input);
   const auto Next = Pin(Set, TEXT("then"))->LinkedTo;
   FBlueprintEditorUtils::RemoveNode(S.Manager, Set, true);
   for (auto* To : Next) Link(Exec, To);
   break;
  }
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("BeginFinale"));
 auto* BadPlay = LatestShiftIntegration::FindCall(G, TEXT("Play"));
 auto* Routes = CastChecked<UK2Node_IfThenElse>(Pin(BadPlay, TEXT("execute"))->LinkedTo[0]->GetOwningNode());
 UEdGraphPin* Tail = nullptr;
 auto* Exec = After(Pin(Routes, TEXT("else")), Tail);
 auto* Reading = V(G, TEXT("FinaleReadingMusic"));
 Pin(Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("SetSound"), Reading), TEXT("NewSound"))->DefaultObject = Background;
 auto* Prefs = LoadObject<UBlueprint>(nullptr, TEXT("/Game/UI/SG_UserPreferences"));
 auto* Level = Op(G, TEXT("Multiply_DoubleDouble"), Ext(G, Prefs->GeneratedClass, TEXT("MusicVolume"), V(G, TEXT("Prefs"))), nullptr, TEXT(".40"));
 auto* FadeIn = Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("FadeIn"), Reading);
 Def(FadeIn, TEXT("FadeInDuration"), TEXT("1.4"));
 Link(Level, Pin(FadeIn, TEXT("FadeVolumeLevel")));
 Link(Exec, Tail);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("PresentFinale"));
 auto* Running = LatestShiftIntegration::FindStore(G, TEXT("FinaleRunning"));
 auto* Thought = LatestShiftIntegration::FindStore(G, TEXT("StoryThoughtUntil"));
 auto* Start = Pin(Running, TEXT("then"));
 auto* Finish = Pin(Thought, TEXT("execute"));
 TArray<UEdGraphNode*> Pending{Start->LinkedTo[0]->GetOwningNode()};
 TSet<UEdGraphNode*> Obsolete;
 while (Pending.Num())
 {
  auto* Next = Pending.Pop();
  if (Next == Thought || Obsolete.Contains(Next)) continue;
  Obsolete.Add(Next);
  for (auto* Pin : Next->Pins)
   if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
    for (auto* Link : Pin->LinkedTo) Pending.Add(Link->GetOwningNode());
 }
 for (auto* Node : Obsolete) FBlueprintEditorUtils::RemoveNode(S.Manager, Node, true);
 Link(Start, Finish);
 BlueprintReadability::Layout(*G, true);

 G = Graph(S.Manager, TEXT("ReturnMainMenu"));
 Exec = After(Pin(Entry(G), TEXT("then")), Tail);
 auto* Completed = Branch(G, Exec, V(G, TEXT("FinaleCompleted")));
 Link(Pin(Completed, TEXT("else")), Tail);
 Exec = Pin(Completed, TEXT("then"));
 auto* Load = Flow(G, Exec, UGameplayStatics::StaticClass(), TEXT("OpenLevel"));
 Def(Load, TEXT("LevelName"), TEXT("/Game/UI/MainMenuMap"));
 BlueprintReadability::Layout(*G, true);
}

void Apply()
{
 FString Source;
 check(FParse::Value(FCommandLine::Get(), TEXT("SoundRevisionAudio="), Source));
 const FStoryAssets S;
 check(!Graph(S.Manager, TEXT("ToggleStoryRecording"))->Nodes.IsEmpty());
 EditAudio(Source, TEXT("ClimberSOS"));
 EditAudio(Source, TEXT("TapeT2"));
 SOS(S);
 UE_LOG(LogTemp, Display, TEXT("STATION SOUND REVISION SOS GRAPHS READY"));
 SlotStyles(S);
 UE_LOG(LogTemp, Display, TEXT("STATION SOUND REVISION SAVE UI READY"));
 AudioTransitions(S, Source);
 for (auto* BP : {S.Checkpoint, static_cast<UBlueprint*>(S.Menu), S.Bed, S.Manager})
 {
  Compile(BP);
  check(BP->Status != BS_Error);
  Save(BP);
 }
 UE_LOG(LogTemp, Display, TEXT("STATION SOUND REVISION COMPLETE"));
}

void ApplySaveMenu()
{
 const FStoryAssets S;
 SlotStyles(S);
 Compile(S.Menu);
 check(S.Menu->Status != BS_Error);
 Save(S.Menu);
 UE_LOG(LogTemp, Display, TEXT("STATION SOUND REVISION SAVE UI COMPLETE"));
}
}
