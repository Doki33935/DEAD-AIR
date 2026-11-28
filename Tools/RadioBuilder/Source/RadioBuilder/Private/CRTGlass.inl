namespace CRTGlass {
using namespace ReceiverUpgrade;

UMaterial* BuildMaterial()
{
 auto* Display = LoadObject<UMaterial>(nullptr, TEXT("/Game/Computer/Art/M_CRTDisplay"));
 check(Display);
 UMaterialExpression* ExposureNode = Display->EmissiveColor.Expression;
 check(ExposureNode && ExposureNode->GetClass()->GetFName() == TEXT("MaterialExpressionEyeAdaptationInverse"));
 auto* Exposure = static_cast<UMaterialExpressionEyeAdaptationInverse*>(ExposureNode);
 auto* Glass = CastChecked<UMaterialExpressionCustom>(Exposure->LightValueInput.Expression);
 if (Display->BlendMode == BLEND_Masked && Glass->Inputs.ContainsByPredicate([](const FCustomInput& Input)
 {
  return Input.InputName == TEXT("Powered");
 })) return Display;

 auto* UV = WinterPass::Expression<UMaterialExpressionTextureCoordinate>(Display);
 auto* Power = WinterPass::Expression<UMaterialExpressionScalarParameter>(Display);
 Power->ParameterName = TEXT("CRTOn");
 Power->DefaultValue = 0.f;
 Glass->Description = TEXT("CRT screen and glass");
 Glass->Code = TEXT(R"shader(
float luma = dot(Color.rgb, float3(0.2126, 0.7152, 0.0722));
float3 picture = max(0.0, lerp(luma.xxx, Color.rgb, Chroma)) * Brightness;
float2 reflection = (UV - float2(0.31, 0.19)) * float2(1.8, 3.1);
float sheen = exp(-dot(reflection, reflection));
float3 glass = float3(0.003, 0.004, 0.005) + float3(0.009, 0.012, 0.015) * sheen;
return lerp(glass, picture + glass * 0.55, saturate(Powered));
)shader");
 WinterPass::Input(Glass, TEXT("UV"), UV);
 WinterPass::Input(Glass, TEXT("Powered"), Power);

 auto* Aperture = CastChecked<UMaterialExpressionCustom>(Display->Opacity.Expression);
 Aperture->Description = TEXT("Single rounded screen aperture");
 Aperture->Inputs.Reset();
 Aperture->Code = TEXT(R"shader(
float2 p = abs(UV - 0.5) * float2(960.0, 720.0) - float2(442.0, 322.0);
float edge = length(max(p, 0.0)) + min(max(p.x, p.y), 0.0) - 38.0;
return saturate(0.5 - edge / max(fwidth(edge), 1.0));
)shader");
 WinterPass::Input(Aperture, TEXT("UV"), UV);
 Display->Opacity.Expression = nullptr;
 Display->OpacityMask.Connect(0, Aperture);
 Display->BlendMode = BLEND_Masked;
 Display->OpacityMaskClipValue = .5f;
 WinterPass::Finish(Display);
 return Display;
}

void ScreenSurface(UWidgetComponent* Screen, UStaticMeshComponent* FormerBacking, UMaterial* Glass)
{
 Screen->Modify();
 Screen->SetBlendMode(EWidgetBlendMode::Masked);
 Screen->SetMaterial(0, Glass);
 Screen->SetVisibility(true);
 Screen->SetManuallyRedraw(true);
 FormerBacking->Modify();
 FormerBacking->SetVisibility(false);
 FormerBacking->SetStaticMesh(nullptr);
}

void PowerGraph(UBlueprint* Monitor)
{
 constexpr auto Hook = TEXT("UpdateCRTGlass");
 Declare(Monitor, {Hook});
 UEdGraphPin* Exec;
 auto* Update = Reset(Monitor, Hook, Exec);
 auto* Screen = V(Update, TEXT("Actor_widget"));
 auto* On = V(Update, TEXT("Powered"));
 auto* Redraw = Flow(Update, Exec, UWidgetComponent::StaticClass(), TEXT("SetManuallyRedraw"), Screen);
 Link(Op(Update, TEXT("Not_PreBool"), On), Pin(Redraw, TEXT("bUseManualRedraw")));
 auto* GetMaterial = Flow(Update, Exec, UWidgetComponent::StaticClass(), TEXT("GetMaterialInstance"), Screen);
 auto* MID = Pin(GetMaterial, TEXT("ReturnValue"));
 Exec = Pin(Branch(Update, Exec, Valid(Update, MID)), TEXT("then"));
 auto* Set = Flow(Update, Exec, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), MID);
 Def(Set, TEXT("ParameterName"), TEXT("CRTOn"));
 Link(Select(Update, On, Scalar(Update, TEXT("1"))), Pin(Set, TEXT("Value")));
 Flow(Update, Exec, UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"), Screen);

 auto* Apply = Graph(Monitor, TEXT("ApplyPowerState"));
 UK2Node_CallFunction* Visibility = nullptr;
 bool AlreadyLinked = false;
 for (auto Node : Apply->Nodes)
 {
  auto* CallNode = Cast<UK2Node_CallFunction>(Node);
  if (!CallNode) continue;
  if (CallNode->GetFunctionName() == Hook) AlreadyLinked = true;
  if (CallNode->GetFunctionName() != TEXT("SetVisibility")) continue;
  const auto& Targets = Pin(CallNode, TEXT("self"))->LinkedTo;
  if (Targets.Num() != 1) continue;
  auto* Target = Cast<UK2Node_VariableGet>(Targets[0]->GetOwningNode());
  if (Target && Target->GetVarName() == TEXT("Actor_widget")) Visibility = CallNode;
 }
 check(Visibility);
 Pin(Visibility, TEXT("bNewVisibility"))->BreakAllPinLinks();
 Def(Visibility, TEXT("bNewVisibility"), TEXT("true"));
 if (!AlreadyLinked) AfterNode(Monitor, Apply, Visibility, Hook);
 Compile(Monitor);
 DeskControlsFinish::SaveAsset(Monitor);
}

void Build()
{
 auto* Material = BuildMaterial();
 auto* Monitor = LoadObject<UBlueprint>(nullptr, TEXT("/Game/My_content/BPS/Monitor/BP_Monitor"));
 auto Component = [Monitor](const TCHAR* Name) { return StationBuild::SCS(Monitor, Name)->ComponentTemplate.Get(); };
 ScreenSurface(CastChecked<UWidgetComponent>(Component(TEXT("Actor_widget"))),
               CastChecked<UStaticMeshComponent>(Component(TEXT("ScreenBlack"))), Material);
 PowerGraph(Monitor);
 TerminalLook::Build();
 for (const auto* Path : {TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* World = GEditor->GetEditorWorldContext().World();
  auto* Actor = InteractionAccess::Find(World, TEXT("BP_Monitor_C"));
  auto* Screen = CastChecked<UWidgetComponent>(MenuVerify::Obj(Actor, TEXT("Actor_widget")));
  auto* Backing = CastChecked<UStaticMeshComponent>(MenuVerify::Obj(Actor, TEXT("ScreenBlack")));
  ScreenSurface(Screen, Backing, Material);
  check(FEditorFileUtils::SaveLevel(World->PersistentLevel));
 }
 UE_LOG(LogTemp, Display, TEXT("CRT GLASS FINISH COMPLETE"));
}
}
