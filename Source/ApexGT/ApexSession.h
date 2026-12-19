#pragma once
#include "CoreMinimal.h"
#include "ApexGame.h"
#include "ApexG920.h"
#include "DriveJS.h"
#include "Dom/JsonObject.h"
#include "Fonts/CompositeFont.h"
#include "Engine/Font.h"
#include "Engine/TextureCube.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

class ACameraActor;
class USkyLightComponent;
class USpotLightComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class USceneCaptureComponent2D;
class USceneCaptureComponentCube;
class UProceduralMeshComponent;
class USoundWaveProcedural;
class UAudioComponent;

namespace Apex
{
using J = TSharedPtr<FJsonObject>;
using A = TArray<TSharedPtr<FJsonValue>>;
inline J Obj(const J& O,const FString& K) {
    const J* V=nullptr;
    return O&&O->TryGetObjectField(K,V)?*V:J();
}
inline double Num(const J& O,const FString& K,double Fallback=0) {
    double V;
    return O&&O->TryGetNumberField(K,V)&&FMath::IsFinite(V)?V:Fallback;
}
inline int I(const J& O,const FString& K,int Fallback=0){return int(Num(O,K,Fallback));}
inline bool Yes(const J& O,const FString& K) {
    bool V=false;return O&&O->TryGetBoolField(K,V)&&V;
}
inline FString Str(const J& O,const FString& K) {
    FString V;if(O)O->TryGetStringField(K,V);return V;
}
inline const A& Arr(const J& O,const FString& K){
    static const A Empty;const A* V=nullptr;
    return O&&O->TryGetArrayField(K,V)?*V:Empty;
}
inline J At(const A& V,int Index){return V.IsValidIndex(Index)?V[Index]->AsObject():nullptr;}
inline double D(const A& V,int Index){return V.IsValidIndex(Index)?V[Index]->AsNumber():0.;}
inline FVector Vec(const A& V,int Start=0){return FVector(D(V,Start),D(V,Start+1),D(V,Start+2));}
inline FLinearColor RGB(uint32 Value,float Alpha=1.f) {
    FLinearColor C=FLinearColor::FromSRGBColor(FColor(Value>>16,Value>>8,Value,255));
    C.A=Alpha;return C;
}
inline FLinearColor Blend(FLinearColor A0,FLinearColor B,float T){return FMath::Lerp(A0,B,T);}
// Both the physical cabin material and the outside dial follow the same
// simulation-time light pattern. Only the small LED cells change luminance.
inline FLinearColor RevLamp(int Index,double Ratio,int Band,bool Bright){
    if(Band==2){
        const bool Peak=Bright==(Index<5||Index>=10);
        return Peak?RGB(0x71e5ff):RGB(0x2851bc);
    }
    if(Band==1){
        if(Index<5)return RGB(0x35dbab);
        return Bright?RGB(Index<10?0xff5e3e:0xffd861):RGB(Index<10?0xaf2735:0x6c512d);
    }
    return (Index+1)/15.>Ratio?RGB(0x202832):RGB(Index<5?0x32f3b7:Index<10?0xff3043:0x3e8eff);
}
inline FString DataPath(const FString& File){return FPaths::ProjectContentDir()/TEXT("Drive")/File;}
inline double Sat(double X){return FMath::Clamp(X,0.,1.);}
inline double Deg(double X){return FMath::RadiansToDegrees(X);}
inline double Wrap(double X,double L){return FMath::Fmod(FMath::Fmod(X,L)+L,L);}
J Parse(const FString& Text);
J Read(const FString& File);
FString Serialize(const J& Data);
FString Clock(double Seconds,int Places=3);
FString Dig(int N);
FString Pct(double N);
FString Two(int N);
FString GearName(const J& Frame);

struct FOpponentView;
struct FHot
{
    FBox2D Bounds;
    FString Key;
    bool bHold=false;
};

struct FPart
{
    FString Role;
    FVector Pivot;
    UStaticMeshComponent* Mesh=nullptr;
    int Wheel=-1;
    void Show(bool bVisible) const;
};
struct FBinding
{
    FString Fx;
    UMaterialInstanceDynamic* MID=nullptr;
    int Wheel=-1;
    FLinearColor Last=FLinearColor(-1,-1,-1,-1);
    float Wear=-1;
    int Tread=-1,LocalField=-1;
    void Color(FLinearColor C);
};
// A single sewn shell per hand. Static vertices never enter the per-frame
// skinning loop. The wheel transform is applied once by the component.
struct FGlove
{
    struct FSkin { FVector3f Point,Normal,Weights; uint8 R,G,B,A; };
    UProceduralMeshComponent* Mesh=nullptr;
    TArray<FSkin> Surface;
    TArray<FVector> P,N;
    TArray<FColor> Tint;
    TArray<int32> Moving;
    TArray<FVector2D> UV,Physical;
    TArray<FVector3f> IndexWeights;
    FVector Rest[7],Last[7];
    double Previous=-1.;
    int Side=1;
    bool Init(AActor* Parent,int Hand,FColor Team);
    void Pose(const J& Data,const FVector& Hub,const FQuat& Grip,double Pull);
    double PadDistance(const FVector& Cap) const;
    double PaddleDistance(const FVector& Lever) const;
};
struct FRig
{
    FGlove Gloves[2];
    FString Id;
    AActor* Root=nullptr;
    TArray<FPart> Parts;
    TArray<FBinding> Materials;
    struct FViewpoint { int Kind; double Distance; FVector Anchor; double Yaw; };
    TArray<FViewpoint> Viewpoints;
    UMaterialInstanceDynamic* People=nullptr;
    int Count=0;
    FVector Eye=FVector::ZeroVector;
    double HalfLength=226.;
    int Number=0;
    struct FWheel
    {
        FVector Mount=FVector::ZeroVector,Hub=FVector::ZeroVector,Axle=FVector::RightVector;
        double Radius=36.9,Compression=.36,Velocity=0,Rise=0,Spring=0,Temp=65,Angular=0,Discharge=0;
        double LastTime=-1.,Phase=0,Shutter=0,Deflation=0;
        bool Integrated=false;
    };
    FWheel WheelState[4];
    struct FTrailPoint
    {
        double T=0,Speed=0,Water=0;
        FVector Base,Forward,Side,Up;
        struct FPatch {
            FVector P=FVector::ZeroVector,Axis=FVector::RightVector;
            float Water=0,Slip=0,Width=0;
        };
        FPatch Contact[4];
    };
    TArray<FTrailPoint> History;
    double LastS=0,Pitch=0,Roll=0,PitchRate=0,RollRate=0,Heave=0;
    void Clear();
    void Show(bool Visible);
};
struct FMusicDeck;
struct FMix
{
    TSharedPtr<FMusicDeck> Deck;
    TArray<float> MusicBed;
    FString NextSong;
    double MusicSeconds=0.,MusicGain=0.,Duck=1.;
    float MusicMeter[5]={};
    bool MusicReady() const;
    void LoadMusic(const A& List);
    bool ReadMusic(const J& Frame,int Count);
    void PositionMusicForTest(int Index,int Tail);
    USoundWaveProcedural* Motor=nullptr;
    UAudioComponent* Speaker=nullptr;
    TArray<uint8> PCM,Library,OutputTap;
    bool Capture=false,MeasureMix=false;
    int64 MixedSamples=0;
    struct FClip { int At=0, Length=0; double Head=0; };
    FClip Tracks[30];
    J RevBank;
    FString RevModel;
    int RevStart=0,RevSamples=0;
    double CutRate=11.,CutDuty=.42,Ignitions=3.,LimiterMix=0.,LimiterPhase=0.,CutSmooth=1.;
    double Bed[2][6]={},RattlePhase=0,TyreBeat=0;
    bool TrackAudio=false;
    bool FieldLoaded=false;
    int ServiceHead=-1;
    double GridBed=0;
    double ImpactAt(int Slot,int Sample) const;
    double Load=0,FarEngine=0,OppSpeed=0,OppSide=0,Stand=0,Rain=0,Wet=0,Low=0,BladeRub=0,BladeClack=0;
    int VoicePhase=0;
    double Play(int Id,double Rate);
    void WriteTap(const FString& Target);
    
