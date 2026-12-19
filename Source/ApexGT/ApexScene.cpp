#include "ApexSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"

using namespace Apex;
namespace
{
const FVector StudioOrigin(0,0,160000);
const FVector PodiumOrigin(0,0,182000);
AActor* MakeHost(UWorld* W)
{
    auto* A0=W->SpawnActor<AActor>();
    USceneComponent* Root=NewObject<USceneComponent>(A0);
    A0->SetRootComponent(Root);
    Root->SetMobility(EComponentMobility::Movable);
    Root->RegisterComponent();
    return A0;
}
template<class T> T* Add(AActor* Owner)
{
    T* C=NewObject<T>(Owner);
    C->SetupAttachment(Owner->GetRootComponent());
    C->SetMobility(EComponentMobility::Movable);
    Owner->AddInstanceComponent(C);
    if constexpr(std::is_base_of_v<UPrimitiveComponent,T>){
        auto* P=C;
        P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        P->SetGenerateOverlapEvents(false);
        P->SetCanEverAffectNavigation(false);
    }
    return C;
}
UMaterialInstanceDynamic* Instance(const FString& Name,UObject* Owner)
{
    auto* Parent=LoadObject<UMaterialInterface>(nullptr,*(TEXT("/Game/Surface/")+Name));
    if(!Parent)UE_LOG(LogTemp,Error,TEXT("Missing surface %s"),*Name);
    return Parent?UMaterialInstanceDynamic::Create(Parent,Owner):nullptr;
}
void SetMatrix(ACameraActor* Camera,FVector Pos,FVector Aim,FVector Up,float HFov)
{
    Camera->SetActorLocationAndRotation(Pos,FRotationMatrix::MakeFromXZ(Aim-Pos,Up).Rotator());
    Camera->GetCameraComponent()->SetFieldOfView(HFov);
}
float HFOV(UWorld* W,float Vertical)
{
    FVector2D Size(1600,900);
    if(W->GetGameViewport())W->GetGameViewport()->GetViewportSize(Size);
    const float Aspect=Size.Y>0?Size.X/Size.Y:16.f/9;
    return FMath::Clamp(2.f*FMath::RadiansToDegrees(FMath::Atan(FMath::Max(1.46f,Aspect)*FMath::Tan(FMath::DegreesToRadians(Vertical*.5f)))),47.f,127.f);
}
}
void FPart::Show(bool Visible) const
{
    if(Mesh&&Mesh->IsVisible()!=Visible)Mesh->SetVisibility(Visible);
}
void FBinding::Color(FLinearColor C)
{
    if(!C.Equals(Last,.001f)){MID->SetVectorParameterValue("Tint",C);Last=C;}
}
void FRig::Clear()
{
    if(Root)Root->Destroy();
    *this=FRig();
}
static bool InServiceView(const Apex::J& Current)
{
    using namespace Apex;
    const auto Bay=Obj(Current,"bay");
    if(!Bay)return false;
    const auto Phase=Str(Current,"stage");
    if(Yes(Bay,"approach"))return Num(Bay,"distance")<=24.;
    return Phase=="box"||((Phase=="waiting"||Phase=="out")&&Num(Obj(Current,"pit"),"afterBox")<.92);
}

