#include "ApexBakeCommandlet.h"
#if WITH_EDITOR
#include "StaticMeshAttributes.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EditorFramework/AssetImportData.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "StaticMeshCompiler.h"

namespace ApexBake
{
// A package imported with Interchange can refer to its author's absolute path.
// Export a clean editor copy to a separate directory without saving the original.
static int32 PlayerTextures()
{
    const FString Destination=FPaths::ProjectDir()/TEXT("Intermediate/SharedContent/Surface");
    IFileManager::Get().MakeDirectory(*Destination,true);
    TArray<FString> Files;
    const FString Source=FPaths::ProjectContentDir()/TEXT("Surface");
    IFileManager::Get().FindFiles(Files,*Source,TEXT("uasset"));
    int Count=0;
    for(const FString& File:Files){
        const auto Name=FPaths::GetBaseFilename(File);
        if(!Name.StartsWith(TEXT("T_")))continue;
        UTexture* Texture=LoadObject<UTexture>(nullptr,*(TEXT("/Game/Surface/")+Name));
        if(!Texture)return 31;
        UPackage* Pkg=Texture->GetOutermost();
        Pkg->FullyLoad();
        Texture->AssetImportData=NewObject<UAssetImportData>(Texture);
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        Args.SaveFlags=SAVE_NoError | SAVE_KeepDirty;
        if(!UPackage::SavePackage(Pkg,Texture,*(Destination/File),Args))return 32;
        ++Count;
        if(Count%25==0)CollectGarbage(RF_NoFlags);
    }
    UE_LOG(LogTemp,Display,TEXT("APEX exported %d texture packages for distribution"),Count);
    return Count?0:33;
}

static bool Write(UObject* Object)
{
    UPackage* Pkg=Object->GetOutermost();
    const FString File=FPackageName::LongPackageNameToFilename(Pkg->GetName(),FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    Args.SaveFlags=SAVE_NoError;
    Pkg->MarkPackageDirty();
    return UPackage::SavePackage(Pkg,Object,*File,Args);
}

template<class T>
static T* NewAsset(const FString& Folder,const FString& Name)
{
    const FString Path=Folder+Name;
    UPackage* Pkg=CreatePackage(*Path);
    Pkg->FullyLoad();
    T* Asset=NewObject<T>(Pkg,*Name,RF_Public|RF_Standalone);
    FAssetRegistryModule::AssetCreated(Asset);
    return Asset;
}

static bool ApplyClearCoat()
{
    UMaterial* Mat=LoadObject<UMaterial>(nullptr,TEXT("/Game/Surface/M_Paint.M_Paint"));
    if (!Mat) return false;
    TMap<FName,UMaterialExpressionScalarParameter*> Inputs;
    for (UMaterialExpression* Expr : Mat->GetExpressions())
    {
        auto* P=Cast<UMaterialExpressionScalarParameter>(Expr);
        if (P && (P->ParameterName=="Lacquer" || P->ParameterName=="Polish"))
        {
            Inputs.Add(P->ParameterName,P);
        }
    }
    int Count=0;
    for (auto& Pair:Inputs)
    {
        if (UMaterialEditingLibrary::ConnectMaterialProperty(Pair.Value,TEXT(""),
            Pair.Key=="Lacquer"?MP_CustomData0:MP_CustomData1)) ++Count;
    }
    UMaterialEditingLibrary::RecompileMaterial(Mat);
    UE_LOG(LogTemp,Display,TEXT("APEX connected %d paint inputs"),Count);
    return Count==2 && Write(Mat);
}

static UMaterialInterface* Surface(const FString& Kind,const FString& Texture)
{
    const FString Key=TEXT("MI_")+Kind+TEXT("_")+Texture;
    const FString Path=TEXT("/Game/Surface/");
    if (auto* Existing=FindObject<UMaterialInstanceConstant>(nullptr,*(Path+Key+TEXT(".")+Key))) return Existing;
    auto* Mat=LoadObject<UMaterial>(nullptr,*(Path+TEXT("M_")+Kind));
    auto* Tex=LoadObject<UTexture2D>(nullptr,*(Path+TEXT("T_")+Texture));
    if (!Mat||!Tex) return nullptr;
    auto* MI=NewAsset<UMaterialInstanceConstant>(Path,Key);
    MI->SetParentEditorOnly(Mat);
    MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo("Base"),Tex);
    MI->PostEditChange();
    if (!Write(MI)) return nullptr;
    return MI;
}

struct FRawVertex
{
    FVector3f Position, Normal;
    FVector2f UV, Physical;
    uint8 R,G,B,A;
};
static_assert(sizeof(FRawVertex)==44);

static bool Model(const FString& Dir,const FString& Key,bool CabinOnly,bool RoadOnly)
{
    TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*(Dir/(Key+TEXT(".apx")))));
    if (!File) return false;
    uint32 Tag=0,Length=0;
    (*File)<<Tag<<Length;
    if (Tag!=0x32585041||Length>10000000) return false;
    TArray<uint8> Bytes;
    Bytes.SetNumZeroed(Length+1);
    File->Serialize(Bytes.GetData(),Length);
    const FString Header=UTF8_TO_TCHAR(reinterpret_cast<const char*>(Bytes.GetData()));
    TSharedPtr<FJsonObject> Data;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Header),Data)) return false;
    int32 PartIndex=0;
    for (const auto& PV:Data->GetArrayField(TEXT("parts")))
    {
        const auto& Part=PV->AsObject();
        const FString Name=FString::Printf(TEXT("SM_%s_%03d"),*Key,PartIndex++);
        const bool RoadPart=Key.StartsWith("track_")&&Part->GetArrayField(TEXT("list")).ContainsByPredicate(
            [](const auto& Value){return Value->AsObject()->GetStringField(TEXT("type"))=="Road";});
        if(CabinOnly||RoadOnly){
            const FString Piece=Part->GetStringField(TEXT("role"));
            const bool Cabin=Piece.StartsWith("arm")||Piece.StartsWith("hand")||Piece=="cockpit"||Piece=="steeringWheel";
            if(RoadOnly?!RoadPart:!Cabin){
                for(const auto& SV:Part->GetArrayField(TEXT("list"))){
                    const auto& Layer=SV->AsObject();
                    const int64 Next=File->Tell()+44LL*Layer->GetIntegerField(TEXT("vc"))+4LL*Layer->GetIntegerField(TEXT("ic"));
                    if(Next<File->Tell()||Next>File->TotalSize())return false;
                    File->Seek(Next);
                }
                continue;
            }
        }
        auto* Mesh=NewAsset<UStaticMesh>(TEXT("/Game/Models/")+Key+TEXT("/"),Name);
        Mesh->SetNumSourceModels(1);
        FStaticMeshSourceModel& Src=Mesh->GetSourceModel(0);
        Src.BuildSettings.bGenerateLightmapUVs=false;
        Src.BuildSettings.bRecomputeNormals=false;
        Src.BuildSettings.bRecomputeTangents=false;
        Src.BuildSettings.bBuildReversedIndexBuffer=false;
        Src.BuildSettings.bRemoveDegenerates=true;
        Src.BuildSettings.bUseFullPrecisionUVs=true;
        Src.BuildSettings.bUseHighPrecisionTangentBasis=RoadPart||Key.StartsWith(TEXT("car_"));
        // Distance fields for distant alpha cards introduce opaque slabs into the
        // Lumen scene. Keep them on architecture and nearby opaque geometry only.
        if(Key.StartsWith("track_")){
            const auto Role=Part->GetStringField(TEXT("role"));
            bool Occluder=false;
            for(const auto& Layer:Part->GetArrayField(TEXT("list"))){
                const auto It=Layer->AsObject();
                const auto Kind=It->GetStringField(TEXT("type"));
                if(Kind=="Road"||Kind=="Barrier"||Kind=="Paint"||
                    (Kind=="Finish"&&It->GetStringField(TEXT("tex"))=="White"))Occluder=true;
            }
            Src.BuildSettings.DistanceFieldResolutionScale=(!Occluder||Role.StartsWith("far"))?0.f:Role.StartsWith("wide")?.01f:.032f;
        }else if(Key=="woodland"){
            Src.BuildSettings.DistanceFieldResolutionScale=PartIndex<=5?0.f:.17f;
        }
        FMeshDescription MD;
        FStaticMeshAttributes Attr(MD);
        Attr.Register();
        auto Positions=Attr.GetVertexPositions();
        auto Normals=Attr.GetVertexInstanceNormals();
        auto Tangents=Attr.GetVertexInstanceTangents();
        auto Signs=Attr.GetVertexInstanceBinormalSigns();
        auto Colors=Attr.GetVertexInstanceColors();
        auto UVs=Attr.GetVertexInstanceUVs();
        UVs.SetNumChannels(2);
        int32 Slot=0;
        for (const auto& SV:Part->GetArrayField(TEXT("list")))
        {
            auto& S=SV->AsObject();
            const int32 NV=S->GetIntegerField(TEXT("vc")), NI=S->GetIntegerField(TEXT("ic"));
            if (NV<1||NV>4000000||NI<3||NI%3||NI>12000000) return false;
            auto* MI=Surface(S->GetStringField(TEXT("type")),S->GetStringField(TEXT("tex")));
            if (!MI) return false;
            const FName SlotName(*FString::Printf(TEXT("Surface_%02d"),Slot++));
            Mesh->GetStaticMaterials().Emplace(MI,SlotName,SlotName);
            FPolygonGroupID Group=MD.CreatePolygonGroup();
            Attr.GetPolygonGroupMaterialSlotNames()[Group]=SlotName;
            TArray<FRawVertex> V;
            TArray<int32> Indices;
            V.SetNumUninitialized(NV); Indices.SetNumUninitialized(NI);
            File->Serialize(V.GetData(),int64(NV)*sizeof(FRawVertex));
            File->Serialize(Indices.GetData(),int64(NI)*sizeof(int32));
            if (File->IsError()) return false;
            TArray<FVertexInstanceID> IDs;
            IDs.Reserve(NV);
            TArray<FVector3f> T,B;
            T.SetNumZeroed(NV); B.SetNumZeroed(NV);
            for (int32 I=0;I<NI;I+=3)
            {
                int32 A=Indices[I], D=Indices[I+1], E=Indices[I+2];
                if (!V.IsValidIndex(A)||!V.IsValidIndex(D)||!V.IsValidIndex(E)) return false;
                const FVector3f E1=V[D].Position-V[A].Position, E2=V[E].Position-V[A].Position;
                const FVector2f U=V[D].UV-V[A].UV,W=V[E].UV-V[A].UV;
                const float Det=U.X*W.Y-U.Y*W.X;
                if (FMath::Abs(Det)>1.e-9f)
                {
                    const FVector3f X=(E1*W.Y-E2*U.Y)/Det,Y=(E2*U.X-E1*W.X)/Det;
                    for (int J : {A,D,E}) { T[J]+=X; B[J]+=Y; }
                }
            }
            for (int32 I=0;I<NV;++I)
            {
                const auto& P=V[I];
                const FVertexID VID=MD.CreateVertex();
                Positions[VID]=P.Position;
                const auto ID=MD.CreateVertexInstance(VID); IDs.Add(ID);
                const FVector3f N=P.Normal.GetSafeNormal(1.e-8f,FVector3f::UpVector);
                FVector3f X=T[I]-N*(N|T[I]);
                if (!X.Normalize()) { FVector3f Other;N.FindBestAxisVectors(X,Other); }
                Normals[ID]=N; Tangents[ID]=X; Signs[ID]=((N^X)|B[I])<0?-1.f:1.f;
                UVs.Set(ID,0,P.UV);UVs.Set(ID,1,P.Physical);
                // UStaticMesh encodes the attribute to sRGB bytes before vertex fetch.
                auto Enc=FLinearColor::FromSRGBColor(FColor(P.R,P.G,P.B,P.A));
                Colors[ID]=FVector4f(Enc.R,Enc.G,Enc.B,Enc.A);
            }
            for (int32 I=0;I<NI;I+=3)
            {
                int A=Indices[I], D=Indices[I+1], E=Indices[I+2];
                if (A==D||D==E||A==E) continue;
                FVertexInstanceID Face[]={IDs[A],IDs[D],IDs[E]};
                MD.CreateTriangle(Group,MakeArrayView(Face));
            }
        }
        UStaticMesh::FBuildMeshDescriptionsParams Params;
        Params.bUseHashAsGuid=true;
        if (!Mesh->BuildFromMeshDescriptions({&MD},Params)) return false;
        FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
        const FString Piece=Part->GetStringField(TEXT("role"));
        const bool Rival=Key.StartsWith("car_")&&!Piece.StartsWith("crew")&&!Piece.StartsWith("arm")&&
            !Piece.StartsWith("hand")&&Piece!="cockpit"&&Piece!="steeringWheel"&&Mesh->GetNumTriangles(0)>640;
        if(Rival||Key=="trackcrew"||(Key=="crowd"&&PartIndex>1)||(Key=="woodland"&&PartIndex>=6)){
            const bool Crowd=Key=="crowd"||Key=="trackcrew",Small=Key=="woodland"&&PartIndex>=11;
            const int Levels=Crowd?4:3;
            Mesh->SetNumSourceModels(Levels);
            Mesh->SetAutoComputeLODScreenSize(false);
            Mesh->GetSourceModel(0).ScreenSize.Default=1.f;
            for(int Level=1;Level<Levels;Level++){
                auto& Model=Mesh->GetSourceModel(Level);
                Model.BuildSettings=Mesh->GetSourceModel(0).BuildSettings;
                Model.ReductionSettings.BaseLODModel=0;
                // A row filling under 1.35% of the frame needs the silhouette
                // and clothing colours. Preserve full detail in the near view.
                Model.ReductionSettings.PercentTriangles=Level==3?.021f:Level==1?(Crowd?.228f:.57f):(Crowd?.057f:.265f);
                Model.ScreenSize.Default=Level==3?.0135f:Level==1?(Crowd?.064f:Small?.09f:.23f):(Crowd?.026f:Small?.043f:.12f);
                if(Rival){
                    const bool Wheel=Piece.StartsWith("wheel")||Piece.StartsWith("rotor")||Piece.StartsWith("brake");
                    const bool Chassis=Piece=="body";
                    Model.ReductionSettings.PercentTriangles=Level==1?(Wheel?.354f:.382f):(Wheel?.132f:.114f);
                    Model.ScreenSize.Default=Level==1?(Wheel?.050f:Chassis?.172f:.092f):(Wheel?.0175f:Chassis?.067f:.036f);
                }
            }
            Mesh->Build(true);
            FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
            if(Mesh->GetNumLODs()<Levels||Mesh->GetNumTriangles(Levels-1)<4||Mesh->GetNumTriangles(Levels-1)>=Mesh->GetNumTriangles(Levels-2)){
                UE_LOG(LogTemp,Error,TEXT("APEX LOD failure %s"),*Name);return false;
            }
            if(Crowd)UE_LOG(LogTemp,Display,TEXT("APEX FAR %s %d %d %d"),*Name,Mesh->GetNumTriangles(0),Mesh->GetNumTriangles(2),Mesh->GetNumTriangles(3));
            UE_LOG(LogTemp,Display,TEXT("APEX LODS %s %d %d %d"),*Name,Mesh->GetNumTriangles(0),Mesh->GetNumTriangles(1),Mesh->GetNumTriangles(2));
        }
        if (!Write(Mesh)) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("APEX BAKED %s: %d assets"),*Key,PartIndex);
    return File->AtEnd() && FFileHelper::SaveStringToFile(Header,*(FPaths::ProjectContentDir()/TEXT("Drive")/(Key+TEXT(".json"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
}
#endif

UApexBakeCommandlet::UApexBakeCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UApexBakeCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    const FString Dir=FPaths::ProjectDir()/TEXT("Tools/Baked");
    FString Subset;
    FParse::Value(*Params,TEXT("Subset="),Subset);
    if(Subset==TEXT("publictextures"))return ApexBake::PlayerTextures();
    const bool CabinOnly=Subset.RemoveFromStart(TEXT("cabin."));
    const bool RoadOnly=Subset.RemoveFromStart(TEXT("pavement."));
    TArray<FString> Terms;
    Subset.ParseIntoArray(Terms,TEXT("+"),true);
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files,*Dir,TEXT("apx"));
    if (!ApexBake::ApplyClearCoat()) return 3;
    int Count=0;
    for (const FString& F:Files)
    {
        const auto Key=FPaths::GetBaseFilename(F);
        if (Terms.Num()&&Subset!=TEXT("tour")&&Subset!=TEXT("all")&&
            !Terms.ContainsByPredicate([&](const FString& Term){return Key.Contains(Term);})) continue;
        if (!ApexBake::Model(Dir,Key,CabinOnly,RoadOnly))
        {
            UE_LOG(LogTemp,Error,TEXT("APEX FAILED %s"),*Key);
            return 4;
        }
        Count++;
        CollectGarbage(RF_NoFlags);
    }
    UE_LOG(LogTemp,Display,TEXT("APEX FINISHED %d models"),Count);
    return Count?0:2;
#else
    return 1;
#endif
}
