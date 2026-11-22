namespace MenuEdgeFinish {
using namespace TerminalIntegration;
void Build(){
 auto BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/UI/WBP_StationMenu"));check(BP);
 TArray<UWidget*> Widgets;BP->WidgetTree->GetAllWidgets(Widgets);
 for(auto W:Widgets){if(auto S=Cast<UScaleBox>(W))UE_LOG(LogTemp,Display,TEXT("MENU EDGE SCALE %s stretch=%d"),*S->GetName(),int(S->Stretch));if(auto I=Cast<UImage>(W))UE_LOG(LogTemp,Display,TEXT("MENU EDGE IMAGE %s resource=%s"),*I->GetName(),*GetPathNameSafe(I->Brush.GetResourceObject()));}
 auto Vignette=BP->WidgetTree->FindWidget(TEXT("MenuVignette"));check(Vignette);auto Root=CastChecked<UCanvasPanel>(Vignette->GetParent());const FString Path=TEXT("/Game/UI/Materials/M_MenuRightEdge");
 auto Mat=LoadObject<UMaterial>(nullptr,*Path);
 if(!Mat){Mat=NewObject<UMaterial>(CreatePackage(*Path),TEXT("M_MenuRightEdge"),RF_Public|RF_Standalone);FAssetRegistryModule::AssetCreated(Mat);Mat->MaterialDomain=MD_UI;Mat->BlendMode=BLEND_Translucent;
 auto UV=NewObject<UMaterialExpressionTextureCoordinate>(Mat);auto Mask=NewObject<UMaterialExpressionCustom>(Mat);Mask->Code=TEXT("return smoothstep(0.68,0.95,UV.x);");Mask->OutputType=CMOT_Float1;FCustomInput Input;Input.InputName=TEXT("UV");Input.Input.Expression=UV;Mask->Inputs.Add(Input);
 auto Black=NewObject<UMaterialExpressionConstant3Vector>(Mat);Black->Constant=FLinearColor::Black;Mat->Expressions.Append({UV,Mask,Black});Mat->EmissiveColor.Expression=Black;Mat->Opacity.Expression=Mask;Mat->PostEditChange();Save(Mat);}
 auto Edge=Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("MenuRightEdge")));if(!Edge)Edge=Widget<UImage>(BP,TEXT("MenuRightEdge"));Edge->SetBrushFromMaterial(Mat);Edge->SetVisibility(ESlateVisibility::HitTestInvisible);
 if(!Edge->Slot)Root->AddChild(Edge);auto Slot=CastChecked<UCanvasPanelSlot>(Edge->Slot);Slot->SetAnchors(FAnchors(0,0,1,1));Slot->SetOffsets(FMargin(0));
 auto Existing=CastChecked<UCanvasPanelSlot>(BP->WidgetTree->FindWidget(TEXT("MenuVignette"))->Slot);Slot->SetZOrder(Existing->GetZOrder()+1);
 auto Bindings=BP->Bindings;for(auto Binding:Bindings)if(Binding.ObjectName==TEXT("MenuVignette")){Binding.ObjectName=TEXT("MenuRightEdge");BP->Bindings.RemoveAll([](const FDelegateEditorBinding& B){return B.ObjectName==TEXT("MenuRightEdge");});BP->Bindings.Add(Binding);}
 Compile(BP);Save(BP);UE_LOG(LogTemp,Display,TEXT("MENU RIGHT EDGE COMPLETE"));
}
}