void FRig::Show(bool Visible)
{
    if(Root&&Root->IsHidden()==Visible)Root->SetActorHiddenInGame(!Visible);
}
namespace
{
void SetRange(UHierarchicalInstancedStaticMeshComponent* H,int Quality,bool Broadcast=false)
{
    if(H->ComponentHasTag("ForestShadow")){
        H->SetCastShadow(Quality>0);
        return;
    }
    if(H->ComponentHasTag("TrackCrew")){
        const int Limit=Broadcast?(Quality==0?23700:32900):(Quality==0?10400:Quality==1?16100:22300);
        H->SetCullDistances(Limit*3/4,Limit);
        H->SetCastShadow(Quality>=2);
        return;
    }
    if(H->ComponentHasTag("Audience")){
        // The telephoto view may fill the frame with seats 300 m away.
        // Reserve that extra draw distance only for trackside coverage.
        const int Limit=Broadcast?(Quality==0?33300:Quality==1?39900:46500):
            (Quality==0?9800:Quality==1?17400:26500);
        H->SetCullDistances(Limit*3/4,Limit);
        return;
    }
    const bool Shadow=H->ComponentHasTag("CanopyDepth");
    const bool Tree=Shadow||H->ComponentHasTag("Canopy"),Meadow=H->ComponentHasTag("Meadow");
    const int Limit=H->ComponentHasTag("Shrubs")?(Quality==0?4300:Quality==1?8100:11600):Meadow?(Quality==0?3200:Quality==1?5200:7500):Tree?
        (Quality==0?11600:Quality==1?20300:28300):(Quality==0?8750:Quality==1?16400:25500);
    H->SetCullDistances(Limit*3/4,Limit);
    H->SetCastShadow(Tree&&!H->ComponentHasTag("CanopyColour")&&Quality>0);
}
// In the low evening sun, the same shadow texel can see hundreds of leaves.
// Draw the original full-detail foliage in the colour pass, but use opaque
// silhouettes only where their long shadows can reach the driving corridor.
bool PlaceForestShadows(FRig& Road,const J& Data,int Quality)
{
    const auto& Rows=Arr(Data,"stands");
    if(Rows.IsEmpty())return false;
    TArray<FTransform> Batches[8];
    for(const auto& Row:Rows){
        const auto& T=Row->AsArray();
        const int Type=int(D(T,0));
        if(T.Num()!=7||Type<0||Type>=8)return false;
        const double Span=D(T,4)*.01;
        Batches[Type].Emplace(FRotator(0,D(T,6),0),Vec(T,1),FVector(Span,Span,D(T,5)*.01));
    }
    for(int K=0;K<8;++K){
        if(Batches[K].IsEmpty())continue;
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Models/spa_shade/SM_spa_shade_%03d"),K));
        if(!Asset)return false;
        auto* H=Add<UHierarchicalInstancedStaticMeshComponent>(Road.Root);
        H->SetStaticMesh(Asset);
        H->SetRenderInMainPass(false);H->SetRenderInDepthPass(false);
        H->SetVisibleInRayTracing(false);H->SetAffectDistanceFieldLighting(false);
        H->bReceivesDecals=false;H->bCastShadowAsTwoSided=true;
        H->ComponentTags.Add("ForestShadow");
        H->InstancingRandomSeed=2753+K;
        SetRange(H,Quality);
        H->bAutoRebuildTreeOnInstanceChanges=false;
        H->AddInstances(Batches[K],false,false,false);
        H->RegisterComponent();
        H->bAutoRebuildTreeOnInstanceChanges=true;
        H->BuildTreeIfOutdated(true,true);
    }
    UE_LOG(LogTemp,Display,TEXT("APEX FOREST %d opaque crowns for %d crossed trees"),Rows.Num(),I(Data,"billboards"));
    return true;
}
void Vegetation(FRig& Road,const J& Manifest,int Quality)
{
    const auto& Rows=Arr(Manifest,"growth");
    TArray<FTransform> Points[13];
    for(const auto& R:Rows){
        const auto& Plant=R->AsArray();
        if(Plant.Num()!=7)continue;
        const int Group=int(D(Plant,0));
        if(Group<0||Group>=13)continue;
        const double Width=D(Plant,4);
        Points[Group].Emplace(FRotator(0,D(Plant,6),0),Vec(Plant,1),FVector(Width,Width,D(Plant,5)));
    }
    for(int K=0;K<13;++K){
        if(!Points[K].Num())continue;
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Models/woodland/SM_woodland_%03d"),K));
        if(!Asset)continue;
        UStaticMesh* Shade=nullptr;
        if(K>=5&&K<=9)Shade=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Models/canopy_shade/SM_canopy_shade_%03d"),K-5));
        if(Shade){
            // Share plant transforms and culling. Keep trunk and major limb
            // geometry exactly aligned, and leave wind on the visible leaves.
            auto* Depth=Add<UHierarchicalInstancedStaticMeshComponent>(Road.Root);
            Depth->SetStaticMesh(Shade);
            Depth->ComponentTags.Add("CanopyDepth");
            Depth->SetRenderInMainPass(false);Depth->SetRenderInDepthPass(false);
            Depth->SetVisibleInRayTracing(false);Depth->SetAffectDistanceFieldLighting(false);
            Depth->bReceivesDecals=false;Depth->bCastShadowAsTwoSided=true;
            Depth->InstancingRandomSeed=9713+K*107;
            SetRange(Depth,Quality);
            Depth->bAutoRebuildTreeOnInstanceChanges=false;
            Depth->AddInstances(Points[K],false,false,false);
            Depth->RegisterComponent();
            Depth->bAutoRebuildTreeOnInstanceChanges=true;
            Depth->BuildTreeIfOutdated(true,true);
        }
        auto* Greenery=Add<UHierarchicalInstancedStaticMeshComponent>(Road.Root);
        if(Shade)Greenery->ComponentTags.Add("CanopyColour");
        Greenery->SetStaticMesh(Asset);
        Greenery->ComponentTags.Add(K<5?FName(TEXT("Meadow")):K>=10?FName(TEXT("Shrubs")):FName(TEXT("Canopy")));
        SetRange(Greenery,Quality);
        Greenery->InstancingRandomSeed=9713+K*107;
        Greenery->bAutoRebuildTreeOnInstanceChanges=false;
        Greenery->SetCollisionProfileName("NoCollision");
        Greenery->AddInstances(Points[K],false,false,false);
        Greenery->RegisterComponent();
        Greenery->bAutoRebuildTreeOnInstanceChanges=true;
        Greenery->BuildTreeIfOutdated(true,true);
    }
    UE_LOG(LogTemp,Display,TEXT("APEX VEGETATION %s %d instances"),*Road.Id,Rows.Num());
}
bool PlaceStaff(FRig& Circuit,const J& Data,int Quality,bool Broadcast)
{
    const auto& People=Arr(Data,"people");
    if(!People.Num())return false;
    TArray<FTransform> Jobs[26];
    for(const auto& Row:People){
        const auto& C=Row->AsArray();
        const int Job=int(D(C,0));
        if(C.Num()!=6||Job<0||Job>=26)return false;
        Jobs[Job].Emplace(FRotator(0,D(C,4),0),Vec(C,1),FVector(D(C,5)));
    }
    for(int j=0;j<26;j++){
        if(!Jobs[j].Num())continue;
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Models/trackcrew/SM_trackcrew_%03d"),j));
        if(!Asset)return false;
        auto* H=Add<UHierarchicalInstancedStaticMeshComponent>(Circuit.Root);
        H->SetStaticMesh(Asset);
        if(!Circuit.People)Circuit.People=H->CreateDynamicMaterialInstance(0);
        if(!Circuit.People)return false;
        H->SetMaterial(0,Circuit.People);
        H->SetCollisionProfileName("NoCollision");
        H->SetAffectDistanceFieldLighting(false);H->bReceivesDecals=false;
        H->ComponentTags.Add("TrackCrew");
        H->InstancingRandomSeed=119+j*347;
        SetRange(H,Quality,Broadcast);
        H->bAutoRebuildTreeOnInstanceChanges=false;
        H->AddInstances(Jobs[j],false,false,false);
        H->RegisterComponent();H->bAutoRebuildTreeOnInstanceChanges=true;
        H->BuildTreeIfOutdated(true,true);
    }
    for(const auto& Row:Arr(Data,"views")){
        const auto& V=Row->AsArray();
        if(V.Num()!=6)return false;
        Circuit.Viewpoints.Add({int(D(V,0)),D(V,1),Vec(V,2),D(V,5)});
    }
    Circuit.Count=People.Num();
    UE_LOG(LogTemp,Display,TEXT("APEX MARSHALS %s %d at %d posts"),*Circuit.Id,People.Num(),Arr(Data,"locations").Num());
    return true;
}
void SeatAudience(FRig& Road,const J& Manifest,int Quality,bool Broadcast)
{
    const auto& Rows=Arr(Manifest,"terraces");
    if(!Rows.Num())return;
    FRandomStream RNG(2548);
    TArray<FTransform> Instances[33];
    int Seats=0,People=0;
    for(const auto& R:Rows){
        const auto& Cells=R->AsArray();
        const FVector Origin=Vec(Cells);
        const auto Orientation=FRotator(0,D(Cells,3),0);
        const FVector Across=Orientation.RotateVector(FVector(0,1,D(Cells,4)));
        const FVector Back=Orientation.RotateVector(FVector(-D(Cells,8)*100,0,D(Cells,9)*100));
        const int Width=int(D(Cells,5)),Depth=int(D(Cells,7));
        if(Width>=6&&Depth>1)
            Road.Viewpoints.Add({0,0.,Origin+100*D(Cells,6)*((Width-1)*.5)*Across,Orientation.Yaw});
        const double Vacancy=RNG.FRandRange(.025f,.19f);
        TArray<int> Neighbours;
        Neighbours.Init(0,Width*Depth);
        for(int j=0;j<Depth;j++)for(int i=0;i<Width;i++){
            int Shape=RNG.FRand()<Vacancy?0:RNG.RandRange(1,32);
            // Avoid clusters of the same person and gesture in visible rows.
            if(Shape){
                for(int n=0;n<32;n++){
                    bool Twin=false;
                    for(int k=FMath::Max(0,j-2);k<=j&&!Twin;++k)
                        for(int x=FMath::Max(0,i-3);x<FMath::Min(Width,i+4);++x)
                            if(Neighbours[k*Width+x]==Shape){Twin=true;break;}
                    if(!Twin)break;
                    Shape=1+(Shape+10)%32;
                }
                Neighbours[j*Width+i]=Shape;
            }
            const FVector Where=Origin+100*D(Cells,6)*i*Across+j*Back;
            const FRotator Facing(0,Orientation.Yaw+RNG.FRandRange(-8.f,8.f),0);
            Instances[Shape].Emplace(Facing,Where,FVector(RNG.FRandRange(.94f,1.056f),RNG.FRandRange(.921f,1.056f),RNG.FRandRange(.924f,1.068f)));
            Seats++;People+=int(Shape>0);
        }
    }
    for(int j=0;j<33;j++){
        if(!Instances[j].Num())continue;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Models/crowd/SM_crowd_%03d"),j));
        if(!Mesh)continue;
        auto* H=Add<UHierarchicalInstancedStaticMeshComponent>(Road.Root);
        H->SetStaticMesh(Mesh);
        H->SetCastShadow(false);H->SetAffectDistanceFieldLighting(false);
        H->SetCollisionProfileName("NoCollision");
        if(!Road.People)Road.People=H->CreateDynamicMaterialInstance(0);
        if(Road.People)H->SetMaterial(0,Road.People);
        H->ComponentTags.Add("Audience");SetRange(H,Quality,Broadcast);
        H->InstancingRandomSeed=j*314+87;
        H->bAutoRebuildTreeOnInstanceChanges=false;
        H->AddInstances(Instances[j],false,false,false);
        H->RegisterComponent();
        H->bAutoRebuildTreeOnInstanceChanges=true;
        H->BuildTreeIfOutdated(true,true);
    }
    Road.Count=People;
    UE_LOG(LogTemp,Display,TEXT("APEX TRIBUNE %s: seated %d / %d"),*Road.Id,People,Seats);
}
}
bool FApexSession::LoadRig(FRig& Rig,const FString& Id,bool Other)
{
    if(Rig.Id==Id)return true;
    Rig.Clear();
    auto Data=Read(Id+TEXT(".json"));
    if(!Data){Failure=TEXT("Rig manifest missing: ")+Id;return false;}
    Rig.Root=MakeHost(World);
    Rig.Id=Id;
    Rig.Eye=Vec(Arr(Data,"eye"));
    Rig.HalfLength=100.*Num(Obj(Data,"dim"),"L",2.26);
    const bool NightRig=Id.StartsWith("night_");
    if(NightRig){
        NightSources=Masts;
        for(const auto& Row:Arr(Data,"lights")){
            const auto& L=Row->AsArray();
            if(L.Num()!=8)continue;
            const auto P=Vec(L,1);
            const auto Aim=Vec(L,4)-P;
            NightSources.Add({D(L,0),P,Aim.Rotation(),D(L,7)>0,Aim.Size()});
        }
    }
    int Index=0;
    const bool Track=Id.StartsWith("track_"),Site=Id.StartsWith("event_");
    if(Site&&!PlaceStaff(Rig,Data,LastQuality,Obj(F,"trackCam").IsValid())){
        Failure=TEXT("Missing track personnel in ")+Id;return false;
    }
    if(Track){
        LastBoardTick=INDEX_NONE;
        SeatAudience(Rig,Data,LastQuality,Obj(F,"trackCam").IsValid());
        Vegetation(Rig,Data,LastQuality);
        if(Id=="track_spa"&&!PlaceForestShadows(Rig,Read(TEXT("spa_shade.json")),LastQuality)){
            Failure=TEXT("Missing Spa forest silhouettes");return false;
        }
        Masts.Reset();
        for(const auto& R:Arr(Data,"lights")){
            const auto& L=R->AsArray();
            if(L.Num()!=7)continue;
            const auto P=Vec(L,1);
            const auto Aim=Vec(L,4)-P;
            Masts.Add({D(L,0),P,Aim.Rotation(),false,Aim.Size()});
        }
    }
    // Per-circuit surfaces with identical source materials share weather
    // and wind inputs across mesh tiles. Car finishes remain independent.
    TMap<UMaterialInterface*,UMaterialInstanceDynamic*> Shared;
    for(const auto& PV:Arr(Data,"parts")){
        const auto& Part=PV->AsObject();
        const FString Role=Str(Part,"role");
        const FString Path=FString::Printf(TEXT("/Game/Models/%s/SM_%s_%03d"),*Id,*Id,Index++);
        if(Other&&(Role=="cockpit"||Role=="steeringWheel"||Role.StartsWith("arm")||Role.StartsWith("hand")))continue;
        UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Asset){Failure=TEXT("Missing mesh ")+Path;UE_LOG(LogTemp,Error,TEXT("%s"),*Failure);return false;}
        auto* Mesh=Add<UStaticMeshComponent>(Rig.Root);
        Mesh->SetStaticMesh(Asset);
        // Only rivals use distance LOD. The driver's own geometry and studio
        // views stay at the authored detail even through a camera cut.
        if(Id.StartsWith("car_")&&(!Other||FParse::Param(FCommandLine::Get(),TEXT("ApexFullMeshes"))))
            Mesh->SetForcedLodModel(1);
        Mesh->bReceivesDecals=false;
        const FVector Pivot=Vec(Arr(Part,"pivot"));
        Mesh->SetRelativeLocation(Pivot);
        const int Wheel=(Role.StartsWith("wheel")||Role.StartsWith("rotor")||Role.StartsWith("blur")||Role.StartsWith("brake"))?FCString::Atoi(*Role.Right(1)):-1;
        if(Track){
            Mesh->SetCullDistance(Role.StartsWith("far")?450000:Role.StartsWith("wide")?195000:126000);
            const auto& Sections=Arr(Part,"list");
            // Mixed cells still cast their original shadows (signs, lamps).
            const bool Cards=Id=="track_spa"&&Role.StartsWith("wide")&&!Sections.IsEmpty()&&
                !Sections.ContainsByPredicate([](const auto& V){
                    return Str(V->AsObject(),"type")!="Foliage"||Str(V->AsObject(),"tex")!="Canopy";
                });
            Mesh->SetCastShadow(!Cards&&!Role.StartsWith("far"));
            if(Cards)Mesh->ComponentTags.Add("ForestColour");
        }
        if(NightRig){Mesh->SetCastShadow(false);Mesh->SetCullDistance(136000);}
        if(Site){
            Mesh->SetCullDistance(Role.StartsWith("venue")&&Index<=Arr(Data,"locations").Num()?36700:60600);
            Mesh->SetCastShadow(true);
        }
        if(Role.StartsWith("wheel")&&Wheel>=0&&Wheel<4){Rig.WheelState[Wheel].Radius=Pivot.Z;Rig.WheelState[Wheel].Mount=Pivot;}
        if(Role.StartsWith("blur"))Mesh->SetCastShadow(false);
        Mesh->RegisterComponent();
        Rig.Parts.Add({Role,Pivot,Mesh,Wheel});
        int Slot=0;
        for(const auto& S:Arr(Part,"list")){
            FString Fx=Str(S->AsObject(),"fx");
            const auto Type=Str(S->AsObject(),"type");
            if(Fx.IsEmpty()&&Type=="Paint")Fx="clearcoat";
            if(Fx.IsEmpty()&&Type=="Road")Fx="road";
            if(Type=="Pennant")Fx="flag";
            if(Fx.IsEmpty()&&(Type=="Ballast"||Type=="Verge"||Type=="Barrier"||Type=="Concrete"))Fx="porous";
            if(!Fx.IsEmpty()&&Fx!="camp"&&Fx!="post"){
                const int Actual=Mesh->GetMaterialIndex(FName(*FString::Printf(TEXT("Surface_%02d"),Slot)));
                const int MaterialSlot=Actual<0?Slot:Actual;
                auto* Source=Mesh->GetMaterial(MaterialSlot);
                const bool Batch=NightRig||Track&&(Fx=="road"||Fx=="porous"||Fx=="flag");
                if(Batch&&Source&&Shared.Contains(Source)){
                    Mesh->SetMaterial(MaterialSlot,Shared.FindChecked(Source));
                    ++Slot;continue;
                }
                auto* MID=Mesh->CreateDynamicMaterialInstance(MaterialSlot);
                if(MID){
                    if(Batch&&Source)Shared.Add(Source,MID);
                    int Channel=Fx=="link"?FCString::Atoi(*Role.Right(1)):Wheel;
                    if(Fx=="beacon"&&Site){
                        const auto& Stations=Arr(Data,"locations");
                        if(Stations.IsValidIndex(Index-1))Channel=int(D(Stations[Index-1]->AsArray(),0));
                    }
                    Rig.Materials.Add({Fx,MID,Channel});
                    if(NightRig&&Fx=="stripLight")Rig.Materials.Last().Color(FLinearColor(5.5f,6.4f,8.f));
                    if(Fx=="clearcoat"){
                        const bool StudioCar=&Rig==&DisplayCar;
                        MID->SetTextureParameterValue("Environment",StudioCar?StudioHDR.Get():DayHDR.Get());
                        MID->SetScalarParameterValue("Reflection",StudioCar?.48f:Track?.67f:.365f);
                        MID->SetScalarParameterValue("Polish",StudioCar?.085f:.138f);
                    }
                }
            }
            ++Slot;
        }
    }
    if(!Other&&Id.StartsWith("car_")&& &Rig!=&DisplayCar){
        const int Brand=I(Vehicle(Id.Mid(4)),"color");
        const FColor Team(uint8(Brand>>16),uint8(Brand>>8),uint8(Brand),255);
        for(int j=0;j<2;j++)if(!Rig.Gloves[j].Init(Rig.Root,j,Team)){
            Failure=TEXT("Cannot read the driving glove surface");return false;
        }
    }
    return true;
}
void FApexSession::MakeScene()
{
    Host=MakeHost(World);
    Cam=World->SpawnActor<ACameraActor>();
    auto* Sensor=Cam->GetCameraComponent();
    Sensor->SetConstraintAspectRatio(false);
    Sensor->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    Sensor->bOverrideAspectRatioAxisConstraint=true;
    PC->SetViewTarget(Cam);
    auto& PP=Sensor->PostProcessSettings;
    PP.bOverride_AutoExposureMethod=true;PP.AutoExposureMethod=AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;PP.AutoExposureApplyPhysicalCameraExposure=false;
    PP.bOverride_AutoExposureBias=true;PP.AutoExposureBias=0;
    PP.bOverride_VignetteIntensity=true;PP.VignetteIntensity=.27f;
    PP.bOverride_BloomIntensity=true;PP.BloomIntensity=.34f;
    PP.bOverride_MotionBlurAmount=true;PP.MotionBlurAmount=.21f;
    PP.bOverride_MotionBlurMax=true;PP.MotionBlurMax=3.5f;
    PP.bOverride_MotionBlurTargetFPS=true;PP.MotionBlurTargetFPS=60;
    PP.bOverride_AmbientOcclusionIntensity=true;PP.AmbientOcclusionIntensity=1.12f;
    PP.bOverride_AmbientOcclusionRadius=true;PP.AmbientOcclusionRadius=78;
    PP.bOverride_ColorContrast=true;PP.ColorContrast=FVector4(1.035,1.03,1.02,1);
    PP.bOverride_ColorSaturation=true;PP.ColorSaturation=FVector4(1,1,1,.94);
    PP.bOverride_SceneFringeIntensity=true;PP.SceneFringeIntensity=.14f;

    Sun=Add<UDirectionalLightComponent>(Host);
    Sun->SetCastShadows(true);Sun->SetDynamicShadowDistanceMovableLight(17800);
    Sun->SetDynamicShadowCascades(4);Sun->SetCascadeDistributionExponent(3.7f);
    Sun->SetCascadeTransitionFraction(.18f);Sun->SetShadowBias(.37f);
    Sun->SetShadowSlopeBias(.46f);Sun->SetLightSourceAngle(1.2f);
    Sun->RegisterComponent();
    Sky=Add<USkyLightComponent>(Host);
    Sky->SourceType=SLS_SpecifiedCubemap;
    Sky->bLowerHemisphereIsBlack=true;
    Sky->SetLowerHemisphereColor(FLinearColor(.055f,.048f,.046f));
    auto Cube=[](const FString& Name){return LoadObject<UTextureCube>(nullptr,*(TEXT("/Game/Surface/T_")+Name));};
    DayHDR.Reset(Cube("Clear"));CloudHDR.Reset(Cube("Cloud"));MistHDR.Reset(Cube("Mist"));
    StudioHDR.Reset(Cube("Studio"));ArdennesHDR.Reset(Cube("Horizon"));
    InterTread.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/Surface/T_Inter.T_Inter")));
    WetTread.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/Surface/T_Wet.T_Wet")));
    for(int k=0;k<3;k++)Swept[k].Reset(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Surface/T_Rapid%d"),k)));
    VisorGlass=Instance("M_Visor",Sensor);
    Sensor->PostProcessSettings.AddBlendable(VisorGlass,1.f);
    if(VisorGlass)VisorGlass->SetScalarParameterValue("RainStrength",0.f);
    Sky->SetCubemap(ArdennesHDR.Get());
    Sky->SetCastShadows(false);
    Sky->RegisterComponent();
    Dome=Add<UStaticMeshComponent>(Host);
    Dome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    Dome->SetAffectDistanceFieldLighting(false);Dome->SetCastShadow(false);Dome->SetWorldScale3D(FVector(12400));
    Firmament=Instance("M_Sky",Dome);
    Dome->SetMaterial(0,Firmament);
    Dome->RegisterComponent();
    Fog=Add<UExponentialHeightFogComponent>(Host);
    Fog->SetFogHeightFalloff(.15f);Fog->SetStartDistance(3300);
    Fog->SetFogDensity(.012f);Fog->SetFogMaxOpacity(.83f);
    Fog->SetFogCutoffDistance(700000);
    Fog->RegisterComponent();
#if WITH_EDITOR
    // The first cockpit appearance can trigger on-demand compilation of the
    // shared display material. Prime it at scene setup, never during a pass.
    if(auto* Panel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/MI_Panel_White")))Panel->EnsureIsComplete();
#endif
    Rear=UKismetRenderingLibrary::CreateRenderTarget2D(PC,640,160,RTF_RGBA16f);
    Display=UKismetRenderingLibrary::CreateRenderTarget2D(PC,1024,320,RTF_RGBA8);
    Display->AddToRoot();
    EventDisplay.Reset(UKismetRenderingLibrary::CreateRenderTarget2D(PC,1024,512,RTF_RGBA8,FLinearColor::Black,true));
    Mirror=Add<USceneCaptureComponent2D>(Host);
    Mirror->TextureTarget=Rear;Mirror->FOVAngle=84;
    Mirror->bCaptureEveryFrame=false;Mirror->bCaptureOnMovement=false;
    Mirror->CaptureSource=SCS_SceneColorHDR;
    Mirror->MaxViewDistanceOverride=43000;
    Mirror->ShowFlags.SetDynamicShadows(false);
    Mirror->ShowFlags.SetMotionBlur(false);
    Mirror->ShowFlags.SetScreenSpaceReflections(false);
    Mirror->ShowFlags.SetAmbientOcclusion(false);
    Mirror->ShowFlags.SetTemporalAA(false);
    Mirror->RegisterComponent();
    EnamelProbe=Add<USceneCaptureComponentCube>(Host);
    auto* EnvironmentRT=NewObject<UTextureRenderTargetCube>(EnamelProbe);
    EnvironmentRT->bAutoGenerateMips=true;
    EnvironmentRT->Init(256,PF_FloatRGBA);
    EnamelProbe->TextureTarget=EnvironmentRT;
    EnamelProbe->bCaptureEveryFrame=false;
    EnamelProbe->bCaptureOnMovement=false;
    EnamelProbe->MaxViewDistanceOverride=750000;
    EnamelProbe->ShowFlags.SetMotionBlur(false);
    EnamelProbe->ShowFlags.SetScreenSpaceReflections(false);
    EnamelProbe->ShowFlags.SetTemporalAA(false);
    EnamelProbe->ShowFlags.SetAmbientOcclusion(false);
    EnamelProbe->RegisterComponent();
    Line=Add<UProceduralMeshComponent>(Host);
    Sparks=Add<UProceduralMeshComponent>(Host);
    Debris=Add<UProceduralMeshComponent>(Host);
    Smoke=Add<UProceduralMeshComponent>(Host);
    Tracks=Add<UProceduralMeshComponent>(Host);
    Shower=Add<UProceduralMeshComponent>(Host);
    Spray=Add<UProceduralMeshComponent>(Host);
    WaterSheet=Add<UProceduralMeshComponent>(Host);
    Glints=Add<UProceduralMeshComponent>(Host);
    for(auto* C:{Line,Sparks,Debris,Smoke,Shower,Spray,Glints,Tracks,WaterSheet}){
        C->SetCastShadow(false);C->SetAffectDistanceFieldLighting(false);
        C->SetCanEverAffectNavigation(false);
        auto* Material=Instance(C==Debris?"M_Laminate":C==Line||C==Sparks?"M_Light":C==Spray?"M_Wake":C==WaterSheet?"M_Sheet":C==Shower?"M_Streak":"M_Smoke",C);
        if(C==WaterSheet)JetSurface=Material;
        if(C==Glints&&Material){
            auto* Strip=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Surface/T_ReflectedLamp.T_ReflectedLamp"));
            if(Strip)Material->SetTextureParameterValue("Base",Strip);
        }
        C->SetMaterial(0,Material);C->RegisterComponent();
    }
    for(int i=0;i<4;i++){
        auto* Light=Add<USpotLightComponent>(Host);
        Light->SetVisibility(false);
        Light->SetCastShadows(false);Light->SetAttenuationRadius(5100);
        Light->SetInnerConeAngle(18);Light->SetOuterConeAngle(58);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetSourceRadius(18);Light->SetSoftSourceRadius(48);
        Light->SetLightColor(FLinearColor(.81f,.91f,1));
        Light->RegisterComponent();Floods.Add(Light);
    }
    Studio=MakeHost(World);Studio->SetActorLocation(StudioOrigin);
    auto Decor=[this](const TCHAR* Shape,FVector Pos,FVector Scale3,FLinearColor Tint,bool Glow=false){
        auto* O=Add<UStaticMeshComponent>(Studio);
        O->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Shape));O->SetRelativeLocation(Pos);
        O->SetRelativeScale3D(Scale3);
        auto* MI=Instance(Glow?"M_Light":"M_Finish",O);
        MI->SetVectorParameterValue("Tint",Tint);O->SetMaterial(0,MI);O->RegisterComponent();
        return O;
    };
    const TCHAR* Disc=TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
    const TCHAR* Box=TEXT("/Engine/BasicShapes/Cube.Cube");
    Decor(Disc,FVector(0,0,-19),FVector(9.6,9.6,.36),RGB(0x4b5560));
    Decor(Disc,FVector(0,0,-24),FVector(9.76,9.76,.406),FLinearColor(1.65f,.078f,.045f),true);
    Decor(Box,FVector(0,0,-68),FVector(70,70,.5),RGB(0x181e24));
    for(int i=0;i<24;++i){
        const float A0=i*UE_PI/12;
        FVector Rad(FMath::Cos(A0),FMath::Sin(A0),0);
        auto* Wall=Decor(Box,Rad*1220+FVector(0,0,285),FVector(.4,3.4,7),RGB(0x20242a));
        Wall->SetRelativeRotation(Rad.Rotation());
        auto* Bar=Decor(Box,Rad*1196+FVector(0,0,76),FVector(.05,3.25,.055),RGB(i%6<2?0xff2030:0xd5eaff)*2.7f,true);
        Bar->SetRelativeRotation(Rad.Rotation());
        if(i%3==0)Decor(Box,Rad*1182+FVector(0,0,303),FVector(.14,.14,3.81),FLinearColor(3,3.2f,3.4f),true);
    }
    Decor(Box,FVector(0,0,635),FVector(36,36,.4),RGB(0x32373a));
    for(int i=0;i<3;++i){
        FVector P(i==0?150:-340,i==0?-310:i==1?290:-165,i==2?210:415);
        auto* Light=Add<URectLightComponent>(Studio);
        Light->SetRelativeLocation(P);Light->SetRelativeRotation((-P).Rotation());
        Light->SetSourceWidth(420);Light->SetSourceHeight(115);
        Light->SetIntensity(i==2?520:820);
        Light->SetLightColor(i==0?FLinearColor(1,.91f,.84f):i==1?FLinearColor(.64f,.8f,1):FLinearColor(1,.29f,.2f));
        Light->SetCastShadows(i==0);Light->RegisterComponent();
        StudioLights.Add(Light);
    }
    Studio->SetActorHiddenInGame(true);
}
void FApexSession::SetQuality(int Q)
{
    LastQuality=Q;
    for(auto* Root:{Road.Root,EventSite.Root})if(Root){
        TArray<UHierarchicalInstancedStaticMeshComponent*> Fans;
        Root->GetComponents(Fans);for(auto* C:Fans)SetRange(C,Q,Obj(F,"trackCam").IsValid());
    }
    auto Set=[](const TCHAR* Key,int Value){
        if(auto* C=IConsoleManager::Get().FindConsoleVariable(Key))C->Set(Value,ECVF_SetByCode);
    };
    Set(TEXT("r.ScreenPercentage"),Q==0?78:Q==3?86:100);
    Set(TEXT("r.AntiAliasingMethod"),Q>=2?4:2);
    Set(TEXT("r.TSR.History.ScreenPercentage"),Q>=2?125:100);
    Set(TEXT("r.TSR.ShadingRejection.Flickering"),1);
    Set(TEXT("r.DynamicGlobalIlluminationMethod"),Q==3?1:0);
    Set(TEXT("r.ReflectionMethod"),Q==3?1:2);
    auto& PP=Cam->GetCameraComponent()->PostProcessSettings;
    PP.bOverride_DynamicGlobalIlluminationMethod=true;
    PP.DynamicGlobalIlluminationMethod=Q==3?EDynamicGlobalIlluminationMethod::Lumen:EDynamicGlobalIlluminationMethod::None;
    PP.bOverride_ReflectionMethod=true;
    PP.ReflectionMethod=Q==3?EReflectionMethod::Lumen:EReflectionMethod::ScreenSpace;
    PrevWeather=-1.f;
    ProbeKey.Empty();
    Set(TEXT("r.Shadow.MaxCSMResolution"),Q>=2?4096:Q==1?2048:1024);
    Set(TEXT("r.SSR.Quality"),Q==0?0:Q>=2?3:2);
    Set(TEXT("r.AmbientOcclusionLevels"),Q==0?1:2);
    Set(TEXT("r.MaxAnisotropy"),Q==0?4:16);
    Set(TEXT("r.MotionBlurQuality"),Q==0?1:3);
    Sun->SetDynamicShadowCascades(Q==0?2:4);
    Sun->SetDynamicShadowDistanceMovableLight(Q==0?9500:Q==1?17800:22800);
}
void FApexSession::UpdateLighting(float E)
{
    const auto Climate=Obj(F,"climate");
    const bool Gallery=LastScene=="garage",Ceremony=LastScene=="podium",Parked=Gallery||Ceremony;
    const bool Speedway=Str(F,"track")=="daytona";
    const float Cloud=Parked?0.f:float(Num(Climate,"cloud"));
    const float Rain=Parked?0.f:float(Num(Climate,"rain"));
    const bool Storm=Str(Obj(F,"options"),"weather")=="rain";
    const bool Night=!Parked&&Yes(F,"night");
    if(Firmament&&!Parked){
        const double Clock=Str(F,"state")=="ready"?Elapsed:Num(Obj(F,"venue"),"time");
        Firmament->SetScalarParameterValue("SkySeconds",Clock);
    }
    const auto Environment=Gallery?StudioHDR.Get():Speedway?DayHDR.Get():ArdennesHDR.Get();
    const auto SkyOvercast=Storm?MistHDR.Get():CloudHDR.Get();
    const bool BehindWheel=Test.Active&&Test.Sequence.IsValidIndex(Test.Shot)&&Test.Sequence[Test.Shot].Contains("knuckle");
    const FString Id=Str(F,"track")+LastScene+Str(Obj(F,"options"),"weather")+(BehindWheel?TEXT("-finger"):TEXT(""))+(Night?TEXT("-night"):TEXT(""));
    if(ClimateId==Id&&FMath::Abs(E-PrevWeather)<.002f&&FMath::Abs(Cloud-PrevCloud)<.003f&&FMath::Abs(Rain-PrevRain)<.003f)return;
    ClimateId=Id;PrevWeather=E;PrevCloud=Cloud;PrevRain=Rain;
    Sun->SetWorldRotation(FRotator((Speedway?-42.:-36.)+E*(Speedway?33.:28.),127-17*E,0));
    Sun->SetLightColor(Blend(FLinearColor(1,.911f,.82f),FLinearColor(1,.441f,.224f),E*(1-Cloud*.74f)));
    Sun->SetIntensity((4.32f-1.87f*E)*(1-.866f*Cloud)*(1-.41f*Rain));
    Sun->SetLightSourceAngle(.93f+Cloud*4.16f+E*.41f);
    Sky->SetCubemapBlend(Environment,SkyOvercast,Cloud);
    Sky->SetIntensity(Gallery?.83f:((Speedway?1.29f:1.37f)-.49f*E+.166f*Cloud*E)*(1-.209f*Cloud-.16f*Rain));
    Fog->SetFogInscatteringColor(Blend(Blend(FLinearColor(.56f,.68f,.84f),FLinearColor(.71f,.345f,.276f),E),FLinearColor(.452f,.539f,.64f),Cloud));
    Fog->SetFogDensity(.0076f+.0087f*Cloud+.063f*Rain+.003f*E);
    Fog->SetDirectionalInscatteringExponent(9.6f-3.5f*Cloud);
    Fog->SetDirectionalInscatteringStartDistance(4200-1700*Rain);
    Fog->SetDirectionalInscatteringColor(Blend(FLinearColor(.92f,.82f,.735f),FLinearColor(1.f,.424f,.159f),E)*(.119f+.27f*E)*(1-.88f*Cloud));
    Fog->SetStartDistance(3400-2175*Rain);
    if(Night){
        Sun->SetWorldRotation(FRotator(-13.,Speedway?58.:148.,0.));
        Sun->SetLightColor(FLinearColor(.37f,.565f,1.f));
        Sun->SetIntensity((.37f-.26f*Cloud)*(1-.42f*Rain));
        Sun->SetLightSourceAngle(2.1f);
        Sky->SetIntensity(.138f-.037f*Rain);
        Fog->SetFogInscatteringColor(Blend(FLinearColor(.023f,.041f,.079f),FLinearColor(.116f,.158f,.212f),Rain));
        Fog->SetDirectionalInscatteringColor(FLinearColor(.015f,.021f,.044f));
        Fog->SetFogDensity(.008f+.006f*Cloud+.052f*Rain);
    }
    if(Firmament){
        Firmament->SetScalarParameterValue("NightLevel",Night?1.f:0.f);
        Firmament->SetTextureParameterValue("Sky",Environment);
        Firmament->SetTextureParameterValue("Storm",SkyOvercast);
        Firmament->SetScalarParameterValue("Cloud",Cloud);
        Firmament->SetScalarParameterValue("RainLevel",Rain);
        Firmament->SetScalarParameterValue("Dusk",E);
        Firmament->SetScalarParameterValue("ProbeFloor",Speedway?.634f:.369f);
        const auto ToSun=-Sun->GetForwardVector();
        Firmament->SetVectorParameterValue("SunVector",FLinearColor(ToSun.X,ToSun.Y,ToSun.Z,1.f));
        const FLinearColor Clear=Speedway?FLinearColor(2.41f,2.48f,2.64f):FLinearColor(1.26f,1.39f,1.56f);
        Firmament->SetVectorParameterValue("Tint",Blend(Clear,FLinearColor(1.11f,.566f,.418f),E));
        Firmament->SetVectorParameterValue("Haze",FLinearColor(.52f,.603f,.69f)*(1-Rain*.26f));
    }
    auto& PP=Cam->GetCameraComponent()->PostProcessSettings;
    PP.bOverride_ScreenSpaceReflectionIntensity=true;
    PP.ScreenSpaceReflectionIntensity=83+Rain*17;
    PP.bOverride_ScreenSpaceReflectionQuality=true;PP.ScreenSpaceReflectionQuality=LastQuality>=2?91:68;
    PP.bOverride_ScreenSpaceReflectionMaxRoughness=true;PP.ScreenSpaceReflectionMaxRoughness=.61f;
    PP.bOverride_ColorSaturation=true;
    PP.bOverride_ColorContrast=true;
    PP.bOverride_ColorGainShadows=true;
    PP.bOverride_ColorGainHighlights=true;
    PP.bOverride_FilmToe=true;PP.FilmToe=.496f;
    PP.bOverride_FilmShoulder=true;PP.FilmShoulder=.299f;
    PP.ColorSaturation=FVector4(1,1,1,Gallery?1.:.966-.127*Cloud+.056*E);
    PP.ColorContrast=FVector4(1,1,1,Gallery?1.:1.014-.018*Cloud);
    PP.ColorGainShadows=FVector4(.981,.996,1.024+E*.031,1.);
    PP.ColorGainHighlights=FVector4(1.008+.011*E,1.,.985-.022*E,1.);
    PP.BloomIntensity=.286f+.073f*Cloud+.088f*E;
    PP.VignetteIntensity=Gallery?.18f:.239f;
    PP.AutoExposureBias=BehindWheel?1.21f:Gallery?.25f:float(.075+.19*Rain+.115*E+.74*E*Cloud+(Photo.Active?.18+Photo.Exposure:0.));
    if(Night){
        PP.ColorSaturation=FVector4(1.,1.,1.,.93-.06*Cloud);
        PP.ColorGainShadows=FVector4(.90,.976,1.115,1.);
        PP.ColorGainHighlights=FVector4(1.,1.,1.024,1.);
        PP.BloomIntensity=.56f+.16f*Rain;
        PP.FilmToe=.43f;
        PP.AutoExposureBias=.14f+.19f*Rain+(Photo.Active?float(Photo.Exposure):0.f);
    }
}
void FApexSession::SurfaceWater()
{
    const auto Climate=Obj(F,"climate");
    const float Drop=Test.SkipRoadWater?0.f:Num(Climate,"rain");
    const float Rolling=Str(F,"state")=="ready"?float(Elapsed):float(Num(F,"renderTime"));
    for(auto& B:Road.Materials){
        if(B.Fx=="flag"){
            B.MID->SetScalarParameterValue("WindTime",Rolling);
            B.MID->SetScalarParameterValue("WindLoad",.7f+.41f*Drop);
        }else if(Drop>.008f&&B.Fx=="road"){
            B.MID->SetScalarParameterValue("TimeSeconds",Rolling);
            B.MID->SetScalarParameterValue("RainAmount",Drop);
        }
    }
    const int Rows=Test.SkipRoadWater?0:I(Climate,"rows"),Revision=I(Climate,"tick");
    const float Wet=Test.SkipRoadWater?0.f:float(Num(Climate,"mean")),Cloud=float(Num(Climate,"cloud"));
    const bool Live=Rows>0&&Rows<1800;
    if(FMath::IsNearlyEqual(PrevFilm,Wet,.0001f)&&WaterRevision==Revision&&PrevRows==Rows)return;
    PrevFilm=Wet;WaterRevision=Revision;PrevRows=Rows;
    if(Live){
        if(!WaterTexture.IsValid()||WaterTexture->GetSizeY()!=Rows){
            WaterTexture.Reset(UTexture2D::CreateTransient(15,Rows,PF_G8));
            WaterTexture->SRGB=false;WaterTexture->NeverStream=true;
            WaterTexture->Filter=TF_Bilinear;WaterTexture->AddressX=TA_Clamp;WaterTexture->AddressY=TA_Wrap;
            WaterTexture->UpdateResource();
        }
        auto* Bytes=static_cast<uint8*>(FMemory::Malloc(15*Rows));
        if(drive_read_water(VM,Bytes,15*Rows)==15*Rows){
            auto* Region=new FUpdateTextureRegion2D(0,0,0,0,15,Rows);
            WaterTexture->UpdateTextureRegions(0,1,Region,15,1,Bytes,
              [](uint8* Pixels,const FUpdateTextureRegion2D* Regions){FMemory::Free(Pixels);delete Regions;});
        }else FMemory::Free(Bytes);
    }
    for(auto& B:Road.Materials){
        if(B.Fx=="road"){
            B.MID->SetScalarParameterValue("Wet",Wet);
            B.MID->SetScalarParameterValue("RainAmount",Drop);
            B.MID->SetScalarParameterValue("LiveWater",Live?1.f:0.f);
            if(Live){
                B.MID->SetTextureParameterValue("Film",WaterTexture.Get());
                const float V=-2.f/float(Num(Venue,"length",7004));
                B.MID->SetVectorParameterValue("WaterUV",FLinearColor(14.f/107.25f,V,.5f/15.f,.5f/Rows-V));
            }
        }else if(B.Fx=="porous")B.MID->SetScalarParameterValue("Wet",Wet);
    }
    for(auto& R:Cars)for(auto& B:R.Materials)if(B.Fx=="clearcoat"){
        B.MID->SetTextureParameterValue("Environment",Cloud>.63f?CloudHDR.Get():DayHDR.Get());
        B.MID->SetScalarParameterValue("Reflection",.31f-.15f*Cloud+.052f*Wet);
        B.MID->SetScalarParameterValue("Polish",.138f-.053f*Wet);
    }
}
void FApexSession::RaceWeekend()
{
    // All cues come from the time and position of the same rendered vehicle.
    // No Tick accumulation: changing camera, pausing and rewinding leave the
    // animation at the same point of the event.
    const auto Figures=Obj(F,"venue");
    const float Clock=float(Num(Figures,"time"));
    const auto Pos=Vec(Arr(Car,"xyz"));
    const float Rain=float(Num(Obj(F,"climate"),"rain"));
    const bool CameraTest=Test.Active&&Test.Sequence.IsValidIndex(Test.Shot)&&Test.Sequence[Test.Shot].StartsWith("stands");
    const float Response=CameraTest&&Test.Sequence[Test.Shot].EndsWith("cheer")?1.f:float(Num(Figures,"reaction"));
    for(auto* Group:{Road.People,EventSite.People})if(Group){
        const bool IsCrew=Group==EventSite.People;
        Group->SetScalarParameterValue("RaceTime",Clock);
        Group->SetScalarParameterValue("Excitement",IsCrew?.09f:Response);
        Group->SetVectorParameterValue("PassingCar",FLinearColor(Pos.X,Pos.Y,Pos.Z,1));
        Group->SetVectorParameterValue("Tint",FLinearColor(1.f-.136f*Rain,1.f-.099f*Rain,1.f-.043f*Rain,1.f));
    }
    if(CameraTest&&Test.Sequence[Test.Shot].EndsWith("empty")){
        TArray<UHierarchicalInstancedStaticMeshComponent*> Seats;
        Road.Root->GetComponents(Seats);
        for(auto* H:Seats)if(H->ComponentHasTag("Audience"))H->SetVisibility(false);
        TestSeatsHidden=true;
    }else if(TestSeatsHidden){
        TArray<UHierarchicalInstancedStaticMeshComponent*> Seats;
        Road.Root->GetComponents(Seats);
        for(auto* H:Seats)if(H->ComponentHasTag("Audience"))H->SetVisibility(true);
        TestSeatsHidden=false;
    }
    const double Length=Num(Venue,"length");
    const bool Blue=Yes(Figures,"blue");
    const auto& Flags=Arr(Figures,"caution");
    const float Pulse=.76f+.24f*FMath::Cos(12.56637f*Clock);
    const auto State=Str(F,"state");
    int Warn=0,Wave=0;
    for(auto& Binding:EventSite.Materials)if(Binding.Fx=="beacon"){
        const double Ahead=Wrap(Binding.Wheel-Num(Car,"s"),Length);
        bool Caution=false;
        for(const auto& Event:Flags)if(Wrap(Event->AsNumber()-Binding.Wheel,Length)<526.){Caution=true;break;}
        const bool Passing=Blue&&(Ahead<470.||Ahead>Length-45.);
        Warn+=int(Caution);Wave+=int(Passing&&!Caution);
        Binding.Color(Caution?FLinearColor(6.f*Pulse,2.76f*Pulse,.01f):
            Passing?FLinearColor(.018f,.87f*Pulse,7.5f*Pulse):
            State=="running"&&Clock<6.2f?FLinearColor(.024f,3.46f,.37f):RGB(0x1b222b));
    }
    LastBluePosts=Wave;LastCautionPosts=Warn;
}

