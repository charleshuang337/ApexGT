#include "ApexGame.h"
#include "ApexSession.h"
#include "InputKeyEventArgs.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "Kismet/KismetSystemLibrary.h"

namespace Apex
{
J Parse(const FString& Text)
{
    J Out;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Out))return nullptr;
    return Out;
}
J Read(const FString& File)
{
    FString Text;
    FFileHelper::LoadFileToString(Text,*DataPath(File));
    return Parse(Text);
}
FString Serialize(const J& Data)
{
    FString Text;
    auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(Data.ToSharedRef(),Writer);
    return Text;
}
FString Clock(double Seconds,int Places)
{
    if(Seconds<0)return TEXT("--:--.---");
    int T=FMath::RoundToInt(Seconds*1000);
    const FString Stamp=FString::Printf(TEXT("%d:%02d.%03d"),T/60000,T/1000%60,T%1000);
    return Stamp.LeftChop(3-Places);
}
FString Dig(int N){return FString::FromInt(N);}
FString Pct(double N){return Dig(FMath::RoundToInt(N*100))+TEXT("%");}
FString Two(int N){return FString::Printf(TEXT("%02d"),N);}
FString GearName(const J& Frame){return Str(Frame,"gear");}
}
using namespace Apex;

AApexGameMode::AApexGameMode()
{
    PlayerControllerClass=AApexController::StaticClass();
    HUDClass=AApexHUD::StaticClass();
    DefaultPawnClass=nullptr;
    bStartPlayersAsSpectators=false;
}
AApexController::AApexController()
{
    bAutoManageActiveCameraTarget=false;
    bShowMouseCursor=true;
    bEnableTouchEvents=true;
}
void AApexController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController()) return;
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    Session=MakeShared<FApexSession>();
    Session->Begin(this);
}
void AApexController::EndPlay(EEndPlayReason::Type Reason)
{
    Session.Reset();
    Super::EndPlay(Reason);
}
void AApexController::PlayerTick(float Dt)
{
    Super::PlayerTick(Dt);
    if(Session)Session->Tick(Dt);
}
bool AApexController::InputKey(const FInputKeyEventArgs& Params)
{
    if(Session){
        Session->Handle(Params.Key,Params.Event);
        // Do not pass the dedicated hotkeys to UE's debug viewport bindings.
        const auto& K=Params.Key;
        if(K==EKeys::F1||K==EKeys::F2||K==EKeys::F3||K==EKeys::F4||K==EKeys::F5||K==EKeys::F6)return true;
    }
    return Super::InputKey(Params);
}
void AApexHUD::DrawHUD()
{
    Super::DrawHUD();
    if(AApexController* Controller=Cast<AApexController>(GetOwningPlayerController()))
        if(Controller->Session&&Canvas)Controller->Session->Interface(Canvas);
}
FApexSession::~FApexSession()
{
    UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
    if(Display&&Display->IsRooted())Display->RemoveFromRoot();
    drive_destroy(VM);
}
void FApexSession::Begin(AApexController* Controller)
{
    PC=Controller;World=PC->GetWorld();
    const FString Fonts=FPaths::EngineContentDir()/TEXT("Slate/Fonts/");
    const TCHAR* Names[]={TEXT("Roboto-Bold"),TEXT("Roboto-BlackItalic"),TEXT("Roboto-Medium"),TEXT("Roboto-BoldCondensedItalic")};
    for(int k=0;k<4;k++){
        Font[k].Reset(NewObject<UFont>(PC));
        Font[k]->FontCacheType=EFontCacheType::Runtime;
        auto& Composite=Font[k]->GetMutableInternalCompositeFont();
        Composite.DefaultTypeface=FTypeface(FName("Regular"),Fonts+Names[k]+TEXT(".ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        FCompositeSubFont& Sub=Composite.SubTypefaces.AddDefaulted_GetRef();
        Sub.Typeface=FTypeface(FName("Regular"),Fonts+TEXT("DroidSansFallback.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        Sub.ScalingFactor=.97f;
        Sub.CharacterRanges.Add(FInt32Range::Inclusive(0x2E80,0x9fff));
        Sub.CharacterRanges.Add(FInt32Range::Inclusive(0xff00,0xffef));
    }
    Catalog=Read("catalog.json");
    BeginTest();
    FString Text;
    if(!Catalog||!FFileHelper::LoadFileToString(Text,*DataPath("simulation.js"))){
        Failure=TEXT("Missing Drive data. Run node ApexGT/Tools/bundle.mjs");return;
    }
    VM=drive_create();
    {
        TArray<uint8> Speeds;
        if(!FFileHelper::LoadFileToArray(Speeds,*DataPath("plans.bin"))||!drive_load_plans(VM,Speeds.GetData(),Speeds.Num())){
            Failure=TEXT("Missing driver speed profiles");return;
        }
    }
    const char* Out=nullptr;
    if(!VM||!drive_eval(VM,TCHAR_TO_UTF8(*Text),&Out)){
        Failure=Out?UTF8_TO_TCHAR(Out):TEXT("VM initialization failed");
        UE_LOG(LogTemp,Error,TEXT("APEX %s"),*Failure);return;
    }
    LoadProfile();
    for(int k=0;k<3;k++){
        TArray<uint8> Data;
        if(FFileHelper::LoadFileToArray(Data,*DataPath(FString::Printf(TEXT("circuit-%d.bin"),k)))&&Data.Num()==896*504*4){
            Posters[k].Reset(UTexture2D::CreateTransient(896,504,PF_B8G8R8A8,NAME_None,TConstArrayView64<uint8>(Data.GetData(),Data.Num())));
            if(Posters[k].IsValid()){
                Posters[k]->SRGB=true;Posters[k]->NeverStream=true;Posters[k]->Filter=TF_Bilinear;Posters[k]->UpdateResource();
            }
        }
    }
    MakeScene();
    Step(0);
    if(!F||!Failure.IsEmpty())return;
    UpdateScene(.016f);
    Sound.Setup(Host);
    UE_LOG(LogTemp,Display,TEXT("APEX SESSION READY %s"),*Str(F,"track"));
}
void FApexSession::LoadProfile()
{
    FString Text;
    if(!Test.Active&&FFileHelper::LoadFileToString(Text,*(FPaths::ProjectSavedDir()/TEXT("Driver.json"))))
        Profile=Parse(Text);
}
FString FApexSession::Pick(FVector2D AtPos,bool bHold) const
{
    for(int j=Buttons.Num()-1;j>=0;--j)
        if(Buttons[j].bHold==bHold&&Buttons[j].Bounds.IsInsideOrOn(AtPos))return Buttons[j].Key;
    return {};
}
void FApexSession::Dispatch(const FString& Key)
{
    if(Key.IsEmpty())return;
    if((Str(F,"ui")=="welcome"||Str(F,"ui")=="learned")&&(Key=="F2"||Key=="F5"))return;
    if(Photo.Active||Key=="F5"){PhotoCommand(Key);return;}
    if(Key=="F"){
        if(auto* Settings=UGameUserSettings::GetGameUserSettings()){
            Settings->SetFullscreenMode(Settings->GetFullscreenMode()==EWindowMode::Windowed?EWindowMode::WindowedFullscreen:EWindowMode::Windowed);
            Settings->ApplyResolutionSettings(false);
            Settings->ConfirmVideoMode();Settings->SaveSettings();
        }
    }
    else if(Key=="exit")UKismetSystemLibrary::QuitGame(PC,PC,EQuitPreference::Quit,false);
    else if(Key=="rotate")Rotating=!Rotating;
    else if(Key=="F2")HideUI=!HideUI;
    else Pending.Add(Key);
}
void FApexSession::Handle(const FKey& Key,EInputEvent Event)
{
    if(!F||(Test.Active&&Test.Name!="controls"))return;
    const bool Gallery=Str(F,"ui")=="garage";
    if(Key==EKeys::LeftMouseButton||Key.IsTouch()){
        if(Event==IE_Released){Dragging=false;return;}
        if(Event==IE_Pressed||Event==IE_DoubleClick){
            if(Key.IsTouch()){TouchMode=true;return;}
            float X,Y;
            if(PC->GetMousePosition(X,Y))Pointer=FVector2D((X-Left)/Scale,(Y-Top)/Scale);
            const FString Hit=Pick(Pointer);
            if(Hit.IsEmpty()&&(Gallery||Photo.Active)){Dragging=true;DragOrigin=Pointer;if(Gallery)Rotating=false;}
            else Dispatch(Hit);
        }
        return;
    }
    if(Event!=IE_Pressed)return;
    if(Gallery&&(Key==EKeys::MouseScrollUp||Key==EKeys::MouseScrollDown)){
        Zoom=FMath::Clamp(Zoom+(Key==EKeys::MouseScrollUp?-.08:.08),.74,1.34);
        return;
    }
    static const TMap<FKey,FString> Alias={
        {EKeys::Zero,"0"},{EKeys::One,"1"},{EKeys::Two,"2"},{EKeys::Three,"3"},{EKeys::Four,"4"},
        {EKeys::Five,"5"},{EKeys::Six,"6"},{EKeys::Seven,"7"},{EKeys::Eight,"8"},{EKeys::Nine,"9"},
        {EKeys::Gamepad_DPad_Up,"Up"},{EKeys::Gamepad_DPad_Down,"Down"},{EKeys::Gamepad_DPad_Left,"Left"},{EKeys::Gamepad_DPad_Right,"Right"},
        {EKeys::Gamepad_FaceButton_Bottom,"Enter"},{EKeys::Gamepad_FaceButton_Right,"Escape"},{EKeys::Gamepad_FaceButton_Top,"C"},
        {EKeys::Gamepad_FaceButton_Left,"SpaceBar"},{EKeys::Gamepad_Special_Right,"P"},{EKeys::Gamepad_LeftShoulder,"R"},
        {EKeys::Gamepad_RightShoulder,"B"},{EKeys::Gamepad_Special_Left,"home"},{EKeys::F1,"quality"}
    };
    if(Str(F,"state")=="running"&&Yes(Obj(F,"rig"),"shift")&&Str(F,"ui").IsEmpty()){
        if(Key==EKeys::Gamepad_DPad_Right){Dispatch("E");return;}
        if(Key==EKeys::Gamepad_DPad_Left){Dispatch("Z");return;}
    }
    if(auto* A0=Alias.Find(Key))Dispatch(*A0);
    else if(Key.IsGamepadKey())return;
    else Dispatch(Key.ToString());
}
void FApexSession::Sample()
{
    const bool Active=Test.Active||FSlateApplication::Get().IsActive();
    if(!Active&&HasFocus)Pending.Add("blur");
    HasFocus=Active;
    float X=0,Y=0;
    if(PC->GetMousePosition(X,Y))Pointer=FVector2D((X-Left)/Scale,(Y-Top)/Scale);
    else Pointer=FVector2D(-50,-50);
    if(Photo.Active){
        if(Dragging&&Active){
            Photo.Yaw+=(Pointer.X-DragOrigin.X)*.24;
            Photo.Elev=FMath::Clamp(Photo.Elev+(Pointer.Y-DragOrigin.Y)*.14,-2.5,79.);
            DragOrigin=Pointer;
        }
        if(!Active)Dragging=false;
        return;
    }
    if(Dragging&&Active){
        GarageYaw+=(Pointer.X-DragOrigin.X)*.31;
        GarageElev=FMath::Clamp(GarageElev+(Pointer.Y-DragOrigin.Y)*.12,3.,38.);
        DragOrigin=Pointer;
    }
    auto Down=[&](FKey K){return PC->IsInputKeyDown(K);};
    const double Stick=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    const double StickAbs=Sat((FMath::Abs(Stick)-.065)/.935);
    Gas=Down(EKeys::W)||Down(EKeys::Up)?1.:Sat(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
    Brake=Down(EKeys::S)||Down(EKeys::Down)?1.:Sat(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
    Steer=int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left));
    if(!Steer)Steer=FMath::Sign(Stick)*Sat((.4*StickAbs+.6*StickAbs*StickAbs)*Num(Obj(Obj(F,"options"),"tuning"),"stick",100)*.01);
    Boost=Down(EKeys::SpaceBar)||Down(EKeys::Gamepad_FaceButton_Left);
    Rewind=Down(EKeys::R)||Down(EKeys::Gamepad_LeftShoulder);
    LookRear=Down(EKeys::Q)||Down(EKeys::Gamepad_RightThumbstick);
    int Now=0;
    for(int i=0;i<10;++i){
        bool Held=false;
        PC->GetInputTouchState(ETouchIndex::Type(i),X,Y,Held);
        if(!Held)continue;
        Now|=1<<i;TouchMode=true;
        FVector2D Pt((X-Left)/Scale,(Y-Top)/Scale);
        const FString Action=Pick(Pt,true);
        if(Action=="gas")Gas=1;
        else if(Action=="brake")Brake=1;
        else if(Action=="left")Steer=-1;
        else if(Action=="right")Steer=1;
        else if(Action=="ers")Boost=true;
        else if(Action=="rewind")Rewind=true;
        else if(!(TouchMask&(1<<i)))Dispatch(Pick(Pt));
    }
    TouchMask=Now;
    if(!Active){Gas=Brake=Steer=0;Boost=Rewind=Dragging=false;}
    if(Str(F,"state")=="ready"&&Str(F,"ui").IsEmpty()&&Gas>.08&&Pending.IsEmpty()&&!Down(EKeys::Up)&&!Down(EKeys::W))Dispatch("W");
}
void FApexSession::Step(double Dt)
{
    if(!VM||!Failure.IsEmpty())return;
    auto Msg=MakeShared<FJsonObject>();
    Msg->SetNumberField(TEXT("dt"),Dt);
    Msg->SetNumberField(TEXT("gas"),Gas);Msg->SetNumberField(TEXT("brake"),Brake);Msg->SetNumberField(TEXT("steer"),Steer);
    Msg->SetBoolField(TEXT("boost"),Boost);Msg->SetBoolField(TEXT("rewind"),Rewind);
    if(Profile){Msg->SetObjectField(TEXT("profile"),Profile);Profile.Reset();}
    if(Pending.Num()){
        TArray<TSharedPtr<FJsonValue>> Events;
        for(auto& String:Pending)Events.Add(MakeShared<FJsonValueString>(String));
        Msg->SetArrayField(TEXT("actions"),Events);Pending.Reset();
    }
    const char* Out=nullptr;
    const FString Input=Serialize(Msg);
    if(!drive_tick(VM,TCHAR_TO_UTF8(*Input),&Out)){
        Failure=UTF8_TO_TCHAR(Out);UE_LOG(LogTemp,Error,TEXT("APEX VM %s"),*Failure);return;
    }
    F=Parse(UTF8_TO_TCHAR(Out));
    Car=At(Arr(F,"cars"),0);Model=Vehicle(Str(Car,"vehicle"));
    if(!F||!Car||!Model){Failure=TEXT("Invalid race state");return;}
    if(!Venue||Str(Venue,"id")!=Str(F,"track"))
        for(auto& V:Arr(Catalog,"tracks"))if(Str(V->AsObject(),"id")==Str(F,"track"))Venue=V->AsObject();
    if(auto Save=Obj(F,"profile");Save&&!Test.Active){
        const FString File=FPaths::ProjectSavedDir()/TEXT("Driver.json");
        if(FFileHelper::SaveStringToFile(Serialize(Save),*(File+TEXT(".tmp")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            IFileManager::Get().Move(*File,*(File+TEXT(".tmp")),true,true);
    }
}
void FApexSession::Tick(float Dt)
{
    if(!Failure.IsEmpty()){
        if(Test.Active)FPlatformMisc::RequestExitWithStatus(false,5);
        return;
    }
    if(!F)return;
    if(!Photo.Active)Elapsed+=Dt;
    if(Test.Active)TestStep();else Sample();
    if(Test.Done)return;
    if(Photo.Active){
        if(HasFocus){
            auto Held=[&](FKey K){return int(PC->IsInputKeyDown(K));};
            const double Nudge=FMath::Min(.05,double(Dt));
            Photo.Yaw+=(Held(EKeys::Right)-Held(EKeys::Left))*Nudge*65.;
            Photo.Elev=FMath::Clamp(Photo.Elev+(Held(EKeys::Up)-Held(EKeys::Down))*Nudge*34.,-2.5,79.);
            Photo.Distance=FMath::Clamp(Photo.Distance+(Held(EKeys::S)-Held(EKeys::W))*Nudge*370.,Photo.Preset==2?112.:375.,1850.);
            if(Photo.Preset==2)Photo.Yaw=FMath::Clamp(Photo.Yaw,-146.,-34.);
        }
        if(!Photo.Path.IsEmpty()&&!FScreenshotRequest::IsScreenshotRequested()){
            // A viewport may decline captures during a resolution change. Always leave photo mode escapable.
            Photo.Notice=TEXT("当前帧无法保存，请重试");Photo.NoticeUntil=FPlatformTime::Seconds()+3;
            Photo.Path.Empty();
            if(!Test.Active)UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
        }
        UpdateScene(0);
        return;
    }
    const FString State=Str(F,"state");
    const bool Moving=State=="running"||State=="countdown"||State=="retiring";
    const double SimStart=Test.ProfileFrame?FPlatformTime::Seconds():0.;
    if(Moving||Pending.Num()||Test.Active||Yes(Obj(F,"summary"),"pending"))Step(Test.Active&&Test.Name!="perf"?Test.StepSeconds:Dt);
    if(!F||!Failure.IsEmpty())return;
    if(Str(F,"state")=="paused"||!Str(F,"ui").IsEmpty()||Str(F,"state")=="finished"||Str(F,"state")=="retired")HideUI=false;
    if(!Test.Active&&Moving&&HasFocus&&Yes(Obj(Obj(F,"options"),"tuning"),"rumble")&&!Yes(F,"demo")&&!Yes(F,"rewind")){
        if(Elapsed>=NextPulse){
            NextPulse=Elapsed+.052;
            const auto Loud=Sat(Num(F,"impact")*1.45+(Yes(F,"curb")?.28:0)+Num(F,"skid")*.22+(Yes(F,"off")?.1:0));
            const auto ABS=Num(Obj(F,"rig"),"absMod")*.31;
            if(Loud>.04||ABS>.03)PC->PlayDynamicForceFeedback(float(FMath::Max(Loud,ABS)),.053f,Loud>.45,true,Loud>.45,true);
        }
    }
    const double SceneStart=Test.ProfileFrame?FPlatformTime::Seconds():0.;
    UpdateScene(Dt);
    if(Test.ProfileFrame){
        Test.FrameSim=SceneStart-SimStart;
        Test.FrameScene=FPlatformTime::Seconds()-SceneStart;
    }
    Sound.Update(F,Car,Model,I(F,"cam")==1);
}
