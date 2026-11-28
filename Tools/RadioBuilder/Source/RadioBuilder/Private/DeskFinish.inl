// Final desk fixes are authored into Blueprint/UMG; this module is editor-only.
namespace DeskFinish {
using namespace TerminalIntegration;
void Build(){
 auto Radio=LoadObject<UBlueprint>(nullptr,TEXT("/Game/StationIntegration/BP_RadioIntegrated"));check(Radio);
 int Fixed=0;for(auto G:Radio->UbergraphPages)for(auto N:G->Nodes)if(auto C=Cast<UK2Node_CallFunction>(N))if(C->GetFunctionName()==TEXT("ProjectWorldLocationToScreen")){Def(C,TEXT("bPlayerViewportRelative"),TEXT("false"));Fixed++;}
 check(Fixed==3);Compile(Radio);Save(Radio);
 auto Menu=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/UI/WBP_StationMenu"));check(Menu);
 auto Text=CastChecked<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("MainNew_Text")));Text->SetAutoWrapText(false);FindFProperty<FFloatProperty>(Text->GetClass(),TEXT("WrapTextAt"))->SetPropertyValue_InContainer(Text,0);
 auto Button=CastChecked<UButton>(Menu->WidgetTree->FindWidget(TEXT("MainNew")));
 if(!Menu->WidgetTree->FindWidget(TEXT("NewGameFit"))){Text->RemoveFromParent();auto Fit=Menu->WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(),TEXT("NewGameFit"));Fit->SetStretch(EStretch::ScaleToFit);Fit->SetStretchDirection(EStretchDirection::DownOnly);Fit->SetContent(Text);Button->SetContent(Fit);}
 Compile(Menu);Save(Menu);
 Notes=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/My_content/BPS/blocknote_test_2/BP_Blocknote"));Notebook=LoadObject<UBlueprint>(nullptr,TEXT("/Game/Computer/BP_NotebookInstrument"));check(Notes&&Notebook);
 if(Graph(Notes,TEXT("TakeEraser")))return;
 Notes->WidgetTree->FindWidget(TEXT("ClearPage"))->SetVisibility(ESlateVisibility::Collapsed);Compile(Notes);Save(Notes);
 auto W=GEditor->GetEditorWorldContext().World();auto Actor=InteractionAccess::Find(W,TEXT("BP_NotebookInstrument_C"));check(Actor);
 auto Root=Notebook->SimpleConstructionScript->GetRootNodes()[0];auto Eraser=CastChecked<UStaticMeshComponent>(Part(Notebook,Root,TEXT("Eraser"),UStaticMeshComponent::StaticClass())->ComponentTemplate);
 Eraser->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/RoomArt/RetroDesk/Eraser")));check(Eraser->GetStaticMesh());InWorld(Eraser,Actor,FVector(461,330,89.68),FRotator(0,-12,0));Eraser->SetCollisionProfileName(TEXT("BlockAllDynamic"));
 Function(Notebook,TEXT("EraseNotebook"));Compile(Notebook);UEdGraphPin* X;auto G=Reset(Notebook,TEXT("EraseNotebook"),X);
 auto Gate=Branch(G,X,Op(G,TEXT("BooleanAND"),V(G,TEXT("ControlsEnabled")),Valid(G,V(G,TEXT("NotesWidget")))));X=Pin(Gate,TEXT("then"));Flow(G,X,Notes->GeneratedClass,TEXT("ClearDrawing"),V(G,TEXT("NotesWidget")));Flow(G,X,UWidgetComponent::StaticClass(),TEXT("RequestRenderUpdate"),V(G,TEXT("PaperWidget")));
 G=Events(Notebook);auto Nodes=G->Nodes;for(auto N:Nodes)if(auto E=Cast<UK2Node_ComponentBoundEvent>(N))if(E->ComponentPropertyName==TEXT("Eraser"))G->RemoveNode(E);
 X=Click(Notebook,TEXT("Eraser"),UPrimitiveComponent::StaticClass());Invoke(Notebook,G,X,TEXT("EraseNotebook"));Compile(Notebook);Save(Notebook);
 UE_LOG(LogTemp,Display,TEXT("DESK FINISH COMPLETE circular viewport coordinates, fullscreen menu, physical eraser"));
}
}
