#include "ApexGame.h"
#include "ApexSession.h"
#include "InputKeyEventArgs.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "Kismet/KismetSystemLibrary.h"

namespace Apex
{
    // Build these JSON views once per rival, then overwrite the scalar slots.
    // Poses are copied out of the VM. Only the game thread reads these objects.
    struct FValue final : FJsonValueNumber {
        FValue():FJsonValueNumber(0.){}
        void Assign(double D0){Value=D0;}
    };
    struct FGround final : FJsonValueString {
        FGround():FJsonValueString(FString(TEXT("track"))){}
        void Assign(int K){
            static const TCHAR* Types[]={TEXT("track"),TEXT("paint"),TEXT("curb"),TEXT("concrete"),TEXT("apron"),TEXT("grass"),TEXT("gravel")};
            if(K!=Last){Value=Types[FMath::Clamp(K,0,6)];Last=K;}
        }
        int Last=0;
    };
    struct FOpponentView {
        static constexpr int Stride=82;
        J Fields;
        TSharedPtr<FValue> Values[Stride];
        TSharedPtr<FGround> Roads[4];
        void Allocate(){
            Fields=MakeShared<FJsonObject>();
            int K=0;
            auto Scalar=[&](){auto N=MakeShared<FValue>();Values[K++]=N;return N;};
            auto Vector=[&](int Count){
                A Items;Items.Reserve(Count);
                for(int i=0;i<Count;i++)Items.Add(Scalar());
                return Items;
            };
            Fields->SetArrayField(TEXT("xyz"),Vector(3));
            Fields->SetArrayField(TEXT("pose"),Vector(4));
            for(const TCHAR* Name:{TEXT("aero"),TEXT("v"),TEXT("brake"),TEXT("angle"),TEXT("acc"),TEXT("lat"),TEXT("frontG")})Fields->SetField(Name,Scalar());
            auto Damage=MakeShared<FJsonObject>();
            for(const TCHAR* Name:{TEXT("front"),TEXT("nose"),TEXT("rear"),TEXT("body")})Damage->SetField(Name,Scalar());
            Fields->SetObjectField(TEXT("damage"),Damage);
            A Wheels;
            for(int j=0;j<4;j++){
                auto Row=Vector(16);
                Roads[j]=MakeShared<FGround>();Row[5]=Roads[j];
                Wheels.Add(MakeShared<FJsonValueArray>(Row));
            }
            Fields->SetArrayField(TEXT("wheels"),Wheels);
            check(K==Stride);
        }
        bool Bind(J Target,const double* Src){
            if(!Fields)Allocate();
            for(int i=0;i<Stride;i++){
                if(!FMath::IsFinite(Src[i]))return false;
                Values[i]->Assign(Src[i]);
            }
            for(int i=0;i<4;i++){
                const double Kind=Src[18+i*16+5];
                if(Kind<0||Kind>6)return false;
                Roads[i]->Assign(int(Kind));
            }
            for(const auto& Pair:Fields->Values)Target->SetField(Pair.Key,Pair.Value);
            return true;
        }
    };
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
        if(K==EKeys::F1||K==EKeys::F2||K==EKeys::F3||K==EKeys::F4||K==EKeys::F5||K==EKeys::F6||K==EKeys::F7||K==EKeys::F8||K==EKeys::F9)return true;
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
    if(ForegroundFrameLimit>=0.f&&GEngine)GEngine->SetMaxFPS(ForegroundFrameLimit);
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
    bCompactField=!FParse::Param(FCommandLine::Get(),TEXT("ApexTextFrames"));
    LoadProfile();
    for(int k=0;k<UE_ARRAY_COUNT(Posters);k++){
        TArray<uint8> Data;
        if(FFileHelper::LoadFileToArray(Data,*DataPath(FString::Printf(TEXT("%s-%d.bin"),k<3?TEXT("circuit"):TEXT("moment"),k%3)))&&Data.Num()==896*504*4){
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
bool FApexSession::WheelDock() const
{
    const auto State=Str(F,"state");
    return G920.Panel&&!WheelPanel&&!HideUI&&!Photo.Active&&!TouchMode&&!LookRear&&
        (State=="running"||State=="countdown")&&Str(F,"ui").IsEmpty()&&
        !Yes(F,"demo")&&!Obj(F,"moment")&&!Yes(F,"tele")&&!Yes(F,"radio")&&
        Arr(F,"order").IsEmpty()&&!Yes(F,"rewind")&&Str(F,"subtitle").IsEmpty();
}
void FApexSession::Dispatch(const FString& Key)
{
    if(Key.IsEmpty())return;
    if(WheelPanel){
        const bool Wheel=Str(Obj(F,"controls"),"mode")=="wheel";
        const int Count=Wheel?8:3;
        if(Key.StartsWith("control:")){Pending.Add(Key);WheelRow=0;return;}
        if(Key=="Up"||Key=="Down"){
            WheelRow=(WheelRow+Count+(Key=="Up"?-1:1))%Count;return;
        }
        if(Key=="Left"||Key=="Right"){
            const TCHAR* Keys[]={TEXT("scheme"),TEXT("manual"),TEXT("shift"),TEXT("range"),
                TEXT("gain"),TEXT("dead"),TEXT("source"),TEXT("swap")};
            Pending.Add(FString(TEXT("control:"))+Keys[FMath::Clamp(WheelRow,0,Count-1)]+(Key=="Left"?TEXT(":-1"):TEXT(":1")));return;
        }
        if(Key=="F9"||Key=="Escape"||Key=="wheelClose"||Key=="back"||Key=="Enter"||Key=="home"){
            WheelPanel=false;
            ReleaseThrottle=true;
        }
        return;
    }
    if(Key=="F9"){
        const auto Mode=Str(F,"ui"),State=Str(F,"state");
        if(Photo.Active||Obj(F,"tutorial")||Obj(F,"moment")||Yes(F,"demo"))return;
        if((Mode.IsEmpty()&&(State=="ready"||State=="paused"))||Mode=="tune"||Mode=="setup"){
            HideUI=false;WheelPanel=true;WheelRow=0;ReleaseThrottle=true;
        }else if(Mode.IsEmpty()&&(State=="running"||State=="countdown")){
            HideUI=false;G920.Panel=!G920.Panel;
        }
        return;
    }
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
    if(!F||(Test.Active&&(!Test.Sequence.IsValidIndex(Test.Shot)||Test.Sequence[Test.Shot]!="controls")))return;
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
        {EKeys::Gamepad_LeftThumbstick,"F8"},{EKeys::Gamepad_RightShoulder,"B"},{EKeys::Gamepad_Special_Left,"home"},{EKeys::F1,"quality"}
    };
    if(Key==EKeys::Gamepad_RightShoulder&&(Str(F,"state")=="ready"||Obj(F,"moment"))){Dispatch("F7");return;}
    if(Str(F,"state")=="running"&&Yes(Obj(F,"rig"),"shift")&&Str(F,"ui").IsEmpty()){
        if(Key==EKeys::Gamepad_DPad_Right){Dispatch("E");return;}
        if(Key==EKeys::Gamepad_DPad_Left){Dispatch("Z");return;}
    }
    if(auto* A0=Alias.Find(Key))Dispatch(*A0);
    else if(Key.IsGamepadKey())return;
    else Dispatch(Key.ToString());
}
void FApexSession::SetApplicationActive(bool Active)
{
    if(Active==HasFocus)return;
    if(!Active&&HasFocus)Pending.Add("blur");
    HasFocus=Active;
    // Avoid running an unfocused championship or car menu at the full cap.
    // The previous value belongs to the current process and is never persisted.
    if(!GEngine||(!Test.Active&&GIsEditor))return;
    if(!Active){
        ForegroundFrameLimit=GEngine->GetMaxFPS();
        if(ForegroundFrameLimit<=0.f||ForegroundFrameLimit>18.f)GEngine->SetMaxFPS(18.f);
    }else if(ForegroundFrameLimit>=0.f){
        GEngine->SetMaxFPS(ForegroundFrameLimit);
        ForegroundFrameLimit=-1.f;
    }
}
void FApexSession::SampleWheel()
{
    const auto Controller=Obj(F,"controls");
    const bool Wheel=Str(Controller,"mode")=="wheel";
    const auto State=Str(F,"state");
    const bool Live=(State=="running"||State=="countdown")&&Str(F,"ui").IsEmpty()&&!WheelPanel;
    const bool Driving=Live&&!Yes(F,"demo")&&(!Obj(F,"moment")||Yes(Obj(F,"moment"),"drive"));
    const bool SwapPaddles=Yes(Obj(Controller,"wheel"),"swap");
    if(!Yes(Controller,"picked")&&!Wheel&&State=="ready"&&Str(F,"ui").IsEmpty()&&!WheelPanel)
        Pending.Add("wheelDetect");
    // All face buttons are reachable without letting go of the rim. B is a
    // held rewind in a live race and is a single back action in menus.
    const auto Press=G920.Pressed,Held=G920.Held;
    auto Pressed=[&](int K){return (Press&(1u<<K))!=0;};
    const bool RadioPanel=Driving&&Yes(F,"radio");
    if(!RadioPanel)WheelRadio=0;
    if(Pressed(0))Dispatch(RadioPanel?Dig(WheelRadio+1):FString("Enter"));
    if(Pressed(1)&&(!Driving||RadioPanel))Dispatch(State=="retired"?"R":"Escape");
    if(Pressed(2))Dispatch("SpaceBar");
    if(Pressed(3))Dispatch("C");
    if(Pressed(4)&&Driving)Dispatch(SwapPaddles?"Z":"E");
    if(Pressed(5)&&Driving)Dispatch(SwapPaddles?"E":"Z");
    if(Pressed(6)&&!Live)Dispatch("F9");
    if(Pressed(7))Dispatch("P");
    if(Pressed(8)&&State=="retired")Dispatch("R");
    if(Pressed(10)&&Driving)Dispatch("F9");
    if(Driving){
        Boost|=(Held&4)!=0;
        Rewind|=!RadioPanel&&((Held&2)!=0||(Held&256)!=0);
        LookRear|=(Held&64)!=0||(Held&512)!=0;
    }
    const TCHAR* Nav[]={TEXT("Up"),TEXT("Right"),TEXT("Down"),TEXT("Left")};
    const TCHAR* RaceKeys[]={TEXT("T"),TEXT("H"),TEXT("B"),TEXT("V")};
    for(int K=0;K<4;K++)if(Pressed(12+K)){
        if(RadioPanel)WheelRadio=(WheelRadio+(K==0||K==3?4:1))%5;
        else if(State=="ready"&&Str(F,"ui").IsEmpty()&&!WheelPanel&&K==0)Dispatch("Left");
        else Dispatch(Driving?RaceKeys[K]:Nav[K]);
    }
    if(G920.Armed&&Wheel&&!WheelPanel){
        Gas=FMath::Max(Gas,G920.Gas);Brake=FMath::Max(Brake,G920.Brake);
    }
}
void FApexSession::Sample()
{
    const bool Active=Test.Active||FSlateApplication::Get().IsActive();
    SetApplicationActive(Active);
    const auto Window=PC->GetWorld()->GetGameViewport()->GetWindow();
    // The offscreen control suite injects its own inputs. Never acquire or
    // actuate a real wheel from a second, unattended instance.
    if(Test.Active||!Active||Photo.Active||!Window||!Window->GetNativeWindow())G920.Disconnect();
    else G920.Read(Window->GetNativeWindow()->GetOSWindowHandle(),FPlatformTime::Seconds());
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
    if(G920.Connected)SampleWheel();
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
    if(WheelPanel||ReleaseThrottle){
        if(!WheelPanel&&Gas<.045&&(!G920.Connected||G920.Gas<.045))ReleaseThrottle=false;
        Gas=Brake=Steer=0.;Boost=Rewind=LookRear=Dragging=false;
        return;
    }
    if(Str(F,"state")=="ready"&&Str(F,"ui").IsEmpty()&&Gas>.08&&Pending.IsEmpty()&&!Down(EKeys::Up)&&!Down(EKeys::W))Dispatch("W");
}
void FApexSession::Step(double Dt)
{
    if(!VM||!Failure.IsEmpty())return;
    auto Msg=MakeShared<FJsonObject>();
    Msg->SetNumberField(TEXT("dt"),Dt);
    if(G920.Connected){
        Msg->SetBoolField(TEXT("wheelConnected"),true);
        if(G920.Armed||WheelPanel)Msg->SetNumberField(TEXT("wheel"),G920.Turn);
        if(G920.Armed&&!WheelPanel&&Str(Obj(F,"controls"),"mode")=="wheel")Msg->SetNumberField(TEXT("clutch"),G920.Clutch);
    }
    Msg->SetBoolField(TEXT("packed"),bCompactField);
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
    const auto& Field=Arr(F,"cars");
    const int Stride=I(F,"opponentStride");
    if(Field.Num()>1&&Stride){
        constexpr int Size=FOpponentView::Stride;
        double Pack[11*Size];
        if(Stride!=Size||Field.Num()>12||!drive_read_rivals(VM,Pack,UE_ARRAY_COUNT(Pack))){
            Failure=TEXT("Mismatched opponent state buffer");return;
        }
        for(int K=1;K<Field.Num();K++){
            const auto Driver=At(Field,K);
            if(!Yes(Driver,"visible"))continue;
            auto& View=Opponents[K-1];
            if(!View)View=MakeShared<FOpponentView>();
            if(I(Driver,"block")!=K||!View->Bind(Driver,Pack+(K-1)*Size)){
                Failure=TEXT("Invalid opponent state");return;
            }
        }
    }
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
    if(Moving||WheelPanel||Pending.Num()||Test.Active||Yes(Obj(F,"summary"),"pending"))Step(Test.Active&&Test.Name!="perf"?Test.StepSeconds:Dt);
    if(!F||!Failure.IsEmpty())return;
    if(Str(F,"state")=="paused"||!Str(F,"ui").IsEmpty()||Str(F,"state")=="finished"||Str(F,"state")=="retired")HideUI=false;
    if(!Test.Active&&Moving&&HasFocus&&(!Obj(F,"moment")||Yes(Obj(F,"moment"),"drive"))&&Yes(Obj(Obj(F,"options"),"tuning"),"rumble")&&!Yes(F,"demo")&&!Yes(F,"rewind")){
        if(Elapsed>=NextPulse){
            NextPulse=Elapsed+.052;
            const auto Loud=Sat(Num(F,"impact")*1.45+(Yes(F,"curb")?.28:0)+Num(F,"skid")*.22+(Yes(F,"off")?.1:0));
            const auto ABS=Num(Obj(F,"rig"),"absMod")*.31;
            if(Loud>.04||ABS>.03)PC->PlayDynamicForceFeedback(float(FMath::Max(Loud,ABS)),.053f,Loud>.45,true,Loud>.45,true);
        }
    }
    if(G920.Connected&&!Test.Active){
        const bool Live=!WheelPanel&&HasFocus&&Str(Obj(F,"controls"),"mode")=="wheel"&&Str(F,"state")=="running"&&Str(F,"ui").IsEmpty()&&
            (!Obj(F,"moment")||Yes(Obj(F,"moment"),"drive"))&&!Yes(F,"demo")&&!Yes(F,"rewind")&&
            Yes(Obj(Obj(F,"options"),"tuning"),"rumble");
        const double Speed=Sat(Num(At(Arr(F,"cars"),0),"v")/32.);
        const double Load=(.22+.55*Speed)*(1.-.48*Sat(Num(F,"skid")))+(Yes(F,"curb")?.13:0.);
        G920.Spring(FPlatformTime::Seconds(),Live?Load:0.);
    }
    const double SceneStart=Test.ProfileFrame?FPlatformTime::Seconds():0.;
    UpdateScene(Dt);
    if(Test.ProfileFrame){
        Test.FrameSim=SceneStart-SimStart;
        Test.FrameScene=FPlatformTime::Seconds()-SceneStart;
    }
    Sound.Update(F,Car,Model,I(F,"cam")==1);
    // A parked or paused car can reuse the frame until the next input.
    if(Yes(F,"reset"))F->RemoveField(TEXT("reset"));
}
