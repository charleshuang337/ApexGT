#include "ApexSession.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "InputKeyEventArgs.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#include "Misc/FileHelper.h"

using namespace Apex;
void FApexSession::BeginTest()
{
    if(!FParse::Value(FCommandLine::Get(),TEXT("ApexTest="),Test.Name,false))return;
    Test.Active=true;
    Test.Output=FPaths::ProjectSavedDir()/TEXT("Checks");
    FString Dir;
    if(FParse::Value(FCommandLine::Get(),TEXT("ApexOutput="),Dir)&&FPaths::GetCleanFilename(Dir)=="Checks")
        Test.Output=Dir;
    IFileManager::Get().MakeDirectory(*Test.Output,true);
    if(Test.Name.Contains(TEXT("film"))){FApp::SetUseFixedTimeStep(true);FApp::SetFixedDeltaTime(1./60);}
    Test.Name.ToLowerInline();Test.Name.ReplaceInline(TEXT("+"),TEXT(","));
    if(Test.Name=="tour")Test.Name="ready,chase,cockpit,garage,track,setup,star,c63,daytona,sarthe,pit,crash,finish,timing,flat,blue,forecast,tr";
    if(Test.Name=="fleet"){
        for(auto& G:Arr(Catalog,"groups"))for(auto& CarId:Arr(Obj(Catalog,"arrays"),G->AsString()))
            for(const TCHAR* Pose : {TEXT("straight"),TEXT("left"),TEXT("right")})
                Test.Sequence.Add(TEXT("seat_")+CarId->AsString()+TEXT("_")+Pose);
    }else Test.Name.ParseIntoArray(Test.Sequence,TEXT(","),true);
    for(auto& Name:Test.Sequence)for(auto Ch:Name)if(!FChar::IsAlnum(Ch)&&Ch!=TEXT('_'))Name="ready";
    UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FApexSession::ShotReceived);
    if(GEngine)GEngine->bEnableOnScreenDebugMessages=false;
    PC->bShowMouseCursor=false;
    Test.Start=FPlatformTime::Seconds();
}
void FApexSession::TakeShot(const FString& Name)
{
    Test.Wait=1;
    UE_LOG(LogTemp,Display,TEXT("APEX CAPTURING %s"),*Name);
    FScreenshotRequest::RequestScreenshot(false);
}
void FApexSession::ShotReceived(int32 W,int32 H,const TArray<FColor>& Colors)
{
    if(!Photo.Path.IsEmpty()){SavePhoto(W,H,Colors);return;}
    if(!Test.Active||!Test.Sequence.IsValidIndex(Test.Shot))return;
    const auto Name=Test.Sequence[Test.Shot];
    if(Name.StartsWith("film")){
        const int Sample=Test.Hold-21;
        Test.Wait=0;
        if(Sample<0)return;
        TArray64<uint8> Jpg;
        const FString FrameFile=Test.Output/Name/FString::Printf(TEXT("%05d.jpg"),Sample);
        if(!FImageUtils::CompressImage(Jpg,TEXT("jpg"),FImageView(Colors.GetData(),W,H),96)||
            !FFileHelper::SaveArrayToFile(Jpg,*FrameFile)){Failure=TEXT("Could not write frame");return;}
        if(Name.StartsWith("filmcut")&&(Sample==11||Sample==12)){
            const float Exposure=Cam->GetCameraComponent()->PostProcessSettings.MotionBlurAmount;
            const bool Right=Sample==11?Exposure<.001f:Exposure>.08f;
            Test.Report+=FString::Printf(TEXT("%s  %s frame=%d shutter=%.4f\n"),Right?TEXT("PASS"):TEXT("FAIL"),*Name,Sample,Exposure);
        }
        if(Name.StartsWith("filmepisode")){
            auto Episode=Obj(F,"moment");
            if(Episode){
                auto Rival=At(Arr(F,"cars"),1);
                Test.Report+=FString::Printf(TEXT("%s %d %d %d %.3f %.3f %.3f %.3f %.3f %.6f %.6f %.6f %s\n"),
                    *Name,Sample,I(F,"rank"),I(F,"cam"),Num(Car,"v")*3.6,Num(Car,"x"),Num(Rival,"x"),
                    Num(Episode,"advantage"),Num(F,"tow"),Num(Car,"finish"),Num(Rival,"finish"),
                    Num(F,"t"),*Str(F,"state"));
            }
        }
        if(Sample+1<Test.MovieFrames)return;
        Sound.WriteTap(Test.Output/(Name+TEXT(".wav")));
    }
    if(Name.StartsWith("audio"))Sound.WriteTap(Test.Output/(Name+TEXT(".wav")));
    TArray<FColor> Pixels=Colors;
    for(auto& C:Pixels)C.A=255;
    TArray64<uint8> Data;
    FImageUtils::PNGCompressImageArray(W,H,Pixels,Data);
    const bool Saved=FFileHelper::SaveArrayToFile(Data,*(Test.Output/(Name+TEXT(".png"))));
    Test.Report+=FString::Printf(TEXT("%s %dx%d %s state=%s track=%s car=%s t=%.3f kmh=%.2f\n"),*Name,W,H,Saved?TEXT("OK"):TEXT("ERROR"),*Str(F,"state"),*Str(F,"track"),*Str(Car,"vehicle"),Num(F,"t"),Num(Car,"v")*3.6);
    if(Name.Contains("mixcost")){
        Test.Report+=FString::Printf(TEXT("%s  realtime mix %lld samples\n"),Sound.FieldLoaded&&Sound.MixedSamples>84000?TEXT("PASS"):TEXT("FAIL"),Sound.MixedSamples);
    }
    if(Name.StartsWith("perf")&&Test.Costs.Num()>5){
        Test.Costs.Sort();
        double Sum=0;for(double C:Test.Costs)Sum+=C;
        Test.Report+=FString::Printf(TEXT("frames=%d meanFPS=%.2f p50_ms=%.2f p95_ms=%.2f\n"),Test.Costs.Num(),Test.Costs.Num()/Sum,Test.Costs[Test.Costs.Num()/2]*1000,Test.Costs[int(Test.Costs.Num()*.95)]*1000);
    }
    if(!Test.Trace.IsEmpty())FFileHelper::SaveStringToFile(Test.Trace,*(Test.Output/(Name+TEXT(".csv"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FFileHelper::SaveStringToFile(Test.Report,*(Test.Output/TEXT("run.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("APEX SHOT %s %dx%d"),*Name,W,H);
    ++Test.Shot;Test.Hold=0;Test.Wait=0;Test.Frames=0;
}
void FApexSession::TestStep()
{
    ++Test.Frames;
    if(!Test.Sequence.IsValidIndex(Test.Shot)||Test.Wait>120){
        Test.Done=true;
        UE_LOG(LogTemp,Display,TEXT("APEX CHECK DONE\n%s"),*Test.Report);
        FPlatformMisc::RequestExitWithStatus(false,Test.Wait>120?6:Test.Report.Contains("FAIL  ")||Test.Report.Contains(" ERROR ")?7:0);return;
    }
    if(Test.Wait){++Test.Wait;return;}
#if WITH_EDITOR
    // When changing car, the new mask and instrument shaders can finish after the
    // first rig. Wait for this scene's shaders before taking a reference image.
    if(Test.Hold>=1&&Test.Hold<=4){
        if(GShaderCompilingManager&&GShaderCompilingManager->IsCompiling())
            GShaderCompilingManager->FinishAllCompilation();
        if(Test.Hold==1&&Test.Frames<240&&FAssetCompilingManager::Get().GetNumRemainingAssets()>0)return;
    }
#endif
    const auto& Name=Test.Sequence[Test.Shot];
    const bool Record=Name.StartsWith("motion"),FullLap=Name.StartsWith("fulllap");
    if(Test.Hold==0){
        if(Test.Shot>0&&Test.Sequence[Test.Shot-1].StartsWith("atmo")){
            PrevFilm=-1;
            if(auto* SSR=IConsoleManager::Get().FindConsoleVariable(TEXT("r.SSR.Quality")))
                SSR->Set(LastQuality==0?0:LastQuality>=2?3:2,ECVF_SetByCode);
            for(auto& Binding:Road.Materials)if(Binding.Fx=="road")Binding.MID->SetScalarParameterValue("Grain",.48f);
        }
        if(Photo.Active)PhotoCommand("Escape");
        Test.Trace.Empty();
        Test.ProfileFrame=Name.StartsWith("diag");
        Test.SkipFogSprites=Test.ProfileFrame&&Name.Contains("nomist");
        Test.SkipGlints=Test.ProfileFrame&&Name.Contains("noglint");
        Test.SkipRain=Test.ProfileFrame&&Name.Contains("nodrops");
        Test.SkipRainFX=(Test.ProfileFrame||Name.StartsWith("atmo"))&&Name.Contains("nofx");
        Test.SkipTrail=(Test.ProfileFrame||Name.StartsWith("atmo"))&&Name.Contains("noprint");
        Test.SkipFloods=Test.ProfileFrame&&Name.Contains("noflood");
        Test.SkipRoadWater=(Test.ProfileFrame||Name.StartsWith("atmo"))&&Name.Contains("dryroad");
        Test.NoRoadReflections=Test.ProfileFrame&&Name.Contains("nossr");
        if(Test.ProfileFrame){
            Test.Trace=TEXT("frame,time,s,kmh,wall,game,render,rhi,gpu,sim,scene,wet\n");
        }
        Test.StepSeconds=0;
        Sound.MixedSamples=0;
        Gas=Brake=Steer=0;Boost=Rewind=LookRear=false;
        HideUI=false;
        FString Code=TEXT("(()=>{const {race:r,init,act,reset}=apex;init();const run=(t,g=1)=>{for(let k=0;k<t*120;k++)r.step({gas:g,steer:0,brake:0})};");
        const auto SetUpService=TEXT("init({quality:2,options:{vehicle:'ferrari',opponents:3,manual:false}});act('W');run(2.7);r.me.s=6601.98;r.time=130;r.me.v=29;r.togglePit();r.cycleTyre();for(let j=0;j<6200&&r.me.pit.stage!=='box';j++)r.step({gas:1,steer:0,brake:0});if(r.me.pit.stage!=='box')throw Error('No service');");
        WheelPanel=ReleaseThrottle=G920.Panel=false;
        G920.Disconnect();WheelRow=0;WheelRadio=0;WheelChoice=0;WheelMenu=BlockWheelB=false;
        if(Name.StartsWith("stands")||Name.StartsWith("post")||Name.StartsWith("paddock")||Name.StartsWith("club")||Name.StartsWith("faneye")){
            const auto VenueName=Name.Contains("sarthe")?TEXT("sarthe"):Name.Contains("daytona")?TEXT("daytona"):TEXT("spa");
            Code+=FString::Printf(TEXT("init({quality:2,introVersion:1,options:{opponents:0,manual:false,track:'%s',weather:'%s'}});r.state='running';r.count=0;r.time=10;r.me.v=44;r.me.s=%d;"),VenueName,Name.Contains("rain")?TEXT("rain"):TEXT("clear"),Name.Contains("post")?290:Name.Contains("pit")?20:559);
            if(Name.EndsWith("late"))Code+=TEXT("r.time=10.41;");
            if(Name.EndsWith("blue"))Code+=TEXT("r.me.blue={number:33,id:1,side:1,gap:10};");
            if(Name.EndsWith("yellow"))Code+=TEXT("r.cars.push({...r.me,number:33,id:1,s:442,retired:{time:9.9,elapsed:.1,side:1,wheel:0}});");
        }else if(Name.StartsWith("atmo")){
            const auto TrackID=Name.Contains("daytona")?TEXT("daytona"):Name.Contains("sarthe")?TEXT("sarthe"):TEXT("spa");
            const auto Rain=Name.Contains("cloud")?TEXT("overcast"):Name.Contains("storm")?TEXT("rain"):Name.Contains("rain")?TEXT("drizzle"):TEXT("clear");
            Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,options:{opponents:0,track:'%s',light:'%s',weather:'%s',vehicle:'ferrari'}});r.state='running';r.time=%.3f;r.count=0;r.me.s=%d;r.me.v=44;"),
                TrackID,Name.Contains("dusk")?TEXT("sunset"):TEXT("day"),Rain,Name.Contains("later")?165.:5.0,Name.Contains("daytona")?1254:Name.Contains("sarthe")?1760:788);
            HideUI=true;
        }else if(Name.StartsWith("rim")&&!Name.StartsWith("rimradio")){
            G920.Connected=G920.Armed=true;
            Code+=TEXT("init({introVersion:1,quality:1,options:{opponents:3,manual:true,tuning:{sim:true,shift:true}}});act('control:wheel');");
            if(Name=="rimgrid")Code+=TEXT("init({introVersion:1,controls:{picked:true,mode:'keyboard'}});");
            if(Name=="rimstart")Code+=TEXT("init({},true);");
            if(Name=="rimsetup")Code+=TEXT("act('Y');act('weather:drizzle');");
            if(Name=="rimtune")Code+=TEXT("act('G');act('Y');");
            if(Name=="rimtrack")Code+=TEXT("act('K');");
            if(Name=="rimgarage")Code+=TEXT("act('J');");
            if(Name=="rimdemo")Code+=TEXT("act('O');run(12);");
            if(Name=="rimcoach")Code+=TEXT("act('U');run(.24);");
            if(Name=="rimcoachbox")Code+=TEXT("act('U');run(r.solution.duration*.983);");
            if(Name=="rimcoachtr")Code+=TEXT("act('U');run(r.solution.duration*.786);");
            if(Name=="rimmoments")Code+=TEXT("act('F7');");
            if(Name=="rimrace"||Name=="rimtr"||Name=="rimpause"||Name=="rimonly"||Name=="rimorders"){
                Code+=TEXT("act('W');run(5.55);");
                if(Name=="rimtr")Code+=TEXT("act('T');");
                if(Name=="rimorders")Code+=TEXT("act('Tab');");
            }
        }else if((Name.StartsWith("wing")&&Name!="wingloss")||Name.StartsWith("filmbox")){
            const bool Missing=Name=="winglost",Booked=Name=="wingbook",GT=Name=="winggt";
            const auto TrackName=Name=="wingday"?TEXT("daytona"):Name=="wingle"?TEXT("sarthe"):TEXT("spa");
            const int Entry=Name=="wingday"?3653:Name=="wingle"?12978:6652;
            const double Lateral=Name=="wingday"?-8.81:Name=="wingle"?7.52:5.65;
            Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,options:{vehicle:'%s',opponents:0,manual:true,track:'%s',laps:4,wear:false}});r.count=0;r.state='running';r.time=91;Object.assign(r.me,{s:%d,v:17,x:%.3f,aim:%.3f});r.me.damage.front=%.2f;r.me.damage.nose=.18;r.cycleTyre();"),
                GT?TEXT("499p"):TEXT("ferrari"),TrackName,Entry,Lateral,Lateral,Missing?1.:Booked?.11:.51);
            if(Booked)Code+=TEXT("act('T');act('6');");
            if(Name.StartsWith("filmbox")){
                IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);Sound.OutputTap.Reset();
                Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;Test.MovieFrames=360;
            }
            if(Name!="filmboxgate")Code+=TEXT("run(.1);if(r.me.pit.stage!=='entry')throw Error('No direct entry');");
            if(Name!="wingentry"&&Name!="filmboxgate"){
                Code+=TEXT("for(let k=0;k<15000&&r.me.pit.stage!=='box';k++)r.step({gas:0,steer:0,brake:0});if(r.me.pit.stage!=='box')throw Error('No box');");
                if(Name=="filmboxswap"){Test.MovieFrames=856;}
                else if(Name=="wingdelay")Code+=TEXT("run(.5);");
                else{
                   const double WorkTime=Name=="wingtyre"?1.15:Name=="wingpull"||Missing?4.17:Name=="wingbare"?5.6:
                       Name=="wingdone"?9.25:Name=="wingclear"?10.48:Name=="winglift"?2.91:7.54;
                   Code+=FString::Printf(TEXT("run(r.me.pit.delay+%.4f);"),WorkTime);
                }
            }
        }else if(Name.StartsWith("drizzle")){
            Code+=TEXT("act('Y');act('weather:drizzle');");
            if(Name!="drizzlesetup")Code+=TEXT("act('confirm');");
            if(Name=="drizzlerace")Code+=TEXT("act('W');run(6.01);");
            if(Name=="drizzlecab")Code+=TEXT("act('C');act('W');run(5.47);");
            if(Name=="drizzlewheel")Code+=TEXT("act('F4');act('F4');act('O');run(14.21);");
        }else if(Name.StartsWith("pad")&&!Name.StartsWith("paddock")){
            // All hardware values are injected. No DirectInput acquisitions or
            // force-feedback effects are made while the verifier owns this session.
            Code+=TEXT("init({introVersion:1,quality:1,options:{opponents:3,manual:true,tuning:{sim:true,shift:true}}});");
            Code+=Name=="padkeyboard"?TEXT("act('control:keyboard');"):TEXT("act('control:wheel');");
            if(Name.StartsWith("padrace")||Name=="paddata"||Name=="padpause"){
                Code+=TEXT("r.state='running';r.count=0;r.time=18;r.cars.forEach((c,k)=>Object.assign(c,{s:690+14*k,x:0,aim:0,v:48,gear:4,rpm:7460}));");
                if(Name=="paddata")Code+=TEXT("act('H');");
                if(Name=="padpause")Code+=TEXT("act('P');");
            }
            if(Name=="padtune")Code+=TEXT("act('G');act('Y');");
            G920.Connected=Name!="padmissing";
            G920.Armed=G920.Connected&&Name!="padrelease";
            G920.Feedback=G920.Connected&&Name!="padinput";
            G920.Playing=Name=="padrace";
            if(G920.Connected){
                G920.Turn=Name=="padleft"?-.52:Name=="padready"?0.:.31;
                G920.Gas=Name=="padleft"?.82:Name=="padready"?0.:.17;
                G920.Brake=Name=="padleft"?.07:Name=="padready"?0.:.51;
                G920.Clutch=Name=="padleft"?.11:Name=="padready"?0.:.89;
                if(Name=="padrelease")G920.Brake=.5;
            }
        }else if(Name.StartsWith("pedal")){
            Code+=FString::Printf(TEXT("init({mode:'time',cam:%d,quality:1,options:{vehicle:'ferrari',manual:true,tuning:{sim:false,shift:%s}}});act('control:wheel');r.state='running';r.time=14;r.count=0;Object.assign(r.me,{s:1632,v:23,gear:1,rpm:7500});"),Name=="pedalcab"?1:0,Name=="pedalauto"?TEXT("false"):TEXT("true"));
            if(Name=="pedalswap")Code+=TEXT("r.state='paused';act('control:swap');r.state='running';");
            G920.Connected=G920.Armed=true;
            G920.Turn=.013;G920.Gas=Name=="pedalcoast"?0.:.73;
            G920.Brake=Name=="pedalbrake"?.64:0.;
            G920.Clutch=0;G920.Held=G920.Pressed=0;
        }else if(Name.StartsWith("atlas")){
            Test.PaintData.Reset();
            const auto Circuit=Name=="atlassarthe"?TEXT("sarthe"):Name=="atlasdaytona"?TEXT("daytona"):TEXT("spa");
            Code+=FString::Printf(TEXT("init({mode:'time',quality:2,options:{manual:false,track:'%s',light:'day',weather:'clear'}});r.state='running';r.count=0;r.time=12;r.me.s=0;r.me.v=0;"),Circuit);
            HideUI=true;
        }else if(Name.StartsWith("enamel")){
            HideUI=true;
            Code+=FString::Printf(TEXT("init({quality:2,options:{manual:false,vehicle:'%s',weather:'%s',compound:'%s',track:'spa'}});act('O');act('I');run(%s);"),Name.Contains("gt")?TEXT("gt3rs"):TEXT("ferrari"),Name.Contains("wet")?TEXT("rain"):TEXT("clear"),Name.Contains("wet")?TEXT("wet"):TEXT("soft"),Name.Contains("woods")?TEXT("22"):TEXT(".46"));
        }else if(Name=="welcome"||Name=="welcomegt"||Name=="welcomeskip"){
            Code+=Name=="welcomegt"?TEXT("init({options:{vehicle:'499p',track:'sarthe',number:51}},true);"):TEXT("init({},true);");
            if(Name=="welcomeskip")Code+=TEXT("act('Right');");
        }else if(Name.StartsWith("moment")){
            const int PickId=Name=="momentbank"||Name=="momentside"?1:Name=="momentfinish"||Name=="momentclose"?2:0;
            const int Count=Name=="momentpass"?213:Name=="momentbank"?71:Name=="momentside"?114:
                Name=="momentfinish"?300:Name=="momentclose"?272:Name=="momentdriver"?167:Name=="momentpause"?84:119;
            Code+=FString::Printf(TEXT("init({quality:2,introVersion:1});act('F7');act('moment:%d');"),PickId);
            if(Name!="moments"){
                Code+=FString::Printf(TEXT("act('watch');for(let i=0;i<%d;i++)apexFrame(JSON.stringify({dt:1/60}));"),Count);
                if(Name=="momentdriver")Code+=TEXT("act('Enter');");
                if(Name=="momentpause")Code+=TEXT("act('P');");
            }
        }else if(Name.StartsWith("teach")){
            Code+=TEXT("init({introVersion:1});act('U');");
            if(Name=="teachdone")Code+=TEXT("run(r.solution.duration+.1);");
            else if(Name=="teachdata"||Name=="teachtr"||Name=="teachpit"||Name=="teachwing"){
                const double Fraction=Name=="teachdata"?.693:Name=="teachtr"?.784:Name=="teachpit"?.975:.566;
                Code+=FString::Printf(TEXT("run(r.solution.duration*%.3f);"),Fraction);
            }
        }else if(Name=="setupweather"||Name=="setupfront"){
            Code+=TEXT("act('Y');act('weather:dynamic');");
            if(Name=="setupfront")Code+=TEXT("act('pattern:front');");
        }else if(Name=="pitgap"||Name=="wingloss"||Name=="graveldata"||Name=="grassdata"||Name=="concretedata"||Name=="curbdata"){
            Code+=TEXT("init({options:{opponents:2,laps:5}});r.state='running';r.count=0;r.time=120;r.cars.forEach((c,k)=>Object.assign(c,{s:1650+80*k,x:0,aim:0,v:44,gear:4,rpm:7560}));act('H');");
            if(Name=="wingloss")Code+=TEXT("r.me.damage.front=1;r.me.damage.nose=.38;");
            if(Name=="graveldata")Code+=TEXT("r.me.s=348;r.me.x=-15.6;");
            if(Name=="grassdata")Code+=TEXT("r.me.x=7.7;");
            if(Name=="curbdata")Code+=TEXT("r.me.s=1532;r.me.x=7.34;");
            if(Name=="concretedata")Code+=TEXT("r.me.s=1530;r.me.x=-9.58;");
            Code+=TEXT("run(.01);");
        }else if(Name.StartsWith("wetlab")){
            const bool Closed=Name.Contains("gt"),Off=Name.Contains("aside"),Dry=Name.Contains("dry"),Residual=Name.Contains("residual");
            const bool SeatView=Name.Contains("visor")||Name.Contains("wind")||Residual;
            const bool Solo=Name.Contains("single")||Name.Contains("solo")||Name.Contains("wheel")||Name.Contains("rear")||Name.Contains("park")||Residual;
            const int View=SeatView?1:Name.Contains("wheel")?4:Name.Contains("rear")?5:0;
            HideUI=true;
            Code+=FString::Printf(TEXT("init({quality:2,introVersion:1,cam:%d,options:{vehicle:'%s',manual:false,opponents:%d,weather:'%s',compound:'%s',light:'%s'}});r.state='running';r.count=0;r.time=18;r.cars.forEach((c,k)=>Object.assign(c,{s:1450+k*20,v:54,gear:4,rpm:8000,x:k*%.1f,aim:k*%.1f}));"),View,Closed?TEXT("499p"):TEXT("ferrari"),
                Solo?0:1,Dry?TEXT("clear"):TEXT("rain"),Dry?TEXT("medium"):Name.Contains("inter")?TEXT("inter"):TEXT("wet"),
                Name.Contains("dusk")?TEXT("sunset"):TEXT("day"),Off?5.7:0.,Off?5.7:0.);
            if(Name.Contains("park"))Code+=TEXT("r.me.v=0;r.me.gear='N';");
            else Code+=TEXT("for(let j=0;j<67;j++)r.step({gas:.42,brake:0,steer:0});");
            if(Residual)Code+=TEXT("r.climate.rain=r.climate.edge=r.climate.line=r.climate.mean=0;for(let j=0;j<36;j++)r.step({gas:.45,steer:0,brake:0});");
            if(Name.Contains("late"))Code+=TEXT("for(let j=0;j<23;j++)r.step({gas:.25,brake:0,steer:0});");
            if(Name.Contains("stopped"))Code+=TEXT("act('P');");
        }else if(Name.StartsWith("charge")){
            const auto Id=Name.Contains("gt")?TEXT("gt3rs"):TEXT("ferrari");
            const bool Seat=Name.Contains("seat")||Name.Contains("wet");
            const bool Held=!Name.Contains("coast");
            Code+=FString::Printf(TEXT("init({mode:'time',cam:%d,quality:2,options:{vehicle:'%s',manual:false,weather:'%s',compound:'%s'}});r.state='running';r.time=%.3f;r.count=0;Object.assign(r.me,{s:1460,v:63,gear:5,power:%.4f});apexFrame(JSON.stringify({dt:.2,gas:1,boost:%s}));"),
                Seat?1:0,Id,Name.Contains("wet")?TEXT("rain"):TEXT("clear"),Name.Contains("wet")?TEXT("inter"):TEXT("medium"),
                Name.Contains("later")?26.236:26.,Name.Contains("empty")?0.:.75,Held?TEXT("true"):TEXT("false"));
            if(Name.Contains("wet"))Code+=TEXT("act('F8');r.me.angle=-.069;apexFrame(JSON.stringify({dt:1/120,gas:1,boost:true}));");
            if(Name.Contains("empty"))Code+=TEXT("r.me.power=0;apexFrame(JSON.stringify({dt:1/120,gas:1,boost:true}));");
        }else if(Name.StartsWith("knuckle")){
            HideUI=true;
            Code+=TEXT("init({mode:'time',quality:2,cam:0,options:{vehicle:'ferrari',manual:false,light:'day',tuning:{sim:true,shift:true}}});r.state='running';r.count=0;r.time=12;Object.assign(r.me,{s:670,v:17,gear:2,rpm:6800});r.me.rig.ratio=2;act('F8');");
            if(Name.Contains("pull"))Code+=Name.Contains("left")?TEXT("act('Z');apexFrame(JSON.stringify({dt:.068,gas:.36}));"):TEXT("act('E');apexFrame(JSON.stringify({dt:.068,gas:.36}));");
            if(Name.Contains("reach"))Code+=TEXT("act('T');act('V');r.time+=.181;");
        }else if(Name.StartsWith("grip_")){
            TArray<FString> Tokens;Name.ParseIntoArray(Tokens,TEXT("_"));
            if(Tokens.Num()!=3||!Vehicle(Tokens[1])){Failure=TEXT("Invalid test grip");return;}
            const auto Action=Tokens[2];
            HideUI=true;
            Code+=FString::Printf(TEXT("init({mode:'time',quality:2,cam:0,options:{vehicle:'%s',manual:false,tuning:{sim:true,shift:true},light:'day'}});r.state='running';r.count=0;r.time=12;Object.assign(r.me,{s:670,v:17,gear:2,rpm:6800});r.me.rig.ratio=2;"),*Tokens[1]);
            if(Action!="helmet"&&Action!="gear")Code+=TEXT("act('F8');");
            if(Action=="left"||Action=="right")Code+=FString::Printf(TEXT("r.me.angle=%.3f;act('B');r.time+=.18;"),Action=="left"?-.207:.207);
            if(Action=="radio"||Action=="box"||Action=="tele"||Action=="tyre"||Action=="line"){
                const TCHAR* Bind=Action=="radio"?TEXT("T"):Action=="box"?TEXT("B"):Action=="tele"?TEXT("H"):Action=="tyre"?TEXT("V"):TEXT("I");
                Code+=FString::Printf(TEXT("act('%s');r.time+=.18;"),Bind);
            }
            if(Action=="ers")Code+=TEXT("apexFrame(JSON.stringify({dt:.192,gas:1,boost:true}));");
            if(Action=="up"||Action=="down")Code+=FString::Printf(TEXT("act('%s');apexFrame(JSON.stringify({dt:.072,gas:.4}));"),Action=="up"?TEXT("E"):TEXT("Z"));
            if(Action=="gear")Code+=TEXT("r.me.wheels[0].flat=true;r.me.wheels[0].collapse=1;r.me.angle=.072;");
        }else if(Name.StartsWith("site_")){
            // A fixed station and camera are shared by the before/after runs.
            TArray<FString> Tokens;Name.ParseIntoArray(Tokens,TEXT("_"),true);
            const int Station=Tokens.Num()>1?FCString::Atoi(*Tokens[1]):-1;
            const int View=Tokens.Num()>2?FCString::Atoi(*Tokens[2]):-1;
            const bool Wet=Name.Contains("rain");
            if(Station<0||Station>=7004||View<0||View>5){Failure=TEXT("Invalid station or view");return;}
            HideUI=true;
            Code+=FString::Printf(TEXT("init({mode:'time',quality:2,cam:%d,options:{vehicle:'ferrari',track:'spa',compound:'%s',weather:'%s',light:'%s'}});r.state='running';r.count=0;r.time=41;Object.assign(r.me,{s:%d,v:44,gear:4,rpm:7250});"),
                View,Wet?TEXT("wet"):TEXT("medium"),Wet?TEXT("rain"):TEXT("clear"),Name.Contains("dusk")?TEXT("sunset"):TEXT("day"),Station);
            if(Name.Contains("wind"))Code+=TEXT("r.time=41.47;");
            if(View==5)Code+=FString::Printf(TEXT("r.state='ready';act('L');act('F3');act('I');r.me.s=%d;r.me.v=65;r.time=15;"),Station);
        }else if(Name.StartsWith("venue")){
            const bool LeMans=Name.Contains("ford")||Name.Contains("dunlop")||Name.Contains("wheel");
            const bool Daytona=Name.Contains("oval")||Name.Contains("palm")||Name.Contains("speedway");
            const int Station=Name.Contains("bus")?6610:Name.Contains("speedway")?3502:Name.Contains("source")?166:Name.Contains("apex")?221:Name.Contains("raid")?1009:Name.Contains("dunlop")?821:Name.Contains("wheel")?13048:LeMans?12988:Name.Contains("palm")?998:Daytona?3862:690;
            const int View=Name.Contains("nose")?2:Name.Contains("high")?3:0;
            Code+=FString::Printf(TEXT("init({mode:'time',quality:2,cam:%d,options:{vehicle:'%s',track:'%s',light:'%s'}});r.state='running';r.time=%d;r.count=0;r.me.s=%d;r.me.v=44;r.me.gear=3;r.me.rpm=6520;"),
                View,LeMans?TEXT("499p"):Daytona?TEXT("mustang"):TEXT("ferrari"),LeMans?TEXT("sarthe"):Daytona?TEXT("daytona"):TEXT("spa"),
                Name.Contains("dusk")?TEXT("sunset"):TEXT("day"),Name.Contains("rotate")?44:41,Station);
            HideUI=true;
        }
        else if(Name.StartsWith("aero")){
            Code+=TEXT("init({mode:'time',quality:2,options:{tuning:{sim:true},manual:false}});r.state='running';r.count=0;r.time=30;r.me.s=1644;r.me.v=76;r.me.gear=6;r.me.rig.ratio=6;run(.31);");
            if(Name.Contains("closed"))Code+=TEXT("for(let j=0;j<18;j++)r.step({gas:0,brake:1,steer:0});");
            if(!Name.Contains("photo"))Code+=TEXT("act('H');");
        }
        else if(Name.StartsWith("photo")){
            const auto Key=Name.Contains("track")?"mustang":Name.Contains("wet")?"499p":Name.Contains("road")?"gt3rs":"ferrari";
            Code+=FString::Printf(TEXT("init({quality:2,options:{vehicle:'%s',weather:'%s',light:'%s',track:'%s'}});act('O');act('I');run(13.16);"),
                *FString(Key),Name.Contains("wet")?TEXT("rain"):TEXT("clear"),Name.Contains("dusk")?TEXT("sunset"):TEXT("day"),
                Name.Contains("track")?TEXT("daytona"):TEXT("spa"));
        }
        else if(Name.StartsWith("seat_")){
            TArray<FString> Tokens;Name.ParseIntoArray(Tokens,TEXT("_"));
            const auto Id=Tokens.IsValidIndex(1)?Tokens[1]:TEXT("");
            if(!Vehicle(Id)){Failure=TEXT("Bad fleet model");return;}
            HideUI=true;
            Code+=FString::Printf(TEXT("init({mode:'time',cam:1,options:{vehicle:'%s'}});r.state='running';r.count=0;r.time=59;r.me.angle=%f;r.me.gear=5;r.me.v=60;r.me.rpm=6300;"),*Id,Name.EndsWith("left")?-.225:Name.EndsWith("right")?.225:0.);
        }
        else if(Name.StartsWith("filmvenue")){
            IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
            Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;
            HideUI=true;Test.MovieFrames=210;
            const auto TrackKey=Name.Contains("sarthe")?TEXT("sarthe"):Name.Contains("daytona")?TEXT("daytona"):TEXT("spa");
            const int From=Name.Contains("pass")?441:Name.Contains("stand")?515:Name.Contains("post")?208:10;
            Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,options:{track:'%s',vehicle:'%s',opponents:0,manual:false,laps:3}});r.state='running';r.count=0;r.time=12;Object.assign(r.me,{v:54,s:%d,x:0,aim:0});"),
                TrackKey,Name.Contains("daytona")?TEXT("mustang"):Name.Contains("sarthe")?TEXT("499p"):TEXT("ferrari"),From);
        }
        else if(Name.StartsWith("film")){
            IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
            Sound.OutputTap.Reset();
            Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;
            Test.MovieFrames=300;
            if(Name=="filmradiolobby"){
                Code+=TEXT("init({quality:2,introVersion:1,music:{menu:{on:true,song:'parade',volume:47}}});");
                Test.MovieFrames=420;
            }else if(Name=="filmradiorun"||Name=="filmradiovoice"){
                const bool Call=Name=="filmradiovoice";
                Test.MovieFrames=Call?720:480;
                Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,cam:%d,music:{race:{on:true,song:'%s',volume:39}},options:{opponents:%d,laps:3,manual:false,light:'%s',weather:'%s'}});act('W');run(4.69);"),
                    Call?1:0,Call?TEXT("radar"):TEXT("arc"),Call?3:7,Call?TEXT("day"):TEXT("sunset"),Call?TEXT("drizzle"):TEXT("clear"));
            }else if(Name=="filmdrizzle"){
                Code+=TEXT("init({introVersion:1,quality:2,cam:1,options:{weather:'drizzle',compound:'inter',vehicle:'ferrari',manual:false,laps:1}});act('O');run(12.8);");
                Test.MovieFrames=300;HideUI=true;
            }else if(Name.StartsWith("filmwash")){
                HideUI=true;Test.MovieFrames=300;
                const int View=Name.Contains("rear")?5:Name.Contains("wheel")?4:Name.Contains("pack")?0:1;
                Code+=FString::Printf(TEXT("init({quality:2,cam:%d,options:{vehicle:'%s',track:'spa',manual:false,opponents:7,weather:'rain',compound:'wet',light:'%s'}});"),
                    View,Name.Contains("gt")?TEXT("499p"):TEXT("ferrari"),Name.Contains("rear")?TEXT("sunset"):TEXT("day"));
                if(View>=4)Code+=TEXT("act('O');act('I');run(10.27);");
                else Code+=TEXT("act('W');run(3.1);");
            }else if(Name.StartsWith("filmknuckle")){
                Test.MovieFrames=174;HideUI=true;
                Code+=TEXT("init({mode:'time',quality:2,options:{manual:false,tuning:{sim:true,shift:true}}});r.state='running';r.time=20;r.count=0;Object.assign(r.me,{s:1461,v:20,gear:1,rpm:9200});act('F8');");
            }else if(Name.StartsWith("filmcharge")){
                Test.MovieFrames=330;
                if(Name.EndsWith("cockpit")){
                    HideUI=true;
                    Code+=TEXT("init({mode:'time',cam:1,quality:2,options:{vehicle:'ferrari',weather:'rain',compound:'wet'}});act('O');act('I');act('F8');run(1.7);");
                }else Code+=TEXT("init({mode:'time',cam:0,quality:2,options:{vehicle:'ferrari',manual:false}});r.state='running';r.time=21;r.count=0;Object.assign(r.me,{s:1290,v:49,gear:3,rpm:6800,power:.84});");
            }else if(Name.StartsWith("filmgrip")){
                Test.MovieFrames=390;HideUI=true;
                Code+=FString::Printf(TEXT("init({mode:'time',quality:2,options:{vehicle:'%s',manual:false,tuning:{sim:true,shift:true}}});r.state='running';r.time=20;r.count=0;Object.assign(r.me,{s:1461,v:24,gear:1,rpm:10000});act('F8');"),Name.Contains("gt")?TEXT("gt3rs"):TEXT("ferrari"));
            }else if(Name.StartsWith("filmspa")){
                HideUI=true;
                const bool Rain=Name.Contains("rain");
                const int View=Name.Contains("seat")?1:Name.Contains("hood")?2:0;
                Test.MovieFrames=Name.Contains("full")?1380:Name.Contains("short")?270:667;
                Code+=FString::Printf(TEXT("init({quality:2,cam:%d,options:{weather:'%s',light:'%s'}});act('O');act('I');run(%.3f);"),
                    View,Rain?TEXT("rain"):TEXT("clear"),Name.Contains("dusk")?TEXT("sunset"):TEXT("day"),
                    Name.Contains("full")?0.:Name.Contains("grid")?.1:Name.Contains("late")?51.:Rain?10.55:9.33);
                if(Name.Contains("tv"))Code+=TEXT("act('F3');");
            }else if(Name.StartsWith("filmepisode")){
                const int Id=Name=="filmepisode2"?2:Name=="filmepisode1"?1:0;
                Test.MovieFrames=Id==2?390:Id==1?300:510;
                Code+=FString::Printf(TEXT("init({quality:2,introVersion:1});act('F7');act('moment:%d');"),Id);
                if(Id)Code+=TEXT("act('watch');");
            }else if(Name.StartsWith("filmcut")){
                const int Frames=Name.StartsWith("filmcutin")?117:193;
                const int Quality=Name.EndsWith("low")?0:Name.EndsWith("hd")?1:Name.EndsWith("lumen")?3:2;
                Test.MovieFrames=23;
                Code+=FString::Printf(TEXT("init({quality:%d,introVersion:1});act('F7');act('watch');for(let f=0;f<%d;f++)apexFrame(JSON.stringify({dt:1/60}));"),Quality,Frames);
            }else if(Name=="filmtyre"||Name=="filmrim"||Name.StartsWith("filmroll")){
                Test.MovieFrames=327;HideUI=true;
                Code+=TEXT("init({quality:2,cam:4,options:{vehicle:'ferrari',track:'spa'}});act('O');act('I');run(11.01);");
            }else if(Name=="filmblade"){
                Test.MovieFrames=225;
                Code+=TEXT("init({quality:2,cam:1,options:{weather:'rain',compound:'wet',manual:false,vehicle:'499p',number:51,opponents:5}});act('W');run(3.2);");
            }else if(Name=="filmhero"){
                Test.MovieFrames=245;HideUI=true;
                Code+=TEXT("init({quality:2,options:{vehicle:'ferrari',light:'sunset'}});act('O');act('I');act('F3');run(11.12);");
            }else if(Name=="filmservice"){
                Test.MovieFrames=311;HideUI=true;
                Code+=SetUpService;
            }else if(Name=="filmgt"){
                Test.MovieFrames=244;HideUI=true;
                Code+=TEXT("init({quality:2,options:{vehicle:'gt3rs',number:92,light:'day'}});act('O');act('I');act('F3');run(.18);");
            }else if(Name=="filmaero"){
                Test.MovieFrames=273;HideUI=true;
                Code+=TEXT("init({quality:2,options:{vehicle:'mclaren',number:81,light:'sunset'}});act('O');act('I');run(21.03);");
            }else if(Name=="filmgrid"){
                Test.MovieFrames=492;Code+=TEXT("init({quality:2,options:{manual:false,opponents:7}});");
            }else if(Name=="filmclimb"){
                Test.MovieFrames=350;Code+=TEXT("init({quality:2,cam:3});act('O');act('I');run(10.15);");
            }else if(Name.StartsWith("filmdraft")){
                int View=Name=="filmdraftseat"?1:Name=="filmdraftvisor"?2:0;
                Test.MovieFrames=View?227:393;HideUI=Name!="filmdraft";
                Code+=FString::Printf(TEXT("init({quality:2,cam:%d,options:{manual:false,opponents:1,compound:'soft',tow:true,dirty:true,line:'all'}});r.state='running';r.count=0;r.time=20;Object.assign(r.me,{s:1420,v:81,x:0,gear:7,rpm:10500,aim:0});Object.assign(r.cars[1],{s:1443,x:0,v:76,aim:0,gear:7});"),View);
            }else if(Name.StartsWith("filmdoor")){
                const int View=Name=="filmdoorlow"?4:Name=="filmdoorseat"?1:0;
                HideUI=true;Test.MovieFrames=263;
                Code+=FString::Printf(TEXT("init({quality:2,cam:%d,options:{manual:false,track:'daytona',level:'pro',light:'sunset',number:22,vehicle:'mustang',opponents:1,laps:1,compound:'soft'}});r.state='running';r.count=0;r.time=9;Object.assign(r.me,{s:856,v:80,x:2,gear:5,rpm:6200,aim:2});Object.assign(r.cars[1],{s:858.3,x:-.94,v:78,aim:-.94,gear:5});"),View);
            }else if(Name.StartsWith("filmclose")){
                const int View=Name=="filmcloseseat"?1:Name=="filmcloseroof"?3:0;
                HideUI=View!=0;Test.MovieFrames=View?289:365;
                Code+=FString::Printf(TEXT("init({quality:2,cam:%d,options:{manual:false,track:'sarthe',level:'normal',number:51,vehicle:'499p',opponents:1,laps:1,compound:'soft'}});r.state='running';r.count=0;r.time=182;r.sectors=[34.8,104.5];Object.assign(r.me,{s:13364,v:34,x:.4,gear:5,rpm:6200,aim:.4});Object.assign(r.cars[1],{s:13380.55,x:0,v:35,aim:0,gear:5});"),View);
            }else if(Name=="filmpass"||Name=="filmpassside"||Name=="filmcontact"){
                const bool Contact=Name=="filmcontact",Side=Name=="filmpassside";
                Test.MovieFrames=Contact?203:289;
                HideUI=Side;
                Code+=Side?TEXT("init({quality:2,cam:4,options:{manual:false,opponents:2,compound:'soft'}});"):
                           TEXT("init({quality:2,options:{manual:false,opponents:2,compound:'soft'}});");
                Code+=TEXT("r.state='running';r.count=0;r.time=21;const c=r.me;");
                // Set the grid and approach speeds only. Both passes, impact and damage come from the race simulation.
                Code+=Contact?TEXT("Object.assign(c,{s:1520,v:89,x:.25,gear:7,rpm:10500,aim:.25});for(let j=1;j<=2;j++)Object.assign(r.cars[j],{s:1548+62*(j-1),x:0,aim:0,v:55,gear:5});"):
                    TEXT("Object.assign(c,{s:1530,v:88,x:2.6,gear:7,rpm:10500,aim:2.6});for(let j=1;j<=2;j++)Object.assign(r.cars[j],{s:1559+38*(j-1),x:-1.6,aim:-1.6,v:73,gear:5});");
            }else if(Name.StartsWith("filmblow")){
                Test.MovieFrames=212;
                HideUI=!Name.Contains("hud");
                Code+=TEXT("init({mode:'time',quality:2,cam:4,options:{manual:false,compound:'soft'}});r.state='running';r.count=0;r.time=21;Object.assign(r.me,{s:1550,v:71,x:0,gear:6,rpm:10500,aim:0});r.me.wheels[0].wear=.9985;");
            }else if(Name=="filmwreck"){
                Test.MovieFrames=320;
                Code+=TEXT("init({mode:'time',quality:2,options:{manual:true,compound:'soft'}});r.state='running';r.count=0;r.time=9;Object.assign(r.me,{s:104,v:50,x:1,gear:5,rpm:10500,aim:1});");
            }else if(Name=="filmrain"){
                Test.MovieFrames=275;Code+=TEXT("init({options:{weather:'rain',compound:'wet',manual:false,opponents:8}});act('W');run(3.15);");
            }else if(Name=="filmfly"){
                Test.MovieFrames=263;HideUI=true;Code+=TEXT("init({options:{track:'sarthe',vehicle:'499p',number:51}});act('O');act('F3');act('I');run(.13);");
            }else if(Name=="filmbank"){
                Test.MovieFrames=310;Code+=TEXT("init({quality:2,options:{light:'sunset',track:'daytona',vehicle:'mustang',number:22}});act('O');act('I');run(9.6);");
            }else if(Name=="filmford"){
                Test.MovieFrames=281;HideUI=true;
                Code+=TEXT("init({quality:2,cam:3,options:{track:'sarthe',vehicle:'499p',number:51}});act('O');act('I');run(r.solution.duration-13.5);");
            }else if(Name=="filmfinish"){
                Test.MovieFrames=369;Code+=TEXT("init({options:{track:'sarthe',vehicle:'499p',number:51}});act('O');run(r.solution.duration-3.37);");
            }
        }
        else if(Name.StartsWith("audiomusic")||Name.StartsWith("jukebox")||Name.StartsWith("rimradio")||Name=="dashboardbg"){
            Code+=TEXT("init({introVersion:1,options:{manual:false,opponents:0}});");
            if(Name.StartsWith("rimradio")){G920.Connected=G920.Armed=true;Code+=TEXT("act('control:wheel');");}
            if(Name.Contains("race")||Name.Contains("duck")||Name.Contains("car")){
                Code+=TEXT("r.state='running';r.time=61;r.count=0;Object.assign(r.me,{s:1644,v:53,gear:5,rpm:8626});act('F10');act('audioPick:arc');");
            }else Code+=TEXT("act('F10');act('audioPick:dawn');");
            if(Name.Contains("race"))Code+=TEXT("act('audioSetting:3:1');");
            if(Name.StartsWith("audiomusic")||Name=="dashboardbg"||Name=="jukeboxcar")Code+=TEXT("act('musicClose');");
            if(Name=="audiomusicmute")Code+=TEXT("act('M');");
            if(Name=="audiomusicoff")Code+=TEXT("act('Backslash');");
        }
        else if(Name.StartsWith("audiopatch")){
            const double Across=Name=="audiopatchleft"?-7.61:Name=="audiopatchright"?7.61:0.;
            Code+=FString::Printf(TEXT("init({mode:'time',options:{manual:true}});r.state='running';r.count=0;r.time=10;Object.assign(r.me,{s:1640,x:%.3f,v:42,gear:4,rpm:7500});run(.01,0);"),Across);
        }else if(Name=="audiorestart"||Name.StartsWith("audiocall")){
            Code+=TEXT("init({options:{opponents:2,manual:false,laps:4}});r.state='running';r.count=0;r.time=125;r.laps=[{time:105,sectors:[33,75,105]}];r.lapStart=105;r.rank=2;r.cars.forEach((c,i)=>Object.assign(c,{s:8620+[0,68,-112][i],v:65,gear:6,rpm:8960,lastLap:[105.312,106.812,104.109][i],lapMark:1}));");
        }
        else if(Name=="audiojack")Code+=SetUpService;
        else if(Name=="audiogrid")Code+=TEXT("init({options:{vehicle:'ferrari',opponents:8,manual:false}});act('W');");
        else if(Name.StartsWith("audiotach")){
            const double Rate=Name.Contains("low")?.43:Name.Contains("mid")?.67:.91;
            Code+=FString::Printf(TEXT("init({mode:'time',options:{manual:false}});r.state='running';r.time=15;r.count=0;const spec=apex.spec(r.me),ratio=%f;r.me.gear=4;r.me.v=spec.gears[3]*ratio/3.6;r.me.rpm=spec.redline*ratio;r.me.gas=.73;"),Rate);
        }
        else if(Name.StartsWith("audio")){
            const auto Key=Name=="audiorain499"?"499p":Name=="audio4"?"s2000":Name=="audio8"?"mustang":Name=="audio12"?"laferrari":"ferrari";
            Code+=FString::Printf(TEXT("init({mode:'time',options:{manual:false,vehicle:'%s',track:'daytona',weather:'%s'}});act('W');"),*FString(Key),Name.Contains("rain")?TEXT("rain"):TEXT("clear"));
        }
        else if(Name=="wiperside"||Name=="bladestart"||Name=="bladestop"||Name=="wheel"||Name=="wheelrain"||Name=="tyreslow"||Name=="topcam"||Name=="toprace"||Name=="wiper"){
            if(Name=="wiperside")Code+=TEXT("init({cam:1,options:{vehicle:'gt3rs',compound:'wet',weather:'rain'}});act('W');run(5.48);");
            if(Name=="bladestart"||Name=="bladestop"){
                Code+=TEXT("init({cam:1,options:{compound:'wet',weather:'rain',vehicle:'499p'}});act('W');");
                Code+=Name=="bladestart"?TEXT("run(5.83);"):TEXT("run(6.317);");
            }
            if(Name=="wheel")Code+=TEXT("init({cam:4});act('O');act('I');run(13.1);");
            if(Name=="tyreslow")Code+=TEXT("init({cam:4,mode:'time'});act('W');run(3.46);");
            if(Name=="wheelrain")Code+=TEXT("init({cam:4,options:{compound:'wet',weather:'rain'}});act('W');run(5.94);");
            if(Name=="wiper")Code+=TEXT("init({cam:1,options:{compound:'wet',weather:'rain',vehicle:'499p'}});act('W');run(5.77);");
            if(Name=="topcam")Code+=TEXT("init({cam:3});act('O');act('I');run(11.1);");
            if(Name=="toprace")Code+=TEXT("init({cam:3});act('W');run(5.82);");
        }
        else if(Name=="sprayleft"||Name=="sprayright"){
            Code+=TEXT("init({mode:'time',options:{weather:'rain',compound:'wet'}});act('W');run(3.15);r.me.v=56;r.me.gear=5;r.me.rpm=8220;r.me.wheels.forEach((w,k)=>w.water=k%2===");
            Code+=Name=="sprayleft"?TEXT("0 ? .94:0);"):TEXT("1 ? .94:0);");
        }
        else if(Name=="rain"||Name=="rainseat"||Name=="overcast"){
            Code+=FString::Printf(TEXT("init({cam:%d,options:{weather:'%s',compound:'%s',manual:false,opponents:8}});act('W');run(5.6);"),Name=="rainseat"?1:0,Name=="overcast"?TEXT("overcast"):TEXT("rain"),Name=="overcast"?TEXT("medium"):TEXT("wet"));
        }
        else if(Name=="dynamic"||Name=="drying"||Name=="storm"){
            Code+=TEXT("init({options:{weather:'dynamic',pattern:'shower',laps:3,opponents:0,manual:false}});");
            if(Name=="dynamic")Code+=TEXT("act('G');act('option:10:1');act('option:10:-1');");
            else {Code+=TEXT("r.state='running';r.count=0;r.me.s=780;r.me.v=51;r.me.gear=4;r.me.compound='inter';r.time=r.climate.duration*");
                  Code+=Name=="drying"?TEXT(".63;run(.02);act('H');"):TEXT(".4;run(.02);");}
        }
        else if(Name=="wetready")Code+=TEXT("init({options:{weather:'rain',compound:'wet'}});");
        else if(Name=="rainstar")Code+=TEXT("init({options:{weather:'rain',track:'sarthe',vehicle:'499p'}});act('O');run(164);");
        else if(Name=="tune")Code+=TEXT("act('G');act('tuning');act('tune:0:1');act('tune:1:1');");
        else if(Name=="rig")Code+=TEXT("init({options:{tuning:{sim:true,shift:true},manual:false}});act('W');run(4.6);act('E');run(1.4);act('H');");
        else if(FullLap){
            const bool Oval=Name.Contains("oval"),Long=Name.Contains("long"),Storm=Name.Contains("storm");
            const int Q=Name.Contains("ultra")?2:Name.Contains("lumen")?3:1;
            const int View=Name.Contains("seat")?1:Name.Contains("wheel")?4:0;
            Code+=FString::Printf(TEXT("init({quality:%d,cam:%d,options:{weather:'%s',pattern:'shower',track:'%s',vehicle:'%s',laps:1}});act('O');act('I');"),
                Q,View,Storm?TEXT("dynamic"):Name.Contains("rain")?TEXT("rain"):TEXT("clear"),Oval?TEXT("daytona"):Long?TEXT("sarthe"):TEXT("spa"),
                Oval?TEXT("mustang"):Long?TEXT("499p"):TEXT("ferrari"));
            Test.Trace=TEXT("frame,time,s,kmh,delta_ms,wall_ms,rain,water,x,y,z,fov\n");
        }
        else if(Record){
            Test.Trace=TEXT("frame,dt,actual_s,sim_s,speed_ms,cx,cy,cz,ex,ey,ez,yaw,pitch,roll,hfov,gas,lat,ax,boost\n");
            if(Name=="motionbank")Code+=TEXT("init({options:{track:'daytona',vehicle:'mustang'}});act('O');run(7);");
            else if(Name=="motionhill")Code+=TEXT("act('O');run(11);");
            else if(Name=="motionlive")Code+=TEXT("init({options:{opponents:11,manual:false}});act('W');run(2.65);r.cars.forEach((c,i)=>{c.s=1430+i*11;c.v=87});");
            else Code+=TEXT("init({mode:'time',options:{manual:false}});act('W');run(2.65);r.me.s=1450;r.me.v=90;r.time=19;");
            Gas=1;
        }
        else if(Name=="guide62"||Name=="guide205"||Name=="guide245"){
            Code+=TEXT("init({mode:'time',options:{line:'all'}});r.state='running';r.time=6;r.count=0;r.me.s=142;r.me.v=")+Name.Mid(5)+TEXT("/3.6;r.me.gear=4;r.me.rpm=8400;");
        }
        else if(Name=="stand"||Name=="pass"||Name=="dunlop"||Name=="bankseat"){
            if(Name=="dunlop")Code+=TEXT("init({options:{track:'sarthe',vehicle:'499p',number:51}});");
            if(Name=="bankseat")Code+=TEXT("init({options:{track:'daytona',vehicle:'mustang',number:22}});");
            Code+=TEXT("act('O');act('F3');act('I');");
            if(Name=="pass")Code+=TEXT("run(13.1);");
            else if(Name=="stand")Code+=TEXT("run(.61);");
            else if(Name=="bankseat")Code+=TEXT("run(13.4);");
            else Code+=TEXT("run(9.5);");
        }
        else if(Name.StartsWith("show_")||Name.StartsWith("back_")||Name.StartsWith("drive_")||Name.StartsWith("park_")){
            const FString Id=Name.Mid(Name.Find(TEXT("_"))+1);
            if(!Vehicle(Id)){Failure=TEXT("Unknown vehicle");return;}
            Code+=FString::Printf(TEXT("init({quality:2,options:{vehicle:'%s'}});"),*Id);
            if(Name.StartsWith("drive_"))Code+=TEXT("act('O');act('F3');act('I');run(.53);");
            else if(!Name.StartsWith("park_"))Code+=TEXT("act('J');");
        }
        else if(Name=="garage")Code+=TEXT("act('J');act('series:lemans');");
        else if(Name=="garagef1")Code+=TEXT("act('J');");
        else if(Name=="garageroad")Code+=TEXT("act('J');act('series:road');act('car:gt3rs');");
        else if(Name=="track")Code+=TEXT("act('K');");
        else if(Name=="setup")Code+=TEXT("act('G');");
        else if(Name=="start")Code+=TEXT("act('W');run(1.9);");
        else if(Name=="chase")Code+=TEXT("act('W');run(5.1);");
        else if(Name=="tele")Code+=TEXT("act('W');run(5.4);act('H');act('T');");
        else if(Name=="pause")Code+=TEXT("act('W');run(5);act('P');");
        else if(Name=="cockpit")Code+=TEXT("act('C');act('W');run(5.45);");
        else if(Name=="nose")Code+=TEXT("act('C');act('C');act('W');run(5.5);");
        else if(Name=="star")Code+=TEXT("act('O');run(11.8);");
        else if(Name=="lesson")Code+=TEXT("act('L');act('lesson');");
        else if(Name=="c63")Code+=TEXT("init({cam:1,options:{vehicle:'c63',number:63}});act('L');run(3.8);");
        else if(Name=="flat"||Name=="timing"||Name=="blue"||Name=="forecast"||Name=="tr"){
            Code+=TEXT("act('W');run(3);r.time=121.1;r.laps=[{time:107,sectors:[31,75,107]}];r.lapStart=107;r.cars.forEach((c,k)=>{c.s=7004+1320+(k-2)*57;c.v=48;c.gear=4;c.lastLap=107.1+k*.36-.75});");
            if(Name=="flat")Code+=TEXT("r.me.wheels[3].flat=true;r.me.wheels[3].wear=1;act('H');");
            if(Name=="timing")Code+=TEXT("act('rank');");
            if(Name=="tr")Code+=TEXT("act('5');");
            if(Name=="blue")Code+=TEXT("r.me.blue={id:1,number:81,gap:36};");
            if(Name=="forecast")Code+=TEXT("r.me.wheels[1].wear=.67;Object.assign(r.me.pit,{advised:1,riskWheel:1,planned:true,next:'hard'});");
        }
        else if(Name=="daytona")Code+=TEXT("init({options:{vehicle:'mustang',number:22,track:'daytona'}});act('O');run(13.5);");
        else if(Name=="sarthe")Code+=TEXT("init({options:{vehicle:'499p',number:51,track:'sarthe'}});act('O');run(155);");
        else if(Name=="pit")Code+=TEXT("act('W');run(2.7);r.me.s=6601.98;r.time=130;r.me.v=29;r.togglePit();r.cycleTyre();for(let j=0;j<6200&&r.me.pit.stage!=='box';j++)r.step({gas:1,steer:0,brake:0});run(1.13);");
        else if(Name=="crash"||Name=="retired")Code+=TEXT("act('W');run(6);r.me.damage.body=.97;run(.72);");
        else if(Name=="finish")Code+=TEXT("init({options:{laps:1,opponents:2}});act('W');run(2.65);r.time=112;r.sectors=[34,78];r.cars.forEach((c,k)=>{c.s=7003-k*8;c.x=(k-1)*3;c.v=75});run(.2);");
        else if(Name.StartsWith("perf")||Test.ProfileFrame){
            const bool Wet=Name.Contains("rain"),Daytona=Name.Contains("oval");
            const int Q=Name.Contains("lumen")?3:Name.Contains("ultra")?2:Name.Contains("low")?0:1;
            Code+=FString::Printf(TEXT("init({quality:%d,options:{opponents:11,manual:false,weather:'%s',compound:'%s',track:'%s'}});act('W');run(2.65);"),Q,Wet?TEXT("rain"):TEXT("clear"),Wet?TEXT("wet"):TEXT("medium"),Daytona?TEXT("daytona"):TEXT("spa"));
            Gas=1;
        }
        else if(Name=="lumen"||Name=="ultra"||Name=="dusk"||Name=="rainlum"||Name=="grass"||Name=="lumwood"||Name=="lumrain"){
            const bool Night=Name=="dusk",Rainy=Name=="rainlum"||Name=="lumrain";
            const int Quality=Name=="ultra"||Night||Name=="grass"?2:3;
            Code+=FString::Printf(TEXT("init({quality:%d,options:{light:'%s',weather:'%s',compound:'%s',manual:false}});"),Quality,Night?TEXT("sunset"):TEXT("day"),Rainy?TEXT("rain"):TEXT("clear"),Rainy?TEXT("wet"):TEXT("medium"));
            if(Name=="grass"||Name=="lumwood")Code+=TEXT("act('O');act('I');run(11.2);");
            else if(Name!="lumen"&&Name!="ultra")Code+=TEXT("act('W');run(5.6);");
        }
        else if(Name=="beauty"){HideUI=true;Code+=TEXT("act('O');run(13.3);");}
        else if(Name=="wetest"){Code+=TEXT("init({options:{vehicle:'gt3rs'}});act('W');run(6.0);");}
        if(Name=="retired")Code+=TEXT("run(4.2);");
        Code+=TEXT("return r.state})()");
        const char* Message=nullptr;
        if(!drive_eval(VM,TCHAR_TO_UTF8(*Code),&Message)){
            Failure=UTF8_TO_TCHAR(Message);UE_LOG(LogTemp,Error,TEXT("APEX CHECK %s"),*Failure);return;
        }
        UE_LOG(LogTemp,Display,TEXT("APEX CHECK %s %s"),*Name,UTF8_TO_TCHAR(Message));
        Test.Time=FPlatformTime::Seconds();
        Test.Costs.Empty();
    }
    const double Now=FPlatformTime::Seconds();
    if(Name.StartsWith("atlas")){BakeReflections(Name);return;}
    if(Name.StartsWith("atmo")&&Test.Hold==3){
        if(auto* SSR=IConsoleManager::Get().FindConsoleVariable(TEXT("r.SSR.Quality")))
            SSR->Set(Name.Contains("nossr")?0:LastQuality==0?0:LastQuality>=2?3:2,ECVF_SetByCode);
        for(auto& Binding:Road.Materials)if(Binding.Fx=="road"){
            Binding.MID->SetScalarParameterValue("Grain",Name.Contains("flat")?0.f:.48f);
        }
    }
    if(Test.ProfileFrame){
        if(Test.Hold==18){
            if(auto* Level=IConsoleManager::Get().FindConsoleVariable(TEXT("r.SSR.Quality")))
                Level->Set(Test.NoRoadReflections?0:LastQuality==0?0:LastQuality>=2?3:2,ECVF_SetByCode);
        }
        Test.StepSeconds=Test.Hold>27?1./60:0.;
        if(Test.Hold>=48){
            auto M=[](uint32 T){return double(FPlatformTime::ToMilliseconds(T));};
            Test.Trace+=FString::Printf(TEXT("%d,%.6f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n"),
                Test.Hold,Num(F,"t"),Num(Car,"s"),Num(Car,"v")*3.6,(Now-Test.Time)*1000.,
                M(GGameThreadTime),M(GRenderThreadTime),M(GRHIThreadTime),M(RHIGetGPUFrameCycles()),
                Test.FrameSim*1000.,Test.FrameScene*1000.,Test.FrameWater*1000.);
        }
        Test.Time=Now;
        if(++Test.Hold>=294)TakeShot(Name);
        return;
    }
    if(FullLap){
        // Accumulate actual elapsed frame times from the start to the finish line.
        // Exclude the stationary warm-up and the podium asset load from the driving sample.
        if(Test.Hold>=58&&Str(F,"state")=="running"){
            const auto Eye=Cam->GetActorLocation();
            Test.Trace+=FString::Printf(TEXT("%d,%.6f,%.3f,%.3f,%.6f,%.6f,%.4f,%.4f,%.2f,%.2f,%.2f,%.5f\n"),
                Test.Hold,Num(F,"t"),Num(Car,"s"),Num(Car,"v")*3.6,double(World->GetDeltaSeconds())*1000.,(Now-Test.Time)*1000.,
                Num(Obj(F,"climate"),"rain"),Num(Obj(F,"climate"),"water"),Eye.X,Eye.Y,Eye.Z,double(Cam->GetCameraComponent()->FieldOfView));
        }
        Test.StepSeconds=Test.Hold<50?0:World->GetDeltaSeconds();
        Test.Time=Now;
        const bool Complete=Test.Hold>=60&&Str(F,"state")=="finished";
        if(++Test.Hold>=64000||Complete){
            if(!Complete)Test.Report+=TEXT("FAIL  did not complete rendered lap\n");
            TakeShot(Name);
        }
        return;
    }
    if(Test.Hold>25)Test.Costs.Add(Now-Test.Time);
    Test.Time=Now;
    if(Record){
        if(Test.Hold>0){
            const auto P=Cars[0].Root->GetActorLocation(),E=Cam->GetActorLocation();
            const auto R=Cam->GetActorRotation();
            Test.Trace+=FString::Printf(TEXT("%d,%.8f,%.8f,%.8f,%.6f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.7f,%.7f,%.7f,%.7f,%.2f,%.4f,%.4f,%d\n"),
                Test.Hold,Test.StepSeconds,double(World->GetDeltaSeconds()),Num(F,"t"),Num(Car,"v"),P.X,P.Y,P.Z,E.X,E.Y,E.Z,R.Yaw,R.Pitch,R.Roll,float(Cam->GetCameraComponent()->FieldOfView),Gas,Num(Car,"lat"),Num(Car,"acc"),int(Yes(Car,"boost")));
        }
        static const double Pattern[]={.0086,.0135,.0064,.0093,.0186,.0102,.0089,.0124};
        Test.StepSeconds=Name=="motionlive"?World->GetDeltaSeconds():Name=="motion90"?1./90:Pattern[Test.Hold%8];
        Boost=Test.Hold>=89&&Test.Hold<274;
    }
    if(Name.StartsWith("audiomusic")){
        if(Test.Hold==18){
            Sound.OutputTap.Reset();
            if(Name=="audiomusicend")Sound.PositionMusicForTest(0,59000);
        }
        if(Name=="audiomusicduck"&&Test.Hold==152)Pending.Add("3");
        if(Name=="audiomusicswitch"&&Test.Hold==140)Pending.Add("RightBracket");
        if(Name=="audiomusicswitch"&&Test.Hold==280)Pending.Add("M");
        if(Name=="audiomusicswitch"&&Test.Hold==358)Pending.Add("M");
        if(Test.Hold==23||Test.Hold==117||Test.Hold==177||Test.Hold==247||Test.Hold==335||Test.Hold==468){
            const auto Meta=Obj(F,"music");
            Test.Report+=FString::Printf(TEXT("%s  %s frame=%d song=%s gain=%.5f duck=%.5f position=%.5f\n"),Sound.MusicReady()?TEXT("PASS"):TEXT("FAIL"),
                *Name,Test.Hold,*Str(Meta,"key"),Sound.MusicGain,Sound.Duck,Sound.MusicSeconds);
        }
        Test.StepSeconds=Name.Contains("duck")||Name.Contains("race")?1./60:0;
        if(++Test.Hold>=500)TakeShot(Name);
        return;
    }
    if(Name=="audiorestart"){
        Test.StepSeconds=1./60;
        if(Test.Hold==7)Pending.Add("5");
        if(Test.Hold==13){
            const bool InFlight=Sound.VoiceIndex<Sound.Speech.Num();
            Test.Report+=InFlight?TEXT("PASS  engineer speaking before restart\n"):TEXT("FAIL  no speech before restart\n");
            Pending.Add("N");
        }
        if(Test.Hold==18){
            const bool Stopped=Sound.VoiceIndex>=Sound.Speech.Num();
            Test.Report+=Stopped?TEXT("PASS  restart terminates previous radio\n"):TEXT("FAIL  old radio active after restart\n");
        }
        if(Test.Hold==24){
            Test.PhotoFov=GEngine->GetMaxFPS();
            SetApplicationActive(false);
        }
        if(Test.Hold==26){
            const double Cap=GEngine->GetMaxFPS();
            Test.Report+=FString::Printf(TEXT("%s  inactive frame limit %.2f\n"),Cap>0&&Cap<=24?TEXT("PASS"):TEXT("FAIL"),Cap);
            SetApplicationActive(true);
        }
        if(Test.Hold==29){
            const double Cap=GEngine->GetMaxFPS();
            Test.Report+=FString::Printf(TEXT("%s  foreground limit restored %.2f\n"),FMath::IsNearlyEqual(Cap,Test.PhotoFov,.005)?TEXT("PASS"):TEXT("FAIL"),Cap);
        }
        if(++Test.Hold>=42)TakeShot(Name);
        return;
    }
    if(Name.StartsWith("audiopatch")||Name.StartsWith("audiocall")){
        if(Test.Hold==0)Sound.OutputTap.Reset();
        if(Test.Hold==4)Test.Report+=Sound.TrackAudio?TEXT("PASS  track sound library loaded\n"):TEXT("FAIL  track sound library\n");
        if(Test.Hold==396&&Name=="audiocalls")Pending.Add("5");
        if(Name.StartsWith("audiocall"))Test.StepSeconds=0.;
        if(++Test.Hold>=(Name.StartsWith("audiocall")?1698:144))TakeShot(Name);
        return;
    }
    if(Name=="audiojack"||Name=="audiogrid"){
        if(Test.Hold==2){
            const bool Service=Name=="audiojack";
            const bool Start=Service?Str(Car,"stage")=="box":Str(F,"state")=="countdown";
            Test.Report+=FString::Printf(TEXT("%s  %s loaded field recordings, origin %s\n"),Sound.FieldLoaded&&Start?TEXT("PASS"):TEXT("FAIL"),*Name,*Str(F,"state"));
        }
        if(Test.Hold==8){Sound.OutputTap.Reset();Sound.ServiceHead=-1;}
        Test.StepSeconds=Test.Hold<8?0.:1./60;
        Gas=Name=="audiogrid"?1.:0.;
        if(++Test.Hold>=8+(Name=="audiojack"?311:453))TakeShot(Name);
        return;
    }
    if(Name.StartsWith("audiotach")){
        if(Test.Hold==63){
            const double Measured=Sound.Rev*60,Reference=Num(F,"rpm");
            const bool Ok=Reference>0&&FMath::Abs(Measured-Reference)<3;
            Test.Report+=FString::Printf(TEXT("%s  %s telemetry %.1f RPM, sound %.1f RPM\n"),Ok?TEXT("PASS"):TEXT("FAIL"),*Name,Reference,Measured);
        }
        if(++Test.Hold>=65)TakeShot(Name);
        return;
    }
    if(Name.StartsWith("audio")){
        Test.StepSeconds=1./60;
        Gas=Test.Hold<48?.35:Test.Hold<85?.05:Test.Hold<637?1.:Test.Hold<715?0.:.84;
        Brake=Test.Hold>=650&&Test.Hold<705?.83:0;
        Boost=Test.Hold>401&&Test.Hold<620;
        if(Test.Hold==(Name=="audiorain499"?67:475))Pending.Add("C");
        if(Test.Hold==704)Pending.Add("3");
    }
    if(Name.StartsWith("film")){
        const int Frame=Test.Hold-20;
        if(Frame>=0){
            Test.StepSeconds=1./60;
            if(Frame==0){Sound.OutputTap.Reset();Sound.ServiceHead=-1;}
            if(Name.StartsWith("filmwash")){
                Gas=Frame<149?.92:Frame<215?.475:.18;Brake=Frame>215?.66:0.;
                if(Frame>0)Test.Report+=FString::Printf(TEXT("water %s %d %.4f %.4f %.4f %.4f %.4f %.4f\n"),*Name,Frame-1,
                    Num(Obj(F,"climate"),"rain"),Num(Obj(F,"climate"),"spray"),Num(Obj(F,"climate"),"screen"),Num(Car,"film"),
                    Cars[0].WheelState[0].Discharge,Cars[0].WheelState[2].Discharge);
            }
            if(Name.StartsWith("filmvenue")){
                Gas=.56;
                if(Frame>0)Test.Report+=FString::Printf(TEXT("venue %s %d %.3f %.3f\n"),*Name,Frame-1,Num(F,"t"),Num(Car,"s"));
            }
            if(Name.StartsWith("filmradio")){
                if(Name=="filmradiolobby"){
                    if(Frame==98)Pending.Add("F10");
                    if(Frame==221)Pending.Add("audioTab:race");
                    if(Frame==228)Pending.Add("audioPick:arc");
                    if(Frame==355)Pending.Add("F10");
                }else{
                    Gas=Frame<112?.86:Frame<173?.05:.79;
                    Brake=Frame>=112&&Frame<190?.78:0;
                    if(Name=="filmradiovoice"&&Frame==91)Pending.Add("3");
                }
                if(Frame>0)Test.Report+=FString::Printf(TEXT("broadcast %s %d %s %.4f %.3f\n"),*Name,Frame-1,*Str(Obj(F,"music"),"key"),Sound.MusicSeconds,Sound.Duck);
            }
            if(Name.StartsWith("filmbox")&&Frame>0){
                const auto Job=Obj(Car,"pit");
                Test.Report+=FString::Printf(TEXT("job %s %d %.4f %.4f %s:%s %.3f %.3f\n"),*Name,Frame-1,
                    Num(Job,"delay"),Num(Job,"remain"),*Str(Job,"stage"),*Str(Job,"phase"),Num(Obj(Car,"damage"),"front"),Num(Obj(Car,"damage"),"nose"));
            }
            if(Name.StartsWith("filmknuckle")){
                Gas=.86;
                if(Frame==27||Frame==76||Frame==144)Pending.Add("E");
                if(Frame>0&&Cars.Num()){
                    const auto& Glove=Cars[0].Gloves[1];
                    for(const auto& Part:Cars[0].Parts)if(Part.Role=="handRpaddle"){
                        const auto Target=Part.Mesh->GetRelativeTransform().TransformPosition(FQuat(FVector::RightVector,.16).RotateVector(FVector(.30,5.8,1.35)));
                        Test.Report+=FString::Printf(TEXT("lever %d %.5f %.5f %.5f %.5f\n"),Frame-1,Glove.Previous,Glove.PaddleDistance(Target)*10.,Glove.Last[5].X,Glove.Last[6].X);
                    }
                }
            }
            if(Name.StartsWith("filmcharge")){
                Gas=1;Boost=Frame>=55&&Frame<245;
                if(Frame>0){
                    Test.Report+=FString::Printf(TEXT("energy %s %d %d %.6f %.5f %.2f\n"),*Name,Frame-1,int(Yes(Car,"boost")),Num(F,"power"),Num(Car,"angle"),Num(Car,"v"));
                }
            }
            if(Name.StartsWith("filmgrip")){
                Gas=Frame>297?.08:.98;Brake=Frame>298?.89:0;
                Boost=Frame>=56&&Frame<122;
                if(Frame==16||Frame==66||Frame==130||Frame==192)Pending.Add("E");
                if(Frame==90||Frame==224)Pending.Add("T");
                if(Frame==147)Pending.Add("V");
                if(Frame==264)Pending.Add("B");
                if(Frame==321||Frame==346||Frame==371)Pending.Add("Z");
                if(Frame>0){
                    auto Hands=Obj(F,"hands");
                    Test.Report+=FString::Printf(TEXT("finger %s %d %d %.4f %.4f %.4f %.4f %.4f %.4f\n"),*Name,Frame-1,I(F,"cam"),Num(Hands,"up"),Num(Hands,"down"),Num(Obj(Hands,"left"),"pressure"),Num(Obj(Hands,"right"),"pressure"),Num(Car,"angle"),Num(Car,"v"));
                }
            }
            if(Name=="filmepisode0"&&Frame==90)Pending.Add("Enter");
            if(Name=="filmgrid"&&Frame>=81){
                if(Frame==81)Pending.Add("W");
                Gas=1;Boost=Frame>=278;
            }
            if(Name=="filmclimb"){
                if(Frame==132){Pending.Add("C");Pending.Add("C");}
                if(Frame==248)HideUI=true;
            }
            if(Name=="filmrain"){
                if(Frame==154)Pending.Add("C");
                Gas=Frame<182?1:Frame<227?.35:0;Brake=Frame>=227?.52:0.;
            }
            if(Name=="filmblade"){Gas=Frame<118?.64:.32;Brake=Frame>200?.23:0.;}
            if(Name.StartsWith("filmdraft")||Name.StartsWith("filmdoor")||Name.StartsWith("filmclose")){
                const bool Draft=Name.StartsWith("filmdraft");
                Gas=Draft&&Frame<106?.74:1.;Boost=!Draft||Frame>=106;
                Steer=!Draft?0.:Frame>=106&&Frame<139?.436:Frame>=244&&Frame<277?-.436:0.;
                const auto& Field=Arr(F,"cars");
                if(Frame>0&&Field.Num()==2){
                    auto Rival=Field[1]->AsObject();
                    Test.Report+=FString::Printf(TEXT("%s %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.6f %.6f\n"),*Name,Frame-1,I(F,"rank"),Num(Car,"v")*3.6,Num(Car,"x"),Num(Rival,"x"),Num(Rival,"s")-Num(Car,"s"),Num(F,"tow"),Num(Obj(Car,"damage"),"front"),Num(Obj(Car,"damage"),"body"),Num(Car,"finish"),Num(Rival,"finish"));
                }
            }
            if(Name.StartsWith("filmroll")||Name.StartsWith("filmblow")){
                const int Id=0;
                if(Frame>0&&Cars.Num()&&Cars[0].Root){
                    const auto& Tire=Cars[0].WheelState[Id];
                    const auto Local=Cars[0].Root->GetActorTransform().InverseTransformPosition(Tire.Hub);
                    Test.Report+=FString::Printf(TEXT("tread %s %d %.4f %.4f %.4f %.5f %.6f %.6f %.6f %.6f\n"),*Name,Frame-1,Local.X,Local.Y,Local.Z,Tire.Phase,Tire.Angular,Tire.Shutter,Tire.Deflation,Tire.Compression);
                }
            }
            if(Name.StartsWith("filmpass")||Name.StartsWith("filmblow")||Name=="filmcontact"||Name=="filmwreck"){
                Gas=1;Boost=true;
                if(Name=="filmcontact"&&Frame==68)Pending.Add("H");
                if(Name=="filmblowhud"&&Frame==99)Pending.Add("H");
                if(Frame%15==0){
                    const auto& Tires=Arr(Car,"wheels");
                    Test.Report+=FString::Printf(TEXT("%s %d rank=%d speed=%.1f front=%.2f body=%.2f flat=%.0f\n"),*Name,Frame,I(F,"rank"),Num(Car,"v")*3.6,Num(Obj(Car,"damage"),"front"),Num(Obj(Car,"damage"),"body"),Tires.IsEmpty()?0.:D(Tires[0]->AsArray(),8));
                }
            }
            if(Name=="filmbank"&&Frame==173){Pending.Add("F3");HideUI=true;}
            FScreenshotRequest::RequestScreenshot(false);Test.Wait=1;
        }
        ++Test.Hold;return;
    }
    if(Name.StartsWith("perf"))Test.StepSeconds=World->GetDeltaSeconds();
    if(Name.StartsWith("aero")&&Test.Hold==3){
        const double Amount=Num(Car,"aero");
        const bool RightState=Name.Contains("closed")?Amount<.02:Amount>.96;
        Test.Report+=FString::Printf(TEXT("%s  %s travel %.3f\n"),RightState?TEXT("PASS"):TEXT("FAIL"),*Name,Amount);
        if(Name.Contains("photo")){PhotoCommand("F5");PhotoPreset(1);Photo.Hidden=true;}
    }
    if(Name.StartsWith("photo")&&Test.Hold==3){
        PhotoCommand("F5");
        PhotoPreset(Name.Contains("wheel")?2:Name.Contains("high")?3:Name.Contains("back")?1:0);
        Photo.Hidden=Name!="photo";
        if(Name.Contains("focus")){PhotoCommand("D");PhotoCommand("D");}
    }
    if(Name.StartsWith("back_")&&Test.Hold>=1)GarageYaw=144.;
    if(Name.StartsWith("show_")&&Test.Hold>=1)GarageYaw=36.;
    if(Test.Hold==4&&Name=="teachdata")Pending.Add("H");
    if(Test.Hold==4&&Name=="teachtr")Pending.Add("T");
    if(Test.Hold==4&&Name=="teachpit"){Pending.Add("V");Pending.Add("B");}
    if(((Name.StartsWith("seat_")&&Test.Hold==6)||(Name.StartsWith("grip_")&&Test.Hold==11))&&I(F,"cam")==1&&Cars.Num()){
        int Sleeves=0;
        for(const auto& P:Cars[0].Parts)if(P.Role.StartsWith("arm")&&P.Mesh->IsVisible()){
            const double Length=P.Mesh->GetRelativeScale3D().Z*100.-3.3;
            if(FMath::Abs(Length-29.5)<.03)Sleeves++;
        }
        Test.Report+=FString::Printf(TEXT("%s  %s forearms at 29.5 cm %d\n"),Sleeves==2?TEXT("PASS"):TEXT("FAIL"),*Name,Sleeves);
    }
    if(Name.StartsWith("wetlab")&&Test.Hold==29&&Cars.Num()){
        const auto WetConditions=Obj(F,"climate");
        const double Plume=Num(WetConditions,"spray"),Wetness=Num(Car,"film"),Lenses=Num(WetConditions,"screen");
        int Jets=0;
        for(const auto& Spring:Cars[0].WheelState)if(Spring.Discharge>.06)Jets++;
        const bool Dry=Name.Contains("dry"),Stopped=Name.Contains("park"),Residual=Name.Contains("residual");
        const bool Paused=Name.Contains("stopped");
        const bool Expects=!Dry&&!Stopped&&!Residual;
        bool Good=Jets==(Expects?4:0);
        if(Dry)Good=Good&&Lenses==0&&Plume==0&&Wetness==0;
        else if(Residual)Good=Good&&Lenses>.3&&Wetness>.4&&Num(WetConditions,"rain")==0;
        else if(Stopped)Good=Good&&Lenses>.5&&Plume<.01;
        else if(Name.Contains("aside"))Good=Good&&Plume<.23;
        else if(Name.Contains("pack"))Good=Good&&Plume>.25;
        if(Paused)Good=Good&&Str(F,"state")=="paused";
        const bool Sheet=WaterSheet&&WaterSheet->IsVisible();
        if(Name.Contains("nosheet"))Good=Good&&!Sheet;
        else Good=Good&&Sheet==Expects;
        Test.Report+=FString::Printf(TEXT("%s  %s jets %d sheet %d wake %.4f screen %.4f film %.4f\n"),
            Good?TEXT("PASS"):TEXT("FAIL"),*Name,Jets,int(Sheet),Plume,Lenses,Wetness);
    }
    if(Name.StartsWith("charge")&&Test.Hold==9){
        const bool Expected=!(Name.Contains("gt")||Name.Contains("empty")||Name.Contains("coast"));
        const bool Live=Yes(Car,"boost");
        Test.Report+=FString::Printf(TEXT("%s  %s active discharge %d energy %.4f\n"),
            Live==Expected&&(!Live||Num(F,"power")<.75)?TEXT("PASS"):TEXT("FAIL"),*Name,int(Live),Num(F,"power"));
    }
    if(Name.StartsWith("knuckle")&&Test.Hold==9&&Cars.Num()){
        const bool LeftHand=Name.Contains("left");
        const int Side=LeftHand?-1:1;
        const auto& Glove=Cars[0].Gloves[LeftHand?0:1];
        const auto& Joints=Glove.Last;
        const double Curvature=Deg(FMath::Acos(FMath::Clamp((Joints[4]-Joints[3]).GetSafeNormal()|(Joints[5]-Joints[4]).GetSafeNormal(),-1.,1.)));
        double Gap=100.;
        for(auto& Part:Cars[0].Parts)if(Part.Role==(LeftHand?"handLpaddle":"handRpaddle")){
            const FVector Pad=Part.Mesh->GetRelativeTransform().TransformPosition(
                FQuat(FVector::RightVector,.16).RotateVector(FVector(.30,Side*5.8,1.35)));
            Gap=Glove.PaddleDistance(Pad);
        }
        const bool Wanted=Name.Contains("pull");
        const bool Moved=Glove.Previous>.95;
        const bool Good=Gap<.24&&Curvature>15.&&Curvature<108.&&Wanted==Moved;
        Test.Report+=FString::Printf(TEXT("%s  %s index bend %.2f deg, lever gap %.3f mm, travel %.3f\n"),
            Good?TEXT("PASS"):TEXT("FAIL"),*Name,Curvature,Gap*10.,Glove.Previous);
    }
    if(Name.StartsWith("grip_")){
        const bool Helmet=Name.EndsWith("_helmet"),HubShot=Name.EndsWith("_gear");
        if((Helmet||HubShot)&&Test.Hold==3){
            PhotoCommand("F5");PhotoPreset(HubShot?2:0);Photo.Hidden=true;
            Photo.Distance=HubShot?149:216;Photo.Height=91;Photo.Yaw=HubShot?42:56;Photo.Lens=HubShot?40:52;Photo.Elev=HubShot?46:14;
        }
        if(Test.Hold==9&&!Helmet&&!HubShot&&Cars.Num()){
            const auto Hands=Obj(F,"hands");
            bool Match=Hands.IsValid()&&Yes(F,"handsView")&&I(F,"cam")==1;
            int Seen=0,Contact=0;
            double Delta=0.;
            for(int Side=0;Side<2;Side++){
                const auto Pose=Obj(Hands,Side?"right":"left");
                const FString Prefix=Side?"handR":"handL";
                const FString Key=Prefix+"cap"+FString::FromInt(I(Pose,"row"));
                FVector Cap=FVector::ZeroVector;
                for(const auto& P:Cars[0].Parts){
                    if(!P.Role.StartsWith(Prefix))continue;
                    if(P.Mesh->IsVisible())Seen++;
                    const auto Transform=P.Mesh->GetRelativeTransform();
                    if(P.Role==Key)Cap=Transform.TransformPosition(FQuat(FVector::RightVector,.16).RotateVector(FVector(-.6,0,0)));
                }
                Match=Match&&Cars[0].Gloves[Side].P.Num()>6500;
                if(Num(Pose,"pressure")>.99){Delta=FMath::Max(Delta,Cars[0].Gloves[Side].PadDistance(Cap));Contact++;}
            }
            const bool Up=Name.EndsWith("_up"),Down=Name.EndsWith("_down");
            if(Up||Down)Match=Match&&Num(Hands,Up?"up":"down")>.94&&Str(F,"gear")==FString(Up?"3":"1");
            else if(!Name.EndsWith("_rest"))Match=Match&&Contact==1;
            Test.Report+=FString::Printf(TEXT("%s  %s moving parts %d contact %d separation %.4f mm\n"),
                Match&&Seen==14&&Delta<.18?TEXT("PASS"):TEXT("FAIL"),*Name,Seen,Contact,Delta*10.);
        }
    }
    if(Name.StartsWith("site_")&&Test.Hold==12){
        int Faces=0;
        UTexture* Board=nullptr;
        for(auto& B:Road.Materials)if(B.Fx=="eventboard"){
            UTexture* Target=nullptr;
            if(B.MID&&B.MID->GetTextureParameterValue(FMaterialParameterInfo("Base"),Target)&&
                Cast<UTextureRenderTarget2D>(Target)&&(!Board||Board==Target)){Board=Target;Faces++;}
        }
        Test.Report+=FString::Printf(TEXT("%s  %s timing screens %d\n"),Faces>=3?TEXT("PASS"):TEXT("FAIL"),*Name,Faces);
        if(Name.EndsWith("_5"))Test.Report+=FString::Printf(TEXT("%s  %s active track camera %d\n"),
            Obj(F,"trackCam").IsValid()?TEXT("PASS"):TEXT("FAIL"),*Name,I(Obj(F,"trackCam"),"station"));
    }
    if(Name.StartsWith("pad")&&!Name.StartsWith("paddock")){
        if(Test.Hold==4&&Name!="padracebase")Dispatch("F9");
        if(Test.Hold==9){
            const bool Setup=!(Name.StartsWith("padrace")||Name=="paddata");
            const bool Compact=Name=="padrace";
            const bool Good=WheelPanel==Setup&&WheelDock()==Compact&&!G920.Device;
            Test.Report+=FString::Printf(TEXT("%s  %s wheel UI setup=%d compact=%d device=%d\n"),
                Good?TEXT("PASS"):TEXT("FAIL"),*Name,int(WheelPanel),int(WheelDock()),int(G920.Device!=nullptr));
        }
    }
    if(Name.StartsWith("pedal")){
        if(Test.Hold>=3&&Test.Hold<15){
            G920.Pressed=Test.Hold==4?(Name=="pedalswap"?32u:16u):0u;
            G920.Held=Name=="pedalcab"?4u:G920.Pressed;
            Gas=Brake=Steer=0;Boost=Rewind=false;
            SampleWheel();
            Test.StepSeconds=1./120;
        }else Test.StepSeconds=0;
        if(Test.Hold==18){
            const bool Auto=Name=="pedalauto",Braking=Name=="pedalbrake";
            const double Expected=(Name=="pedalcoast"||Braking)?0.:.73;
            const bool Good=FMath::Abs(Num(F,"gas")-Expected)<.01&&FMath::Abs(Num(Car,"brake")-(Braking?.64:0.))<.01&&
                Str(F,"gear")==FString(Auto?"1":"2")&&Yes(Car,"boost")==bool(Name=="pedalcab")&&!G920.Device;
            Test.Report+=FString::Printf(TEXT("%s  %s pedal test gas %.3f brake %.3f gear %s ERS %d\n"),
                Good?TEXT("PASS"):TEXT("FAIL"),*Name,Num(F,"gas"),Num(Car,"brake"),*Str(F,"gear"),int(Yes(Car,"boost")));
        }
    }
    if(Name.StartsWith("rim")){
        if(Test.Hold==5){
            unsigned int Press=0;
            if(Name=="rimpause"||Name=="rimoptions")Press=1024;
            if(Name=="rimphoto")Dispatch("F5");
            if(Name=="rimonly")Press=128;
            if(Name=="rimcontrol")Press=64;
            if(Name=="rimtr")WheelRadio=5;
            if(Name=="rimcoachtr")Press=4096;
            if(Press){G920.Pressed=G920.Held=Press;SampleWheel();G920.Pressed=G920.Held=0;}
        }
        if(Test.Hold==14){
            bool Good=!G920.Device&&RimMode()&&Yes(Obj(F,"controls"),"prompts");
            if(Name=="rimpause"||Name=="rimonly")Good&=RimOverlay()&&Str(F,"state")=="paused";
            if(Name=="rimcontrol")Good&=WheelPanel;
            if(Name=="rimphoto")Good&=Photo.Active;
            if(Name=="rimoptions")Good&=RimOverlay()&&WheelMenu;
            if(Name=="rimtr")Good&=WheelRadio==5&&Yes(F,"radio");
            Test.Report+=FString::Printf(TEXT("%s  %s wheel prompts=%d overlay=%d station=%d\n"),
               Good?TEXT("PASS"):TEXT("FAIL"),*Name,int(RimMode()),int(RimOverlay()),WheelRadio);
        }
    }
    if(Name.StartsWith("drizzle")&&Test.Hold==15){
        const auto Options=Obj(F,Name=="drizzlesetup"?"draft":"options");
        const bool Valid=Str(Options,"weather")=="drizzle"&&Str(Options,"compound")=="inter"&&
            (Name=="drizzlesetup"||FMath::Abs(Num(Obj(F,"climate"),"water")-.36)<.001);
        Test.Report+=FString::Printf(TEXT("%s  %s fixed light rain and I tyres\n"),Valid?TEXT("PASS"):TEXT("FAIL"),*Name);
    }
    if(Name.StartsWith("wing")&&Name!="wingloss"&&Test.Hold==16){
        const auto Pit=Obj(Car,"pit"),Loss=Obj(Car,"damage");
        const auto Phase=Str(Pit,"phase");
        const double Delay=Num(Pit,"delay");
        const bool Booked=Name=="wingbook",Early=Name=="wingentry",Complete=Name=="wingclear";
        bool Valid=FMath::Abs(Num(Loss,"nose")-.18)<.001&&
            (Booked?Delay==0&&!Yes(Pit,"unscheduled"):Delay>=1&&Delay<=3&&Yes(Pit,"unscheduled"));
        const auto Wing=Cars[0].Parts.FindByPredicate([](const FPart& P){return P.Role=="nose";});
        const bool Active=PitShop.Root&&!PitShop.Root->IsHidden();
        Valid&=Wing&&Active==(!Early&&!Complete&&Name!="wingdelay");
        if(!Early&&!Complete){
            Valid&=Yes(Pit,"replacingWing")&&FMath::Abs(Num(Pit,"duration")-Delay-10.4)<.001;
            if(Name=="wingdelay")Valid&=Phase=="waitingCrew";
            if(Name=="wingtyre")Valid&=Phase=="tyres";
            if(Name=="wingpull")Valid&=Phase=="remove"&&Wing&&Wing->Mesh->GetRelativeLocation().X>92;
            if(Name=="wingbare"||Name=="winglost")Valid&=Wing&&!Wing->Mesh->IsVisible();
            if(Name=="wingfit")Valid&=Phase=="replace"&&Wing&&Wing->Mesh->IsVisible()&&Wing->Mesh->GetRelativeLocation().X>92;
            if(Name=="wingdone")Valid&=Phase=="lock"&&Wing&&Wing->Mesh->IsVisible()&&FMath::Abs(Wing->Mesh->GetRelativeLocation().X)<1.;
        }
        if(Complete)Valid&=Num(Loss,"front")==0&&I(Pit,"count")==1&&Str(Car,"stage")!="box";
        Test.Report+=FString::Printf(TEXT("%s  %s crew=%d delay=%.3f job=%s wing=%.2f nose=%.2f\n"),
            Valid?TEXT("PASS"):TEXT("FAIL"),*Name,int(Active),Delay,*Phase,Num(Loss,"front"),Num(Loss,"nose"));
    }
    if(Name.StartsWith("stands")||Name.StartsWith("post")||Name.StartsWith("paddock")||Name.StartsWith("club")||Name.StartsWith("faneye")){
        if(Test.Hold==5){
            PhotoCommand("F5");PhotoCommand("F3");
            PhotoPreset(Name.StartsWith("post")?1:Name.StartsWith("paddock")?2:Name.StartsWith("club")?3:Name.StartsWith("faneye")?4:0);
            if(Name.EndsWith("wide")){Photo.Distance=2240.;Photo.Yaw=18.;Photo.Elev=14.;}
            Photo.Hidden=!Name.EndsWith("panel");
        }
        if(Test.Hold==21){
            const bool Ready=Photo.Scenery&&EventSite.Count>200&&Road.Count>1000&&Road.People&&EventSite.People&&
                (!Name.EndsWith("yellow")||LastCautionPosts)&&(!Name.EndsWith("blue")||LastBluePosts);
            Test.Report+=FString::Printf(TEXT("%s  %s staff=%d crowd=%d blue=%d yellow=%d\n"),
                Ready?TEXT("PASS"):TEXT("FAIL"),*Name,EventSite.Count,Road.Count,LastBluePosts,LastCautionPosts);
        }
    }
    if(Name=="controls")InputCheck();
    if((Name=="sprayleft"||Name=="sprayright")&&Test.Hold==33){
        for(int j=0;j<4;++j){
            const bool WetSide=(j%2==0)==(Name=="sprayleft");
            const double Flow=Cars[0].WheelState[j].Discharge;
            Test.Report+=FString::Printf(TEXT("%s  %s wheel %d spray %.3f\n"),
              (WetSide?Flow>.7:Flow<.01)?TEXT("PASS"):TEXT("FAIL"),*Name,j,Flow);
        }
    }
    const int Frames=Name=="controls"?534:Name.StartsWith("audio")?932:Record?415:Name.StartsWith("perf")?300:Test.Shot==0?80:Name.StartsWith("seat_")?9:40;
    if(++Test.Hold>=Frames)TakeShot(Name);
}

