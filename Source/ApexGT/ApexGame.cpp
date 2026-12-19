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
    return Stamp.LeftChop(Places==0?4:3-Places);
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
        if(K==EKeys::F1||K==EKeys::F2||K==EKeys::F3||K==EKeys::F4||K==EKeys::F5||K==EKeys::F6||K==EKeys::F7||K==EKeys::F8||K==EKeys::F9||K==EKeys::F10)return true;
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
    if(auto Levels=Read("Music/levels.json"))Catalog->SetObjectField(TEXT("musicLevels"),Levels);
    Sound.LoadMusic(Arr(Catalog,"music"));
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
        !Yes(F,"demo")&&!Obj(F,"moment")&&!Obj(F,"drill")&&!Yes(F,"tele")&&!Yes(F,"radio")&&
        Arr(F,"order").IsEmpty()&&!Yes(F,"rewind")&&Str(F,"subtitle").IsEmpty();
}
bool FApexSession::RimMode() const
{
    return G920.Connected&&Str(Obj(F,"controls"),"mode")=="wheel";
}
bool FApexSession::RimOverlay() const
{
    if(Photo.Active||WheelPanel||Yes(Obj(F,"music"),"open")||!Str(F,"ui").IsEmpty())return false;
    return RimMode()&&Str(F,"state")=="paused"&&!Yes(F,"demo")&&!Obj(F,"moment")&&!Obj(F,"drill");
}
TArray<FApexSession::FRimCommand> FApexSession::WheelCommands() const
{
    const bool Grid=Str(F,"state")=="ready";
    TArray<FRimCommand> Out;
    Out.Add({Grid?TEXT("返回发车区"):Obj(F,"qual")?(Yes(Obj(F,"qual"),"waiting")?TEXT("继续结算"):TEXT("继续排位")):Obj(F,"session")?TEXT("继续练习"):TEXT("继续比赛"),"resume"});
    if(Yes(Obj(F,"qual"),"waiting")){
        Out.Add({TEXT("返回发车区"),"home"});
        return Out;
    }
    Out.Add({TEXT("控制设置"),"F9"});
    Out.Add({TEXT("音乐与电台"),"F10"});
    if(Grid&&Str(F,"category")=="f1")Out.Add({Obj(F,"rig")?TEXT("切换至经典驾驶"):TEXT("切换至模拟驾驶"),"F6"});
    if(!Grid){
        if(Obj(F,"session"))Out.Add({TEXT("结束练习并查看成绩"),"sessionFinish"});
        else if(Obj(F,"qual"))Out.Add({TEXT("本节提前收车"),"sessionFinish"});
        else Out.Add({TEXT("车辆排名"),"Tab"});
        Out.Add({TEXT("座舱手部近景"),"F8"});
        Out.Add({G920.Panel?TEXT("收起输入监测"):TEXT("显示输入监测"),"dock"});
    }
    Out.Add({TEXT("高位与前轮视角"),"F4"});
    Out.Add({TEXT("后轮视角"),"rearAxle"});
    Out.Add({TEXT("摄影模式"),"F5"});
    Out.Add({Yes(F,"muted")?TEXT("恢复声音"):TEXT("静音"),"M"});
    Out.Add({TEXT("全屏或窗口"),"F"});
    Out.Add({I(F,"quality")==3?TEXT("画质    LUMEN"):I(F,"quality")==2?TEXT("画质    极致"):I(F,"quality")==1?TEXT("画质    高清"):TEXT("画质    流畅"),"quality"});
    if(!Grid){
        Out.Add({Obj(F,"qual")?TEXT("从 Q1 重新开始"):TEXT("重新发车"),"N"});
        Out.Add({TEXT("返回发车区"),"home"});
    }
    if(Grid)Out.Add({TEXT("退出游戏"),"exit"});
    return Out;
}
void FApexSession::SelectRimCommand(int Index)
{
    const auto List=WheelCommands();
    if(!List.IsValidIndex(Index))return;
    const auto Key=List[Index].Action;
    const bool Paused=Str(F,"state")=="paused";
    if(Key=="exit"){WheelChoice=Index;Dispatch("exit");return;}
    if(Key=="resume"){
        WheelMenu=false;WheelChoice=0;if(Paused)Pending.Add("P");
    }else if(Key=="dock"){
        G920.Panel=!G920.Panel;
        HideUI=false;
    }else if(Key=="F10"||Key=="F5"||Key=="F9"||Key=="quality"||Key=="M"||Key=="F"){
        Dispatch(Key);
    }else{
        Dispatch(Key);WheelMenu=false;WheelChoice=0;
        if(Paused&&Key!="home"&&Key!="N"&&Key!="sessionFinish")Pending.Add("P");
    }
}
void FApexSession::Dispatch(const FString& Key)
{
    if(Key.IsEmpty())return;
    // A modal owns every input edge. Only an explicit second action quits.
    if(ExitPrompt){
        if(Key=="Left"||Key=="Right"||Key=="Up"||Key=="Down"){ExitYes=!ExitYes;return;}
        if(Key=="Escape"||Key=="quitCancel"||Key=="P"||Key=="Enter"||Key=="quitAccept"){
            const bool Confirm=Key=="quitAccept"||(Key=="Enter"&&ExitYes);
            ExitPrompt=false;ExitYes=false;ReleaseThrottle=true;
            if(Confirm){
                WheelMenu=false;WheelChoice=0;
                if(Test.Active)Test.QuitAccepted=true;
                else UKismetSystemLibrary::QuitGame(PC,PC,EQuitPreference::Quit,false);
            }
        }
        return;
    }
    // Exit belongs exclusively to the lobby's More Settings menu.
    const bool AtGrid=Str(F,"state")=="ready"&&Str(F,"ui").IsEmpty()&&
        !Photo.Active&&!WheelPanel&&!Yes(Obj(F,"music"),"open");
    const auto Page=Obj(F,"lobby");
    if(AtGrid&&Key=="Enter"){
        const auto Current=Str(Page,"action");
        if(Current=="exit"||Current=="F9"||Current=="F10"||Current=="F5"||Current=="F"){
            Dispatch(Current);return;
        }
    }
    if(Key=="exit"){
        if(AtGrid&&Str(Page,"page")=="more"){ExitPrompt=true;ExitYes=false;ReleaseThrottle=true;HideUI=false;}
        return;
    }
    if(AtGrid&&(Key=="rimMenu"||Key=="P"||Key=="Escape"||Key=="settings"||Key=="back")){
        ReleaseThrottle=true;HideUI=false;Pending.Add(Key);return;
    }
    if(AtGrid&&(Key=="W"||Key=="N"))return;
    if(AtGrid&&(Key=="start"||Key=="Enter")&&(G920.Gas>.06||Gas>.06))ReleaseThrottle=true;
    if(!WheelPanel&&!Photo.Active&&(Key=="F10"||Yes(Obj(F,"music"),"open"))){
        if(Key=="F10"||Key=="musicClose"||Key=="Escape")ReleaseThrottle=Str(F,"state")=="ready";
        HideUI=false;Pending.Add(Key);return;
    }
    if(Key=="rimMenu")return;
    if(Key.StartsWith("rim:")&&RimOverlay()){SelectRimCommand(FCString::Atoi(*Key.Mid(4)));return;}
    if(RimOverlay()&&(Key=="Up"||Key=="Down"||Key=="Left"||Key=="Right"||Key=="Enter"||Key=="Escape")){
        const int Total=WheelCommands().Num();
        if(Key=="Escape")SelectRimCommand(0);
        else if(Key=="Enter")SelectRimCommand(WheelChoice);
        else WheelChoice=(WheelChoice+Total+((Key=="Up"||Key=="Left")?-1:1))%Total;
        return;
    }
    if(WheelPanel){
        const bool Wheel=Str(Obj(F,"controls"),"mode")=="wheel";
        const int Count=Wheel?9:3;
        if(Key.StartsWith("control:")){Pending.Add(Key);WheelRow=0;return;}
        if(Key=="Up"||Key=="Down"){
            WheelRow=(WheelRow+Count+(Key=="Up"?-1:1))%Count;return;
        }
        if(Key=="Left"||Key=="Right"){
            const TCHAR* Keys[]={TEXT("scheme"),TEXT("manual"),TEXT("shift"),TEXT("range"),
                TEXT("gain"),TEXT("dead"),TEXT("source"),TEXT("swap"),TEXT("feedback")};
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
        if(Photo.Active||Obj(F,"tutorial")||Obj(F,"drill")||Obj(F,"moment")||Yes(F,"demo"))return;
        if((Mode.IsEmpty()&&(State=="ready"||State=="paused"))||Mode=="tune"||Mode=="setup"){
            HideUI=false;WheelPanel=true;WheelRow=0;ReleaseThrottle=true;
        }else if(Mode.IsEmpty()&&(State=="running"||State=="countdown")){
            HideUI=false;G920.Panel=!G920.Panel;
        }
        return;
    }
    if((Str(F,"ui")=="welcome"||Str(F,"ui")=="learned"||Str(F,"ui")=="chapters"||Obj(F,"drill"))&&(Key=="F2"||Key=="F5"))return;
    if(Photo.Active||Key=="F5"){PhotoCommand(Key);return;}
    if(Key=="F"){
        if(auto* Settings=UGameUserSettings::GetGameUserSettings()){
            Settings->SetFullscreenMode(Settings->GetFullscreenMode()==EWindowMode::Windowed?EWindowMode::WindowedFullscreen:EWindowMode::Windowed);
            Settings->ApplyResolutionSettings(false);
            Settings->ConfirmVideoMode();Settings->SaveSettings();
        }
    }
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
    if(Key==EKeys::F4&&!Photo.Active&&(PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift))){
        Dispatch("rearAxle");return;
    }
    if(Gallery&&(Key==EKeys::MouseScrollUp||Key==EKeys::MouseScrollDown)){
        Zoom=FMath::Clamp(Zoom+(Key==EKeys::MouseScrollUp?-.08:.08),.74,1.34);
        return;
    }
    if(Str(F,"state")=="ready"&&Str(F,"ui").IsEmpty()&&Str(Obj(F,"lobby"),"page")=="modes"&&!WheelPanel&&!Yes(Obj(F,"music"),"open")){
        if(Key==EKeys::Hyphen||Key==EKeys::Subtract){Dispatch("duration:-1");return;}
        if(Key==EKeys::Equals||Key==EKeys::Add){Dispatch("duration:1");return;}
    }
    static const TMap<FKey,FString> Alias={
        {EKeys::Zero,"0"},{EKeys::One,"1"},{EKeys::Two,"2"},{EKeys::Three,"3"},{EKeys::Four,"4"},
        {EKeys::Five,"5"},{EKeys::Six,"6"},{EKeys::Seven,"7"},{EKeys::Eight,"8"},{EKeys::Nine,"9"},
        {EKeys::Gamepad_DPad_Up,"Up"},{EKeys::Gamepad_DPad_Down,"Down"},{EKeys::Gamepad_DPad_Left,"Left"},{EKeys::Gamepad_DPad_Right,"Right"},
        {EKeys::Gamepad_FaceButton_Bottom,"Enter"},{EKeys::Gamepad_FaceButton_Right,"Escape"},{EKeys::Gamepad_FaceButton_Top,"C"},
        {EKeys::Gamepad_FaceButton_Left,"SpaceBar"},{EKeys::Gamepad_Special_Right,"P"},{EKeys::Gamepad_LeftShoulder,"R"},
        {EKeys::Gamepad_LeftThumbstick,"F8"},{EKeys::Gamepad_RightShoulder,"B"},{EKeys::Gamepad_Special_Left,"home"},{EKeys::F1,"quality"}
    };
    if(Key==EKeys::Gamepad_Special_Left&&(Str(F,"ui")=="welcome"||Str(F,"ui")=="learned"||Str(F,"ui")=="chapters"||Obj(F,"tutorial")||Obj(F,"drill"))){Dispatch("K");return;}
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
// Keep the two old keyboard aliases while giving the wheel one item per report.
int FApexSession::RadioChoices() const
{
    if(const auto Plan=Obj(F,"strategy"))return Arr(Plan,"options").Num();
    return Obj(F,"tutorial")?3:Obj(F,"qual")?6:5;
}
int FApexSession::RadioCommand(int Index) const
{
    constexpr int IDs[]={1,2,4,6,7,8};
    if(Index<0||Index>=RadioChoices())return 0;
    return Obj(F,"strategy")?Index+1:IDs[Index];
}
void FApexSession::SampleWheel()
{
    const auto Controller=Obj(F,"controls");
    const bool Wheel=Str(Controller,"mode")=="wheel";
    const auto State=Str(F,"state"),Ui=Str(F,"ui");
    const bool Live=(State=="running"||State=="countdown")&&Ui.IsEmpty()&&!WheelPanel;
    const bool Coach=Obj(F,"tutorial").IsValid(),Demo=Yes(F,"demo"),Moment=Obj(F,"moment").IsValid();
    const auto Drill=Obj(F,"drill");
    const bool Driving=Live&&!Demo&&(!Moment||Yes(Obj(F,"moment"),"drive"));
    const bool SwapPaddles=Yes(Obj(Controller,"wheel"),"swap");
    const auto Press=G920.Pressed,Held=G920.Held;
    auto Pressed=[&](int K){return (Press&(1u<<K))!=0;};
    const bool System=Pressed(10)||Pressed(7); // G920 G HUB Button 11 (Xbox logo) or MENU. Leave shifter inputs alone.
    const TCHAR* Nav[]={TEXT("Up"),TEXT("Right"),TEXT("Down"),TEXT("Left")};
    // Modal contexts own the whole input edge. Holding B after leaving a
    // menu or confirming a radio question must never rewind the car.
    if(!(Held&2))BlockWheelB=false;
    if(Pressed(1)&&(!Driving||Yes(F,"radio")||Photo.Active))BlockWheelB=true;
    if(ExitPrompt){
        if(Pressed(1)||System)Dispatch("quitCancel");
        else if(Pressed(0))Dispatch("Enter");
        else for(int K=0;K<4;K++)if(Pressed(12+K))Dispatch(Nav[K]);
        return;
    }
    if(Photo.Active){
        if(Pressed(7)){Dispatch("F3");return;}
        if(Pressed(1)||System){Dispatch("Escape");return;}
        if(Pressed(0))Dispatch("F6");
        if(Pressed(2))Dispatch("D");
        if(Pressed(3))Dispatch("C");
        if(Pressed(4))Dispatch("MouseScrollUp");
        if(Pressed(5))Dispatch("MouseScrollDown");
        if(Pressed(6))Dispatch("F2");
        if(Pressed(8))Dispatch("Q");
        if(Pressed(9))Dispatch("E");
        return;
    }
    if(Yes(Obj(F,"music"),"open")){
        if(Pressed(1)||System||Pressed(6))Dispatch("musicClose");
        else if(Pressed(0))Dispatch("Enter");
        else if(Pressed(4))Dispatch("RightBracket");
        else if(Pressed(5))Dispatch("LeftBracket");
        else for(int K=0;K<4;K++)if(Pressed(12+K))Dispatch(Nav[K]);
        return;
    }
    if(WheelPanel){
        if(Pressed(0)||Pressed(1)||System||Pressed(6))Dispatch("wheelClose");
        else for(int K=0;K<4;K++)if(Pressed(12+K))Dispatch(Nav[K]);
        return;
    }
    if(RimOverlay()){
        if(System||Pressed(1)){SelectRimCommand(0);return;}
        if(Pressed(6)){Dispatch("F9");return;}
        const int Count=WheelCommands().Num();
        WheelChoice=FMath::Clamp(WheelChoice,0,Count-1);
        if(Pressed(12)||Pressed(15))WheelChoice=(WheelChoice+Count-1)%Count;
        if(Pressed(13)||Pressed(14))WheelChoice=(WheelChoice+1)%Count;
        if(Pressed(0))SelectRimCommand(WheelChoice);
        return;
    }
    if(Ui=="chapters"||Ui=="welcome"||Ui=="learned"){
        if(Pressed(1)||System){Dispatch("Escape");return;}
        if(Pressed(6)){Dispatch("K");return;}
        if(Pressed(2)){Dispatch(Ui=="welcome"?"handsOn":Ui=="learned"?"learn":"watch");return;}
    }
    if(Ui.IsEmpty()&&(Coach||Drill)&&Pressed(6)){Dispatch("chapters");return;}
    if(Drill&&Ui.IsEmpty()){
        if(Pressed(8)){Dispatch("N");return;}
        if(Yes(Drill,"done")||State=="paused"||State=="retired"||State=="retiring"||State=="finished"){
            if(Pressed(1))Dispatch("home");
            else if(Pressed(0))Dispatch("Enter");
            else if(Yes(Drill,"done")&&Pressed(2))Dispatch("SpaceBar");
            else if(System)Dispatch(Yes(Drill,"done")?"chapters":"P");
            return;
        }
    }
    if(System&&Ui.IsEmpty()){
        HideUI=false;WheelChoice=0;
        if(State=="ready"&&Wheel){Dispatch("rimMenu");ReleaseThrottle=true;}
        else if(Live||State=="paused")Dispatch("P");
        return;
    }
    if(!Ui.IsEmpty()){
        if(Pressed(1)){Dispatch("Escape");return;}
        if(Pressed(0)){Dispatch("Enter");return;}
        for(int K=0;K<4;K++)if(Pressed(12+K))Dispatch(Nav[K]);
        if(Pressed(6))Dispatch("F9");
        if(Ui=="setup"&&Pressed(3))Dispatch("tuning");
        if(Ui=="garage"){
            if(Pressed(4))Dispatch("inc");
            if(Pressed(5))Dispatch("dec");
            if(Pressed(2))Dispatch("rotate");
        }
        if(Ui=="moments"&&Pressed(2))Dispatch("take");
        if(Ui=="learned"&&Pressed(3))Dispatch("learn");
        if(Ui=="momentend"&&Pressed(2))Dispatch(Yes(Obj(F,"moment"),"drive")?"watch":"take");
        if(Ui=="momentend"&&Pressed(3))Dispatch("F7");
        return;
    }
    if(State=="ready"){
        if(Pressed(1)&&Wheel){Dispatch("Escape");return;}
        for(int K=0;K<4;K++)if(Pressed(12+K))Dispatch(Nav[K]);
        if(Str(Obj(F,"lobby"),"page")=="modes"){
            if(Pressed(4))Dispatch("duration:1");
            if(Pressed(5))Dispatch("duration:-1");
        }
        if(Pressed(6))Dispatch("F9");
        if(Pressed(0))Dispatch("Enter");
        if(Pressed(2))Dispatch("F7");
        if(Pressed(3))Dispatch("C");
        if(Pressed(8)&&Wheel&&Str(F,"category")=="f1")Dispatch("F6");
        if(Pressed(9))Dispatch("F10");
    }else if(State=="qualResults"){
        if(Pressed(0))Dispatch("Enter");
        if(Pressed(1))Dispatch("home");
        if(Pressed(2))Dispatch("N");
    }else if(State=="retired"||State=="retiring"||State=="finished"){
        if(Pressed(0))Dispatch(State=="finished"?(Demo?"practice":"N"):"R");
        if(Pressed(1))Dispatch("home");
    }else if(Moment){
        if(Pressed(1)&&!Driving)Dispatch("Escape");
        if(Pressed(0))Dispatch("Enter");
        if(Pressed(2)&&!Driving)Dispatch("take");
        if(Pressed(3))Dispatch("C");
        if(Pressed(6)&&!Driving)Dispatch("F7");
        if(Pressed(8))Dispatch("N");
    }else if(Coach){
        if(Pressed(0)&&!Yes(F,"radio"))Dispatch("practice");
        if(Pressed(1))Dispatch(Yes(F,"radio")?"T":"Escape");
        if(Pressed(2))Dispatch("SpaceBar");
        if(Pressed(3))Dispatch("C");
        if(Pressed(4))Dispatch("F4");
        if(Pressed(5))Dispatch("I");
    }else if(Demo){
        if(Pressed(0))Dispatch("practice");
        if(Pressed(1))Dispatch("Escape");
        if(Pressed(2))Dispatch("SpaceBar");
        if(Pressed(3))Dispatch("C");
        if(Pressed(4))Dispatch("rate");
        if(Pressed(5))Dispatch("jump");
        if(Pressed(6))Dispatch("F3");
        if(Pressed(12))Dispatch("lesson");
        if(Pressed(13))Dispatch("I");
        if(Pressed(14))Dispatch("F4");
        return;
    }else if(State=="paused"){
        if(Pressed(0)||Pressed(1))Dispatch("P");
        if(Pressed(6))Dispatch("F9");
        return;
    }
    const bool RadioPanel=(Driving||Coach)&&Yes(F,"radio");
    if(!RadioPanel)WheelRadio=0;
    if(RadioPanel){
        const int Count=FMath::Max(1,RadioChoices());
        if(WheelRadio>=Count)WheelRadio=0;
        if(Pressed(0)){Dispatch(Dig(RadioCommand(WheelRadio)));WheelRadio=0;}
        if(Pressed(1)&&!Coach)Dispatch("Escape");
        for(int K=0;K<4;K++)if(Pressed(12+K))
            WheelRadio=(WheelRadio+(K==0||K==3?Count-1:1))%Count;
    }else if((Driving&&!Moment)||Coach){
        const TCHAR* RaceKeys[]={TEXT("T"),TEXT("H"),TEXT("B"),TEXT("V")};
        for(int K=0;K<4;K++)if(Pressed(12+K))Dispatch(RaceKeys[K]);
    }
    if(Driving){
        if(!Moment&&!RadioPanel){
            if(Pressed(0))Dispatch("I");
            if(Pressed(3))Dispatch("C");
            if(!Drill&&Pressed(8))Dispatch("X");
            if(Pressed(9))Dispatch("Tab");
        }
        if(Pressed(4))Dispatch(SwapPaddles?"Z":"E");
        if(Pressed(5))Dispatch(SwapPaddles?"E":"Z");
        Boost|=(Held&4)!=0;
        Rewind|=!RadioPanel&&!Moment&&!BlockWheelB&&(Held&2)!=0;
        LookRear|=!Drill&&(Held&64)!=0;
    }
    if(G920.Armed&&Wheel){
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
    if(Test.Active||!Active||!Window||!Window->GetNativeWindow())G920.Disconnect();
    else G920.Read(Window->GetNativeWindow()->GetOSWindowHandle(),FPlatformTime::Seconds());
    if(Str(F,"state")!="ready")WheelMenu=false;
    if(!G920.Connected)BlockWheelB=false;
    if(!Test.Active&&G920.Connected!=Yes(Obj(F,"controls"),"present"))Pending.Add("wheelDetect");
    float X=0,Y=0;
    if(PC->GetMousePosition(X,Y))Pointer=FVector2D((X-Left)/Scale,(Y-Top)/Scale);
    else Pointer=FVector2D(-50,-50);
    if(Photo.Active){
        if(G920.Connected&&!Test.Active){
            G920.Spring(FPlatformTime::Seconds(),0.);
            SampleWheel();
        }
        Gas=Brake=Steer=0.;Boost=Rewind=LookRear=false;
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
    if(ExitPrompt||WheelPanel||WheelMenu||ReleaseThrottle||Str(F,"ui")=="chapters"||Yes(Obj(F,"music"),"open")){
        if(!WheelPanel&&!WheelMenu&&Gas<.045&&(!G920.Connected||G920.Gas<.045))ReleaseThrottle=false;
        Gas=Brake=Steer=0.;Boost=Rewind=LookRear=Dragging=false;
        return;
    }
    // Pedals never navigate a menu or confirm an event.
    if(Str(F,"state")=="ready")Gas=Brake=Steer=0.;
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
    Msg->SetBoolField(TEXT("guideBuffer"),bCompactField);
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
            auto Hat=[&](int K){return int(G920.Connected&&(G920.Held&(1u<<(12+K))));};
            Photo.Yaw+=(Held(EKeys::Right)-Held(EKeys::Left)+Hat(1)-Hat(3))*Nudge*65.;
            Photo.Elev=FMath::Clamp(Photo.Elev+(Held(EKeys::Up)-Held(EKeys::Down)+Hat(0)-Hat(2))*Nudge*34.,-2.5,79.);
            Photo.Distance=FMath::Clamp(Photo.Distance+(Held(EKeys::S)-Held(EKeys::W)+(RimMode()&&G920.Armed?G920.Brake-G920.Gas:0.))*Nudge*370.,Photo.Scenery?(Photo.Preset==1?182.:250.):Photo.Preset==2?112.:375.,Photo.Scenery?2800.:1850.);
            if(!Photo.Scenery&&Photo.Preset==2)Photo.Yaw=FMath::Clamp(Photo.Yaw,-146.,-34.);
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
    // Completed drills reuse the frame in the shipping game and in the audio test.
    const bool ForceTick=Test.Active&&(Test.Hold<=1||!Yes(Obj(F,"drill"),"done"));
    if(Moving||WheelPanel||Pending.Num()||ForceTick||Yes(Obj(F,"summary"),"pending"))Step(Test.Active&&Test.Name!="perf"?Test.StepSeconds:Dt);
    else F->RemoveField(TEXT("voice")); // Voice requests belong to the first use of a cached frame.
    if(!F||!Failure.IsEmpty())return;
    if(Str(F,"state")=="paused"||!Str(F,"ui").IsEmpty()||Str(F,"state")=="finished"||Str(F,"state")=="retired")HideUI=false;
    if(!Test.Active&&!RimMode()&&!Yes(Obj(F,"drill"),"waiting")&&Moving&&HasFocus&&(!Obj(F,"moment")||Yes(Obj(F,"moment"),"drive"))&&Yes(Obj(Obj(F,"options"),"tuning"),"rumble")&&!Yes(F,"demo")&&!Yes(F,"rewind")){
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
        const auto Output=Obj(F,"feedback");
        G920.Spring(FPlatformTime::Seconds(),Live&&Output&&!Photo.Active?Num(Output,"coefficient"):0.,Num(Output,"centre"),Num(Output,"axisScale",.5));
    }
    const double SceneStart=Test.ProfileFrame?FPlatformTime::Seconds():0.;
    UpdateScene(Dt);
    if(Test.ProfileFrame){
        Test.FrameSim=SceneStart-SimStart;
        Test.FrameScene=FPlatformTime::Seconds()-SceneStart;
    }
    Sound.Update(F,Car,Model,I(F,"cam")==1);
    if(Test.ProfileFrame)Test.FrameMix=FPlatformTime::Seconds()-SceneStart-Test.FrameScene;
    if(!Sound.NextSong.IsEmpty()){
        Pending.Add(Sound.NextSong);Sound.NextSong.Empty();
    }
    // A parked or paused car can reuse the frame until the next input.
    if(Yes(F,"reset"))F->RemoveField(TEXT("reset"));
}