    TArray<int16> Speech;
    J Bank;
    int VoiceIndex=0,LastCount=-1,LastGear=0;
    double Phase=0,OppPhase=0,Turbo=0,Whine=0,Slips=0,Rev=0,Wind=0,Hi=0,Filter=0,Level=0,Click=0;
    double Crash=0,Pulse=0,Shift=0,Bump=0,Delay=0,PreviousHit=0,Tick=0,SignalHz=0;
    FRandomStream Noise{358};
    TArray<float> Echo;
    int EchoIndex=0;
    void Setup(AActor* Host);
    void Update(const J& F,const J& Car,const J& Model,bool Cockpit);
};
struct FRunCheck
{
    bool Active=false,Done=false,QuitAccepted=false;
    bool ProfileFrame=false,SkipFogSprites=false,SkipGlints=false,SkipRain=false,SkipRainFX=false,SkipTrail=false;
    bool SkipFloods=false,SkipRoadWater=false,NoRoadReflections=false;
    double FrameSim=0,FrameScene=0,FrameWater=0,FrameMix=0;
    int SoakLap=0,SoakWorking=0,SoakPrivate=0,SoakAvailable=0;
    FString Name,Output,Report,Still;
    TSet<FString> Stills;
    int RankForStart=0,Settle=0;
    int Shot=0,Hold=0,Frames=0,Wait=0,MovieFrames=0;
    double Start=0,Time=0,StepSeconds=0,PhotoTime=0,PhotoFov=0;
    FString Trace;
    struct FDriveInput { int32 Values[4]={0,0,0,0}; };
    TArray<FDriveInput> DriveLap;
    TArray<uint8> PaintData;
    TArray<double> Costs;
    TArray<FString> Sequence;
};
}