void FApexSession::UpdateScene(float Dt)
{
    const FString State=Str(F,"state"),Ui=Str(F,"ui"),Track=Str(F,"track");
    const bool StudioView=Ui=="garage",Podium=State=="finished"&&!Obj(F,"moment")&&!Obj(F,"session")&&!Obj(F,"drill")&&!Obj(F,"tutorial");
    const FString Scene=StudioView?"garage":Podium?"podium":"track";
    if(State!="finished")LastPanel.Empty();
    const auto Weather=Obj(F,"climate");
    BladeCycle=FMath::Fmod(State=="ready"?Elapsed*(.36+.76*Num(Weather,"rain")):Num(Weather,"sweep"),1.);
    const bool GlassOn=!Photo.Active&&I(F,"cam")==1&&!LookRear&&!StudioView&&!Podium&&!Obj(Car,"crash")&&!Obj(F,"trackCam");
    if(VisorGlass){
        VisorGlass->SetScalarParameterValue("RainStrength",GlassOn?Num(Weather,"screen",Num(Weather,"rain")):0.f);
        VisorGlass->SetVectorParameterValue("ScreenData",FLinearColor(Num(Weather,"spray"),Num(Weather,"streak"),Num(Weather,"rain"),1.f));
        VisorGlass->SetScalarParameterValue("VehicleSpeed",Num(Car,"v"));
        VisorGlass->SetScalarParameterValue("ClosedCar",Yes(Model,"open")?0.f:1.f);
        VisorGlass->SetScalarParameterValue("RaceSeconds",State=="ready"?Elapsed:Num(F,"renderTime")+2.6-Num(F,"count"));
        VisorGlass->SetScalarParameterValue("BladePhase",BladeCycle);
    }
    const bool Cut=CloseHands!=Yes(F,"handsView")||LastScene!=Scene||LastCam!=I(F,"cam")||Yes(F,"reset");
    if(Cut){
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        BoostLens=0;LensSpeed=-1;LastMirror=LastDash=-100;LastCam=I(F,"cam");CloseHands=Yes(F,"handsView");
        LastScene=Scene;PrevWeather=-1;
        if(StudioView){GarageYaw=36;GarageElev=15;Zoom=1;Rotating=true;}
        else Dragging=false;
    }
    if(I(F,"quality")!=LastQuality)SetQuality(I(F,"quality"));
    UpdateLighting(StudioView||Podium?0:Num(F,"twilight"));
    Studio->SetActorHiddenInGame(!StudioView);
    for(auto* L:StudioLights)L->SetVisibility(StudioView);
    if(!LoadRig(Road,TEXT("track_")+Track))return;
    if(!LoadRig(PitShop,TEXT("pitshop"))||!LoadRig(EventSite,TEXT("event_")+Track))return;
    EventSite.Show(!Podium&&!StudioView);
    if(Podium||StudioView||!Obj(Car,"bay"))PitShop.Show(false);
    const bool Night=Yes(F,"night")&&!Podium&&!StudioView;
    if(Night&&!LoadRig(NightGrid,TEXT("night_")+Track))return;
    if(!Night)NightLighting(false);
    Road.Show(!Podium&&!StudioView);LightCircuit();
    Stage.Show(Podium);DisplayCar.Show(StudioView);
    if(StudioView||Podium){
        for(auto& C:Cars)C.Show(false);
        for(auto* C:{Line,Sparks,Debris,Smoke,Shower,Spray,Glints,Tracks,WaterSheet})C->SetVisibility(false);
        Cam->GetCameraComponent()->PostProcessSettings.MotionBlurAmount=PC->PlayerCameraManager->bGameCameraCutThisFrame?0.f:.06f;
        if(StudioView)Showroom(Dt);else Finish(Dt);
        return;
    }
    const auto& Field=Arr(F,"cars");
    FString Grid=Track;
    for(auto& Ref:Field){auto& C=Ref->AsObject();Grid+=Str(C,"vehicle")+Dig(I(C,"number"));}
    if(Grid!=LastGrid){
        for(auto& C:Cars)C.Clear();
        Cars.SetNum(Field.Num());
        Mirror->ClearHiddenComponents();
        for(int k=0;k<Cars.Num();k++){
            auto C=At(Field,k);
            if(!LoadRig(Cars[k],TEXT("car_")+Str(C,"vehicle"),k>0))return;
            Label(Cars[k],C);
        }
        Mirror->HideActorComponents(Cars[0].Root);
        Label(Road,Car);
        LastGrid=Grid;WaterRevision=-1;
    }
    RaceWeekend();
    UpdateTimingDisplay();
    SurfaceWater();
    for(auto& Bind:Road.Materials){
        const FString& Fx=Bind.Fx;
        if(Fx.StartsWith("start")){
            const int Number=FCString::Atoi(*Fx.Right(1));
            const int Lit=State=="countdown"?FMath::Min(5,1+FMath::FloorToInt((2.6-Num(F,"count"))/.432)):0;
            Bind.Color(Number<Lit?FLinearColor(9,.063f,.018f):State=="ready"?FLinearColor(1.1f,.018f,.009f):RGB(0x352225));
        }else if(Fx.StartsWith("pitlamp")){
            const int Id=FCString::Atoi(*Fx.Mid(7));
            const auto Status=Str(At(Field,Id/2),"stage");
            const bool Green=Status=="out"||Status=="lane",Stop=Status=="box"||Status=="waiting";
            Bind.Color(Id%2?(Green?FLinearColor(.22f,6,1.55f):RGB(0x173931)):(Stop?FLinearColor(7,.09f,.005f):RGB(0x491b23)));
        }
    }
    const int Anchor=I(Obj(F,"trackCam"),"station",INDEX_NONE);
    const int ViewContext=(LookRear?1:0)|(State=="ready"?2:0)|(Obj(Car,"crash")?4:0)|(LastCam==0&&InServiceView(Car)?8:0);
    if(ShotAnchor!=Anchor||LastViewContext!=ViewContext)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    LastViewContext=ViewContext;
    if((ShotAnchor==INDEX_NONE)!=(Anchor==INDEX_NONE)){
        for(auto* Root:{Road.Root,EventSite.Root}){
            TArray<UHierarchicalInstancedStaticMeshComponent*> Seating;Root->GetComponents(Seating);
            for(auto* H:Seating)if(H->ComponentHasTag("Audience")||H->ComponentHasTag("TrackCrew"))SetRange(H,LastQuality,Anchor!=INDEX_NONE);
        }
    }
    ShotAnchor=Anchor;
    const bool Seat=!Photo.Active&&LastCam==1&&!Obj(Car,"crash")&&!LookRear&&Anchor==INDEX_NONE;
    for(int k=0;k<Cars.Num();k++){
        auto& Rig=Cars[k];const auto C=At(Field,k);
        const bool Visible=Yes(C,"visible")&&(!k||Num(C,"gap")> -23||Seat||LookRear);
        Rig.Show(Visible);
        if(Visible)Animate(Rig,C,Seat&&!k,Dt);
    }
    Camera(Dt);
    if(Night)NightLighting(true);
    if(Seat)Dashboard();
    if(Photo.Active)Line->SetVisibility(false);else Guide();
    Particles();
    const double WaterStart=Test.ProfileFrame?FPlatformTime::Seconds():0.;
    ContactHistory();
    if(Test.SkipTrail)Tracks->SetVisibility(false);
    if(!Test.SkipRainFX)RainEffects();
    else {Shower->SetVisibility(false);Spray->SetVisibility(false);Glints->SetVisibility(false);WaterSheet->SetVisibility(false);}
    if(Test.ProfileFrame)Test.FrameWater=FPlatformTime::Seconds()-WaterStart;
    if(!Cars.IsEmpty())Reflect(Cars[0],false);
    PaintReflections();
}