// Inject events only into our player controller. No OS-level keyboard or pointer events.
void FApexSession::InputCheck()
{
    auto Key=[&](FKey K,bool Press=true){
        FInputKeyEventArgs Event(World->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64());
        PC->InputKey(Event);
    };
    auto Tap=[&](FKey K){Key(K);Key(K,false);};
    auto TestValue=[&](bool Good,const FString& Name){
        Test.Report+=(Good?TEXT("PASS  "):TEXT("FAIL  "))+Name+TEXT("\n");
        if(!Good)UE_LOG(LogTemp,Warning,TEXT("Input validation failed on %s"),*Name);
    };
    auto Click=[&](double X,double Y,FString Intended){
        const FString Found=Pick(FVector2D(X,Y));
        TestValue(Found==Intended,TEXT("button ")+Intended);
        if(Found==Intended)Dispatch(Found);
    };
    const auto U=Str(F,"ui"),State=Str(F,"state");
    Test.StepSeconds=1./60;
    switch(Test.Hold){
    case 5:Tap(EKeys::K);break;
    case 6:TestValue(U=="track","K track list");Click(1280,394,"track:daytona");break;
    case 8:Click(1241,782,"confirm");break;
    case 10:TestValue(Str(F,"track")=="daytona","change circuit");Tap(EKeys::J);break;
    case 11:TestValue(U=="garage","J garage");Tap(EKeys::Down);break;
    case 13:TestValue(Str(Obj(F,"draft"),"vehicle")=="mclaren","select constructor");Click(1420,641,"num:81");break;
    case 14:TestValue(I(Obj(F,"draft"),"number")==81,"select driver");Tap(EKeys::Enter);break;
    case 16:TestValue(I(Car,"number")==81&&Str(Car,"vehicle")=="mclaren","commit vehicle");Tap(EKeys::G);break;
    case 18:TestValue(U=="setup","G settings");Click(878,652,"option:10:1");break;
    case 19:Click(643,698,"option:12:-1");break;
    case 20:Click(1200,55,"tuning");break;
    case 21:TestValue(U=="tune","tuning page");Tap(EKeys::Right);break;
    case 22:Tap(EKeys::Down);break;
    case 23:Tap(EKeys::Right);break;
    case 24:Tap(EKeys::Enter);break;
    case 25:Click(1215,823,"confirm");break;
    case 26:TestValue(Yes(Obj(F,"rig"),"sim")&&Yes(Obj(F,"rig"),"shift"),"shift mode");
        TestValue(Str(Obj(F,"options"),"weather")=="overcast","overcast");
        TestValue(Str(Obj(F,"options"),"light")=="sunset"&&Num(F,"twilight")>.95,"dusk lighting");break;
    case 27:Key(EKeys::W);break;
    case 38:TestValue(State=="countdown"&&Num(F,"gas")>.9,"W throttle held through start");break;
    case 191:TestValue(State=="running"&&Num(Car,"v")>22&&Num(F,"gas")>.9,"rolling start");break;
    case 194:Tap(EKeys::E);break;
    case 198:TestValue(GearName(F)=="2","E shift");Key(EKeys::D);break;
    case 203:TestValue(Num(Car,"angle")>.01,"D steering");Key(EKeys::D,false);break;
    case 205:Tap(EKeys::C);Tap(EKeys::B);break;
    case 207:TestValue(I(F,"cam")==1&&Yes(Obj(Car,"pit"),"planned"),"camera and pit request");Tap(EKeys::V);break;
    case 208:TestValue(Str(Obj(Car,"pit"),"next")!="medium","tyre cycle");Tap(EKeys::T);break;
    case 209:TestValue(Yes(F,"radio"),"radio menu");Tap(EKeys::Five);break;
    case 210:TestValue(!Str(F,"subtitle").IsEmpty()&&Arr(F,"voice").Num()>0,"last-lap speech");Tap(EKeys::Tab);break;
    case 211:TestValue(Arr(F,"order").Num()==6,"classification");Tap(EKeys::H);break;
    case 212:TestValue(Yes(F,"tele")&&Arr(F,"order").IsEmpty(),"telemetry");Tap(EKeys::I);break;
    case 214:TestValue(Str(Obj(F,"options"),"line")=="all","guide mode");Key(EKeys::R);break;
    case 220:TestValue(Yes(F,"rewind")&&Num(F,"t")<.43,"rewind");Key(EKeys::R,false);Key(EKeys::W,false);break;
    case 223:Tap(EKeys::P);break;
    case 225:TestValue(State=="paused","pause");Tap(EKeys::Enter);break;
    case 227:TestValue(State=="running","resume");Tap(EKeys::N);break;
    case 229:TestValue(State=="countdown","restart");Dispatch("home");break;
    case 231:TestValue(State=="ready","grid");Tap(EKeys::O);break;
    case 233:TestValue(Yes(F,"star"),"star lap");Tap(EKeys::V);break;
    case 234:TestValue(Num(F,"rate")==2,"2x replay");Tap(EKeys::V);break;
    case 235:TestValue(Num(F,"rate")==3,"3x replay");Tap(EKeys::K);break;
    case 237:TestValue(U=="lesson","corner list");Dispatch("turn:1");break;
    case 241:TestValue(Num(Car,"s")>580&&Num(Car,"s")<720,"jump to turn 1");Tap(EKeys::SpaceBar);break;
    case 243:TestValue(State=="paused","pause replay");Tap(EKeys::Escape);break;
    case 245:TestValue(State=="ready"&&!Yes(F,"demo"),"return from replay");Tap(EKeys::Tab);break;
    case 247:TestValue(Str(F,"mode")=="time"&&Arr(F,"cars").Num()==1,"time trial");break;
    case 250:Tap(EKeys::C);Tap(EKeys::C);break;
    case 254:Tap(EKeys::L);break;
    case 256:TestValue(Yes(F,"demo")&&!Yes(F,"star"),"coach lap");Tap(EKeys::F3);break;
    case 258:TestValue(Obj(F,"trackCam").IsValid(),"trackside camera");Tap(EKeys::F4);break;
    case 260:TestValue(I(F,"cam")==3&&!Obj(F,"trackCam"),"T-cam");Tap(EKeys::F4);break;
    case 262:TestValue(I(F,"cam")==4,"wheel view");Tap(EKeys::F4);break;
    case 264:TestValue(I(F,"cam")==0,"restore chase");Tap(EKeys::F2);break;
    case 266:TestValue(HideUI,"hide HUD");Tap(EKeys::F2);break;
    case 268:TestValue(!HideUI,"restore HUD");break;
    case 270:Test.PhotoTime=Num(F,"t");Tap(EKeys::F5);break;
    case 274:TestValue(Num(F,"t")==Test.PhotoTime,"photo mode stops race time");
        Test.PhotoFov=Cam->GetCameraComponent()->FieldOfView;Tap(EKeys::MouseScrollUp);break;
    case 277:TestValue(Cam->GetCameraComponent()->FieldOfView<Test.PhotoFov-.5,"photo zoom");Tap(EKeys::C);break;
    case 280:Tap(EKeys::D);break;
    case 283:TestValue(Cam->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance>0,"photo aperture");break;
    case 284:Tap(EKeys::E);break;
    case 285:TestValue(Photo.Exposure>.3,"photo exposure");Tap(EKeys::Q);break;
    case 286:Tap(EKeys::F6);break;
    case 292:TestValue(Photo.LastBytes>10000&&IFileManager::Get().FileSize(*(Test.Output/TEXT("photo-test.png")))==Photo.LastBytes,"photo saved");Tap(EKeys::Escape);break;
    case 297:TestValue(Yes(F,"demo")&&State=="running"&&Num(F,"t")>Test.PhotoTime&&I(F,"cam")==0,"photo returns to original camera");break;
    case 298:TestValue(Cam->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance==0,"restore lens");Tap(EKeys::Escape);break;
    case 300:Tap(EKeys::F5);Tap(EKeys::D);Tap(EKeys::D);break;
    case 303:TestValue(Photo.Active&&Photo.Aperture==2,"shallow photo depth");Tap(EKeys::Escape);Tap(EKeys::J);break;
    case 310:Click(953,720,"weatherMenu");break;
    case 312:TestValue(U=="setup"&&I(F,"menu")==10,"weather focus");Click(1428,246,"weather:dynamic");break;
    case 314:Click(1432,314,"pattern:clearing");break;
    case 316:TestValue(Str(Obj(F,"draft"),"compound")=="wet"&&D(Arr(F,"forecast"),0)>.8,"rain forecasts");Tap(EKeys::Escape);break;
    case 319:Click(775,842,"U");break;
    case 321:TestValue(Obj(F,"tutorial").IsValid()&&Yes(F,"star"),"enter guided lap");Tap(EKeys::C);break;
    case 323:TestValue(Yes(Obj(F,"tutorial"),"tried"),"try camera");Tap(EKeys::H);break;
    case 325:TestValue(Yes(F,"tele"),"try telemetry");Tap(EKeys::T);break;
    case 327:TestValue(Yes(F,"radio"),"try radio");Tap(EKeys::Three);break;
    case 329:TestValue(!Str(F,"subtitle").IsEmpty(),"try tyre report");Tap(EKeys::P);break;
    case 331:TestValue(State=="paused","pause lesson");Tap(EKeys::Escape);break;
    case 333:TestValue(State=="ready"&&!Obj(F,"tutorial"),"leave lesson");Tap(EKeys::Gamepad_DPad_Left);break;
    case 335:TestValue(I(F,"homeIndex")==8,"home gamepad back wrap");Tap(EKeys::Gamepad_FaceButton_Bottom);break;
    case 337:TestValue(Obj(F,"tutorial").IsValid(),"gamepad start lesson");Tap(EKeys::Gamepad_FaceButton_Right);break;
    case 340:TestValue(State=="ready","gamepad leave lesson");Click(503,53,"F7");break;
    case 342:TestValue(U=="moments","enter moments");Click(815,347,"moment:1");break;
    case 344:TestValue(I(F,"menu")==1,"choose banked turn");Click(1360,789,"watch");break;
    case 347:TestValue(Obj(F,"moment")&&Str(F,"track")=="daytona","start side by side");Tap(EKeys::P);break;
    case 350:TestValue(State=="paused"&&Obj(F,"moment"),"pause moment");Click(1345,789,"Enter");break;
    case 353:TestValue(State=="running"&&Yes(Obj(F,"moment"),"drive"),"take the wheel");Tap(EKeys::N);break;
    case 356:TestValue(Yes(Obj(F,"moment"),"drive")&&Num(F,"t")<10,"retry in driving mode");Tap(EKeys::F7);break;
    case 359:TestValue(U=="moments"&&I(F,"menu")==1,"reopen selection");Tap(EKeys::Gamepad_DPad_Right);break;
    case 362:TestValue(I(F,"menu")==2,"gamepad moment choice");Tap(EKeys::Gamepad_FaceButton_Left);break;
    case 365:TestValue(Yes(Obj(F,"moment"),"drive")&&Str(F,"track")=="sarthe","gamepad drive from start");Tap(EKeys::Gamepad_RightShoulder);break;
    case 368:TestValue(U=="moments","gamepad return to selection");Tap(EKeys::Gamepad_FaceButton_Right);break;
    case 371:TestValue(U.IsEmpty()&&State=="ready"&&!Obj(F,"moment"),"return to saved grid");Tap(EKeys::Gamepad_RightShoulder);break;
    case 374:TestValue(U=="moments","gamepad moments from grid");Tap(EKeys::Escape);break;
    case 376:Tap(EKeys::O);break;
    case 378:Tap(EKeys::F8);break;
    case 380:TestValue(Yes(F,"handsView")&&Obj(F,"hands").IsValid()&&I(F,"cam")==1,"F8 hands close up");Tap(EKeys::Gamepad_LeftThumbstick);break;
    case 382:TestValue(!Yes(F,"handsView"),"gamepad restores driving view");Tap(EKeys::Gamepad_LeftThumbstick);break;
    case 384:TestValue(Yes(F,"handsView"),"gamepad inspects pilot");Tap(EKeys::C);break;
    case 386:TestValue(!Yes(F,"handsView"),"normal camera leaves inspection");Tap(EKeys::Escape);break;
    case 389:TestValue(State=="ready"&&!Yes(F,"handsView"),"pilot inspection exits cleanly");break;
    case 391:Click(732,55,"F9");break;
    case 393:TestValue(WheelPanel&&State=="ready"&&Pick({110.,715.}).IsEmpty(),"wheel page blocks grid clicks");Tap(EKeys::W);break;
    case 395:TestValue(WheelPanel&&State=="ready","pedal check cannot start race");Click(1250,792,"wheelClose");break;
    case 398:TestValue(State=="ready"&&!WheelPanel,"wheel returns to grid");Tap(EKeys::G);break;
    case 400:Tap(EKeys::Y);break;
    case 402:TestValue(U=="tune","wheel tuning context");Click(1171,154,"F9");break;
    case 404:TestValue(WheelPanel&&U=="tune","wheel tuning overlay");Tap(EKeys::Gamepad_FaceButton_Right);break;
    case 406:TestValue(!WheelPanel&&U=="tune","wheel returns to tuning");Tap(EKeys::Escape);break;
    case 408:Tap(EKeys::Escape);break;
    case 410:TestValue(State=="ready"&&U.IsEmpty(),"wheel to race");Tap(EKeys::W);break;
    case 412:Tap(EKeys::F9);break;
    case 414:TestValue(WheelDock()&&!WheelPanel,"live wheel telemetry");Tap(EKeys::H);break;
    case 416:TestValue(!WheelDock()&&Yes(F,"tele"),"data takes priority over wheel");Tap(EKeys::H);break;
    case 418:TestValue(WheelDock(),"wheel restores after data");Tap(EKeys::F2);break;
    case 420:TestValue(!WheelDock()&&HideUI,"wheel hidden with HUD");Tap(EKeys::F2);Tap(EKeys::P);break;
    case 422:TestValue(State=="paused"&&!WheelDock(),"paused wheel dock suppressed");Click(1093,614,"F9");break;
    case 424:TestValue(WheelPanel&&State=="paused","stationary wheel from pause");Tap(EKeys::F9);break;
    case 426:TestValue(!WheelPanel&&State=="paused"&&!G920.Device,"no real wheel from UI test");Dispatch("home");break;
    case 429:TestValue(State=="ready","return after wheel check");break;
    case 432:Tap(EKeys::F9);break;
    case 434:Click(620,181,"control:wheel");break;
    case 436:TestValue(Str(Obj(F,"controls"),"mode")=="wheel","switch to wheel profile");Tap(EKeys::Down);break;
    case 438:Tap(EKeys::Down);break;
    case 440:Tap(EKeys::Down);break;
    case 442:Tap(EKeys::Right);break;
    case 444:TestValue(I(Obj(F,"controls"),"range")==180,"wheel effective lock editable");Tap(EKeys::F9);break;
    case 446:TestValue(!WheelPanel,"wheel settings close");Tap(EKeys::F9);break;
    case 448:TestValue(I(Obj(F,"controls"),"range")==180,"wheel settings persist after reopening");Tap(EKeys::Left);break;
    case 450:TestValue(Str(Obj(F,"controls"),"mode")=="keyboard","keyboard profile restored");Tap(EKeys::Escape);break;
    case 452:TestValue(!G920.Connected&&!G920.Device&&!WheelPanel,"hardware isolation");Tap(EKeys::W);break;
    case 455:G920.Held=2;G920.Pressed=2;SampleWheel();TestValue(Rewind&&!Boost&&!WheelPanel,"G920 B holds rewind");break;
    case 457:G920.Held=4;G920.Pressed=4;SampleWheel();TestValue(Boost&&!Rewind,"G920 X boost held");break;
    case 459:G920.Held=64;G920.Pressed=64;SampleWheel();TestValue(LookRear,"G920 view held");break;
    case 461:Dispatch("P");break;
    case 463:G920.Pressed=64;SampleWheel();break;
    case 465:TestValue(WheelPanel&&State=="paused","G920 View opens paused settings");G920.Pressed=2;SampleWheel();break;
    case 467:TestValue(!WheelPanel&&State=="paused","G920 B exits wheel controls");Dispatch("home");break;
    case 469:TestValue(State=="ready","return to grid after G920 keys");break;
    case 471:Dispatch("rearAxle");break;
    case 473:TestValue(I(F,"cam")==5,"rear wheel camera");Dispatch("rearAxle");break;
    case 475:TestValue(I(F,"cam")==0,"rear view restores chase");Dispatch("control:wheel");break;
    case 477:Dispatch("start");break;
    case 479:G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=1024;SampleWheel();break;
    case 481:TestValue(State=="paused"&&!G920.Device,"G920 Xbox button opens menu");G920.Connected=true;G920.Held=1024;G920.Pressed=0;SampleWheel();break;
    case 483:TestValue(State=="paused","held Xbox does not double toggle");G920.Connected=true;G920.Pressed=1024;SampleWheel();break;
    case 485:TestValue(State=="countdown"||State=="running","Xbox returns to track");Dispatch("home");break;
    case 487:Dispatch("control:keyboard");break;
    case 489:TestValue(!G920.Device&&!G920.Connected,"wheel disconnected after menu test");Tap(EKeys::F5);break;
    case 491:TestValue(Photo.Active&&!Photo.Scenery,"photo starts on car");Tap(EKeys::F3);break;
    case 493:TestValue(Photo.Scenery&&Photo.Preset==0,"enter spectator tour");Tap(EKeys::C);break;
    case 495:TestValue(Photo.Scenery&&Photo.Preset==1,"tour changes to marshals");G920.Connected=true;G920.Pressed=128;SampleWheel();break;
    case 497:TestValue(Photo.Active&&!Photo.Scenery,"MENU toggles track visit");Tap(EKeys::Escape);break;
    case 499:TestValue(!Photo.Active&&State=="ready","return to driver after visit");break;
    case 500:Tap(EKeys::F10);break;
    case 502:TestValue(Yes(Obj(F,"music"),"open")&&!Yes(Obj(F,"music"),"on"),"start with music off");Tap(EKeys::Enter);break;
    case 504:TestValue(Yes(Obj(F,"music"),"on")&&Str(Obj(F,"music"),"channel")=="menu","lobby music enabled");Tap(EKeys::Down);break;
    case 506:Tap(EKeys::Right);break;
    case 508:TestValue(I(Obj(F,"music"),"volume")==53,"menu volume adjustment");Click(472,277,"audioTab:race");break;
    case 510:TestValue(!Yes(Obj(F,"music"),"on")&&Str(Obj(F,"music"),"channel")=="race","independent race music");Click(903,304,"audioPick:radar");break;
    case 512:TestValue(Str(Obj(F,"music"),"key")=="radar","click track");Tap(EKeys::Escape);break;
    case 514:TestValue(!Yes(Obj(F,"music"),"open")&&Str(Obj(F,"music"),"key")=="dawn","leaving preview returns to menu music");Tap(EKeys::Enter);break;
    case 516:TestValue(Str(Obj(F,"music"),"key")=="radar","race music ready");Tap(EKeys::RightBracket);break;
    case 518:TestValue(Str(Obj(F,"music"),"key")=="tunnel","next song");Tap(EKeys::F10);break;
    case 520:TestValue(State=="paused"&&Yes(Obj(F,"music"),"open"),"music screen stops car");G920.Connected=true;G920.Pressed=2;SampleWheel();break;
    case 522:TestValue(!Yes(Obj(F,"music"),"open")&&State=="countdown","wheel leaves music");Tap(EKeys::Backslash);break;
    case 524:TestValue(!Yes(Obj(F,"music"),"on"),"race radio off");Dispatch("home");break;
    case 526:TestValue(Yes(Obj(F,"music"),"on")&&State=="ready","menu channel remained on");Tap(EKeys::Backslash);break;
    case 306:TestValue(U=="garage"&&Cam->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance==0,"photo to garage focus");Tap(EKeys::Escape);break;
    }
    Sample();
}