struct FApexSession
{
    AApexController* PC=nullptr;
    UWorld* World=nullptr;
    DriveVM* VM=nullptr;
    Apex::J F,Catalog,Car,Model,Venue,Profile;
    TSharedPtr<Apex::FOpponentView> Opponents[11];
    bool bCompactField=true;
    FString Failure;
    TArray<FString> Pending;
    TArray<Apex::FHot> Buttons;
    FVector2D Pointer=FVector2D(-100,-100),DragOrigin=FVector2D::ZeroVector;
    bool Dragging=false,Rotating=true,HasFocus=true,TouchMode=false,HideUI=false,LookRear=false;
    float ForegroundFrameLimit=-1.f;
    int TouchMask=0;
    float Scale=1,Left=0,Top=0;
    double Gas=0,Brake=0,Steer=0;
    FApexG920 G920;
    bool WheelPanel=false,ReleaseThrottle=false;
    int WheelRow=0,WheelRadio=0,WheelChoice=0;
    bool ExitPrompt=false,ExitYes=false;
    bool WheelMenu=false,BlockWheelB=false;
    bool RimOverlay() const;
    struct FRimCommand { FString Caption,Action; };
    TArray<FRimCommand> WheelCommands() const;
    bool RimMode() const;
    void SelectRimCommand(int Index);
    void SampleWheel();
    bool WheelDock() const;
    bool Boost=false,Rewind=false;
    struct FPhotoMode {
        bool Active=false,Hidden=false;
        int Preset=0,Aperture=0;
        bool Scenery=false;
        double Yaw=32,Elev=12,Distance=690,Lens=36,Height=63,Exposure=0;
        FString Path,Notice;
        double NoticeUntil=0;
        int LastBytes=0;
    } Photo;
    bool VenueCamera();
    void PhotoPreset(int Index);
    void PhotoCommand(const FString& Key);
    void SavePhoto(int32 W,int32 H,const TArray<FColor>& Pixels);
    double NextPulse=0,Elapsed=0,GarageYaw=-36,GarageElev=15,Zoom=1,LastMirror=-2,LastDash=-2,PrevWeather=-1,BoostLens=0,LensSpeed=-1;
    bool CloseHands=false;
    int LastCam=-1,LastQuality=-1,LastViewContext=-1;
    FString LastScene,LastGrid,LastPanel;
    float PrevCloud=-1,PrevRain=-1,PrevFilm=-1;
    int WaterRevision=-1;
    USceneCaptureComponentCube* EnamelProbe=nullptr;
    int ShotAnchor=INDEX_NONE,ProbeCountdown=-1;
    FString ProbeKey,RadianceId;
    TStrongObjectPtr<UTexture2D> TrackRadiance;
    TStrongObjectPtr<UTexture2D> Posters[6];
    FString ClimateId;
    TStrongObjectPtr<UTextureCube> DayHDR,CloudHDR,MistHDR,StudioHDR,ArdennesHDR;
    TStrongObjectPtr<UTexture2D> WaterTexture,InterTread,WetTread;
    UProceduralMeshComponent* Tracks=nullptr;
    UProceduralMeshComponent* Shower=nullptr;
    UProceduralMeshComponent* WaterSheet=nullptr;
    UMaterialInstanceDynamic* JetSurface=nullptr;
    UProceduralMeshComponent* Spray=nullptr;
    UProceduralMeshComponent* Glints=nullptr;
    AActor* Host=nullptr;
    ACameraActor* Cam=nullptr;
    UDirectionalLightComponent* Sun=nullptr;
    USkyLightComponent* Sky=nullptr;
    UStaticMeshComponent* Dome=nullptr;
    UMaterialInstanceDynamic* Firmament=nullptr;
    UExponentialHeightFogComponent* Fog=nullptr;
    USceneCaptureComponent2D* Mirror=nullptr;
    UTextureRenderTarget2D* Rear=nullptr;
    UTextureRenderTarget2D* Display=nullptr;
    TStrongObjectPtr<UTextureRenderTarget2D> EventDisplay;
    int LastBoardTick=INDEX_NONE;
    FString BoardState;
    TStrongObjectPtr<UTexture2D> Swept[3];
    UMaterialInstanceDynamic* VisorGlass=nullptr;
    int PrevRows=-1;
    double BladeCycle=0;
    UProceduralMeshComponent* Line=nullptr;
    UProceduralMeshComponent* Sparks=nullptr;
    UProceduralMeshComponent* Debris=nullptr;
    UProceduralMeshComponent* Smoke=nullptr;
    TArray<Apex::FRig> Cars;
    Apex::FRig Road,Stage,DisplayCar,PitShop,EventSite;
    int LastCautionPosts=0,LastBluePosts=0;
    bool TestSeatsHidden=false;
    int LockedWatchShot=INDEX_NONE;
    Apex::FRig::FViewpoint TestStand{};
    void RaceWeekend();
    void ServicePeople(Apex::FRig& Rig,const Apex::J& Pit,bool Open);
    AActor* Studio=nullptr;
    TArray<USceneComponent*> StudioLights;
    struct FLamp {
        double S;FVector Position;FRotator Aim;bool Pit=false;double Throw=0.;
    };
    Apex::FRig NightGrid;
    TArray<FLamp> NightSources;
    TArray<USpotLightComponent*> NightSpots,CarBeams;
    bool NightWasOn=false;
    void NightLighting(bool Enabled);
    int RadioCommand(int Index) const;
    int RadioChoices() const;
    TArray<FLamp> Masts;
    TArray<USpotLightComponent*> Floods;
    void LightCircuit();
    Apex::FMix Sound;
    Apex::FRunCheck Test;
    TStrongObjectPtr<UFont> Font[4];