void FApexSession::Showroom(float Dt)
{
    const auto Draft=Obj(F,"draft");const auto Id=Str(Draft,"vehicle");
    if(!LoadRig(DisplayCar,TEXT("car_")+Id))return;
    DisplayCar.Show(true);
    if(DisplayCar.Number!=I(Draft,"number"))Label(DisplayCar,Draft);
    DisplayCar.Root->SetActorLocation(StudioOrigin);
    for(auto& P:DisplayCar.Parts)P.Show(!(P.Role=="cockpit"||P.Role=="steeringWheel"||P.Role.StartsWith("arm")||P.Role.StartsWith("hand")||P.Role.StartsWith("crew")||P.Role.StartsWith("blur")||P.Role=="wiper"));
    for(auto& M:DisplayCar.Materials){
        if(M.Fx=="stop")M.Color(FLinearColor(2,.026f,.01f));
        if(M.Fx=="disc")M.Color(RGB(0x574e47));
        if(M.Fx=="head")M.Color(FLinearColor(2.55f,2.69f,3.03f));
        if(M.Fx=="wear")M.MID->SetVectorParameterValue("Stripe",Yes(Vehicle(Id),"open")?RGB(0xffd03a):RGB(0x343439));
    }
    Reflect(DisplayCar,true);
    if(Rotating&&!Test.Active)GarageYaw+=Dt*8;
    const double Radius=(Yes(Vehicle(Id),"open")?1040.:984.)*Zoom;
    const FVector View=FRotator(GarageElev,GarageYaw,0).Vector();
    const FVector Look=StudioOrigin+FVector(0,0,61);
    const FVector Right=(-View).Rotation().RotateVector(FVector::RightVector);
    const float Angle=HFOV(World,31.4f);
    const FVector Shift=Right*(Radius*FMath::Tan(FMath::DegreesToRadians(double(Angle)*.5))*.294);
    SetMatrix(Cam,Look+View*Radius+Shift,Look+Shift,FVector::UpVector,Angle);
}
void FApexSession::Finish(float Dt)
{
    const FString Id=TEXT("podium_")+Str(F,"track");
    if(!LoadRig(Stage,Id))return;
    Stage.Show(true);
    Stage.Root->SetActorLocation(PodiumOrigin);
    Sun->SetWorldRotation(FRotator(-38,28,0));Sun->SetIntensity(3.4f);
    const auto& Pod=Arr(Obj(F,"summary"),"podium");
    if(Stage.Number!=I(Car,"number")||LastPanel!=LastGrid+Str(F,"mode")+Dig(Pod.Num())){
        Label(Stage,Car); LastPanel=LastGrid+Str(F,"mode")+Dig(Pod.Num());
    }
    for(auto& P:Stage.Parts){
        if(P.Role=="stage")continue;
        int Index=FCString::Atoi(*P.Role.Right(1));
        P.Show(Index<Pod.Num());
        if(P.Role.StartsWith("winner"))P.Mesh->SetRelativeRotation(FRotator(0,1.9*FMath::Sin(Elapsed*1.42+Index),.7*FMath::Sin(Elapsed*2+Index)));
    }
    SetMatrix(Cam,PodiumOrigin+FVector(-970,186,215),PodiumOrigin+FVector(0,186,197),FVector::UpVector,HFOV(World,33));
}

