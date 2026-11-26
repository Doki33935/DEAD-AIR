#include "EdGraphNode_Comment.h"
#include "Engine/LevelScriptBlueprint.h"

namespace BlueprintReadability {
using namespace ReceiverUpgrade;

void UpdateInteractionHint()
{
 auto* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Interaction/BP_OperatorController"));
 auto* G = Graph(BP, TEXT("SetHoveredInstrument"));
 bool Found = false;
 for (auto Node : G->Nodes)
  for (auto* P : Node->Pins)
   if (P->DefaultValue == TEXT("ЛКМ — приблизить") || P->DefaultValue == TEXT("ЛКМ - Приблизить"))
   {
    Schema->TrySetDefaultValue(*P, TEXT("ЛКМ - Приблизить"));
    Found = true;
   }
 check(Found);
 Compile(BP);
 DeskControlsFinish::SaveAsset(BP);
}

struct FLayoutNode
{
 UEdGraphNode* Node;
 TArray<int32> Neighbors;
 TArray<int32> Execution;
 TArray<int32> Readers;
 int32 Incoming = 0;
 int32 Column = INDEX_NONE;
 int32 Lane = INDEX_NONE;
 int32 Order = 0;
 bool bExec = false;
 bool bVisited = false;
 FIntPoint Size;
};

FIntPoint EstimateSize(const UEdGraphNode* Node)
{
 int32 Inputs = 0, Outputs = 0, InputWidth = 0, OutputWidth = 0;
 for (const auto* P : Node->Pins)
 {
  if (P->bHidden) continue;
  const int32 Label = P->PinFriendlyName.IsEmpty() ? P->PinName.ToString().Len() : P->PinFriendlyName.ToString().Len();
  if (P->Direction == EGPD_Input)
  {
   ++Inputs;
   const int32 DefaultLength = FMath::Max(P->DefaultValue.Len(), P->DefaultTextValue.ToString().Len());
   InputWidth = FMath::Max(InputWidth, Label + (P->LinkedTo.IsEmpty() ? FMath::Min(36, DefaultLength) : 0));
  }
  else
  {
   ++Outputs;
   OutputWidth = FMath::Max(OutputWidth, Label);
  }
 }
 const int32 Title = Node->GetNodeTitle(ENodeTitleType::ListView).ToString().Len();
 return FIntPoint(FMath::Max3(320, (InputWidth + OutputWidth) * 8 + 105, Title * 8 + 80),
                  FMath::Max(95, FMath::Max(Inputs, Outputs) * 27 + 72));
}

// Only defaults and connections from the loaded graph are compared. Layout
// deliberately touches node positions and comments, never pin data or wiring.
uint32 SemanticHash(const UEdGraph& G)
{
 uint32 Hash = 0;
 for (auto Node : G.Nodes)
 {
  Hash = HashCombine(Hash, GetTypeHash(Node->NodeGuid));
  for (const auto* P : Node->Pins)
  {
   Hash = HashCombine(Hash, GetTypeHash(P->PinId));
   Hash = HashCombine(Hash, GetTypeHash(P->DefaultValue));
   Hash = HashCombine(Hash, GetTypeHash(P->DefaultTextValue.ToString()));
   Hash = HashCombine(Hash, GetTypeHash(P->DefaultObject.Get()));
   for (const auto* Linked : P->LinkedTo)
    Hash = HashCombine(Hash, GetTypeHash(Linked->PinId));
  }
 }
 return Hash;
}

void ExplainEntry(UEdGraph& G)
{
 static const TMap<FName, FString> Notes = {
  {TEXT("FocusInstrument"), TEXT("Проверяет цель и запрашивает её камеру через интерфейс прибора.")},
  {TEXT("WatchCameraState"), TEXT("При смене режима обновляет курсор и доступ к кнопкам.")},
  {TEXT("UpdateDeskLook"), TEXT("Относительное движение мыши меняет поворот и наклон общего обзора.")},
  {TEXT("UpdateRoomTurn"), TEXT("Удержание взгляда на краю диапазона переводит камеру к кровати или обратно.")},
  {TEXT("HandlePauseKey"), TEXT("Esc открывает паузу, закрывает верхнее окно или возвращает в игру.")},
  {TEXT("ResumeGame"), TEXT("Закрывает меню и восстанавливает доступ к текущему прибору.")},
  {TEXT("CaptureAndSave"), TEXT("Собирает состояние сеанса и записывает выбранный слот.")},
  {TEXT("ApplyCheckpoint"), TEXT("Восстанавливает данные сеанса и синхронизирует приборы и интерфейс.")},
  {TEXT("RefreshReception"), TEXT("Выбирает профиль по частоте, пересчитывает захват и уровни звука.")},
  {TEXT("ScanProfile"), TEXT("Сравнивает кандидата из таблицы с текущей частотой.")},
  {TEXT("UpdateDeckKeyLighting"), TEXT("Свечение надписей следует за зафиксированной клавишей транспорта.")},
  {TEXT("ApplyPowerState"), TEXT("Синхронизирует экран, питание, звук и области клика.")},
  {TEXT("OpenDocument"), TEXT("Читает строку по ID; при пропуске данных открытое письмо сохраняется.")},
  {TEXT("TakeEraser"), TEXT("Запоминает положение ластика и сразу совмещает кончик с курсором.")},
  {TEXT("EraseAtTip"), TEXT("Удаляет участок штриха под кончиком и сохраняет края пересечённой линии.")},
  {TEXT("SweepEraserTip"), TEXT("Стирает вдоль всего перемещения кончика, в том числе при быстром движении.")},
  {TEXT("BindFinale"), TEXT("Создаёт сцену финала и регистрирует бокс 07 как объект осмотра.")},
  {TEXT("BindSet"), TEXT("Находит бокс и тарелку на карте, выставляет камеру и вычисляет конечный азимут.")},
  {TEXT("CycleFinaleHint"), TEXT("По очереди показывает три подсказки, затем переводит камеру к боксу.")},
  {TEXT("InspectBox07"), TEXT("Первый клик открывает крышку, второй забирает T2 из-под подкладки.")},
  {TEXT("SelectT2"), TEXT("Выбирает T2 в лотке после освобождения деки. Вставкой управляет игрок.")},
  {TEXT("TrackFinaleTape"), TEXT("Засчитывает непрерывное прослушивание T2 и сохраняет прогресс.")},
  {TEXT("AnnounceFinalReport"), TEXT("Отправляет письмо об итоговом отчёте после готовности TX и прослушивания T2.")},
  {TEXT("CloseFinalReport"), TEXT("Фиксирует результат выезда, отправляет приказ и включает последнее обращение по радио.")},
  {TEXT("FinalRadioPower"), TEXT("Фиксирует выключение старого радио и сразу останавливает речь.")},
  {TEXT("WatchFinale"), TEXT("Запускает предупреждение у радио, а после выключения и отхода запускает финал.")},
  {TEXT("BeginFinale"), TEXT("Выбирает ракурс и сцену: силуэт проверяющего или поворот тарелки.")},
  {TEXT("AnimateDish"), TEXT("Плавно поворачивает тарелку и останавливает обновление на конечном азимуте.")},
  {TEXT("PresentFinale"), TEXT("Показывает текст исхода и сохраняет завершённое прохождение.")},
  {TEXT("StartStoryTX"), TEXT("После второго сна кладёт пустую TX в лоток и ждёт ручной записи.")},
  {TEXT("RecordNightTX"), TEXT("Проверяет вставку TX и запускает ночную диктовку по кнопке REC.")},
  {TEXT("ToggleStoryRecording"), TEXT("Проверяет выбранный источник, ставит деку на ожидание PLAY или начинает захват эфира.")},
  {TEXT("RefreshStoryArchive"), TEXT("Обновляет подсказки и показывает только доступные записи.")},
  {TEXT("WakeStory"), TEXT("Возвращает изображение после отдыха и выдаёт задачи новой смены.")},
 };
 const auto* Text = Notes.Find(G.GetFName());
 if (!Text) return;
 for (auto Node : G.Nodes)
  if (auto* Start = Cast<UK2Node_FunctionEntry>(Node); Start && Start->NodeComment.IsEmpty())
  {
   Start->NodeComment = *Text;
   Start->bCommentBubbleVisible = true;
  }
}

int32 Layout(UEdGraph& G, bool SeparateBranches = false)
{
 const uint32 Before = SemanticHash(G);
 TArray<FLayoutNode> Nodes;
 TMap<const UEdGraphNode*, int32> Index;
 struct FComment { UEdGraphNode_Comment* Node; TArray<int32> Members; };
 TArray<FComment> Comments;
 for (auto Node : G.Nodes)
 {
  if (auto* Comment = Cast<UEdGraphNode_Comment>(Node))
   Comments.Add({Comment, {}});
  else
  {
   Index.Add(Node, Nodes.Num());
   auto& Entry = Nodes.AddDefaulted_GetRef();
   Entry.Node = Node;
   Entry.Size = EstimateSize(Node);
   Entry.bExec = Node->Pins.ContainsByPredicate([](const UEdGraphPin* P)
   {
    return P->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec;
   });
  }
 }
 for (auto& Frame : Comments)
  for (int32 I = 0; I < Nodes.Num(); ++I)
  {
   const auto* N = Nodes[I].Node;
   const auto* C = Frame.Node;
   if (N->NodePosX >= C->NodePosX && N->NodePosX < C->NodePosX + C->NodeWidth &&
       N->NodePosY >= C->NodePosY && N->NodePosY < C->NodePosY + C->NodeHeight)
    Frame.Members.Add(I);
  }

 for (int32 I = 0; I < Nodes.Num(); ++I)
  for (const auto* P : Nodes[I].Node->Pins)
  {
   if (P->Direction != EGPD_Output) continue;
   for (const auto* Other : P->LinkedTo)
   {
    const auto* Target = Index.Find(Other->GetOwningNode());
    if (!Target || *Target == I) continue;
    Nodes[I].Neighbors.AddUnique(*Target);
    Nodes[*Target].Neighbors.AddUnique(I);
    if (P->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
    {
     if (!Nodes[I].Execution.Contains(*Target)) ++Nodes[*Target].Incoming;
     Nodes[I].Execution.AddUnique(*Target);
    }
    else Nodes[I].Readers.AddUnique(*Target);
   }
  }

 int32 Top = 0;
 for (int32 First = 0; First < Nodes.Num(); ++First)
 {
  if (Nodes[First].bVisited) continue;
  TArray<int32> Component{First}, Queue;
  Nodes[First].bVisited = true;
  for (int32 I = 0; I < Component.Num(); ++I)
   for (const int32 Neighbor : Nodes[Component[I]].Neighbors)
    if (!Nodes[Neighbor].bVisited)
    {
     Nodes[Neighbor].bVisited = true;
     Component.Add(Neighbor);
    }
  int32 NextLane = 0;
  for (const int32 I : Component)
   if (Nodes[I].bExec && Nodes[I].Incoming == 0)
   {
    Nodes[I].Column = 0;
    Nodes[I].Lane = SeparateBranches ? NextLane++ : 0;
    Queue.Add(I);
   }
  for (int32 I = 0; I < Queue.Num(); ++I)
  {
   auto& Node = Nodes[Queue[I]];
   Node.Order = I;
   for (int32 Edge = 0; Edge < Node.Execution.Num(); ++Edge)
   {
    const int32 Next = Node.Execution[Edge];
    auto& Target = Nodes[Next];
    Target.Column = FMath::Max(Target.Column, Node.Column + 1);
    const int32 Lane = SeparateBranches && Edge > 0 ? NextLane++ : Node.Lane;
    Target.Lane = Target.Lane == INDEX_NONE ? Lane : FMath::Min(Target.Lane, Lane);
    if (--Target.Incoming == 0) Queue.Add(Next);
   }
  }
  for (const int32 I : Component)
   if (Nodes[I].bExec && Nodes[I].Lane == INDEX_NONE) Nodes[I].Lane = 0;
  TSet<int32> Resolving;
  TSet<int32> PlacedData;
  TFunction<int32(int32)> PlaceData = [&](int32 I)
  {
   auto& Node = Nodes[I];
   if (Node.bExec) return FMath::Max(0, Node.Column);
   if (PlacedData.Contains(I)) return Node.Column;
   if (Resolving.Contains(I)) return 0;
   Resolving.Add(I);
   int32 NextColumn = MAX_int32, NextOrder = MAX_int32, Lane = 0;
   for (const int32 Reader : Node.Readers)
   {
    const int32 Column = PlaceData(Reader);
    if (Column < NextColumn || (Column == NextColumn && Nodes[Reader].Order < NextOrder))
    {
     NextColumn = Column;
     NextOrder = Nodes[Reader].Order;
     Lane = FMath::Max(0, Nodes[Reader].Lane);
    }
   }
   Node.Column = NextColumn == MAX_int32 ? 0 : NextColumn - 1;
   Node.Order = NextOrder == MAX_int32 ? I : NextOrder;
   Node.Lane = Lane;
   Resolving.Remove(I);
   PlacedData.Add(I);
   return Node.Column;
  };
  TMap<int32, TArray<int32>> ByColumn;
  for (const int32 I : Component)
   ByColumn.FindOrAdd(PlaceData(I)).Add(I);
  TArray<int32> Columns;
  ByColumn.GetKeys(Columns);
  Columns.Sort();
  TArray<int32> Heights;
  Heights.SetNumZeroed(FMath::Max(NextLane, 1));
  TMap<int32, int32> Widths;
  for (const int32 Column : Columns)
  {
   TArray<int32> Usage;
   Usage.SetNumZeroed(Heights.Num());
   int32 Width = 0;
   for (const int32 I : ByColumn[Column])
   {
    const auto& Entry = Nodes[I];
    Usage[Entry.Lane] += Entry.Size.Y + 66;
    Width = FMath::Max(Width, Entry.Size.X);
   }
   Widths.Add(Column, Width + 150);
   for (int32 Lane = 0; Lane < Heights.Num(); ++Lane) Heights[Lane] = FMath::Max(Heights[Lane], Usage[Lane]);
  }
  TArray<int32> RowStarts;
  int32 Bottom = Top;
  for (const int32 Height : Heights)
  {
   RowStarts.Add(Bottom);
   if (Height > 0) Bottom += Height + 90;
  }
  int32 X = 0;
  if (SeparateBranches)
   for (const int32 Column : Columns)
    if (Column < 0) X -= Widths[Column];
  for (const int32 Column : Columns)
  {
   auto& Indices = ByColumn[Column];
   Indices.StableSort([&Nodes](int32 A, int32 B)
   {
    return Nodes[A].bExec == Nodes[B].bExec ? Nodes[A].Order < Nodes[B].Order : Nodes[A].bExec;
   });
   auto Offsets = RowStarts;
   for (const int32 I : Indices)
   {
    auto& Entry = Nodes[I];
    Entry.Node->NodePosX = X;
    auto& Y = Offsets[Entry.Lane];
    Entry.Node->NodePosY = Y;
    Y += Entry.Size.Y + 66;
   }
   X += Widths[Column];
  }
  Top = Bottom + 210;
 }
 // Keep authored notes attached to the nodes they originally framed.
 for (auto& Item : Comments)
 {
  if (Item.Members.IsEmpty()) continue;
  FIntPoint Min(MAX_int32, MAX_int32), Max(MIN_int32, MIN_int32);
  for (const int32 I : Item.Members)
  {
   const auto& Entry = Nodes[I];
   const FIntPoint Origin(Entry.Node->NodePosX, Entry.Node->NodePosY);
   Min.X = FMath::Min(Min.X, Origin.X);
   Min.Y = FMath::Min(Min.Y, Origin.Y);
   Max.X = FMath::Max(Max.X, Origin.X + Entry.Size.X);
   Max.Y = FMath::Max(Max.Y, Origin.Y + Entry.Size.Y);
  }
  Item.Node->NodePosX = Min.X - 35;
  Item.Node->NodePosY = Min.Y - 55;
  Item.Node->NodeWidth = Max.X - Min.X + 70;
  Item.Node->NodeHeight = Max.Y - Min.Y + 90;
 }
 ExplainEntry(G);
 check(Before == SemanticHash(G));
 return Nodes.Num();
}

int32 LayoutBlueprint(UBlueprint* BP, int32& NodeCount)
{
 TArray<UEdGraph*> Graphs;
 BP->GetAllGraphs(Graphs);
 for (auto* G : Graphs) NodeCount += Layout(*G);
 return Graphs.Num();
}

void Build()
{
 auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
 Registry.SearchAllAssets(true);
 FARFilter Filter;
 Filter.PackagePaths = {TEXT("/Game/Interaction"), TEXT("/Game/UI"), TEXT("/Game/StationIntegration"),
                        TEXT("/Game/RadioExample"), TEXT("/Game/Computer"), TEXT("/Game/My_content/BPS")};
 Filter.ClassNames.Add(UBlueprint::StaticClass()->GetFName());
 Filter.bRecursivePaths = true;
 Filter.bRecursiveClasses = true;
 TArray<FAssetData> Assets;
 Registry.GetAssets(Filter, Assets);
 Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
 int32 GraphCount = 0, NodeCount = 0, BlueprintCount = 0;
 for (const auto& Asset : Assets)
  if (auto* BP = Cast<UBlueprint>(Asset.GetAsset()))
  {
   int32 Nodes = 0;
   const int32 Graphs = LayoutBlueprint(BP, Nodes);
   if (Nodes) DeskControlsFinish::SaveAsset(BP);
   GraphCount += Graphs;
   NodeCount += Nodes;
   ++BlueprintCount;
   UE_LOG(LogTemp, Display, TEXT("BLUEPRINT LAYOUT %s graphs=%d nodes=%d"), *Asset.PackageName.ToString(), Graphs, Nodes);
  }
 for (const auto* Path : {TEXT("/Game/UI/MainMenuMap"), TEXT("/Game/StationIntegration/StationIntegrationMap"), TEXT("/Game/RoomIntegration/RoomIntegrationMap")})
 {
  check(FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Path, FPackageName::GetMapPackageExtension()), false, true));
  auto* Level = GEditor->GetEditorWorldContext().World()->PersistentLevel.Get();
  if (auto* BP = Level->GetLevelScriptBlueprint(true))
  {
   int32 Nodes = 0;
   GraphCount += LayoutBlueprint(BP, Nodes);
   NodeCount += Nodes;
   if (Nodes) check(FEditorFileUtils::SaveLevel(Level));
   ++BlueprintCount;
   UE_LOG(LogTemp, Display, TEXT("LEVEL BLUEPRINT LAYOUT %s nodes=%d"), Path, Nodes);
  }
 }
 check(BlueprintCount >= 20);
 UE_LOG(LogTemp, Display, TEXT("BLUEPRINT LAYOUT COMPLETE blueprints=%d graphs=%d nodes=%d"), BlueprintCount, GraphCount, NodeCount);
}
}
