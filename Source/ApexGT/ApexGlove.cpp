#include "ApexSession.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"

using namespace Apex;

bool FGlove::Init(AActor* Parent,int Hand,FColor Team)
{
    static_assert(sizeof(FSkin)==40);
    const TArray<uint8> Raw=[]{
        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes,*DataPath(TEXT("grip.bin")));
        return Bytes;
    }();
    if(Raw.Num()<96||FMemory::Memcmp(Raw.GetData(),"AGH3",4))return false;
    uint32 Count=0,Faces=0;
    FMemory::Memcpy(&Count,Raw.GetData()+4,4);
    FMemory::Memcpy(&Faces,Raw.GetData()+8,4);
    if(Count<256||Count>40000||Faces>80000||Raw.Num()!=int32(96+40*Count+12*Faces))return false;
    Side=Hand?1:-1;
    for(int j=0;j<7;j++){
        FVector3f Loc;
        FMemory::Memcpy(&Loc,Raw.GetData()+12+12*j,12);
        Rest[j]=FVector(Loc.X,Side*Loc.Y,Loc.Z);
        Last[j]=Rest[j];
    }
    Surface.SetNumUninitialized(Count);
    FMemory::Memcpy(Surface.GetData(),Raw.GetData()+96,Count*40);
    TArray<int32> Ixs;Ixs.SetNumUninitialized(3*Faces);
    FMemory::Memcpy(Ixs.GetData(),Raw.GetData()+96+40*Count,12*Faces);
    for(int k:Ixs)if(!Surface.IsValidIndex(k))return false;
    if(Hand==0)for(int i=0;i<Ixs.Num();i+=3)Swap(Ixs[i+1],Ixs[i+2]);
    UV.Init(FVector2D(0.,0.),Count);Physical.Init(FVector2D(.83,.013),Count);
    P.SetNumUninitialized(Count);N.SetNumUninitialized(Count);Tint.SetNumUninitialized(Count);
    IndexWeights.Init(FVector3f::ZeroVector,Count);
    const auto Proximal=(Rest[5]-Rest[3]).GetSafeNormal();
    const auto Distal=(Rest[6]-Rest[4]).GetSafeNormal();
    for(int k=0;k<Surface.Num();k++){
        auto& B=Surface[k];
        B.Point.Y*=Side;B.Normal.Y*=Side;
        P[k]=FVector(B.Point);N[k]=FVector(B.Normal);
        UV[k]=FVector2D(B.Point.Y*Side*10.,B.Point.Z*10.);
        if(B.Weights.GetMax()>.00001f)Moving.Add(k);
        if(B.Weights.Z>.00001f){
            const float Mid=FMath::SmoothStep(-1.24f,1.24f,float((P[k]-Rest[4])|Proximal));
            const float Tip=FMath::SmoothStep(-1.16f,1.16f,float((P[k]-Rest[5])|Distal));
            IndexWeights[k]=FVector3f(1.f-Mid,Mid*(1.f-Tip),Mid*Tip)*B.Weights.Z;
        }
        auto Dye=[&](uint8 Value,uint8 Primary){return uint8(Value+(Primary-Value)*B.A*.0036f);};
        Tint[k]=FColor(Dye(B.R,Team.R),Dye(B.G,Team.G),Dye(B.B,Team.B),255);
    }
    auto* Finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/M_Suit.M_Suit"));
    if(!Finish)return false;
    Mesh=NewObject<UProceduralMeshComponent>(Parent);
    Mesh->SetupAttachment(Parent->GetRootComponent());
    Mesh->SetMobility(EComponentMobility::Movable);
    Parent->AddInstanceComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(true);
    Mesh->SetVisibility(false);
    Mesh->SetMaterial(0,Finish);Mesh->RegisterComponent();
    Mesh->CreateMeshSection(0,P,Ixs,N,UV,Physical,{},{},Tint,{},false);
    return true;
}

void FGlove::Pose(const J& Data,const FVector& Hub,const FQuat& Grip,double Pull)
{
    if(!Mesh)return;
    if(Mesh->IsVisible()!=Data.IsValid())Mesh->SetVisibility(Data.IsValid());
    if(!Data)return;
    Mesh->SetRelativeLocationAndRotation(Hub,Grip);
    auto ReadPoint=[&](const TCHAR* Field){
        const FVector Local=Vec(Arr(Data,Field));
        return FVector(-Local.Z,Local.X,Local.Y)*100.;
    };
    const FVector Goals[]={ReadPoint(TEXT("base")),ReadPoint(TEXT("joint")),ReadPoint(TEXT("tip")),
        ReadPoint(TEXT("mcp")),ReadPoint(TEXT("pip")),ReadPoint(TEXT("dip")),ReadPoint(TEXT("pad"))};
    if(FMath::IsNearlyEqual(Pull,Previous,.0001)&&Last[0].Equals(Goals[0],.0008)&&
       Last[1].Equals(Goals[1],.0008)&&Last[2].Equals(Goals[2],.0008))return;
    FVector3f Origin[5],Shift[5];
    FQuat4f Q[5];
    // Independent rotations for the two thumb bones and the three segments
    // of the index. Neighbouring skin weights blend through the knuckle folds.
    for(int k=0;k<5;k++){
        const int Start=k<2?k:k+1;
        const auto From=(Rest[Start+1]-Rest[Start]).GetSafeNormal();
        const auto To=(Goals[Start+1]-Goals[Start]).GetSafeNormal();
        Q[k]=FQuat4f(FQuat::FindBetweenNormals(From,To));
        Origin[k]=FVector3f(Rest[Start]);Shift[k]=FVector3f(Goals[Start]);
    }
    for(const int i:Moving){
        const auto& Vertex=Surface[i];
        FVector3f X=Vertex.Point,Z=Vertex.Normal;
        for(int j=0;j<5;j++){
            const float a=j<2?Vertex.Weights[j]:IndexWeights[i][j-2];
            if(a<.00001f)continue;
            X+=a*(Q[j].RotateVector(Vertex.Point-Origin[j])+Shift[j]-Vertex.Point);
            Z+=a*(Q[j].RotateVector(Vertex.Normal)-Vertex.Normal);
        }
        P[i]=FVector(X);N[i]=FVector(Z.GetSafeNormal());
    }
    Mesh->UpdateMeshSection(0,P,N,UV,Physical,{},{},Tint,{});
    Previous=Pull;
    for(int j=0;j<7;j++)Last[j]=Goals[j];
}
double FGlove::PadDistance(const FVector& Cap) const
{
    if(!Mesh||!Mesh->IsVisible())return 1.e4;
    const FVector Touch=Mesh->GetRelativeTransform().InverseTransformPosition(Cap);
    double Best=1.e8;
    for(int i:Moving)if(Surface[i].Weights.Y>.85f)Best=FMath::Min(Best,(P[i]-Touch).SizeSquared());
    return FMath::Sqrt(Best);
}
double FGlove::PaddleDistance(const FVector& Lever) const
{
    if(!Mesh||!Mesh->IsVisible())return 1.e4;
    const FVector Touch=Mesh->GetRelativeTransform().InverseTransformPosition(Lever);
    double Best=1.e8;
    for(int i:Moving)if(IndexWeights[i].Z>.86f)Best=FMath::Min(Best,(P[i]-Touch).SizeSquared());
    return FMath::Sqrt(Best);
}