bool FApexSession::VenueCamera()
{
    const bool Footage=Test.Active&&Test.Sequence.IsValidIndex(Test.Shot)&&Test.Sequence[Test.Shot].StartsWith("filmvenue");
    if(!Footage&&(!Photo.Active||!Photo.Scenery))return false;
    const FString Name=Footage?Test.Sequence[Test.Shot]:FString();
    const int Mode=Footage?(Name.Contains("post")?1:Name.Contains("shop")?2:Name.Contains("club")?3:Name.Contains("pass")?4:0):Photo.Preset;

    const auto& Entries=Mode==0||Mode==4?Road.Viewpoints:EventSite.Viewpoints;
    const FVector Player=Vec(Arr(Car,"xyz"));
    const FRig::FViewpoint* Nearest=nullptr;
    double Best=DBL_MAX;
    for(const auto& V:Entries){
        if(V.Kind!=(Mode==4?0:Mode))continue;
        double Score=FVector::DistSquared(Player,V.Anchor);
        if((Mode==2||Mode==3)&&FMath::Abs(V.Distance-32)<.5)Score=0.;
        if(Score<Best){Best=Score;Nearest=&V;}
    }
    if(!Nearest)return false;
    if(Footage&&LockedWatchShot!=Test.Shot){
        LockedWatchShot=Test.Shot;TestStand=*Nearest;
        Photo.Scenery=true;PhotoPreset(Mode);Photo.Scenery=false;
    }
    const auto& Focus=Footage?TestStand:*Nearest;
    const FVector Up=FVector::UpVector;
    const FRotator Base(0,Focus.Yaw,0.);
    const FVector Front=Base.Vector();
    const FVector Pivot=Focus.Anchor+(Mode==0?Up*154:Mode==4?Front*54+Up*157:FVector::ZeroVector);
    const double Range=Photo.Distance;
    const auto Fov=float(2.*Deg(FMath::Atan(18./Photo.Lens)));
    auto& Lens=Cam->GetCameraComponent()->PostProcessSettings;
    Lens.MotionBlurAmount=0;
    Lens.bOverride_DepthOfFieldFocalDistance=true;
    Lens.bOverride_DepthOfFieldFstop=Photo.Aperture>0;
    Lens.bOverride_DepthOfFieldSensorWidth=Photo.Aperture>0;
    Lens.DepthOfFieldSensorWidth=36.f;
    Lens.DepthOfFieldFstop=Photo.Aperture==1?5.6f:2.4f;
    Lens.DepthOfFieldFocalDistance=Photo.Aperture?float(Range):0;
    const double Pan=Footage&&Mode!=4?FMath::Clamp((Test.Hold-125)*.032,-3.,3.):0.;
    const FVector Orbit=FRotator(Photo.Elev,Focus.Yaw+Photo.Yaw+Pan,0).Vector();
    if(Mode==4){
        const FVector Eye=Pivot+Up*(Str(F,"track")=="daytona"?355.:81.)+Front*FMath::Clamp((Range-740.)*.27,-44.,148.);
        SetMatrix(Cam,Eye,Eye+Orbit*Range-Up*(Str(F,"track")=="daytona"?422.:108.),Up,Fov);
    }else{
        SetMatrix(Cam,Pivot+Orbit*Range,Pivot,Up,Fov);
    }
    return true;
}