    ~FApexSession();
    void Begin(AApexController* Controller);
    void Tick(float Dt);
    void Handle(const FKey& Key,EInputEvent Event);
    void SetApplicationActive(bool Active);
    void Sample();
    void Dispatch(const FString& Key);
    FString Pick(FVector2D At,bool bHold=false) const;
    void Step(double Dt);
    void LoadProfile();
    void MakeScene();
    void SetQuality(int Level);
    void UpdateScene(float Dt);
    void UpdateLighting(float Evening);
    void Camera(float Dt);
    void Reflect(Apex::FRig& Rig,bool Gallery);
    void Showroom(float Dt);
    void Finish(float Dt);
    bool LoadRig(Apex::FRig& Rig,const FString& Id,bool Other=false);
    void Label(Apex::FRig& Rig,const Apex::J& Driver);
    void Animate(Apex::FRig& Rig,const Apex::J& Driver,bool Seat,float Dt);
    void Dashboard();
    void UpdateTimingDisplay();
    void Fragments();
    void Particles();
    void RainEffects();
    void ContactHistory();
    void SurfaceWater();
    void Guide();
    void Interface(UCanvas* Canvas);
    void Text(UCanvas* Canvas,const FString& Value,double X,double Y,double Size,FLinearColor Color,int Face=0,double Align=0,double Width=0,bool Shadow=false);
    void BeginTest();
    void TestStep();
    void CheckDriveSample(int Frame);
    void PaintReflections();
    void BakeReflections(const FString& Name);
    void InputCheck();
    void TakeShot(const FString& Name);
    void ShotReceived(int32 W,int32 H,const TArray<FColor>& Colors);
    Apex::J Vehicle(const FString& Id) const {return Apex::Obj(Apex::Obj(Catalog,"vehicles"),Id);}
};
