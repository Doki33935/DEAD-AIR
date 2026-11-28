#include "K2Node_SwitchInteger.h"

namespace StationRelease {
using namespace StoryPilot;

void VaryKnobs(const FStoryAssets& S, const FString& Source)
{
 constexpr int32 Count = 6;
 TArray<USoundWave*> Clips;
 for (int32 Index = 0; Index < Count; ++Index)
 {
  const FString Name = FString::Printf(TEXT("RadioDetent%02d"), Index + 1);
  Clips.Add(StationSound::Import(Source, *Name, false));
 }
 auto* Radio = S.Radio;
 auto* Component = CastChecked<UAudioComponent>(StationBuild::SCS(Radio, TEXT("KnobDetentAudio"))->ComponentTemplate);
 Component->SetSound(Clips[0]);
 if (!FindFProperty<FIntProperty>(Radio->SkeletonGeneratedClass, TEXT("LastKnobDetent")))
 {
  Variable(Radio, TEXT("LastKnobDetent"), Type(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
  Compile(Radio);
  auto* G = Graph(Radio, TEXT("PlayKnobDetent"));
  auto* Play = LatestShiftIntegration::FindCall(G, TEXT("Play"));
  auto* PlayInput = Pin(Play, TEXT("execute"));
  auto* Exec = UnlinkInput(PlayInput);
  auto* Variant = Call(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"));
  Def(Variant, TEXT("Min"), TEXT("1"));
  Def(Variant, TEXT("Max"), *FString::FromInt(Count - 1));
  auto* Shift = Op(G, TEXT("Add_IntInt"), V(G, TEXT("LastKnobDetent")), Pin(Variant, TEXT("ReturnValue")));
  Assign(G, Exec, TEXT("LastKnobDetent"), Op(G, TEXT("Percent_IntInt"), Shift, nullptr, *FString::FromInt(Count)));
  auto* Choose = Node<UK2Node_SwitchInteger>(G);
  Choose->StartIndex = 0;
  Choose->AllocateDefaultPins();
  Link(Exec, Pin(Choose, TEXT("execute")));
  Link(V(G, TEXT("LastKnobDetent")), Pin(Choose, TEXT("Selection")));
  auto* Audio = V(G, TEXT("KnobDetentAudio"));
  for (int32 Index = 0; Index < Count; ++Index)
  {
   const FString Port = FString::FromInt(Index);
   if (!Choose->FindPin(*Port)) Choose->AddPinToSwitchNode();
   Exec = Pin(Choose, *Port);
   Pin(Flow(G, Exec, UAudioComponent::StaticClass(), TEXT("SetSound"), Audio), TEXT("NewSound"))->DefaultObject = Clips[Index];
   Link(Exec, PlayInput);
  }
  BlueprintReadability::Layout(*G, true);
 }
 Compile(Radio);
 Save(Radio);
}

void Apply()
{
 FString Art, Audio;
 check(FParse::Value(FCommandLine::Get(), TEXT("StationReleaseArt="), Art));
 check(FParse::Value(FCommandLine::Get(), TEXT("StationReleaseAudio="), Audio));
 const FStoryAssets S;
 StationSettingsPolish::CassetteRack(S, Art);
 Compile(S.Menu);
 Save(S.Menu);
 VaryKnobs(S, Audio);
 StationSettingsPolish::DimRoom();
 UE_LOG(LogTemp, Display, TEXT("STATION RELEASE COMPLETE"));
}
}