void FApexSession::Camera(float Dt)
{
    if(Cars.IsEmpty()||!Cars[0].Root)return;
    if(VenueCamera())return;
    const FVector Base=Cars[0].Root->GetActorLocation();
    const FQuat Q=Cars[0].Root->GetActorQuat();
    const FVector FW=Q.GetForwardVector(),Side=Q.GetRightVector(),Up=Q.GetUpVector(),WorldUp=FVector::UpVector;
    const double V=Num(Car,"v"),Speed=Sat(V/96),T=Num(F,"renderTime"),Shake=Num(F,"impact");
    const bool Open=Yes(Model,"open");
    auto& Optics=Cam->GetCameraComponent()->PostProcessSettings;
    const bool Focused=Photo.Active&&Photo.Aperture;
    Optics.bOverride_DepthOfFieldFocalDistance=true;
    Optics.bOverride_DepthOfFieldFstop=Focused;
    Optics.bOverride_DepthOfFieldSensorWidth=Focused;
    Optics.DepthOfFieldSensorWidth=36.f;
    Optics.DepthOfFieldFstop=Photo.Aperture==1?5.6f:2.4f;
    Optics.DepthOfFieldFocalDistance=0.f;
    if(Photo.Active){
        const auto Orientation=FRotator(Photo.Elev,Photo.Yaw,0).Vector();
        const FVector Point=Photo.Preset==2?Cars[0].WheelState[LastCam==5?2:0].Hub:Base+Up*Photo.Height;
        FVector Eye=Point+Q.RotateVector(Orientation)*Photo.Distance;
        const double Clearance=(Eye-Base)|Up;
        if(Clearance<17.)Eye+=Up*(17.-Clearance);
        SetMatrix(Cam,Eye,Point,Up,float(2.*Deg(FMath::Atan(18./Photo.Lens))));
        if(Focused)Optics.DepthOfFieldFocalDistance=float(FMath::Max(50.,FVector::Distance(Point,Eye)-(Photo.Preset==2?16.:Photo.Preset==3?0.:65.)));
        Cam->GetCameraComponent()->PostProcessSettings.MotionBlurAmount=0;
        return;
    }
    if(LensSpeed<0)LensSpeed=Speed;
    if(Str(F,"state")!="paused"){
        LensSpeed+=(Speed-LensSpeed)*(1.-FMath::Exp(-FMath::Min(.018,double(Dt))*10.));
        // Blend in lens-space. Pulsed deployment no longer steps the view by two degrees.
        const double Target=Yes(Car,"boost")?1.:0.;
        BoostLens+=(Target-BoostLens)*(1.-FMath::Exp(-FMath::Min(.04,double(Dt))*6.));
    }
    const double Bump=(Yes(F,"curb")?1.15:.06)*Speed;
    const double Jitter=Bump*(FMath::Sin(89*T)+.4*FMath::Cos(T*111))+5*Shake*FMath::Sin(92*T);
    const auto State=Str(F,"state");
    auto& Post=Cam->GetCameraComponent()->PostProcessSettings;
    // No valid shutter interval bridges two camera poses. With TSR and
    // sharpening, requesting the blur input here can expose the old view.
    Post.MotionBlurAmount=PC->PlayerCameraManager->bGameCameraCutThisFrame?0.f:State=="ready"?.06f:float(.13+.16*Speed);
    if(const auto Bay=Obj(Car,"bay"); LastCam==0&&!LookRear&&InServiceView(Car)){
        const auto Pit=Obj(Car,"pit");
        const double Work=Num(Bay,"work");
        const auto& R=Arr(Bay,"pose");
        const FRotator Rot(Deg(D(R,1)),Deg(D(R,0)),-Deg(D(R,2)));
        const FQuat Anchor=Rot.Quaternion();
        const FVector BayF=Anchor.GetForwardVector(),BayS=Anchor.GetRightVector(),BayU=Anchor.GetUpVector();
        const FVector Station=Vec(Arr(Bay,"xyz"));
        const double Gather=Sat((.26-Work)/2.2),Wide=Gather*Gather*(3.-2.*Gather);
        const double Depart=Sat(Num(Pit,"afterBox")/.92);
        const double Outlook=Depart*Depart*(3.-2.*Depart);
        const double Approach=Sat((Work-1.79)/1.28),Set=Sat((Work-9.3)/1.03);
        const double K=Yes(Pit,"replacingWing")?Approach*Approach*(3.-2.*Approach)*(1.-Set*Set*(3.-2.*Set)):0;
        const double SideSign=Str(F,"track")=="daytona"?1.:-1.;
        const double ServiceT=Sat((Work-(Yes(Pit,"replacingWing")?9.65:2.1))/1.28);
        const double Tech=Yes(Pit,"cooling")?ServiceT*ServiceT*(3.-2.*ServiceT)*(1.-Sat((.82-Num(Pit,"remain"))/.82)):0.;
        const auto Eye=Station+BayF*(449-97*K-253*Tech+133*Wide+91*Outlook)
            +BayS*SideSign*(481-44*K-97*Tech+188*Wide+110*Outlook)+BayU*(204+47*K+69*Tech+99*Wide+53*Outlook);
        const auto Aim=Station+BayF*(35+222*K-71*Tech-112*Wide+82*Outlook)+BayU*(59-10*K+15*Wide)+BayS*SideSign*(49*Tech-44*Wide);
        SetMatrix(Cam,Eye,Aim,BayU,HFOV(World,float(47-9*K+10*Wide+8*Outlook)));
        return;
    }
    if(auto Incident=Obj(Car,"crash")){
        const double Age=Num(Incident,"elapsed"),Progress=Sat(Age/4.8),Amount=Sat((Age-3.1)/1.7);
        auto& P=Arr(Car,"pose");
        const FVector In=FRotator(Deg(D(P,1)),Deg(D(P,0)),0).Quaternion().GetRightVector()*Num(Incident,"side");
        const double Travel=FMath::Sin((Progress-.51)*1.09);
        const FVector CamPos=Base+In*(775-Progress*164)+Travel*FW*646+WorldUp*(233-Progress*113+8*FMath::Exp(-Age*6)*FMath::Sin(Age*60));
        const FVector Aim=Base+Up*69+(Base-CamPos).Rotation().RotateVector(FVector::RightVector)*Amount*161;
        SetMatrix(Cam,CamPos,Aim,WorldUp,HFOV(World,float(35+Amount*5)));
        return;
    }
    if(const auto TV=Obj(F,"trackCam");TV&&!LookRear){
        const FVector Eye=Vec(Arr(TV,"pos"));
        const FVector Aim=Base+Up*(Open?57:76)+FW*Speed*31;
        const double D0=(Aim-Eye).Length();
        const double Magnification=100*Num(TV,"span",6.75)+D0*.016;
        const float Angle=FMath::Clamp(float(2.*Deg(FMath::Atan(Magnification/D0))),4.75f,99.f);
        SetMatrix(Cam,Eye,Aim,WorldUp,Angle);
        return;
    }
    if(LookRear){
        const FVector Eye=Base+Up*152-FW*186;
        SetMatrix(Cam,Eye,Eye-FW*100-Up*8,Up,HFOV(World,49));return;
    }
    if(State=="ready"&&LastCam==0){
        const double Orbit=Test.Active?0:FMath::Sin(Elapsed*.147);
        const FVector Hero=Base+FW*(Open?786:715)+Side*(417+Orbit*36)+Up*(130+Orbit*22);
        const FVector Target=Base+Up*(Open?55:74);
        const FVector R=FRotationMatrix::MakeFromXZ(Target-Hero,Up).GetUnitAxis(EAxis::Y);
        const float Fov=HFOV(World,34.f);
        const FVector Pan=-R*((Hero-Target).Size()*FMath::Tan(FMath::DegreesToRadians(Fov*.5))*.254);
        SetMatrix(Cam,Hero+Pan,Target+Pan,FMath::Lerp(WorldUp,Up,.91).GetSafeNormal(),Fov);
        return;
    }
    if(LastCam==1){
        // Inspect the actual flexing mesh from the column side. These views
        // are only used by offscreen validation and never steal a driving input.
        if(Test.Active&&Test.Sequence.IsValidIndex(Test.Shot)&&Test.Sequence[Test.Shot].Contains("knuckle")){
            const auto& Name=Test.Sequence[Test.Shot];
            const double Sign=Name.Contains("left")?-1.:1.;
            const auto& Glove=Cars[0].Gloves[Sign<0?0:1];
            if(Glove.Mesh){
                const auto Hand=Glove.Mesh->GetComponentTransform();
                const auto Target=Hand.TransformPosition(FVector(.3,Sign*16.7,1.33));
                const auto Local=Name.Contains("side")?FVector(15.,Sign*37.,12.5):FVector(24.3,Sign*18.6,5.8);
                SetMatrix(Cam,Hand.TransformPosition(Local),Target,Hand.GetUnitAxis(EAxis::Z),53.f);
                for(const auto& Part:Cars[0].Parts)if(Part.Role=="cockpit"||Part.Role=="body"||Part.Role=="nose")Part.Show(false);
                return;
            }
        }
        const double Sway=FMath::Clamp(Num(Car,"lat")*.036,-1.6,1.6);
        const auto BodyStyle=Str(Model,"body");
        const bool RoadRim=!Open&&BodyStyle!="prototype"&&BodyStyle!="stock";
        const FVector DriverEye=Cars[0].Eye+FVector(0.,0.,CloseHands?0.:RoadRim?2.6:BodyStyle=="stock"?1.6:0.);
        const FVector Pos=Base+Q.RotateVector(DriverEye)+Up*Jitter*.18-Side*Sway;
        const double Pitch=(CloseHands?(RoadRim?.419:BodyStyle=="stock"?.388:.304):(RoadRim?.132:BodyStyle=="stock"?.15:.161))+Num(Car,"acc")*(CloseHands?.00013:.00047);
        const FVector Focus=Pos+FW*100-Up*FMath::Tan(Pitch)*100;
        SetMatrix(Cam,Pos,Focus,Up+Side*(Num(Car,"lat")*.00067),HFOV(World,CloseHands?52.5f:float((RoadRim?72.:70.)+4*LensSpeed)));
        if(VisorGlass&&!Open&&Num(Obj(F,"climate"),"screen")>.005){
            // Project the same pivot, normal and focal length used by the solid blade.
            const double Focal=.5/FMath::Tan(FMath::DegreesToRadians(Cam->GetCameraComponent()->FieldOfView*.5));
            auto Uniform=[&](FName Key,FVector Direction){
                const FVector Axis=Q.UnrotateVector(Direction);
                VisorGlass->SetVectorParameterValue(Key,FLinearColor(Axis.X,Axis.Y,Axis.Z,1));
            };
            for(const auto& Part:Cars[0].Parts)if(Part.Role=="wiper"){
                Uniform("GlassPivot",(Base+Q.RotateVector(Part.Pivot)-Pos)*.01);break;
            }
            Uniform("GlassForward",Cam->GetActorForwardVector()*Focal);
            Uniform("GlassRight",Cam->GetActorRightVector());
            Uniform("GlassUp",Cam->GetActorUpVector());
        }
        if(Elapsed-LastMirror>(LastQuality>=2?.032:.043)){
            Mirror->SetWorldLocationAndRotation(Pos+Up*6,FRotationMatrix::MakeFromXZ(-FW-Up*.064,Up).Rotator());
            Mirror->CaptureScene();LastMirror=Elapsed;
        }
        return;
    }
    if(LastCam==3){
        const FVector Mount=Open?FVector(9,0,139.):FVector(0,0,Cars[0].Eye.Z+53.);
        const FVector Eye=Base+Q.RotateVector(Mount)+Up*(Jitter*.23);
        const FVector Aim=Eye+FW*100-Up*(Open?25.3:15.8);
        SetMatrix(Cam,Eye,Aim,Up,HFOV(World,float((Open?61.:55.)+LensSpeed*5.)));
        return;
    }
    if(LastCam==5){
        const auto P=Cars[0].WheelState[2].Mount;
        const FVector Eye=Base+Q.RotateVector(P+FVector(Open?-117.:-133.,Open?-64.:-78.,Open?19.:26.))+Up*Jitter*.09;
        const FVector Aim=Base+Q.RotateVector(P+FVector(18.,11.,3.));
        SetMatrix(Cam,Eye,Aim,Up,HFOV(World,float(54.+LensSpeed*3.)));
        return;
    }
    if(LastCam==4){
        const FVector Eye=Base+Q.RotateVector(FVector(Open?39.:-30.,Open?-125.:-132.,Open?55.:67.))+Up*(.12*Jitter);
        const FVector Aim=Eye+FW*113+Side*(Open?30:25)-Up*7;
        SetMatrix(Cam,Eye,Aim,Up,HFOV(World,float(57+LensSpeed*4)));
        return;
    }
    if(LastCam==2){
        const FVector Eye=Base+FW*(Open?71:112)+Up*((Open?119.7:126)+Jitter*.56);
        SetMatrix(Cam,Eye,Eye+FW*100-Up*12.5,Up,HFOV(World,float(64+LensSpeed*7)));return;
    }
    const bool Pit=!Str(Car,"stage").IsEmpty();
    const auto& Ahead=Arr(F,"ahead");
    const FVector RoadF=FRotator(Deg(FMath::Atan(D(Ahead,1))),Deg(D(Ahead,0)),0).Vector();
    const double YawMix=Pit?.59:(Yes(Obj(F,"options"),"manual")&&!Yes(F,"demo")?.04:.22);
    const FVector Chase=FMath::Lerp(FW,RoadF,YawMix).GetSafeNormal();
    const FVector Tilt=FMath::Lerp(WorldUp,Up,Pit?.34:.65).GetSafeNormal();
    const double Distance=Pit?795:Open?665+Speed*34:619+Speed*36;
    const double Height=Pit?295:218+18*Speed;
    const FVector Eye=Base-Chase*Distance+Up*(Height+Jitter)+Side*(Num(Car,"lat")*.63+Shake*6);
    const FVector Aim=Eye+Chase*100-Up*((Pit?20.6:16.2)+1.34*Speed+Num(Car,"acc")*.035);
    SetMatrix(Cam,Eye,Aim,Tilt+Side*(.011*Num(F,"steer")+.018*Shake*FMath::Sin(39*T)),
        HFOV(World,float(48.8+6.6*LensSpeed+1.38*BoostLens)));
}

void FApexSession::Reflect(FRig& Rig,bool Gallery)
{
    // The high resolution local probe is captured only while parked. Driving never does a
    // six-face capture on the game thread. Sky irradiance and SSR keep moving with the car.
    const bool Enabled=LastQuality!=0&&(Gallery||Photo.Active||Str(F,"state")=="ready");
    const FString Key=Enabled?(LastScene+Rig.Id+LastGrid+ClimateId+(Photo.Active?TEXT("-photo"):TEXT(""))):TEXT("run");
    if(ProbeKey!=Key){
        ProbeKey=Key;ProbeCountdown=Enabled?6:-1;
        if(!Enabled){
            for(auto& M:Rig.Materials)if(M.Fx=="clearcoat"){
                M.MID->SetTextureParameterValue("Environment",PrevCloud>.6?CloudHDR.Get():DayHDR.Get());
                M.MID->SetScalarParameterValue("Reflection",.31f-.13f*PrevCloud);
            }
        }
    }
    if(!Enabled||ProbeCountdown<0||ProbeCountdown-->0)return;
    EnamelProbe->ClearHiddenComponents();
    EnamelProbe->HideActorComponents(Rig.Root);
    EnamelProbe->SetWorldLocation(Rig.Root->GetActorLocation()+FVector(0,0,89));
    EnamelProbe->CaptureScene();
    for(auto& M:Rig.Materials)if(M.Fx=="clearcoat"){
        M.MID->SetTextureParameterValue("Environment",EnamelProbe->TextureTarget);
        M.MID->SetScalarParameterValue("Reflection",Gallery?.83f:.64f);
    }
}

void FApexSession::LightCircuit()
{
    auto Scene=Obj(F,"climate");
    const float Power=FMath::Clamp(float((Num(F,"twilight")-.34)*1.7+Num(Scene,"rain")*.61+Num(Scene,"cloud")*.26),0.f,1.f);
    const double S=Num(Car,"s"),L=Num(Venue,"length",7004.);
    if(Road.Id=="track_sarthe"){
        const auto* Wheel=Road.Parts.FindByPredicate([](const FPart& P){return P.Role=="rideSpin";});
        if(Wheel){
            const double RideTime=Str(F,"state")=="ready"?Elapsed:Num(F,"renderTime");
            const auto Rotation=FQuat(FVector(-.93217809,.362,0).GetSafeNormal(),RideTime*UE_TWO_PI/106.);
            Wheel->Mesh->SetRelativeRotation(Rotation);
            for(const auto& Part:Road.Parts)if(Part.Role.StartsWith("rideCabin")){
                Part.Mesh->SetRelativeLocation(Wheel->Pivot+Rotation.RotateVector(Part.Pivot-Wheel->Pivot));
            }
        }
    }
    for(auto& B:Road.Materials)if(B.Fx=="stripLight"){
        B.Color(FLinearColor(.82f,.93f,1.f)*(.87f+5.8f*Power));
    }
    auto Distance=[&](const FLamp& Lamp){return FMath::Abs(Wrap(Lamp.S-S+L*.5,L)-L*.5);};
    const bool DayFloods=Power>.05f&&!Yes(F,"night");
    if(DayFloods)Masts.Sort([&](const FLamp& A0,const FLamp& B){return Distance(A0)<Distance(B);});
    for(int K=0;K<Floods.Num();K++){
        USpotLightComponent* Spotlight=Floods[K];
        const bool Visible=!Test.SkipFloods&&LastScene=="track"&&DayFloods&&Masts.IsValidIndex(K)&&Distance(Masts[K])<62;
        if(Visible){
            const auto& Lamp=Masts[K];
            Spotlight->SetWorldLocationAndRotation(Lamp.Position,Lamp.Aim);
            Spotlight->SetIntensity(Power*float(2600*Sat((62.-Distance(Lamp))/21)));
        }
        if(Spotlight->IsVisible()!=Visible)Spotlight->SetVisibility(Visible);
    }
}

// Night-only lamps are mounted on the authored structures. A bounded set
// of lights follows the visible section of the circuit, never the car's
// yaw. The next bank fades in before the last one leaves range.
void FApexSession::NightLighting(bool Enabled)
{
    NightGrid.Show(Enabled);
    if(!Enabled){
        if(NightWasOn){
            for(auto* Light:NightSpots)Light->SetVisibility(false);
            for(auto* Light:CarBeams)Light->SetVisibility(false);
            NightWasOn=false;
        }
        return;
    }
    NightWasOn=true;
    auto NewLight=[this](float Radius,float Inner,float Outer,float Source,const FLinearColor& Tint){
        auto* Light=Add<USpotLightComponent>(Host);
        Light->SetVisibility(false);
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetAttenuationRadius(Radius);
        Light->SetInnerConeAngle(Inner);
        Light->SetOuterConeAngle(Outer);
        Light->SetSourceRadius(Source);Light->SetSoftSourceRadius(2*Source);
        Light->SetLightColor(Tint);
        Light->RegisterComponent();
        return Light;
    };
    if(NightSpots.IsEmpty()){
        for(int j=0;j<16;j++)NightSpots.Add(NewLight(6200,47,74,27,FLinearColor(.835f,.916f,1.f)));
        for(int j=0;j<7;j++){
            const bool Tail=j==6;
            CarBeams.Add(Tail?NewLight(460,32,63,12,FLinearColor(1,.012f,.004f)):
                NewLight(j<2?8250:5400,8,24,7,FLinearColor(1,.945f,.81f)));
        }
    }
    const auto CameraLocation=Cam->GetActorLocation();
    const FVector Along=Cam->GetActorForwardVector();
    const FVector Interest=CameraLocation+Along*3150.;
    struct FNearLamp { int Index;double Dist; };
    TArray<FNearLamp,TInlineAllocator<32>> Candidates;
    const double Radius=LastQuality==0?9800.:14300.;
    for(int k=0;k<NightSources.Num();k++){
        const auto& Source=NightSources[k];
        const double D2=FVector::DistSquared(Interest,Source.Position);
        if(D2<Radius*Radius)Candidates.Add({k,FMath::Sqrt(D2)});
    }
    Candidates.Sort([](const FNearLamp& A0,const FNearLamp& B){return A0.Dist<B.Dist;});
    const bool Oval=Str(F,"track")=="daytona";
    const int Capacity=LastQuality==0?10:NightSpots.Num();
    for(int j=0;j<NightSpots.Num();j++){
        auto* Light=NightSpots[j];
        const bool Show=!Test.SkipFloods&&j<Capacity&&Candidates.IsValidIndex(j);
        if(Show){
            const auto& Picked=Candidates[j];const auto& Lamp=NightSources[Picked.Index];
            const float Fade=Sat((Radius-Picked.Dist)/3850.);
            Light->SetWorldLocationAndRotation(Lamp.Position,Lamp.Aim);
            // Compensation for tall banks and lamps behind wide runoff.
            // Respect the wall instead of moving the pole onto the asphalt.
            const float Reach=Lamp.Pit?4700.f:FMath::Clamp(float(3200.+1.42*Lamp.Throw),5800.f,10000.f);
            const float Power=Lamp.Pit?870.f:Oval?1930.f:
                1320.f*FMath::Clamp(float(FMath::Pow(Lamp.Throw/1980.,2.45)),.84f,11.f);
            if(FMath::Abs(Light->AttenuationRadius-Reach)>1.f)Light->SetAttenuationRadius(Reach);
            Light->SetIntensity(Power*Fade*Fade*(3.f-2.f*Fade));
        }
        if(Light->IsVisible()!=Show)Light->SetVisibility(Show);
    }

    // Formula cars run under circuit floodlights. A closed car instead
    // projects two beams from its nose. Nearest rivals also light the road.
    const auto& Field=Arr(F,"cars");
    TArray<FNearLamp,TInlineAllocator<12>> Nearby;
    for(int j=1;j<Cars.Num()&&j<Field.Num();j++){
        const auto& R=Cars[j];
        if(!R.Root||R.Root->IsHidden()||Yes(Vehicle(Str(At(Field,j),"vehicle")),"open"))continue;
        const double D0=FVector::Dist(CameraLocation,R.Root->GetActorLocation());
        if(D0<7600.)Nearby.Add({j,D0});
    }
    Nearby.Sort([](const FNearLamp& A0,const FNearLamp& B){return A0.Dist<B.Dist;});
    for(int j=0;j<CarBeams.Num();j++){
        auto* Light=CarBeams[j];
        const bool Main=j<2,Tail=j==6;
        const int k=Main||Tail?0:Nearby.IsValidIndex(j-2)&&j<(LastQuality==0?4:6)?Nearby[j-2].Index:INDEX_NONE;
        const bool Show=Cars.IsValidIndex(k)&&Cars[k].Root&&!Cars[k].Root->IsHidden()&&
            (Tail||!Main||!Yes(Model,"open"));
        if(Show){
            const auto& R=Cars[k];const auto Current=At(Field,k);
            const double Sign=Main?(j==0?-1.:1.):0.;
            const FVector Nose=R.WheelState[0].Mount;
            const double Angle=FMath::Clamp(Num(Current,"angle")*6.,-2.5,2.5);
            const FVector Local=Tail?FVector(-R.HalfLength-14.,0.,56.):
                FVector(R.HalfLength+3.,Sign*FMath::Abs(Nose.Y)*.86,FMath::Clamp(Nose.Z+24.,46.,67.));
            const FRotator Aim=Tail?FRotator(-39.,180.,0.):FRotator(-2.1,Angle+Sign*4.2,0.);
            const auto Transform=R.Root->GetActorTransform();
            Light->SetWorldLocationAndRotation(Transform.TransformPosition(Local),Transform.GetRotation()*Aim.Quaternion());
            const float Strength=Tail?(Num(Current,"brake")>.03?7.2f:1.15f):
                Main?2680.f:float(2090.*Sat((7600.-Nearby[j-2].Dist)/3500.));
            Light->SetIntensity(Strength);
        }
        if(Light->IsVisible()!=Show)Light->SetVisibility(Show);
    }
}
