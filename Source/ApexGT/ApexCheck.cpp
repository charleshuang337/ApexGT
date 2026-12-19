#include "ApexSession.h"
#include "HAL/PlatformMemory.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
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
    const auto Name=Test.Still.IsEmpty()?Test.Sequence[Test.Shot]:Test.Still;
    if(Name.StartsWith("film")){
        const int Sample=Test.Hold-21;
        Test.Wait=0;
        if(Sample<0)return;
        if(Name=="filmattack230")CheckDriveSample(Sample);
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
    if(!Test.Still.IsEmpty())Test.Report+=TEXT("still ");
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
    if(!Test.Still.IsEmpty()){Test.Still.Empty();Test.Wait=0;return;}
    ++Test.Shot;Test.Hold=0;Test.Wait=0;Test.Frames=0;
}
void FApexSession::CheckDriveSample(int Frame)
{
    const double Now=FPlatformTime::Seconds(),DriveMs=(Now-Test.Time)*1000.;
    Test.Time=Now;
    const auto Rig=Obj(F,"rig"),Grip=Obj(F,"traction");
    const bool OK=!G920.Device&&G920.Armed&&RimMode()&&Yes(Obj(F,"options"),"manual")&&
        Rig&&Grip&&!Yes(Rig,"tc")&&!Yes(Rig,"abs")&&!Yes(F,"off")&&!Yes(F,"blocked")&&!Yes(Car,"retired")&&
        (Str(F,"state")=="running"||(Str(F,"state")=="finished"&&Frame+1==Test.MovieFrames));
    if(!OK&&!Test.Report.Contains("FAIL  drive"))
        Test.Report+=FString::Printf(TEXT("FAIL  drive frame=%d state=%s rig=%d grip=%d wheel=%d manual=%d off=%d\n"),
            Frame,*Str(F,"state"),int(Rig.IsValid()),int(Grip.IsValid()),int(RimMode()),int(Yes(Obj(F,"options"),"manual")),int(Yes(F,"off")));
    Test.Trace+=FString::Printf(TEXT("%d,%.6f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.3f,%d,%.6f,%d,%d,%d,%d,%d,%.4f\n"),
        Frame,Num(F,"t"),Num(Car,"s"),Num(Car,"v")*3.6,Num(Car,"x"),Num(Grip,"lat"),Num(Grip,"angle"),
        Num(Grip,"load"),Num(Grip,"front"),Num(Grip,"rear"),Num(Grip,"torque"),I(F,"cam"),Num(Car,"finish"),int(OK),
        FMath::RoundToInt(G920.Turn*1000000),FMath::RoundToInt(Gas*1000000),FMath::RoundToInt(Brake*1000000),int(Boost),DriveMs);
    if(Frame+1==Test.MovieFrames){
        const bool Finished=OK&&Num(Car,"s")>=7003.99&&Num(Car,"finish")>90&&Num(Car,"finish")<114;
        Test.Report+=FString::Printf(TEXT("%s  drive laps=1 inputs=%d finish=%.6f m=%.2f\n"),Finished?TEXT("PASS"):TEXT("FAIL"),Test.MovieFrames,Num(Car,"finish"),Num(Car,"s"));
    }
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
    const bool Attack=Name=="attack230"||Name=="filmattack230";
    const bool Record=Name.StartsWith("motion"),FullLap=Name.StartsWith("fulllap");
    if(Test.Hold==0){
        if(Test.Shot>0&&Test.Sequence[Test.Shot-1].StartsWith("atmo")){
            PrevFilm=-1;
            if(auto* SSR=IConsoleManager::Get().FindConsoleVariable(TEXT("r.SSR.Quality")))
                SSR->Set(LastQuality==0?0:LastQuality>=2?3:2,ECVF_SetByCode);
            for(auto& Binding:Road.Materials)if(Binding.Fx=="road")Binding.MID->SetScalarParameterValue("Grain",.48f);
        }
        if(Photo.Active)PhotoCommand("Escape");
        Test.Trace.Empty();Test.DriveLap.Reset();
        Test.ProfileFrame=Name.StartsWith("diag")||Name.StartsWith("fulllapspa6");Test.SoakLap=0;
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
        if(Test.Shot>0&&(Test.Sequence[Test.Shot-1].StartsWith("fulllapgrid23")||Test.Sequence[Test.Shot-1].StartsWith("filmnight250")))Code+=TEXT("delete r.step;");
        if(Test.Shot>0&&(Test.Sequence[Test.Shot-1].StartsWith("fulllapspa6")||Test.Sequence[Test.Shot-1].StartsWith("qrun260")||Test.Sequence[Test.Shot-1]=="filmqual260"))Code+=TEXT("delete r.step;");
        const auto SetUpService=TEXT("init({quality:2,options:{vehicle:'ferrari',opponents:3,manual:false}});act('prepare');act('modes');act('start');run(2.7);r.me.s=6601.98;r.time=130;r.me.v=29;r.togglePit();r.cycleTyre();for(let j=0;j<6200&&r.me.pit.stage!=='box';j++)r.step({gas:1,steer:0,brake:0});if(r.me.pit.stage!=='box')throw Error('No service');");
        ExitPrompt=ExitYes=false;
        WheelPanel=ReleaseThrottle=G920.Panel=false;
        G920.Disconnect();WheelRow=0;WheelRadio=0;WheelChoice=0;WheelMenu=BlockWheelB=false;
        if(Attack){
            // Read only bounded numeric controls from the private test bucket.
            // The same path as gameplay handles the axes, ERS and two 120 Hz steps.
            const auto InputFile=Test.Output/TEXT("formula-lap.csv");
            const int64 Bytes=IFileManager::Get().FileSize(*InputFile);
            TArray<FString> Lines;
            bool Valid=Bytes>0&&Bytes<=768*1024&&FFileHelper::LoadFileToStringArray(Lines,*InputFile);
            Valid=Valid&&Lines.Num()>=5400&&Lines.Num()<=10800;
            for(const FString& Row:Lines){
                TArray<FString> Values;
                if(Row.Len()>34||Row.ParseIntoArray(Values,TEXT(","),false)!=4){Valid=false;break;}
                FRunCheck::FDriveInput In;
                for(int J0=0;J0<4;J0++){
                    const auto& Part=Values[J0];
                    const int Limit=J0==3?1:1000000;
                    if(Part.IsEmpty()||Part.Len()>8||!LexTryParseString(In.Values[J0],*Part)||
                       In.Values[J0]<(J0==0?-Limit:0)||In.Values[J0]>Limit||FString::FromInt(In.Values[J0])!=Part){Valid=false;break;}
                }
                if(!Valid)break;
                Test.DriveLap.Add(In);
            }
            if(!Valid){
                Failure=TEXT("Missing or malformed formula-lap.csv in test output directory");
                UE_LOG(LogTemp,Error,TEXT("APEX CHECK %s"),*Failure);
                Test.Done=true;FPlatformMisc::RequestExitWithStatus(false,7);return;
            }
            G920.Connected=G920.Armed=true;
            Test.MovieFrames=Test.DriveLap.Num();
            Test.Trace=TEXT("frame,t,s,kmh,x,lat,beta,load,front,rear,torque,cam,finish,valid,wheel,gas,brake,boost,ms\n");
            Test.Trace.Reserve(Test.MovieFrames*170);
            if(Name=="filmattack230"){
                IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
                Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;
            }
            Code+=TEXT("init(({mode:'time',introVersion:1,quality:2,controls:{mode:'wheel',wheel:{manual:true,range:360,source:900,gain:100,dead:1,feedback:80}},options:{vehicle:'ferrari',track:'spa',line:'corners',manual:true,weather:'clear',compound:'soft',laps:1,wear:true,tuning:{sim:true,shift:false,tc:false,abs:false}}}));const c=r.me;r.state='running';r.count=0;r.time=0;Object.assign(c,{s:0,x:0,aim:0,v:62.5,gear:5,rpm:12500*225/251});c.rig.ratio=5;c.rig.rpm=c.rpm;c.wheels.forEach(w=>w.temp=88);act('H');");
        }else if(Name.StartsWith("audioqual260_")){
            // Isolate one actual radio command or traffic call. The clock,
            // tyre, vehicle and 48 kHz audio threads use the normal tick.
            Code+=TEXT("init({mode:'qualifying',introVersion:1,options:{track:'spa',vehicle:'ferrari',opponents:5,level:'normal',weather:'clear',compound:'soft',manual:false,tuning:{sim:false}}});act('prepare');act('modes');act('start');r.state='running';r.count=0;r.time=55;r.qual.firstCall=true;r.qual.trafficAt=55.001;const [p,o]=r.cars;for(const car of r.cars){car.s=7004+(car.id?3400+car.id*201:1500);car.v=48;car.x=car.aim=0;car.gear=4;Object.assign(car.q,{phase:'hot',line:2,began:8,release:0})}");
            if(Name.Contains("behind"))Code+=TEXT("p.q.phase='cool';o.s=p.s-199;o.v=75;");
            if(Name.Contains("ahead"))Code+=TEXT("p.v=66;o.q.phase='cool';o.s=p.s+177;o.v=31;");
            if(Name.Contains("gap"))Code+=TEXT("p.q.best=114.385;p.q.posted=49;o.q.best=113.420;o.q.posted=43;");
            if(Name.Contains("cut"))Code+=TEXT("r.cars.forEach((a,i)=>{a.q.best=i?110+i*.63:115.273;a.q.posted=34+i});");
            if(Name.Contains("hold"))Code+=TEXT("p.q.phase='cool';");
            if(Name.Contains("flag"))Code+=TEXT("r.time=r.qual.end-.014;p.q.began=r.time-42;");
            if(Name.Contains("invalid"))Code+=TEXT("p.x=9.1;p.v=21;");
            Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;
        }else if(Name.StartsWith("filmslip260")){
            // A repeatable incident with the actual player controller and its
            // 900 degree source. Only the starting state and test inputs are
            // prescribed. The vehicle and all four tyres then run normally.
            IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
            Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;
            G920.Connected=G920.Armed=true;G920.Turn=0.;G920.Clutch=0.;
            Test.MovieFrames=150;
            Test.Trace=TEXT("frame,seconds,s,x,kmh,yaw,wheel,damage,front_left,front_right,rear_left,rear_right\n");
            Code+=FString::Printf(TEXT("init({mode:'practice',introVersion:1,quality:2,cam:%d,controls:{mode:'wheel',wheel:{manual:true,shift:true,range:360,source:900,gain:100,dead:1}},options:{vehicle:'ferrari',track:'spa',compound:'soft',weather:'clear',light:'day',manual:true,wear:true,damage:true,tuning:{sim:%s,shift:true}}});act('prepare');act('modes');act('start');r.state='running';r.count=0;r.time=30;const c=r.me,spin=%s,b=(spin?76:7)*Math.PI/180,v=(spin?235:178)/3.6;Object.assign(c,{s:spin?1440:1510,x:spin?0:-1,aim:spin?0:-1,v:v*Math.cos(b),lateral:-v*Math.sin(b),yaw:b,rate:spin?2.1:1.1,gear:5,rpm:10600});c.wheels.forEach(t=>{t.temp=88});const box=c.rig||c.box;if(box){box.ratio=5;box.rpm=10600}"),int(Name.Contains("seat")),Name.Contains("physical")?TEXT("true"):TEXT("false"),Name.Contains("back")?TEXT("true"):TEXT("false"));
        }else if(Name.StartsWith("qscene260_")||Name.StartsWith("qrun260")||Name=="filmqual260"){
            const bool Wheel=Name.Contains("rim"),RaceRun=Name.StartsWith("qrun260")||Name=="filmqual260";
            G920.Connected=G920.Armed=Wheel;
            Code+=FString::Printf(TEXT("delete r.step;init({mode:'race',introVersion:1,quality:2,cam:%d,controls:{mode:'%s',wheel:{manual:false}},options:{track:'spa',vehicle:'ferrari',weather:'%s',compound:'%s',light:'%s',qualFormat:'%s',opponents:11,level:'%s',wear:true,damage:true,manual:false,tuning:{sim:%s}}});act('prepare');act('modes');act('choose:qualifying');act('start');"),
                int(Name.Contains("seat")),Wheel?TEXT("wheel"):TEXT("keyboard"),Name.Contains("wet")?TEXT("rain"):TEXT("clear"),
                Name.Contains("wet")?TEXT("wet"):TEXT("soft"),Name.Contains("night")?TEXT("night"):TEXT("day"),
                Name.Contains("full")?TEXT("full"):TEXT("short"),Name.Contains("knockout")?TEXT("ace"):TEXT("normal"),
                Name.Contains("physical")||Name.Contains("wet")||Name.Contains("knockout")?TEXT("true"):TEXT("false"));
            if(Name=="filmqual260"){
                IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
                Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Sound.VoicePhase=0;Test.MovieFrames=330;
            }
            if(RaceRun){
                // In the offscreen progression test the automated driver uses
                // ordinary pedal requests. No times, lap states or positions
                // are inserted. Every opponent sees the selected difficulty.
                Code+=TEXT("const step=r.step.bind(r);r.step=function(input){if(r.state==='running'&&!r.me.pit.stage&&!r.me.finish&&!r.me.retired){const level=r.options.level;r.options.level='pro';input={...r.robot(r.me,1/120),steer:0};r.options.level=level}return step(input)};");
                Test.Stills.Reset();Test.Still.Empty();Test.RankForStart=0;Test.Settle=0;
                Test.Trace=TEXT("frame,t,round,left,phase,rank,best,cutoff,flag,waiting,road,kmh,gap\n");
            }else if(Name.Contains("countdown"))Code+=TEXT("run(.6,0);");
            else if(Name.Contains("full"))Code+=TEXT("run(9,0);");
            else{
                Code+=TEXT("run(9);");
                if(Name.Contains("cool")||Name.Contains("rear"))Code+=TEXT("act('T');act('8');");
                if(Name.Contains("cold"))Code+=TEXT("act('T');act('8');act('T');act('8');");
                if(Name.Contains("invalid"))Code+=TEXT("r.me.x=9;run(.05,.15);");
                if(Name.Contains("table"))Code+=TEXT("act('rank');");
                if(Name.Contains("info"))Code+=TEXT("act('H');");
                if(Name.Contains("talk"))Code+=TEXT("act('T');");
                if(Name.Contains("pause"))Code+=TEXT("act('P');");
                if(Name.Contains("early"))Code+=TEXT("act('P');act('sessionFinish');run(.35,0);");
                if(Name.Contains("rear"))Code+=TEXT("const b=r.cars.at(-1);b.q.phase='hot';b.q.invalid='';b.s=r.me.s-92;b.v=83;r.qual.trafficAt=-1;run(.025,.2);");
                if(Name.Contains("nonclosing"))Code+=TEXT("act('T');act('8');const b=r.cars.at(-1);b.q.phase='hot';b.q.invalid='';b.s=r.me.s-92;b.v=54;r.qual.trafficAt=-1;run(.025,.2);");
                if(Name.Contains("ahead"))Code+=TEXT("const f=r.cars.at(-1);f.s=r.me.s+82;f.v=34;f.q.phase='cool';r.qual.trafficAt=-1;run(.025,.5);");
            }
        }else if(Name.StartsWith("flow260")||Name.StartsWith("rimflow260")){
            const bool Rim=Name.StartsWith("rim"),Night=Name.Contains("night");
            G920.Connected=G920.Armed=Rim;
            Code+=FString::Printf(TEXT("init({mode:'race',introVersion:1,quality:2,controls:{mode:'%s'},options:{track:'%s',vehicle:'%s',opponents:11,laps:6,level:'pro',weather:'%s',pattern:'shower',light:'%s',compound:'%s',tuning:{sim:true}}});"),
                Rim?TEXT("wheel"):TEXT("keyboard"),Name.Contains("sarthe")?TEXT("sarthe"):TEXT("spa"),Name.Contains("sarthe")?TEXT("499p"):TEXT("ferrari"),
                Night?TEXT("drizzle"):TEXT("clear"),Night?TEXT("night"):TEXT("day"),Night?TEXT("inter"):TEXT("soft"));
            if(Name.Contains("event")||Name.Contains("general")||Name.Contains("shows")||Name.Contains("modes")||Name.Contains("qual")||Name.Contains("practice")||Name.Contains("start")||Name.Contains("setup"))
                Code+=TEXT("act('prepare');");
            if(Name.Contains("shows"))Code+=TEXT("act('shows');");
            if(Name.Contains("settings")||Name.Contains("general")||Name.Contains("display")||Name.Contains("more")||Name.Contains("quit")||Name.Contains("music")||Name.Contains("controls"))Code+=TEXT("act('settings');");
            if(Name.Contains("display"))Code+=TEXT("act('display');");
            if(Name.Contains("more")||Name.Contains("quit"))Code+=TEXT("act('more');");
            if(Name.Contains("modes")||Name.Contains("qual")||Name.Contains("practice")||Name.Contains("start")){
                Code+=TEXT("act('modes');");
                if(Name.Contains("qual"))Code+=TEXT("act('choose:qualifying');");
                if(Name.Contains("practice"))Code+=TEXT("act('choose:practice');");
                if(Name.Contains("full"))Code+=TEXT("act('duration:1');");
                if(Name.Contains("start"))Code+=TEXT("act('start');run(.25,0);");
            }
            if(Name.Contains("setup"))Code+=TEXT("act('G');");
            if(Name.Contains("garage"))Code+=TEXT("act('J');");
            if(Name.Contains("circuit"))Code+=TEXT("act('K');");
            if(Name.Contains("guard"))Code+=TEXT("act('W');act('N');act('start');");
        }else if(Name.StartsWith("week250")||Name.StartsWith("rim250")||Name.StartsWith("audioteam250")||Name.StartsWith("filmteam250")){
            const bool Wheel=Name.StartsWith("rim"),Audio=Name.StartsWith("audio"),Movie=Name.StartsWith("film");
            const bool Clear=Name.Contains("dry"),Heavy=Name.Contains("heavy"),Tires=Name.Contains("tyres");
            const bool Solo=Name.Contains("solo"),Timed=Name.Contains("practice"),Plan=Name.Contains("plan");
            const auto WMode=Name.Contains("fixed")||Tires?TEXT("drizzle"):Clear?TEXT("clear"):TEXT("dynamic");
            G920.Connected=G920.Armed=Wheel;
            // Stable visual test fixture, normal gameplay gets an independent
            // draw. The runtime RNG is restored immediately after setup.
            Code+=FString::Printf(TEXT("const random=Math.random;Math.random=()=>%.4f;init({introVersion:1,mode:'%s',quality:1,cam:%d,controls:{mode:'%s'},options:{track:'spa',vehicle:'ferrari',opponents:%d,laps:10,level:'pro',light:'%s',weather:'%s',pattern:'%s',compound:'%s',manual:false,wear:true,tuning:{sim:true}}});Math.random=random;"),
              Name.Contains("wet")?.8893:.3821,Solo?TEXT("time"):Timed?TEXT("practice"):TEXT("race"),int(Name.Contains("seat")),Wheel?TEXT("wheel"):TEXT("keyboard"),Plan?3:2,
              Name.Contains("day")?TEXT("day"):TEXT("night"),WMode,Name.Contains("random")?TEXT("random"):TEXT("front"),Heavy?TEXT("inter"):TEXT("medium"));
            if(Name.Contains("setup")||Name.Contains("weather")&&!Audio&&!Movie||Solo||Timed){
                Code+=TEXT("act('G');");
                if(Name.Contains("weather"))Code+=TEXT("act('pattern:random');");
                else if(Solo||Timed)Code+=TEXT("act('light:night');");
                else Code+=TEXT("act('difficulty:ace');");
            }else if(!Name.Contains("grid")&&!Name.Contains("more")&&!Name.Contains("confirm")){
                Code+=TEXT("r.state='running';r.count=0;r.time=112;r.laps=[{time:111.92,sectors:[37,69,111.92]}];r.lapStart=111.92;r.cars.forEach((c,i)=>{Object.assign(c,{s:7004+[1541,1634,1450,1611][i],x:0,aim:0,v:59,lastLap:[111.92,113.25,110.67,112.42][i],lapMark:1,gear:5,rpm:9100});if(c.rig){c.rig.ratio=5;c.rig.rpm=9100;}});");
                // Keep the clocks and distance in the visual fixtures aligned
                // with a plausible flying lap before the weather call.
                if(!Audio)Code+=TEXT("r.time=138.46;");
                if(Heavy){
                    Code+=TEXT("r.time=.604*r.climate.duration;");
                    if(!Audio)Code+=TEXT("r.lapStart=r.time-27.6;r.laps=Array.from({length:6},()=>({time:111.92,sectors:[37,69,111.92]}));r.cars.forEach(c=>{c.s+=5*7004;c.lapMark=6;});");
                }
                if(Name.Contains("later"))Code+=TEXT("r.time=0;r.laps=[];r.lapStart=0;r.cars.forEach(c=>{c.s-=7004;c.lapMark=0;c.lastLap=0;});");
                Code+=TEXT("r.step({gas:.41,steer:0,brake:0});");
                if(Tires)Code+=TEXT("r.me.damage.nose=.11;r.me.wheels[0].wear=.41;");
                if(Plan)Code+=TEXT("r.me.wheels.forEach(w=>w.wear=.487);");
                if(!Audio&&!Movie){
                    Code+=TEXT("act('T');");
                    if(Plan)Code+=TEXT("act('4');");
                    else if(Tires)Code+=TEXT("act('1');");
                    else if(Name.Contains("gap"))Code+=TEXT("act('2');");
                    else if(Name.Contains("call"))Code+=TEXT("act('7');");
                }
                if(Audio||Movie){Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();}
                if(Movie){
                    IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
                    Sound.OutputTap.Reset();Test.MovieFrames=780;
                }
            }
        }else if(Name.StartsWith("night250_")||Name.StartsWith("filmnight250")){
            const bool Oval=Name.Contains("oval"),Endurance=Name.Contains("499p"),RoadCar=Name.Contains("gt86");
            const bool Rain=Name.Contains("rain"),Movie=Name.StartsWith("film");
            const TCHAR* Track=Endurance?TEXT("sarthe"):Oval?TEXT("daytona"):TEXT("spa");
            const TCHAR* VehicleId=Endurance?TEXT("499p"):Oval?TEXT("mustang"):RoadCar?TEXT("gt86"):TEXT("ferrari");
            const int View=Name.Contains("seat")?1:Name.Contains("wheel")?4:0;
            const int Quality=Name.Contains("lumen")?3:Name.Contains("low")?0:2;
            const auto Lighting=Name.EndsWith("_day")?TEXT("day"):Name.EndsWith("_sunset")?TEXT("sunset"):TEXT("night");
            Code+=FString::Printf(TEXT("init({mode:'race',introVersion:1,cam:%d,quality:%d,options:{track:'%s',vehicle:'%s',weather:'%s',light:'%s',compound:'%s',level:'pro',opponents:%d,manual:false,laps:4,line:'corners',tuning:{sim:true}}});"),
                View,Quality,Track,VehicleId,Rain?TEXT("rain"):Name.Contains("cloud")?TEXT("overcast"):TEXT("clear"),Lighting,
                Rain?TEXT("wet"):TEXT("medium"),Name.Contains("solo")?0:5);
            if(Name.EndsWith("grid")){ /* keep the lobby */ }
            else if(Name.Contains("pit")){
                Code+=TEXT("r.state='running';r.time=99;r.count=0;r.me.s=6610;r.me.v=31;r.togglePit();for(let j=0;j<6500&&r.me.pit.stage!=='box';j++)r.step({gas:1,steer:0,brake:0});run(.38,0);");
            }else{
                const double Place=Name.Contains("t1")?211.:Name.Contains("hill")?645.:Name.Contains("forest")?3042.:Name.Contains("fast")?1366.:Endurance?3780.:Oval?657.:RoadCar?1460.:12.;
                Code+=FString::Printf(TEXT("r.state='running';r.time=17;r.count=0;r.cars.forEach((c,i)=>{Object.assign(c,{s:%.2f+i*26,x:!i?0:i%%2?-1.6:1.9,aim:0,v:%d,gear:4,rpm:6600});if(c.rig){c.rig.ratio=4;c.rig.rpm=6600;}});run(.28,.67);"),
                    Place,RoadCar?44:Oval?68:Name.Contains("t1")?19:54);
                if(Movie){
                    Code+=TEXT("const advance=r.step.bind(r);r.step=function(input){return advance({...r.robot(r.me,1/120),steer:0})};");
                    IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
                    Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Test.MovieFrames=420;
                }
            }
        }else if(Name.StartsWith("rad240")||Name.StartsWith("rim240rad")||Name.StartsWith("audioradar")||Name=="filmradar240"){
            const bool Wheel=Name.StartsWith("rim"),Stop=Name.Contains("stop")||Name.Contains("damp"),Front=Name.Contains("front");
            const bool Menu=Name.Contains("menu")||Name.Contains("rim240rad")||(Name.StartsWith("audioradar")&&!Name.Contains("auto"));
            G920.Connected=G920.Armed=Wheel;
            const double Seconds=Name.Contains("damp")?112.:Stop?66.:Front?107.:Name.Contains("auto")?0.:2.;
            Code+=FString::Printf(TEXT("init({mode:'practice',introVersion:1,quality:1,controls:{mode:'%s'},options:{manual:false,vehicle:'ferrari',track:'spa',weather:'dynamic',pattern:'%s',compound:'%s',minutes:5,wear:false,line:'corners'}});r.state='running';r.count=0;r.time=%.3f;r.me.s=1520;r.me.x=r.me.aim=0;r.step({gas:0,brake:1,steer:0});"),
                Wheel?TEXT("wheel"):TEXT("keyboard"),Stop?TEXT("clearing"):Front?TEXT("front"):TEXT("shower"),Stop?TEXT("wet"):TEXT("medium"),Seconds);
            if(Menu)Code+=TEXT("act('T');");
            if(Name.StartsWith("audio")){Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();}
            if(Name=="filmradar240"){
                IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
                Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Test.MovieFrames=573;
                // This recording uses the classic powertrain. Only the optional
                // simulation powertrain owns a second gearbox state.
                Code+=TEXT("Object.assign(r.me,{v:46,gear:4});if(r.me.rig)r.me.rig.ratio=4;act('T');");
            }
        }else if(Name.StartsWith("quit240")||Name.StartsWith("rim240quit")){
            const bool Wheel=Name.StartsWith("rim");
            G920.Connected=G920.Armed=Wheel;
            Code+=FString::Printf(TEXT("init({introVersion:%d,controls:{mode:'%s'},options:{vehicle:'gt86',manual:true}},true);"),Name.Contains("first")?0:1,Wheel?TEXT("wheel"):TEXT("keyboard"));
        }else if(Name.StartsWith("view240_")||Name=="filmview240"){
            const bool Wet=Name.EndsWith("_wet");
            FString Id=Name=="filmview240"?"gt86":Name.Mid(8);
            Id.RemoveFromEnd("_wet");
            if(!Vehicle(Id)){Failure=TEXT("Unknown test car");return;}
            Code+=FString::Printf(TEXT("init({introVersion:1,mode:'time',quality:2,cam:1,options:{vehicle:'%s',weather:'%s',compound:'%s',manual:false,track:'spa',wear:false,line:'all',tuning:{sim:true}}});r.state='running';r.time=21;r.count=0;Object.assign(r.me,{s:1484,v:49,gear:4,rpm:5600});r.me.rig.ratio=4;r.me.rig.rpm=5600;run(.38,.5);"),*Id,Wet?TEXT("rain"):TEXT("clear"),Wet?TEXT("wet"):TEXT("medium"));
            if(Name=="filmview240"){
                IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);
                Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();Test.MovieFrames=405;
            }
        }else if(Name.StartsWith("lamp240_")||Name.StartsWith("audiolimit_")||Name=="filmlimit240"){
            const bool Audio=Name.StartsWith("audio"),Movie=Name=="filmlimit240";
            FString Id=Movie?"gt86":Name.Mid(Audio?11:8);
            const bool Cold=Id.EndsWith("_shift")||Id.EndsWith("_blink"),Dim=Id.EndsWith("_dark")||Id.EndsWith("_blink");
            for(const TCHAR* EndKey:{TEXT("_shift"),TEXT("_blink"),TEXT("_dark"),TEXT("_full")})Id.RemoveFromEnd(EndKey);
            const auto Spec=Vehicle(Id);
            if(!Spec){Failure=TEXT("Unknown limiter test vehicle");return;}
            const double Ratio=Movie||Audio?.78:Cold?.964:1.;
            const double Km=Num(Spec,"redline");
            const auto& Speeds=Arr(Spec,"gears");
            const int Gear=Movie||Audio?1:3;
            Code+=FString::Printf(TEXT("init({mode:'time',introVersion:1,quality:1,cam:1,options:{vehicle:'%s',track:'spa',manual:false,line:'all',tuning:{sim:true,shift:true}}});r.state='running';r.time=%.3f;r.count=0;const c=r.me;Object.assign(c,{s:1470,x:0,aim:0,v:%.7f,gear:%d,rpm:%.2f,gas:1});c.rig.ratio=c.gear;c.rig.rpm=c.rpm;c.rig.pedal=1;"),
                *Id,Dim?(Cold?20.35:20.15):20.035,Ratio*D(Speeds,Gear-1)/3.6,Gear,Km*Ratio);
            if(Audio||Movie){Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();}
            if(Movie){IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);Test.MovieFrames=360;}
        }else if(Name.StartsWith("bay240")||Name.StartsWith("filmbay240")){
            const bool Movie=Name.StartsWith("film"),Slot=Name.Contains("seat"),Late=Name.Contains("late");
            if(Movie){
                IFileManager::Get().MakeDirectory(*(Test.Output/Name),true);Sound.OutputTap.Reset();
                Sound.VoiceIndex=Sound.Speech.Num();Test.MovieFrames=Slot?720:Late?772:680;
            }
            Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,mode:'race',cam:%d,controls:{mode:'wheel',wheel:{manual:true}},options:{vehicle:'ferrari',track:'spa',laps:4,opponents:0,manual:true,wear:false,tuning:{sim:true}}});r.state='running';r.time=91;r.count=0;const c=r.me;Object.assign(c,{s:6652,v:17,x:5.65,aim:5.65,angle:.13,handwheel:1.2});r.cycleTyre();if(!%d)c.pit.planned=true;run(.1,0);if(!c.pit.stage)throw Error('no pit lane entry');const stopAt=(delta)=>{for(let j=0;j<12000&&c.pit.stop-c.s>delta;j++)r.step({gas:0,brake:0,steer:0})};"),int(Slot),int(Late));
            G920.Connected=G920.Armed=true;G920.Turn=.29;
            if(Movie)Code+=TEXT("stopAt(39);");
            else if(Name.EndsWith("join"))Code+=TEXT("run(.38);");
            else if(Name.EndsWith("turn"))Code+=TEXT("stopAt(8.);");
            else if(Name.EndsWith("run"))Code+=TEXT("stopAt(19.);");
            else if(Name.EndsWith("reach"))Code+=TEXT("stopAt(3.);");
            else{
                const double When=Name.EndsWith("late")?.27:Name.EndsWith("pickup")?2.19:Name.EndsWith("out")?3.12:Name.EndsWith("seat")?1.04:.11;
                Code+=FString::Printf(TEXT("stopAt(.011);run(%.4f,0);"),When);
            }
        }else if(Name.StartsWith("force23")||Name.StartsWith("rimforce")){
            const bool Rim=Name.StartsWith("rimforce"),Rain=Name.Contains("wet");
            const bool GT=Name=="force23road",Seat=Name.EndsWith("seat")||Name.EndsWith("wetin");
            const bool Raw=Name.EndsWith("spin"),Legacy=Name.EndsWith("classic");
            G920.Connected=G920.Armed=Rim;
            Code+=FString::Printf(TEXT("init({mode:'time',quality:1,cam:%d,introVersion:1,controls:{mode:'%s',wheel:{manual:false}},options:{track:'spa',vehicle:'%s',manual:false,wear:false,weather:'%s',compound:'%s',line:'all',tuning:{sim:%s,tc:%s}}});"),
                int(Seat),Rim?TEXT("wheel"):TEXT("keyboard"),GT?TEXT("499p"):TEXT("ferrari"),Rain?TEXT("rain"):TEXT("clear"),Rain?TEXT("wet"):TEXT("soft"),Legacy?TEXT("false"):TEXT("true"),Raw?TEXT("false"):TEXT("true"));
            if(Name.EndsWith("setup")||GT){
                Code+=TEXT("act('G');act('Y');act('Up');act('Right');");
            }else if(!Name.EndsWith("grid")&&!Legacy){
                Code+=TEXT("const c=r.me;r.state='running';r.time=15;r.count=0;const set=(s,speed,g,temp=88)=>{Object.assign(c,{s,v:speed/3.6,x:0,aim:0,gear:g,rpm:11000});c.rig.ratio=g;c.rig.rpm=c.rpm;c.wheels.forEach(w=>w.temp=temp)};");
                if(Name=="rimforcebraking"||Name=="rimforcepower"||Name=="rimforcelock"){
                    if(Name=="rimforcebraking")Code+=TEXT("set(1640,260,7);c.power=.32;for(let j=0;j<58;j++)r.step({steer:0,gas:0,brake:.74});");
                    if(Name=="rimforcepower")Code+=TEXT("set(1640,195,4);c.power=.8;for(let j=0;j<76;j++)r.step({steer:0,gas:1,boost:true,brake:0});");
                    if(Name=="rimforcelock")Code+=TEXT("set(1640,127,2);c.power=.95;c.rig.abs=false;for(let j=0;j<59;j++)r.step({steer:0,gas:0,brake:1});");
                }else if(Name=="force23exit"||Raw){
                    Code+=TEXT("set(150,65,1);for(let j=0;j<1200&&c.s<260;j++)r.step({gas:c.s<239?.184:Math.min(1,.184+(c.s-239)*.034),boost:c.s>238,steer:0,brake:0});");
                }else if(Name=="force23hill"||Name=="rimforcehill"){
                    Code+=TEXT("set(280,80,1);for(let j=0;j<2400&&c.s<1002;j++)r.step({gas:1,boost:true,brake:0,steer:0});");
                }else if(Name=="force23brake"){
                    Code+=TEXT("set(68,285,7);for(let j=0;j<50;j++)r.step({brake:.12+.88*(c.v*3.6/285)**2,steer:0,gas:0});");
                }else{
                    if(Name=="force23wing")Code+=TEXT("c.damage.front=.74;");
                    Code+=FString::Printf(TEXT("const v=%d;set(3495,v,%d,%d);for(let j=0;j<720&&c.s<3655;j++)r.step({gas:Math.max(0,Math.min(1,.63+(v/3.6-c.v)*.4)),steer:0,brake:0});"),Rain?184:Name=="force23wing"?182:265,Rain||Name=="force23wing"?4:6,Rain?66:88);
                }
                if(Name!="force23off")Code+=TEXT("act('H');");
            }
        }else if(Name.StartsWith("acad")||Name.StartsWith("rimacd")){
            const bool Closed=Name=="acadgt",Wheel=Name.StartsWith("rimacd");
            G920.Connected=G920.Armed=Wheel;
            const int Chapter=Name.EndsWith("grip")?1:Name.EndsWith("ers")?2:Name.EndsWith("aero")?3:Name.EndsWith("tow")?4:
                Name.EndsWith("damage")?5:Name.EndsWith("data")?6:Name.EndsWith("radio")?7:Name.EndsWith("weather")?8:
                Name.EndsWith("pit")?9:Name=="acadfilm"?2:Name.EndsWith("nodes")||Closed?4:0;
            Code+=FString::Printf(TEXT("init({quality:2,introVersion:1,mode:'practice',cam:1,completed:['sight','grip'],options:{vehicle:'%s',track:'%s',minutes:15,opponents:4,weather:'overcast',tuning:{sim:true,shift:true}}});%sact('U');act('K');act('chapter:%d');"),
                Closed?TEXT("499p"):TEXT("ferrari"),Closed?TEXT("sarthe"):TEXT("spa"),Wheel?TEXT("act('control:wheel');"):TEXT(""),Chapter);
            if(Name=="acadfilm")Code+=TEXT("act('watch');run(.34);");
            else if(!Name.EndsWith("nodes")&&!Closed){
                Code+=TEXT("act('handsOn');const advance=(actions,dt,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));");
                if(Name=="acadgrip")Code+=TEXT("advance([],.18,{brake:.83});advance([],.18,{brake:.84});");
                if(Name.EndsWith("ers"))Code+=TEXT("advance([],.19,{gas:1,boost:true});advance([],.19,{gas:1,boost:true});");
                if(Name=="acadaero")Code+=TEXT("advance(['H'],.18,{gas:1});advance([],.14,{gas:1});");
                if(Name=="acadtow")Code+=TEXT("advance([],.18,{gas:.85});advance([],.14,{gas:.83});");
                if(Name=="acaddamage"||Name.EndsWith("radio"))Code+=TEXT("advance(['T'],.12);");
                if(Name=="acaddata")Code+=TEXT("advance(['H'],.15);");
                if(Name=="acadweather")Code+=TEXT("advance(['V'],.13);");
                if(Name=="acadpit")Code+=TEXT("advance(['V','B'],.2,{gas:.7});for(let i=0;i<320&&r.me.pit.stage!=='box';i++)advance([],.2,{gas:.74});");
                if(Name.EndsWith("done"))Code+=TEXT("advance(['C'],.1);");
                if(Name=="acadpause")Code+=TEXT("act('P');");
            }
        }else if(Name.StartsWith("stint")||Name.StartsWith("rimstint")){
            const bool Wheel=Name.StartsWith("rim");
            G920.Connected=G920.Armed=Wheel;
            Code+=TEXT("init({introVersion:1,mode:'practice',quality:2,options:{minutes:5,track:'daytona',vehicle:'mustang',number:22,manual:false,weather:'dynamic',pattern:'clearing',tuning:{sim:true}}});");
            if(Wheel)Code+=TEXT("act('control:wheel');");
            if(Name.Contains("setup"))Code+=TEXT("act('G');");
            else if(!Name.Contains("grid")){
                Code+=TEXT("r.state='running';r.count=0;r.time=278.15;r.lapStart=242;r.me.s=4*4023+2271;r.me.v=57;r.me.rig.ratio=4;r.sectors=[21.452];r.laps=[65.011,59.992,58.734,58.263].map(time=>({time,sectors:[time*.344,time*.64,time]}));r.me.lastLap=58.263;run(.08,.71);");
                if(Name.Contains("pause"))Code+=TEXT("act('P');");
                if(Name.Contains("table"))Code+=TEXT("act('Tab');");
                if(Name.Contains("done"))Code+=TEXT("r.time=299.995;run(.06);");
                if(Name.Contains("zero"))Code+=TEXT("r.laps=[];r.time=299.995;r.me.s=2341;r.lapStart=0;run(.06);");
            }
        }else if(Name.StartsWith("fault")){
            const bool Front=Name=="faultchip"||Name=="faultbare";
            Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,options:{opponents:1,laps:4,track:'spa',manual:false,wear:false,tuning:{sim:true}}});r.time=69;r.state='running';r.count=0;const c=r.me,o=r.cars[1];Object.assign(c,{s:1635,v:48,x:0,aim:0,gear:4});c.rig.ratio=4;Object.assign(o,{s:c.s+%d,v:%d,x:0,aim:0});r.collide(c,o);o.s=c.s+220;o.v=64;"),
                Front?5:-5,Front?22:72);
            if(Front){
                Code+=TEXT("run(.187,.12);");
                if(Name=="faultbare")Code+=TEXT("c.shatter=o.shatter=null;");
            }else if(Name=="faultrear")Code+=TEXT("run(.145,.52);");
            else if(Name=="faultservice"){
                Code+=TEXT("c.s=6602;c.v=27;c.x=c.aim=1.5;c.damage.front=.6;c.damage.nose=.09;act('B');for(let j=0;j<6800&&c.pit.stage!=='box';j++)r.step({gas:.68,steer:0,brake:0});run(12.11,.12);");
            }else{
                Code+=TEXT("c.shatter=o.shatter=null;c.mechanical.temp=127.;run(.22);");
                if(Name=="faulthot")Code+=TEXT("act('H');");
                if(Name=="faultstop"||Name=="faultdnf")Code+=TEXT("c.mechanical.temp=134;c.mechanical.stress=.99999;run(.69,1);");
                if(Name=="faultdnf")Code+=TEXT("run(5);");
            }
        }else if(Name.StartsWith("rig210")){
            Code+=TEXT("init({quality:2,introVersion:1,options:{vehicle:'ferrari',manual:true,opponents:0,tuning:{sim:true,trim:2,balance:1,spring:-1,frontP:2,rearP:-2}}});");
            if(Name.Contains("setup"))Code+=TEXT("act('G');act('Y');act('tune:10:1');");
            else{
                Code+=TEXT("r.state='running';r.time=56;r.count=0;Object.assign(r.me,{s:1443,v:75,aim:0,x:0});r.me.rig.ratio=6;for(let j=0;j<100;j++)r.step({gas:0,brake:.73,steer:.054});act('H');");
                if(Name.Contains("seat"))Code+=TEXT("act('C');");
            }
        }else if(Name.StartsWith("stands")||Name.StartsWith("post")||Name.StartsWith("paddock")||Name.StartsWith("club")||Name.StartsWith("faneye")){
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
                Code+=TEXT("act('prepare');act('modes');act('start');run(5.55);");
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
            if(Name=="drizzlerace")Code+=TEXT("act('prepare');act('modes');act('start');run(6.01);");
            if(Name=="drizzlecab")Code+=TEXT("act('C');act('prepare');act('modes');act('start');run(5.47);");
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
            if(Name=="filmlearn"){
                Code+=TEXT("init({quality:2,mode:'practice',introVersion:1,cam:1,completed:['sight','grip'],options:{minutes:15,manual:false,vehicle:'ferrari',tuning:{sim:true}}});");
                Test.MovieFrames=780;
            }else if(Name=="filmtrial"){
                Code+=TEXT("init({quality:2,mode:'race',introVersion:1,music:{menu:{on:true,song:'parade',volume:38}},options:{track:'daytona',vehicle:'mustang',number:22,manual:false,weather:'clear',tuning:{sim:true}}});");
                Test.MovieFrames=660;
            }else if(Name=="filmheat"||Name=="filmrepair"){
                Code+=TEXT("init({introVersion:1,quality:2,options:{opponents:1,laps:4,track:'spa',manual:false,wear:false,tuning:{sim:true}}});r.time=69;r.state='running';r.count=0;const c=r.me,o=r.cars[1];Object.assign(c,{s:1635,v:48,x:0,aim:0,gear:4});c.rig.ratio=4;Object.assign(o,{s:c.s-5,v:72,x:0,aim:0});r.collide(c,o);o.s=c.s+220;o.v=64;c.shatter=o.shatter=null;");
                if(Name=="filmheat"){
                    Code+=TEXT("c.mechanical.temp=128.3;act('H');");
                    Test.MovieFrames=360;
                }else{
                    Code+=TEXT("c.s=6602;c.v=27;c.x=c.aim=1.5;c.damage.front=.6;c.damage.nose=.09;act('B');for(let j=0;j<6800&&c.pit.stage!=='box';j++)r.step({gas:.68,steer:0,brake:0});if(c.pit.stage!=='box'||!c.pit.cooling)throw Error('Service clock');");
                    Test.MovieFrames=1014;
                }
            }else if(Name.StartsWith("filmchassis")){
                const bool GT=Name=="filmchassisgt";
                if(Name=="filmchassisboard"){
                    Code+=TEXT("init({quality:2,introVersion:1,music:{menu:{on:true,song:'parade',volume:44}},options:{tuning:{sim:true}}});act('G');act('Y');");
                    Test.MovieFrames=360;
                }else{
                    Code+=FString::Printf(TEXT("init({mode:'time',quality:2,introVersion:1,cam:%d,music:{race:{on:true,song:'arc',volume:26}},options:{track:'%s',manual:false,weather:'%s',compound:'%s',vehicle:'%s',tuning:{sim:true,spring:%d}}});r.state='running';r.time=24;r.count=0;Object.assign(r.me,{v:%d,s:%d,aim:0,x:0});r.me.rig.ratio=%d;act('H');"),
                        GT?0:1,GT?TEXT("sarthe"):TEXT("spa"),GT?TEXT("drizzle"):TEXT("clear"),GT?TEXT("inter"):TEXT("medium"),GT?TEXT("499p"):TEXT("ferrari"),GT?-1:0,GT?51:63,GT?2250:1475,GT?4:5);
                    Test.MovieFrames=480;
                }
            }else if(Name=="filmradiolobby"){
                Code+=TEXT("init({quality:2,introVersion:1,music:{menu:{on:true,song:'parade',volume:47}}});");
                Test.MovieFrames=420;
            }else if(Name=="filmradiorun"||Name=="filmradiovoice"){
                const bool Call=Name=="filmradiovoice";
                Test.MovieFrames=Call?720:480;
                Code+=FString::Printf(TEXT("init({introVersion:1,quality:2,cam:%d,music:{race:{on:true,song:'%s',volume:39}},options:{opponents:%d,laps:3,manual:false,light:'%s',weather:'%s'}});act('prepare');act('modes');act('start');run(4.69);"),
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
                else Code+=TEXT("act('prepare');act('modes');act('start');run(3.1);");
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
                Code+=TEXT("init({quality:2,cam:1,options:{weather:'rain',compound:'wet',manual:false,vehicle:'499p',number:51,opponents:5}});act('prepare');act('modes');act('start');run(3.2);");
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
                Test.MovieFrames=275;Code+=TEXT("init({options:{weather:'rain',compound:'wet',manual:false,opponents:8}});act('prepare');act('modes');act('start');run(3.15);");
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
        else if(Name=="audiolesson")Code+=TEXT("init({quality:1,introVersion:1,options:{manual:false,vehicle:'ferrari',opponents:0}});");
        else if(Name.StartsWith("audiopatch")){
            const double Across=Name=="audiopatchleft"?-7.61:Name=="audiopatchright"?7.61:0.;
            Code+=FString::Printf(TEXT("init({mode:'time',options:{manual:true}});r.state='running';r.count=0;r.time=10;Object.assign(r.me,{s:1640,x:%.3f,v:42,gear:4,rpm:7500});run(.01,0);"),Across);
        }else if(Name=="audiorestart"||Name.StartsWith("audiocall")){
            Code+=TEXT("init({options:{opponents:2,manual:false,laps:4}});r.state='running';r.count=0;r.time=125;r.laps=[{time:105,sectors:[33,75,105]}];r.lapStart=105;r.rank=2;r.cars.forEach((c,i)=>Object.assign(c,{s:8620+[0,68,-112][i],v:65,gear:6,rpm:8960,lastLap:[105.312,106.812,104.109][i],lapMark:1}));");
        }
        else if(Name=="audiojack")Code+=SetUpService;
        else if(Name=="audiogrid")Code+=TEXT("init({options:{vehicle:'ferrari',opponents:8,manual:false}});act('prepare');act('modes');act('start');");
        else if(Name.StartsWith("audiotach")){
            const double Rate=Name.Contains("low")?.43:Name.Contains("mid")?.67:.91;
            Code+=FString::Printf(TEXT("init({mode:'time',options:{manual:false}});r.state='running';r.time=15;r.count=0;const spec=apex.spec(r.me),ratio=%f;r.me.gear=4;r.me.v=spec.gears[3]*ratio/3.6;r.me.rpm=spec.redline*ratio;r.me.gas=.73;"),Rate);
        }
        else if(Name.StartsWith("audio")){
            const auto Key=Name=="audiorain499"?"499p":Name=="audio4"?"s2000":Name=="audio8"?"mustang":Name=="audio12"?"laferrari":"ferrari";
            Code+=FString::Printf(TEXT("init({mode:'time',options:{manual:false,vehicle:'%s',track:'daytona',weather:'%s'}});act('prepare');act('modes');act('start');"),*FString(Key),Name.Contains("rain")?TEXT("rain"):TEXT("clear"));
        }
        else if(Name=="wiperside"||Name=="bladestart"||Name=="bladestop"||Name=="wheel"||Name=="wheelrain"||Name=="tyreslow"||Name=="topcam"||Name=="toprace"||Name=="wiper"){
            if(Name=="wiperside")Code+=TEXT("init({cam:1,options:{vehicle:'gt3rs',compound:'wet',weather:'rain'}});act('prepare');act('modes');act('start');run(5.48);");
            if(Name=="bladestart"||Name=="bladestop"){
                Code+=TEXT("init({cam:1,options:{compound:'wet',weather:'rain',vehicle:'499p'}});act('prepare');act('modes');act('start');");
                Code+=Name=="bladestart"?TEXT("run(5.83);"):TEXT("run(6.317);");
            }
            if(Name=="wheel")Code+=TEXT("init({cam:4});act('O');act('I');run(13.1);");
            if(Name=="tyreslow")Code+=TEXT("init({cam:4,mode:'time'});act('prepare');act('modes');act('start');run(3.46);");
            if(Name=="wheelrain")Code+=TEXT("init({cam:4,options:{compound:'wet',weather:'rain'}});act('prepare');act('modes');act('start');run(5.94);");
            if(Name=="wiper")Code+=TEXT("init({cam:1,options:{compound:'wet',weather:'rain',vehicle:'499p'}});act('prepare');act('modes');act('start');run(5.77);");
            if(Name=="topcam")Code+=TEXT("init({cam:3});act('O');act('I');run(11.1);");
            if(Name=="toprace")Code+=TEXT("init({cam:3});act('prepare');act('modes');act('start');run(5.82);");
        }
        else if(Name=="sprayleft"||Name=="sprayright"){
            Code+=TEXT("init({mode:'time',options:{weather:'rain',compound:'wet'}});act('prepare');act('modes');act('start');run(3.15);r.me.v=56;r.me.gear=5;r.me.rpm=8220;r.me.wheels.forEach((w,k)=>w.water=k%2===");
            Code+=Name=="sprayleft"?TEXT("0 ? .94:0);"):TEXT("1 ? .94:0);");
        }
        else if(Name=="rain"||Name=="rainseat"||Name=="overcast"){
            Code+=FString::Printf(TEXT("init({cam:%d,options:{weather:'%s',compound:'%s',manual:false,opponents:8}});act('prepare');act('modes');act('start');run(5.6);"),Name=="rainseat"?1:0,Name=="overcast"?TEXT("overcast"):TEXT("rain"),Name=="overcast"?TEXT("medium"):TEXT("wet"));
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
        else if(Name=="rig")Code+=TEXT("init({options:{tuning:{sim:true,shift:true},manual:false}});act('prepare');act('modes');act('start');run(4.6);act('E');run(1.4);act('H');");
        else if(Name.StartsWith("diag499")){
            const int AtMetres=Name.Contains("sector5")?1836:Name.Contains("sector6")?3444:Name.Contains("sector7")?1290:Name.Contains("sector1")?2120:Name.Contains("sector3")?6280:Name.Contains("sector4")?280:5732;
            const TCHAR* LightMode=Name.Contains("day")?TEXT("day"):TEXT("sunset");
            Code+=FString::Printf(TEXT("init({quality:%d,mode:'race',cam:%d,controls:{mode:'wheel',wheel:{manual:true,shift:true}},options:{track:'spa',vehicle:'499p',light:'%s',pattern:'shower',level:'normal',laps:6,opponents:6,manual:true,weather:'dynamic',compound:'medium',tuning:{sim:false,shift:true},line:'all'}});r.state='running';r.count=0;r.time=1126;r.laps=[{time:164,sectors:[]},{time:193,sectors:[]},{time:192,sectors:[]},{time:214,sectors:[]},{time:172,sectors:[]}];r.lapStart=990;r.climate.tick=4504;r.cars.forEach((c,i)=>{Object.assign(c,{s:35020+%d+(i>1?820+i*30:i*60),x:0,v:66.3,rpm:6740,gear:5,lapMark:5});if(c.box)c.box.ratio=5;});r.step({gas:1,steer:0,brake:0});"),Name.Contains("hd")?1:2,Name.Contains("chase")?0:1,LightMode,AtMetres);
            G920.Connected=G920.Armed=true;
        }
        else if(Name.StartsWith("fulllapspa6")){
            G920.Connected=G920.Armed=true;
            const auto Weather=Name.Contains("clear")?TEXT("clear"):TEXT("dynamic");
            const auto Lighting=Name.Contains("day")?TEXT("day"):Name.Contains("night")?TEXT("night"):TEXT("auto");
            Code+=FString::Printf(TEXT(R"APEX(const cfg={mode:'race',introVersion:1,quality:%d,cam:%d,controls:{picked:true,mode:'wheel',wheel:{manual:true,shift:true,source:900,feedback:100,range:0,gain:100,dead:1}},options:{vehicle:'499p',number:51,track:'spa',manual:true,light:'%s',weather:'%s',pattern:'shower',line:'all',level:'normal',laps:6,opponents:6,wear:true,tow:true,dirty:true,damage:true,compound:'medium',tuning:{sim:false,shift:true}}};
delete r.step;init(cfg);r.start();
const tickDriver=r.step.bind(r),v=apex.spec(r.me);
r.step=function(input){
 const c=r.me;
 if(r.state!=='running'||c.pit.stage)return tickDriver({...input,steer:0});
 if(c.pit.weatherChoice&&!c.pit.planned&&c.pit.cancelled!==Math.floor(c.s/7004))r.togglePit();
 if(c.box){
   const n=c.box.ratio,kmh=c.v*3.6;
   if(n<v.gears.length&&kmh>=v.gears[n-1]*.973)act('E');
   else if(n>1&&kmh<v.gears[n-2]*.8)act('Z');
 }
 const cmd=r.robot(c,1/120);
 r.options.manual=false;
 const result=tickDriver({...input,...cmd,steer:0,handwheel:c.angle*6.8});
 r.options.manual=true;
 return result;
};)APEX"),Name.Contains("hd")?1:2,Name.Contains("chase")?0:1,Lighting,Weather);
            if(Name.Contains("tail"))Code+=TEXT("run(709,1);");
            Test.Trace=TEXT("frame,time,s,kmh,lap,delta,wall,sim,scene,wetfx,mix,game,render,rhi,gpu,rain,wet,mean,cloud,dusk,field,pits,working,private,avail,gear,waterTick,x,y,z\n");
            Test.Trace.Reserve(28*1024*1024);
            Test.Report.Reserve(32768);
        }
        else if(Name.StartsWith("fulllapgrid23")){
            // Stress the shipping renderer with all 12 contact solvers. Only
            // this offline test uses an AI to press the player's pedals.
            const bool Wet=Name.Contains("rain");
            Code+=FString::Printf(TEXT("delete r.step;init({mode:'race',introVersion:1,quality:1,options:{track:'spa',vehicle:'ferrari',tuning:{sim:true},opponents:11,level:'ace',manual:false,light:'%s',weather:'%s',compound:'%s',line:'corners',wear:true,damage:true,laps:1}});r.start();const advance=r.step.bind(r);r.step=function(input){return advance(r.state==='running'?{...r.robot(r.me,1/120),steer:0}:input)};run(2.65);act('H');"),Name.Contains("night")?TEXT("night"):TEXT("day"),Wet?TEXT("rain"):TEXT("clear"),Wet?TEXT("wet"):TEXT("soft"));
            Test.Trace=TEXT("frame,time,s,kmh,delta_ms,wall_ms,rain,water,x,y,z,fov\n");
        }
        else if(Name=="fulllapovalpractice"){
            Code+=TEXT("init({quality:1,mode:'practice',introVersion:1,options:{track:'daytona',vehicle:'mustang',number:22,minutes:5,manual:false,wear:true,tuning:{sim:true}}});r.start();run(2.65);");
            Test.Trace=TEXT("frame,time,s,kmh,delta_ms,wall_ms,rain,water,x,y,z,fov\n");
        }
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
            if(Name.StartsWith("motionrack")){
                G920.Connected=G920.Armed=true;
                Code+=FString::Printf(TEXT("init({introVersion:1,mode:'practice',quality:1,controls:{mode:'wheel',wheel:{manual:true,range:360,source:900,feedback:80}},options:{minutes:5,manual:true,track:'spa',weather:'%s',compound:'medium',tuning:{sim:true}}});r.state='running';r.time=60;r.count=0;Object.assign(r.me,{s:1640,v:86,x:0,aim:0,gear:7});r.me.rig.ratio=7;"),
                    Name.EndsWith("wet")?TEXT("rain"):TEXT("clear"));
            }
            else if(Name=="motionbank")Code+=TEXT("init({options:{track:'daytona',vehicle:'mustang'}});act('O');run(7);");
            else if(Name=="motionhill")Code+=TEXT("act('O');run(11);");
            else if(Name=="motionlive")Code+=TEXT("init({options:{opponents:11,manual:false}});act('prepare');act('modes');act('start');run(2.65);r.cars.forEach((c,i)=>{c.s=1430+i*11;c.v=87});");
            else Code+=TEXT("init({mode:'time',options:{manual:false}});act('prepare');act('modes');act('start');run(2.65);r.me.s=1450;r.me.v=90;r.time=19;");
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
        else if(Name.StartsWith("studio240_")||Name.StartsWith("show_")||Name.StartsWith("back_")||Name.StartsWith("drive_")||Name.StartsWith("park_")){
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
        else if(Name=="start")Code+=TEXT("act('prepare');act('modes');act('start');run(1.9);");
        else if(Name=="chase")Code+=TEXT("act('prepare');act('modes');act('start');run(5.1);");
        else if(Name=="tele")Code+=TEXT("act('prepare');act('modes');act('start');run(5.4);act('H');act('T');");
        else if(Name=="pause")Code+=TEXT("act('prepare');act('modes');act('start');run(5);act('P');");
        else if(Name=="cockpit")Code+=TEXT("act('C');act('prepare');act('modes');act('start');run(5.45);");
        else if(Name=="nose")Code+=TEXT("act('C');act('C');act('prepare');act('modes');act('start');run(5.5);");
        else if(Name=="star")Code+=TEXT("act('O');run(11.8);");
        else if(Name=="lesson")Code+=TEXT("act('L');act('lesson');");
        else if(Name=="c63")Code+=TEXT("init({cam:1,options:{vehicle:'c63',number:63}});act('L');run(3.8);");
        else if(Name=="flat"||Name=="timing"||Name=="blue"||Name=="forecast"||Name=="tr"){
            Code+=TEXT("act('prepare');act('modes');act('start');run(3);r.time=121.1;r.laps=[{time:107,sectors:[31,75,107]}];r.lapStart=107;r.cars.forEach((c,k)=>{c.s=7004+1320+(k-2)*57;c.v=48;c.gear=4;c.lastLap=107.1+k*.36-.75});");
            if(Name=="flat")Code+=TEXT("r.me.wheels[3].flat=true;r.me.wheels[3].wear=1;act('H');");
            if(Name=="timing")Code+=TEXT("act('rank');");
            if(Name=="tr")Code+=TEXT("act('5');");
            if(Name=="blue")Code+=TEXT("r.me.blue={id:1,number:81,gap:36};");
            if(Name=="forecast")Code+=TEXT("r.me.wheels[1].wear=.67;Object.assign(r.me.pit,{advised:1,riskWheel:1,planned:true,next:'hard'});");
        }
        else if(Name=="daytona")Code+=TEXT("init({options:{vehicle:'mustang',number:22,track:'daytona'}});act('O');run(13.5);");
        else if(Name=="sarthe")Code+=TEXT("init({options:{vehicle:'499p',number:51,track:'sarthe'}});act('O');run(155);");
        else if(Name=="pit")Code+=TEXT("act('prepare');act('modes');act('start');run(2.7);r.me.s=6601.98;r.time=130;r.me.v=29;r.togglePit();r.cycleTyre();for(let j=0;j<6200&&r.me.pit.stage!=='box';j++)r.step({gas:1,steer:0,brake:0});run(1.13);");
        else if(Name=="crash"||Name=="retired")Code+=TEXT("act('prepare');act('modes');act('start');run(6);r.me.damage.body=.97;run(.72);");
        else if(Name=="finish")Code+=TEXT("init({options:{laps:1,opponents:2}});act('prepare');act('modes');act('start');run(2.65);r.time=112;r.sectors=[34,78];r.cars.forEach((c,k)=>{c.s=7003-k*8;c.x=(k-1)*3;c.v=75});run(.2);");
        else if(Name.StartsWith("perf")||Test.ProfileFrame){
            const bool Wet=Name.Contains("rain"),Daytona=Name.Contains("oval");
            const int Q=Name.Contains("lumen")?3:Name.Contains("ultra")?2:Name.Contains("low")?0:1;
            Code+=FString::Printf(TEXT("init({quality:%d,options:{opponents:11,manual:false,weather:'%s',compound:'%s',track:'%s'}});act('prepare');act('modes');act('start');run(2.65);"),Q,Wet?TEXT("rain"):TEXT("clear"),Wet?TEXT("wet"):TEXT("medium"),Daytona?TEXT("daytona"):TEXT("spa"));
            Gas=1;
        }
        else if(Name=="lumen"||Name=="ultra"||Name=="dusk"||Name=="rainlum"||Name=="grass"||Name=="lumwood"||Name=="lumrain"){
            const bool Night=Name=="dusk",Rainy=Name=="rainlum"||Name=="lumrain";
            const int Quality=Name=="ultra"||Night||Name=="grass"?2:3;
            Code+=FString::Printf(TEXT("init({quality:%d,options:{light:'%s',weather:'%s',compound:'%s',manual:false}});"),Quality,Night?TEXT("sunset"):TEXT("day"),Rainy?TEXT("rain"):TEXT("clear"),Rainy?TEXT("wet"):TEXT("medium"));
            if(Name=="grass"||Name=="lumwood")Code+=TEXT("act('O');act('I');run(11.2);");
            else if(Name!="lumen"&&Name!="ultra")Code+=TEXT("act('prepare');act('modes');act('start');run(5.6);");
        }
        else if(Name=="beauty"){HideUI=true;Code+=TEXT("act('O');run(13.3);");}
        else if(Name=="wetest"){Code+=TEXT("init({options:{vehicle:'gt3rs'}});act('prepare');act('modes');act('start');run(6.0);");}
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
    if(Name.StartsWith("fulllapspa6")){
        const auto State=Str(F,"state");
        if(Test.Hold==54){
            const bool Good=Arr(F,"cars").Num()==7&&I(F,"laps")==6&&Str(Car,"vehicle")=="499p"&&
               Yes(Obj(F,"manualBox"),"shift")&&Str(Obj(F,"options"),"line")=="all"&&!G920.Device;
            Test.Report+=FString::Printf(TEXT("%s  six-lap start %s seat=%d quality=%d controls=%d\n"),
              Good?TEXT("PASS"):TEXT("FAIL"),*Name,I(F,"cam"),LastQuality,int(RimMode()));
        }
        if(Test.Hold>=58&&State=="running"){
            const auto Weather=Obj(F,"climate");
            const auto Pos=Cam->GetActorLocation();
            const int Lap=I(F,"lap");
            int Visible=0;
            for(const auto& R:Cars)if(R.Root&&!R.Root->IsHidden())Visible++;
            auto Ms=[](uint32 X){return double(FPlatformTime::ToMilliseconds(X));};
            if(Test.Hold%360==60||Test.SoakLap!=Lap){
                const auto Memory=FPlatformMemory::GetStats();
                Test.SoakWorking=Memory.UsedPhysical/(1024*1024);
                Test.SoakPrivate=Memory.UsedVirtual/(1024*1024);
                Test.SoakAvailable=Memory.AvailablePhysical/(1024*1024);
                Test.SoakLap=Lap;
                Test.Report+=FString::Printf(TEXT("sample lap=%d t=%.3f s=%.1f peakWet=%.4f mean=%.4f sky=%.3f pits=%d rss=%d mem=%d free=%d frame=%d\n"),Lap,
                 Num(F,"t"),Num(Car,"s"),Num(Weather,"line"),Num(Weather,"mean"),Num(F,"twilight"),I(Obj(Car,"pit"),"count"),
                 Test.SoakWorking,Test.SoakPrivate,Test.SoakAvailable,Test.Hold);
                FFileHelper::SaveStringToFile(Test.Report,*(Test.Output/(Name+TEXT("-progress.txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            }
            Test.Trace+=FString::Printf(TEXT("%d,%.5f,%.3f,%.2f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f,%.5f,%d,%d,%d,%d,%d,%s,%d,%.2f,%.2f,%.2f\n"),
              Test.Hold,Num(F,"t"),Num(Car,"s"),Num(Car,"v")*3.6,Lap,double(World->GetDeltaSeconds())*1000.,(Now-Test.Time)*1000.,
              Test.FrameSim*1000.,Test.FrameScene*1000.,Test.FrameWater*1000.,Test.FrameMix*1000.,
              Ms(GGameThreadTime),Ms(GRenderThreadTime),Ms(GRHIThreadTime),Ms(RHIGetGPUFrameCycles()),
              Num(Weather,"rain"),Num(Weather,"line"),Num(Weather,"mean"),Num(Weather,"cloud"),Num(F,"twilight"),
              Visible,I(Obj(Car,"pit"),"count"),Test.SoakWorking,Test.SoakPrivate,Test.SoakAvailable,*Str(F,"gear"),I(Weather,"tick"),Pos.X,Pos.Y,Pos.Z);
        }
        Test.StepSeconds=Test.Hold<50?0.:Name.Contains("fast")?.1:World->GetDeltaSeconds();
        Test.Time=Now;
        const bool Arrived=State=="finished"&&Test.Hold>=60;
        if(++Test.Hold>256000||Arrived||State=="retired"){
            const bool Good=Arrived&&Test.SoakLap==6&&Num(Car,"s")>=42023.;
            Test.Report+=FString::Printf(TEXT("%s  spa 6 laps time=%.5f s=%.2f stops=%d frames=%d\n"),
               Good?TEXT("PASS"):TEXT("FAIL"),Num(F,"t"),Num(Car,"s"),I(Obj(Car,"pit"),"count"),Test.Hold);
            TakeShot(Name);
        }
        return;
    }
    if(Name.StartsWith("diag499")&&Test.Hold==8){
        const bool Legacy=Name.Contains("legacy");
        const bool Cast=!Legacy&&!Name.Contains("nocrown");
        const bool Masks=Legacy||Name.Contains("nearalpha");
        bool Normal=true;
        int Tiles=0,Trees=0,Groups=0,Canopies=0,Depth=0;
        for(auto& Part:Road.Parts)if(Part.Mesh&&Part.Mesh->ComponentHasTag("ForestColour")){
            ++Tiles;
            if(Test.Shot==0)Normal&=!Part.Mesh->CastShadow;
            Part.Mesh->SetCastShadow(Legacy);
        }
        TArray<UHierarchicalInstancedStaticMeshComponent*> Parts;
        Road.Root->GetComponents(Parts);
        for(auto* H:Parts)if(H->ComponentHasTag("ForestShadow")){
            Trees+=H->GetInstanceCount();Groups++;
            if(Test.Shot==0)Normal&=bool(H->CastShadow);
            H->SetCastShadow(Cast);
        }else if(H->ComponentHasTag("CanopyColour")){
            Canopies+=H->GetInstanceCount();
            if(Test.Shot==0)Normal&=!H->CastShadow;
            H->SetCastShadow(Masks);
        }else if(H->ComponentHasTag("CanopyDepth")){
            Depth+=H->GetInstanceCount();
            if(Test.Shot==0)Normal&=bool(H->CastShadow);
            H->SetCastShadow(!Masks&&!Name.Contains("nonear"));
        }
        const bool Good=Normal&&Tiles==296&&Trees>4000&&Groups==8&&Canopies==Depth&&Depth>1600&&Str(F,"track")=="spa";
        Test.Report+=FString::Printf(TEXT("%s  %s forest cells=%d trees=%d shadow=%d near=%d pitch=%.1f\n"),Good?TEXT("PASS"):TEXT("FAIL"),
                *Name,Tiles,Trees,int(Cast),Depth,Sun->GetComponentRotation().Pitch);
    }
    if(Test.ProfileFrame){
        if(Test.Hold==18){
            if(auto* Level=IConsoleManager::Get().FindConsoleVariable(TEXT("r.SSR.Quality")))
                Level->Set(Test.NoRoadReflections?0:LastQuality==0?0:LastQuality>=2?3:2,ECVF_SetByCode);
        }
        Test.StepSeconds=Name.StartsWith("diag499")?0.:Test.Hold>27?1./60:0.;
        if(Test.Hold>=48){
            auto M=[](uint32 T){return double(FPlatformTime::ToMilliseconds(T));};
            Test.Trace+=FString::Printf(TEXT("%d,%.6f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n"),
                Test.Hold,Num(F,"t"),Num(Car,"s"),Num(Car,"v")*3.6,(Now-Test.Time)*1000.,
                M(GGameThreadTime),M(GRenderThreadTime),M(GRHIThreadTime),M(RHIGetGPUFrameCycles()),
                Test.FrameSim*1000.,Test.FrameScene*1000.,Test.FrameWater*1000.);
        }
        Test.Time=Now;
        if(++Test.Hold>=(Name.StartsWith("diag499")?116:294))TakeShot(Name);
        return;
    }
    if(FullLap){
        if(Name.StartsWith("fulllapgrid23")&&Test.Hold==60){
            const bool Valid=Yes(F,"night")==Name.Contains("night")&&Arr(F,"cars").Num()==12&&Obj(F,"traction")&&!Yes(F,"demo")&&Obj(F,"rig")&&Str(F,"category")=="f1";
            Test.Report+=FString::Printf(TEXT("%s  %s F1 field=%d tele=%d\n"),Valid?TEXT("PASS"):TEXT("FAIL"),*Name,Arr(F,"cars").Num(),int(Yes(F,"tele")));
        }
        if(Name=="fulllapovalpractice"){
            Gas=Num(Car,"v")<68.?1.:0.;
            Brake=Num(Car,"v")>71.?.2:0.;
            if(Str(F,"state")=="finished"){
                const auto Session=Obj(F,"session"),Results=Obj(F,"summary");
                const bool Good=Yes(Results,"practice")&&Yes(Results,"valid")&&I(Results,"laps")>=4&&Num(Session,"left")==0&&FMath::Abs(Num(F,"t")-300.)<.0001;
                Test.Report+=FString::Printf(TEXT("%s  continuous practice laps=%d fast=%.4f t=%.3f\n"),Good?TEXT("PASS"):TEXT("FAIL"),I(Results,"laps"),Num(Results,"fast"),Num(F,"t"));
            }
        }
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
    if(Attack){
        const bool Capture=Name=="filmattack230";
        const int Frame=Test.Hold-20;
        if(Frame>0&&!Capture)CheckDriveSample(Frame-1);
        if(Frame>=Test.MovieFrames){
            Test.StepSeconds=0;TakeShot(Name);return;
        }
        if(Frame>=0){
            Test.StepSeconds=1./60;
            if(Frame==0){Test.Time=Now;Sound.OutputTap.Reset();Sound.ServiceHead=-1;}
            const auto& In=Test.DriveLap[Frame];
            G920.Turn=In.Values[0]*.000001;
            Gas=G920.Gas=In.Values[1]*.000001;
            Brake=G920.Brake=In.Values[2]*.000001;
            Boost=In.Values[3]!=0;Steer=0;
            if(Capture){
                // Camera cuts operate on the rendered car only.
                if(Frame==555||Frame==2430||Frame==4620)Pending.Add("C");
                if(Frame==1050||Frame==2860||Frame==5410){Pending.Add("C");Pending.Add("C");}
                FScreenshotRequest::RequestScreenshot(false);Test.Wait=1;
            }
        }
        ++Test.Hold;return;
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
        if(Name.StartsWith("motionrack")){
            // A synthetic steering doublet with real input processing and the
            // shipping car/camera. No physical device is acquired or actuated.
            if(Test.Hold>2){
                const auto Signal=Obj(F,"feedback"),Ctrl=Obj(F,"controls");
                const bool Valid=Signal&&!G920.Device&&!G920.Playing&&!Yes(F,"off")&&Num(Car,"v")>65.&&
                     Num(Signal,"coefficient")>0.&&Num(Signal,"axisScale")<=.9&&Yes(Obj(F,"options"),"manual")&&Obj(F,"rig");
                Test.Report+=FString::Printf(TEXT("%s %s %d %.5f %.6f %.6f %.6f %.6f\n"),Valid?TEXT("steering"):TEXT("FAIL"),*Name,Test.Hold,
                    Num(Ctrl,"degrees"),Num(Signal,"coefficient"),Num(Signal,"axisScale"),Num(Car,"x"),Num(Car,"v"));
            }
            const double Pulse=Sat((Test.Hold-80.)/240.);
            G920.Turn=(2.3/450.)*FMath::Sin(UE_TWO_PI*Pulse)*FMath::Cos(UE_TWO_PI*2.*Pulse);
        }
    }
    if(Name.StartsWith("audioqual260_")){
        Test.StepSeconds=Test.Hold<8?0.:1./60.;
        if(Test.Hold==8){
            Sound.OutputTap.Reset();Test.Trace.Empty();
            if(Name.Contains("gap")||Name.Contains("cut")){Pending.Add("T");Pending.Add("2");}
            if(Name.Contains("abort")||Name.Contains("hold")){Pending.Add("T");Pending.Add("8");}
        }
        if(Test.Hold==9){
            const auto Msg=Str(F,"subtitle");
            const auto& Words=Arr(F,"voice");
            const auto Hit=Name.Contains("behind")?TEXT("后方"):Name.Contains("ahead")?TEXT("前方"):
              Name.Contains("abort")?TEXT("放弃"):Name.Contains("hold")?TEXT("继续冷却"):Name.Contains("cut")?TEXT("淘汰区"):
              Name.Contains("invalid")?TEXT("无效"):Name.Contains("flag")?TEXT("方格旗"):TEXT("0.965");
            FString Seq;
            for(const auto& Word:Words){if(!Seq.IsEmpty())Seq+=",";Seq+=Word->AsString();}
            const bool OK=Msg.Contains(Hit)&&Words.Num()>0&&Sound.Speech.Num()>4800&&Sound.VoiceIndex>0;
            Test.Settle=Sound.Speech.Num();
            Test.Report+=FString::Printf(TEXT("%s  %s sample_count=%d clips=%s subtitle=%s\n"),
              OK?TEXT("PASS"):TEXT("FAIL"),*Name,Test.Settle,*Seq,*Msg);
        }
        if(Test.Hold>11&&(Sound.VoiceIndex>=Test.Settle||Sound.Speech.Num()!=Test.Settle||Test.Hold>2200)){
            const bool Complete=Test.Settle>4800&&Sound.VoiceIndex==Test.Settle&&Sound.Speech.Num()==Test.Settle;
            Test.Report+=FString::Printf(TEXT("%s  %s ended at frame %d of %d samples\n"),
              Complete?TEXT("PASS"):TEXT("FAIL"),*Name,Test.Hold,Test.Settle);
            TakeShot(Name);return;
        }
        ++Test.Hold;return;
    }
    if(Name=="filmqual260"&&Test.Hold==8){
        // Run the approach and first flyer at the same 120 Hz as play. The
        // camera starts after a time has been posted. No entries are seeded.
        if(Num(F,"t")<177&&Test.Frames<1600){Test.StepSeconds=.2;return;}
        Test.StepSeconds=0;
        const auto Q=Obj(F,"qual");
        const bool Good=Num(Q,"best")>100&&Num(Q,"cutTime")>0&&Str(Q,"phase")=="cool";
        Test.Report+=FString::Printf(TEXT("%s  filmqual260 live best=%.3f bubble=%.3f time=%.3f\n"),
           Good?TEXT("PASS"):TEXT("FAIL"),Num(Q,"best"),Num(Q,"cutTime"),Num(F,"t"));
        Sound.OutputTap.Reset();Sound.VoiceIndex=Sound.Speech.Num();
    }
    if(Name.StartsWith("qscene260_")){
        const bool Wheel=Name.Contains("rim");
        if(Test.Hold==5&&Wheel&&Name.Contains("talk"))WheelRadio=5;
        if(Test.Hold==10&&Name.Contains("button")){
            G920.Held=G920.Pressed=1;SampleWheel();
            G920.Held=G920.Pressed=0;
        }
        if(Test.Hold==27){
            const auto Q=Obj(F,"qual");
            const auto State=Str(F,"state"),Kind=Str(Q,"phase"),Reason=Str(Q,"invalid");
            const auto CarsLeft=I(Q,"remainingCars");
            bool Good=Q&&I(Q,"round")==1&&I(Q,"count")==12&&I(Q,"cutoff")==9&&!G920.Device&&Wheel==RimMode();
            if(Name.Contains("pause"))Good&=State=="paused"&&(Wheel?RimOverlay():Pick({670.,713.})=="sessionFinish");
            else if(Name.Contains("countdown"))Good&=State=="countdown";
            else if(Name.Contains("early"))Good&=Yes(Q,"waiting")&&CarsLeft>0&&Pick({1330.,800.})=="P";
            else{
                Good&=Pick({111.,60.})=="rank";
                if(Name.Contains("button"))Good&=Kind=="cool"&&!Yes(F,"radio");
                else if(Name.Contains("talk"))Good&=RadioChoices()==6&&RadioCommand(5)==8&&Pick({127.,718.})=="8"&&Yes(F,"radio");
                else if(Name.Contains("invalid"))Good&=!Reason.IsEmpty();
                else if(Name.Contains("full"))Good&=Kind=="pit"&&!Yes(Q,"short")&&Num(Q,"left")>1000.;
                else if(Name.Contains("table"))Good&=Yes(Q,"table")&&Arr(Q,"rows").Num()==12&&Pick({231.,287.})=="rank";
                else if(Name.Contains("info"))Good&=Yes(F,"tele")&&!Yes(Q,"table");
                else if(Name.Contains("nonclosing"))Good&=Kind=="cool"&&!Obj(Q,"traffic")&&!Str(F,"subtitle").Contains(TEXT("让行"));
                else if(Name.Contains("rear")||Name.Contains("ahead"))Good&=Obj(Q,"traffic")&&Yes(Obj(Q,"traffic"),"behind")==Name.Contains("rear")&&Str(F,"subtitle").Contains(TEXT("让行"));
                else if(Name.Contains("cold")||Name.Contains("cool"))Good&=Kind=="cool"&&Yes(Q,"next")==Name.Contains("cool");
                else Good&=Kind=="hot"&&Num(Q,"elapsed")>0.;
            }
            Test.Report+=FString::Printf(TEXT("%s  %s phase=%s reason=%s remaining=%d wheel=%d text=%s\n"),
              Good?TEXT("PASS"):TEXT("FAIL"),*Name,*Kind,*Reason,CarsLeft,int(Wheel),*Str(F,"subtitle"));
        }
    }
    if(Name.StartsWith("qrun260")){
        if(Test.Hold<35){++Test.Hold;return;}
        const auto Q=Obj(F,"qual");
        const auto State=Str(F,"state"),Kind=Str(Q,"phase");
        const int Round=I(Q,"round");
        const auto Id=Name+TEXT("_q")+Dig(Round)+TEXT("_");
        const auto Ahead=Obj(Q,"traffic");
        const bool Knockout=Name.Contains("knockout");
        auto Snap=[&](const FString& Tag){
            if(Test.Stills.Contains(Tag)||!Test.Still.IsEmpty())return;
            Test.Still=Tag;Test.Stills.Add(Tag);
            Test.StepSeconds=0;TakeShot(Tag);
        };
        Test.StepSeconds=0;
        ++Test.Hold;
        if(Test.Hold>22000||!Q&&State!="ready"){
            Test.Report+=TEXT("FAIL  qualifying did not complete\n");TakeShot(Name);return;
        }
        if(State=="ready"){
            if(++Test.Settle<25)return;
            const bool Good=Test.RankForStart>0&&I(F,"gridPlace")==Test.RankForStart&&Arr(F,"cars").Num()==12&&
                Str(Obj(F,"lobby"),"page")=="modes"&&Str(F,"mode")=="race"&&Pick({1369.,728.})=="start";
            Test.Report+=FString::Printf(TEXT("%s  %s race grid P%d from qualifying P%d\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,I(F,"gridPlace"),Test.RankForStart);
            TakeShot(Name);return;
        }
        if(State=="qualResults"){
            if(++Test.Settle==20){
                const auto& Rows=Arr(Q,"grid");
                int Valid=0;
                for(const auto& Entry:Arr(Q,"rows"))if(Num(Entry->AsObject(),"best")>0)++Valid;
                const auto Key=Yes(Q,"advanced")?"nextQual":"toRace";
                bool Good=Round>=1&&Round<=3&&Rows.Num()==12&&Num(Q,"left")<.001&&Valid>=2&&
                    I(Q,"count")==15-3*Round&&Num(Q,"best")>0&&Pick({1333.,789.})==Key&&
                    (Knockout?Yes(Q,"eliminated"):Round<3?Yes(Q,"advanced"):Yes(Q,"complete"));
                const int R=I(Q,"rank");
                Good&=R>0&&I(At(Rows,R-1),"slot",-1)==0&&D(Arr(At(Rows,R-1),"periods"),Round-1)==Num(Q,"best");
                Test.Report+=FString::Printf(TEXT("%s  %s result rank=%d/%d valid=%d best=%.4f command=%s\n"),
                    Good?TEXT("PASS"):TEXT("FAIL"),*Id,R,I(Q,"count"),Valid,Num(Q,"best"),*FString(Key));
                Snap(Id+TEXT("results"));
            }else if(Test.Settle>23){
                if(!Yes(Q,"advanced"))Test.RankForStart=I(Q,"rank");
                Dispatch("Enter");Test.Settle=0;
            }
            return;
        }
        if(Test.Hold%5==0)Test.Trace+=FString::Printf(TEXT("%d,%.3f,%d,%.3f,%s,%d,%.3f,%d,%d,%d,%.2f,%.3f,%.2f\n"),
          Test.Hold,Num(F,"t"),Round,Num(Q,"left"),*Kind,I(Q,"rank"),Num(Q,"best"),I(Q,"cutoff"),int(Yes(Q,"flag")),
          int(Yes(Q,"waiting")),Num(Car,"s"),Num(Car,"v")*3.6,Num(Ahead,"gap",-999));
        Test.StepSeconds=.15;
        if(State=="countdown")return;
        if(Yes(Q,"waiting"))Snap(Id+TEXT("waiting"));
        else if(Yes(Q,"table")){
            if(!Test.Stills.Contains(Id+TEXT("timing")))Snap(Id+TEXT("timing"));
            else Dispatch("rank");
        }else if(Num(Q,"best")>0&&Num(Q,"cutTime")>0&&!Test.Stills.Contains(Id+TEXT("timing")))Dispatch("rank");
        else if(Yes(Q,"flag"))Snap(Id+TEXT("flag"));
        else if(Ahead&&Num(Ahead,"gap")>15&&Num(Ahead,"gap")<112)Snap(Id+(Yes(Ahead,"behind")?TEXT("behind"):TEXT("ahead")));
        else if(Kind=="hot"&&Num(Q,"elapsed")>29&&Num(Car,"v")>65)Snap(Id+TEXT("hot"));
        else if(Kind=="cool"&&Num(Q,"elapsed")>10)Snap(Id+TEXT("cool"));
        else if(Kind=="out"&&Num(Q,"elapsed")>1.8)Snap(Id+TEXT("out"));
        return;
    }
    if(Name.StartsWith("flow260")||Name.StartsWith("rimflow260")){
        const bool Rim=Name.StartsWith("rim");
        if(Test.Hold==5){
            if(Name.Contains("quit"))Dispatch("exit");
            if(Name.Contains("music"))Dispatch("F10");
            if(Name.Contains("controls"))Dispatch("F9");
        }
        if(Test.Hold==24){
            const auto MenuView=Obj(F,"lobby");
            const auto Phase=Str(MenuView,"page");
            const auto& Links=Arr(MenuView,"actions");
            bool Good=!G920.Device&&(!Rim||RimMode());
            const auto Mode=Str(F,"ui");
            if(Name.Contains("quit"))Good&=ExitPrompt&&!ExitYes&&Pick({907.,512.})=="quitAccept";
            else if(Name.Contains("music"))Good&=Yes(Obj(F,"music"),"open");
            else if(Name.Contains("controls"))Good&=WheelPanel;
            else if(Name.Contains("garage"))Good&=Mode=="garage";
            else if(Name.Contains("circuit"))Good&=Mode=="track";
            else if(Name.Contains("setup"))Good&=Mode=="setup"&&Pick({856.,294.})=="difficulty:ace";
            else if(Name.Contains("start"))Good&=Str(F,"state")=="countdown";
            else{
                Good&=Links.Num()==4&&Str(F,"state")=="ready"&&Mode.IsEmpty();
                for(int j=0;j<Links.Num()&&j<4;j++)Good&=Pick({178.+370.*j,718.})==Links[j]->AsString();
                const FString Want=Name.Contains("more")?"more":Name.Contains("display")?"display":
                     Name.Contains("general")||Name.Contains("settings")?"settings":Name.Contains("shows")?"shows":
                     Name.Contains("event")?"event":Name.Contains("modes")||Name.Contains("practice")||Name.Contains("qual")?"modes":"home";
                Good&=Phase==Want;
                if(Phase!="modes")for(const auto& Key:Links)Good&=Key->AsString()!="start";
                if(Name.Contains("qual"))Good&=Str(F,"mode")=="qualifying"&&I(Obj(F,"qual"),"count")==12;
            }
            Test.Report+=FString::Printf(TEXT("%s  %s lobby=%s view=%s mode=%s wheel=%d\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,*Phase,*Mode,*Str(F,"mode"),int(RimMode()));
        }
    }
    if(Name.StartsWith("night250_")&&Test.Hold==24){
        const bool Expected=!Name.EndsWith("_day")&&!Name.EndsWith("_sunset");
        int Rows=0,Heads=0;
        for(auto* Light:NightSpots)if(Light->IsVisible()&&Light->Intensity>0.f)Rows++;
        for(int k=0;k<CarBeams.Num()-1;k++)if(CarBeams[k]->IsVisible())Heads++;
        const bool On=NightGrid.Root&&!NightGrid.Root->IsHidden();
        bool Good=Yes(F,"night")==Expected&&On==Expected;
        Good&=Expected?(Rows>=3&&Rows<=16&&NightSources.Num()>109&&(Yes(Model,"open")?Heads==0:Heads>=2)):(!Rows&&!Heads);
        Test.Report+=FString::Printf(TEXT("%s  %s night=%d banks=%d active=%d heads=%d\n"),
          Good?TEXT("PASS"):TEXT("FAIL"),*Name,int(On),NightSources.Num(),Rows,Heads);
    }
    if(Name.StartsWith("week250")||Name.StartsWith("rim250")){
        const bool Wheel=Name.StartsWith("rim");
        if(Test.Hold==5&&(Name.Contains("more")||Name.Contains("confirm"))){Dispatch("settings");Dispatch("more");}
        if(Test.Hold==8&&Name.Contains("confirm"))Dispatch("Up");
        if(Test.Hold==9&&Name.Contains("confirm"))Dispatch("Enter");
        if(Test.Hold==6&&Wheel&&Name.Contains("menu"))WheelRadio=4;
        if(Test.Hold==24){
            const auto Options=Obj(F,"options"),Draft=Obj(F,"draft");
            const auto Plan=Obj(F,"strategy"),Advice=Obj(F,"weatherTip");
            const FString Message=Str(F,"subtitle");
            bool Good=!G920.Device&&(!Wheel||RimMode());
            if(Name.Contains("confirm"))Good&=ExitPrompt&&!ExitYes&&Str(Obj(F,"lobby"),"page")=="more";
            else if(Name.Contains("more"))Good&=Str(Obj(F,"lobby"),"page")=="more"&&!ExitPrompt&&Pick({1378.,729.})=="exit";
            else if(Name.Contains("setup")||Name.Contains("weather")||Name.Contains("solo")||Name.Contains("practice")){
                const bool Solo=Name.Contains("solo")||Name.Contains("practice");
                Good&=Str(F,"ui")=="setup"&&Str(Draft,"light")=="night"&&
                  (Solo?Pick({840.,294.})!="difficulty:ace":Pick({840.,294.})=="difficulty:ace");
                if(Name.Contains("weather"))Good&=Str(Draft,"pattern")=="random"&&Arr(F,"forecast").IsEmpty()&&Pick({1447.,315.})=="pattern:random";
                if(Name.Contains("setup"))Good&=Str(Draft,"level")=="ace"&&I(F,"menu")==2;
            }else if(Name.Contains("grid")){
                Good&=!ExitPrompt&&!WheelMenu&&Pick({1470.,56.})=="settings"&&Str(Options,"level")=="pro";
                if(Name.Contains("random"))Good&=Str(Options,"pattern")=="random"&&!Obj(F,"radar")&&Str(Car,"compound")==Str(F,"startTyre");
                if(Name.Contains("wetrandom"))Good&=Num(Obj(F,"climate"),"water")>.3;
            }else if(Name.Contains("plan")){
                Good&=Plan.IsValid()&&Num(Plan,"loss")>0&&Arr(Plan,"options").Num()>=2&&Yes(F,"radio")&&Pick({153.,429.})=="1";
            }else if(Name.Contains("tyres")){
                Good&=Message.Contains(TEXT("车头结构"))&&Message.Contains(TEXT("胎温"))&&Message.Contains(TEXT("半雨胎"))&&Message.Contains(TEXT("不适合"))&&Advice.IsValid();
            }else if(Name.Contains("gap")){
                Good&=Message.Contains(TEXT("前车差距"))&&Message.Contains(TEXT("后车差距"))&&Message.Contains("1:51.920")&&Message.Contains("1.330");
            }else if(Name.Contains("call"))Good&=Advice&&Message.Contains(TEXT("适合"))&&!Yes(F,"radio");
            else Good&=Yes(F,"radio")&&RadioChoices()==5&&Pick({136.,732.})=="7"&&Pick({136.,620.})=="4";
            Test.Report+=FString::Printf(TEXT("%s  %s weekend scene=%s ai=%s light=%s pattern=%s plan=%d reply=%s\n"),Good?TEXT("PASS"):TEXT("FAIL"),
               *Name,*Str(F,"ui"),*Str(Draft,"level"),*Str(Draft,"light"),*Str(Draft,"pattern"),int(Plan.IsValid()),*Message);
        }
    }
    if(Name.StartsWith("audioteam250")){
        Test.StepSeconds=Test.Hold<8?0.:1./60.;
        if(Test.Hold==8){
            Sound.OutputTap.Reset();
            Pending.Add("T");Pending.Add(Name.Contains("tyres")?"3":Name.Contains("gap")?"2":Name.Contains("plan")?"4":"7");
        }
        if(Test.Hold==11){
            const auto Msg=Str(F,"subtitle");
            const bool Fits=Name.Contains("tyres")?Msg.Contains(TEXT("抓地力"))&&Msg.Contains(TEXT("半雨胎")):
                Name.Contains("gap")?Msg.Contains(TEXT("前车差距"))&&Msg.Contains("1:51.920"):
                Name.Contains("plan")?Msg.Contains(TEXT("进站损失")):Msg.Contains(TEXT("适合"))&&Msg.Contains(TEXT("胎"));
            const bool Good=Fits&&Sound.Speech.Num()>24000&&Sound.VoiceIndex>0;
            Test.Report+=FString::Printf(TEXT("%s  %s start samples=%d text=%s\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,Sound.Speech.Num(),*Msg);
        }
        if(Test.Hold>23&&Sound.VoiceIndex>=Sound.Speech.Num()||Test.Hold>3100){
            Test.Report+=FString::Printf(TEXT("%s  %s speech complete frame=%d\n"),Sound.VoiceIndex>=Sound.Speech.Num()?TEXT("PASS"):TEXT("FAIL"),*Name,Test.Hold);
            TakeShot(Name);return;
        }
        ++Test.Hold;return;
    }
    if(Name.StartsWith("quit240")||Name.StartsWith("rim240quit")){
        const bool First=Name.Contains("first"),More=Name=="quit240menu";
        if(!First&&Test.Hold==6){Dispatch("settings");Dispatch("more");}
        if(!First&&!More&&Test.Hold==8)Dispatch("Up");
        if(!First&&!More&&Test.Hold==9)Dispatch("Enter");
        if(Name.Contains("yes")&&Test.Hold==12)Dispatch("Right");
        if(Test.Hold==24){
            const bool Good=First?(Str(F,"ui")=="welcome"&&Pick({1430.,52.})!="exit"&&!ExitPrompt):
              More?Str(Obj(F,"lobby"),"page")=="more"&&!ExitPrompt&&Pick({1366.,720.})=="exit":
              ExitPrompt&&Str(Obj(F,"lobby"),"page")=="more"&&ExitYes==Name.Contains("yes")&&Pick({899.,515.})=="quitAccept"&&Pick({642.,515.})=="quitCancel";
            Test.Report+=FString::Printf(TEXT("%s  %s safe quit prompt\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name);
        }
    }
    if(Name.StartsWith("rad240")||Name.StartsWith("rim240rad")||Name.StartsWith("audioradar")){
        const bool Audio=Name.StartsWith("audio"),Wheel=Name.StartsWith("rim"),Menu=Name.Contains("menu");
        const bool AutoCall=Name.Contains("auto");
        if(Audio){Test.StepSeconds=Test.Hold<6?0.:1./60.;if(Test.Hold==5)Sound.OutputTap.Reset();}
        if(Wheel&&Test.Hold==5){G920.Held=G920.Pressed=4096;SampleWheel();G920.Held=G920.Pressed=0;}
        if(Test.Hold==8&&!AutoCall&&!Menu){
            if(Wheel){G920.Held=G920.Pressed=1;SampleWheel();G920.Held=G920.Pressed=0;}
            else{if(!Yes(F,"radio"))Pending.Add("T");Pending.Add("7");}
        }
        if(Test.Hold==(Audio?74:24)){
            const auto Forecast=Obj(F,"radar");
            const auto Speech=Str(F,"subtitle");
            const bool Valid=Forecast&&Obj(F,"weatherTip")&&Arr(Forecast,"plot").Num()==25&&
                (Menu?Yes(F,"radio")&&Pick({144.,734.})=="7"&&(!Wheel||WheelRadio==4):
                 (!Yes(F,"radio")&&Speech.Contains(TEXT("赛车线"))&&
                  Speech.Contains(Name.Contains("stop")?TEXT("停雨"):Name.Contains("damp")?TEXT("雨已停"):Name.Contains("front")?TEXT("大雨"):TEXT("下雨"))))&&
                (!Audio||Sound.Speech.Num()>24000&&Sound.VoiceIndex>5000&&Sound.VoiceIndex<Sound.Speech.Num());
            Test.Report+=FString::Printf(TEXT("%s  %s radar=%.3f/%.3f road=%.3f/%.3f count=%d reply=%s\n"),Valid?TEXT("PASS"):TEXT("FAIL"),*Name,
                Num(Forecast,"on"),Num(Forecast,"off"),Num(Forecast,"damp"),Num(Forecast,"dry"),Sound.Speech.Num(),*Speech);
        }
        if(Audio){
            if(Test.Hold==430&&Name.Contains("front")&&!Str(F,"subtitle").Contains(TEXT("大雨")))Test.Report+=TEXT("FAIL  forecast was interrupted\n");
            if(Test.Hold>=1043&&Sound.VoiceIndex<Sound.Speech.Num())Test.Report+=TEXT("FAIL  incomplete radar voice\n");
            if(++Test.Hold>=1044)TakeShot(Name);
            return;
        }
    }
    if(Name.StartsWith("audiolimit_")){
        Test.StepSeconds=Test.Hold<8?0.:1./60.;
        if(Test.Hold==8){
            Sound.OutputTap.Reset();
            Test.Trace=TEXT("frame,t,rpm,gear,at,target,redline,band,bright,limit,cut,gain\n");
        }
        if(Test.Hold>8){
            const auto Cue=Obj(F,"revCue");
            Test.Trace+=FString::Printf(TEXT("%d,%.6f,%.2f,%d,%d,%d,%d,%d,%d,%d,%.3f,%.4f\n"),Test.Hold-9,Num(F,"t"),
                Num(F,"rpm"),I(Cue,"gear"),I(Cue,"at"),I(Cue,"target"),I(Cue,"redline"),I(Cue,"band"),
                int(Yes(Cue,"bright")),int(Yes(Cue,"limiter")),Sound.CutRate,Sound.LimiterMix);
        }
        Gas=Test.Hold<148?1.:0.;
        if(Test.Hold==151)Pending.Add("E");
        if(Test.Hold==130||Test.Hold==184){
            const bool On=Test.Hold<148;
            const auto Cue=Obj(F,"revCue");
            const bool Valid=Sound.Tracks[29].Length>8000&&Yes(Cue,"limiter")==On&&
                (On?Sound.LimiterMix>.95&&I(Cue,"band")==2:Sound.LimiterMix<.01);
            Test.Report+=FString::Printf(TEXT("%s  %s sample=%d band=%d rpm=%.1f cut=%.2f level=%.4f length=%d\n"),
                Valid?TEXT("PASS"):TEXT("FAIL"),*Name,Test.Hold,I(Cue,"band"),Num(F,"rpm"),Sound.CutRate,Sound.LimiterMix,Sound.Tracks[29].Length);
        }
        if(++Test.Hold>=201)TakeShot(Name);
        return;
    }
    if(Name.StartsWith("lamp240_")&&Test.Hold==24){
        const auto Cue=Obj(F,"revCue");
        const bool First=Name.EndsWith("_shift")||Name.EndsWith("_blink");
        const bool Lit=Name.EndsWith("_shift")||Name.EndsWith("_full");
        const bool Valid=I(Cue,"band")==int(First?1:2)&&Yes(Cue,"bright")==Lit&&Yes(Cue,"limiter")!=First;
        Test.Report+=FString::Printf(TEXT("%s  %s stage=%d rate=%.1f lamp=%d rpm=%d\n"),
            Valid?TEXT("PASS"):TEXT("FAIL"),*Name,I(Cue,"band"),Num(Cue,"hz"),int(Yes(Cue,"bright")),I(F,"rpm"));
    }
    if(Name.StartsWith("bay240")&&Test.Hold==24){
        const auto StageNow=Str(Car,"stage");
        const auto Bay=Obj(Car,"bay");
        const double Work=Num(Bay,"work"),Axis=Num(Car,"handwheel");
        int Fit=0,Carriers=0,Tyres=0,Hands=0;
        double Height=0;
        for(auto& Part:PitShop.Parts)if(Part.Mesh&&Part.Mesh->IsVisible()&&!PitShop.Root->IsHidden()){
            if(Part.Role.StartsWith("baybody")){
                if(FCString::Atoi(*Part.Role.Right(1))>=6)Carriers++;else Fit++;
            }
            if(Part.Role.StartsWith("baygrip"))Hands++;
            if(Part.Role.StartsWith("bayrubber")){Tyres++;Height=FMath::Max(Height,Part.Mesh->GetRelativeLocation().Z);}
        }
        bool Good=!StageNow.IsEmpty()&&!G920.Device&&Carriers==Tyres&&Hands==2*Carriers;
        if(Name.EndsWith("turn"))Good&=StageNow=="in"&&FMath::Abs(Axis)>.12;
        if(Name.EndsWith("seat")||Name.EndsWith("late"))Good&=StageNow=="box"&&FMath::Abs(Axis)<.01;
        if(Name.EndsWith("run")||Name.EndsWith("late"))Good&=Carriers>=2&&Height>57.;
        if(Name.EndsWith("reach"))Good&=Carriers==4&&Fit>=4;
        if(Name.EndsWith("out"))Good&=StageNow=="out"&&Carriers>=2&&Height>57.;
        Test.Report+=FString::Printf(TEXT("%s  %s stage=%s t=%.4f axis=%.5f fit=%d carriers=%d tyres=%d hands=%d height=%.1f\n"),
          Good?TEXT("PASS"):TEXT("FAIL"),*Name,*StageNow,Work,Axis,Fit,Carriers,Tyres,Hands,Height);
    }
    if(Name=="audiolesson"){
        Test.StepSeconds=1./60.;
        if(Test.Hold==12){Sound.OutputTap.Reset();Pending.Add("U");}
        if(Test.Hold==60)Pending.Add("chapters");
        if(Test.Hold==160)Pending.Add("Escape");
        if(Test.Hold==213){Pending.Add("chapters");Pending.Add("chapter:7");Pending.Add("handsOn");}
        if(Test.Hold==426){Pending.Add("T");Pending.Add("3");}
        // The merged damage and tyre report can outlast the old five-second
        // fixture. Allow the real 16 kHz speech cursor to reach its own end,
        // then observe silence both before and after leaving the exercise.
        if(Test.Hold==468){
            Test.MovieFrames=426+FMath::DivideAndRoundUp(Sound.Speech.Num()*3,800);
            Test.Report+=FString::Printf(TEXT("lesson reply samples=%d endFrame=%d\n"),Sound.Speech.Num(),Test.MovieFrames);
        }
        const int End=Test.Hold<468?1800:Test.MovieFrames;
        if(Test.Hold==End+46)Pending.Add("home");
        if(Test.Hold==48||Test.Hold==110||Test.Hold==193||Test.Hold==255||Test.Hold==402||Test.Hold==468||Test.Hold==640||Test.Hold==742||Test.Hold==End+17||Test.Hold==End+63){
            const auto Task=Obj(F,"drill");
            const bool Silent=Test.Hold==110||Test.Hold==402||Test.Hold>=End;
            const bool ExpectMotor=Test.Hold==48||Test.Hold==193;
            const bool Talk=Sound.VoiceIndex<Sound.Speech.Num();
            const bool Good=(ExpectMotor?Sound.Level>.95:Sound.Level<.01)&&
                (Test.Hold==110?Str(F,"ui")=="chapters":Talk!=Silent)&&
                (Test.Hold!=640||(Talk&&Sound.VoiceIndex>51000))&&
                (Test.Hold!=742||(Yes(Task,"done")&&Sound.VoiceIndex>60000))&&
                (Test.Hold!=End+17||(Sound.VoiceIndex==Sound.Speech.Num()&&Yes(Task,"done")&&Str(F,"state")=="paused"))&&
                (Test.Hold!=End+63||(!Task&&Str(F,"state")=="ready"))&&
                (Test.Hold!=468||(Yes(Task,"done")&&Str(F,"state")=="paused"&&Sound.VoiceIndex>9500&&Str(F,"subtitle").Contains(TEXT("胎温"))));
            Test.Report+=FString::Printf(TEXT("%s  voice lesson frame=%d engine=%.4f play=%d samples=%d\n"),Good?TEXT("PASS"):TEXT("FAIL"),Test.Hold,Sound.Level,int(Talk),Sound.VoiceIndex);
        }
        if(++Test.Hold>=End+82)TakeShot(Name);
        return;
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
            if(Name=="filmqual260"){
                if(Frame==13)Pending.Add("rank");
                if(Frame==299)Pending.Add("rank");
                if(Frame==34){
                    const auto Q=Obj(F,"qual");
                    Test.Report+=FString::Printf(TEXT("%s  filmqual260 tower rows=%d\n"),Yes(Q,"table")&&Arr(Q,"rows").Num()==12?TEXT("PASS"):TEXT("FAIL"),Arr(Q,"rows").Num());
                }
            }
            if(Name.StartsWith("filmslip260")){
                const bool Back=Name.Contains("back"),Late=Name.Contains("late");
                G920.Turn=0.;
                if(!Back&&(!Late||Frame>=15)){
                    const char* Reading=nullptr;
                    // Test driver only. Countersteer, then progressively
                    // unwind and aim back towards the centre of the road.
                    const char* Feedback="(()=>{const c=apex.race.me;const b=180/Math.PI*Math.atan2(c.lateral,Math.abs(c.axial??c.v));const u=c.s>1530&&Math.abs(b)<4?-.6*(c.yaw+.045*c.x)-.17*c.rate:b*.12-c.rate*.62;return Math.sign(u)*(Math.min(1,Math.abs(u))*179+1)/450})()";
                    if(!drive_eval(VM,Feedback,&Reading)||!Reading){Failure=TEXT("No test steering input");return;}
                    G920.Turn=FCStringAnsi::Atod(Reading);
                }
                const auto& Hinges=Arr(Car,"wheels");
                const double Speed=Num(Car,"v")*3.6,Angle=Deg(D(Arr(Car,"pose"),3));
                const auto Tire=[&](int i){return Hinges.IsValidIndex(i)?D(Hinges[i]->AsArray(),14):0.;};
                const auto Damage=Obj(Car,"damage");
                const double Loss=Num(Damage,"front")+Num(Damage,"nose")+Num(Damage,"body")+Num(Damage,"rear");
                Test.Trace+=FString::Printf(TEXT("%d,%.6f,%.4f,%.4f,%.3f,%.3f,%.4f,%.4f,%.3f,%.3f,%.3f,%.3f\n"),
                    Frame,Num(F,"t")-30.,Num(Car,"s"),Num(Car,"x"),Speed,Angle,G920.Turn,Loss,Tire(0),Tire(1),Tire(2),Tire(3));
                if(Frame==22||Frame==60||Frame==148){
                    bool Good=!G920.Device&&G920.Armed&&RimMode()&&Yes(Obj(F,"options"),"manual")&&!Yes(F,"demo");
                    if(Frame==22&&Back)Good&=Speed>199&&Speed<210&&Angle>100&&Angle<125;
                    if(Frame==60){
                        if(Back)Good&=Speed>168&&Tire(0)<0&&Tire(1)<0&&Tire(2)<0&&Tire(3)<0;
                        else if(Late)Good&=Speed>90&&FMath::Abs(Angle)>68&&Loss>.001;
                        else Good&=Speed>155&&Loss<.001&&FMath::Abs(Angle)<6;
                    }
                    if(Frame==148&&!Back&&!Late)Good&=Loss<.001&&Speed>135&&FMath::Abs(Num(Car,"x"))<1.5&&FMath::Abs(Angle)<5.;
                    Test.Report+=FString::Printf(TEXT("%s  %s frame=%d kmh=%.2f yaw=%.2f x=%.2f damage=%.3f\n"),
                        Good?TEXT("PASS"):TEXT("FAIL"),*Name,Frame,Speed,Angle,Num(Car,"x"),Loss);
                }
            }
            if(Name.StartsWith("filmteam250")){
                if(Frame==10)Pending.Add("T");
                if(Frame==103)Pending.Add(Name.Contains("plan")?"4":Name.Contains("tyres")?"1":Name.Contains("gap")?"2":"7");
                if(Name.Contains("plan")&&Frame==545)Pending.Add("1");
                Gas=.56;
            }
            if(Name=="filmradar240"&&Frame==96)Pending.Add("7");
            if(Name=="filmradar240")Gas=Frame<160?.46:Frame<290?.07:.23;
            if(Name=="filmview240")Gas=Frame<290?.69:.27;
            if(Name=="filmlimit240"){
                Gas=Frame<312?1.:0.;
                if(Frame==109||Frame==222)Pending.Add("E");
                if(Frame>0)Test.Report+=FString::Printf(TEXT("limiter %d %d %d %.0f %s %.5f\n"),Frame-1,I(Obj(F,"revCue"),"band"),int(Yes(Obj(F,"revCue"),"bright")),Num(F,"rpm"),*Str(F,"gear"),Sound.LimiterMix);
            }
            if(Name.StartsWith("filmbay240")&&Frame>0){
                const auto Position=Obj(Car,"bay");
                const auto PitStage=Str(Car,"stage");
                const double MotionTime=Num(Position,"work",-9.);
                int Hands=0;FVector Tyre=FVector::ZeroVector;
                for(auto& Part:PitShop.Parts)if(Part.Mesh&&Part.Mesh->IsVisible()&&!PitShop.Root->IsHidden()){
                    if(Part.Role.StartsWith("baygrip"))Hands++;
                    if(Part.Role=="bayrubber0")Tyre=Part.Mesh->GetRelativeLocation();
                    if(Part.Role.StartsWith("bayleg")||Part.Role.StartsWith("bayrubber")||Part.Role.StartsWith("baygrip")){
                        if(Test.Trace.IsEmpty()){
                            Test.Trace=TEXT("frame,work,part,x,y,z,yaw\n");
                            Test.Trace.Reserve(750000);
                        }
                        const auto V=Part.Mesh->GetRelativeLocation();
                        Test.Trace+=FString::Printf(TEXT("%d,%.5f,%s,%.2f,%.2f,%.2f,%.2f\n"),Frame-1,MotionTime,*Part.Role,
                            V.X,V.Y,V.Z,Part.Mesh->GetRelativeRotation().Yaw);
                    }
                }
                Test.Report+=FString::Printf(TEXT("carry %s %d %s %.4f %.5f %.5f %d %.2f %.2f %.2f %.3f\n"),
                    *Name,Frame-1,*PitStage,MotionTime,Num(Car,"handwheel"),Num(Car,"angle"),Hands,Tyre.X,Tyre.Y,Tyre.Z,Num(Car,"v"));
            }
            if(Name=="filmlearn"){
                if(Frame==3)Pending.Add("U");
                if(Frame==106)Pending.Add("K");
                if(Frame==142||Frame==177)Pending.Add("Down");
                if(Frame==249)Pending.Add("watch");
                if(Frame==440)Pending.Add("handsOn");
                Gas=Frame>=566&&Frame<=704?.94:0.;
                Boost=Frame>=594&&Frame<676;
                if(Frame>0)Test.Report+=FString::Printf(TEXT("school %d %s %s %s %.4f\n"),Frame-1,*Str(F,"ui"),*Str(Obj(F,"tutorial"),"stage"),*Str(Obj(F,"drill"),"id"),Num(Obj(F,"drill"),"progress"));
            }
            if(Name=="filmtrial"){
                if(Frame==58)Pending.Add("prepare");
                if(Frame==86)Pending.Add("modes");
                if(Frame==111)Pending.Add("choose:practice");
                if(Frame==139)Pending.Add("G");
                if(Frame==193||Frame==227)Pending.Add("Left");
                if(Frame==280)Pending.Add("Enter");
                if(Frame==343)Pending.Add("start");
                if(Frame==338||Frame==534){
                    const auto State=Str(F,"state");
                    const double PracticeLeft=Num(Obj(F,"session"),"left");
                    const bool Ready=Frame==338;
                    const bool Good=Str(F,"mode")=="practice"&&(Ready?
                        State=="ready"&&Str(Obj(F,"lobby"),"page")=="modes"&&PracticeLeft==300.:
                        State=="running"&&PracticeLeft<300.&&PracticeLeft>298.);
                    Test.Report+=FString::Printf(TEXT("%s  practice record frame=%d state=%s left=%.3f\n"),Good?TEXT("PASS"):TEXT("FAIL"),Frame,*State,PracticeLeft);
                }
                Gas=Frame>=366?.93:0.;
                if(Frame>0)Test.Report+=FString::Printf(TEXT("practice %d %s %.3f\n"),Frame-1,*Str(F,"state"),Num(Obj(F,"session"),"left"));
            }
            if(Name=="filmheat"||Name=="filmrepair"){
                Gas=Name=="filmheat"&&Frame<167?.84:0.;
                if(Frame>0)Test.Report+=FString::Printf(TEXT("thermal %s %d %.4f %.4f %s %.3f\n"),*Name,Frame-1,
                    Num(Obj(Car,"mechanical"),"temp"),Num(Obj(Car,"mechanical"),"reduction"),*Str(Obj(Car,"pit"),"phase"),Num(Obj(Car,"damage"),"nose"));
            }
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
            if(Name.StartsWith("filmchassis")){
                if(Name=="filmchassisboard"){
                    if(Frame==24||Frame==65)Pending.Add("tune:7:1");
                    if(Frame==116)Pending.Add("tune:8:1");
                    if(Frame==193)Pending.Add("tune:9:-1");
                    if(Frame==250)Pending.Add("tune:10:1");
                    if(Frame==294)Pending.Add("tune:11:-1");
                }else{
                    const bool GT=Name=="filmchassisgt";
                    Gas=GT?.87:Frame<304?1.:Frame>395?.64:0.;
                    Brake=!GT&&Frame>304&&Frame<395?.79:0.;
                    if(Frame>0){
                        const auto Gauge=Obj(F,"rig");
                        const auto& DataRow=Arr(Car,"sensors");
                        if(DataRow.Num()==4)
                            Test.Report+=FString::Printf(TEXT("chassis %s %d %.4f %.4f %.4f %.4f %.4f %.4f\n"),*Name,Frame-1,Num(Car,"v"),Num(Gauge,"frontG"),Num(Gauge,"pitch"),Num(Gauge,"roll"),D(DataRow[0]->AsArray(),0),D(DataRow[0]->AsArray(),1));
                    }
                }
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
    // A clean garage plate for the offline sound comparison. Use the
    // in-game studio, vehicle geometry and paint with no extra overlays.
    if(Name.StartsWith("studio240_")&&Test.Hold>=1){
        GarageYaw=43.;GarageElev=11.;Zoom=.86;
    }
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
            if(Name=="rimtr")WheelRadio=3;
            if(Name=="rimcoachtr")Press=4096;
            if(Press){G920.Pressed=G920.Held=Press;SampleWheel();G920.Pressed=G920.Held=0;}
        }
        if(Test.Hold==14){
            bool Good=!G920.Device&&RimMode()&&Yes(Obj(F,"controls"),"prompts");
            if(Name=="rimpause"||Name=="rimonly")Good&=RimOverlay()&&Str(F,"state")=="paused";
            if(Name=="rimcontrol")Good&=WheelPanel;
            if(Name=="rimphoto")Good&=Photo.Active;
            if(Name=="rimoptions")Good&=Str(Obj(F,"lobby"),"page")=="settings"&&!RimOverlay();
            if(Name=="rimtr")Good&=WheelRadio==3&&Yes(F,"radio");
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
        const auto Bay=Obj(Car,"bay");
        const bool Team=Bay.IsValid();
        Valid&=Wing&&Active==Team;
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
    if((Name.StartsWith("acad")||Name.StartsWith("rimacd"))&&Test.Hold==24){
        const auto Exercise=Obj(F,"drill");
        const bool Choose=Name.EndsWith("nodes")||Name=="acadgt",Watch=Name=="acadfilm";
        bool Good=Choose?Str(F,"ui")=="chapters"&&Arr(F,"chapters").Num()==(Name=="acadgt"?9:10):
            Watch?Str(Obj(F,"tutorial"),"stage")=="ers":Exercise.IsValid()&&!Yes(F,"demo");
        if(Name.EndsWith("done"))Good&=Yes(Exercise,"done")&&Str(F,"state")=="paused"&&!RimOverlay();
        if(Name.EndsWith("ers"))Good&=Yes(Car,"boost")&&Num(F,"power")<1.;
        if(Name=="acadpit")Good&=Str(Car,"stage")=="box";
        if(Name=="acadenter")Good&=Yes(Exercise,"waiting")&&!Obj(F,"feedback");
        Test.Report+=FString::Printf(TEXT("%s  %s school step=%d progress=%.4f\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,I(Exercise,"step"),Num(Exercise,"progress"));
    }
    if((Name.StartsWith("stint")||Name.StartsWith("rimstint"))&&Test.Hold==24){
        const auto Session=Obj(F,"session");
        bool Good=Num(Session,"total")==300&&Arr(F,"cars").Num()==1&&I(F,"laps")==0;
        if(Name.EndsWith("done")||Name=="stintzero")Good&=Str(F,"state")=="finished"&&Num(Session,"left")==0.&&I(Obj(F,"summary"),"laps")==((Name=="stintzero")?0:4);
        if(Name.EndsWith("pause"))Good&=Str(F,"state")=="paused"&&Num(Session,"left")>20&&Num(Session,"left")<23;
        if(Name=="stinttable")Good&=Arr(Session,"log").Num()==4;
        Test.Report+=FString::Printf(TEXT("%s  %s practice remain=%.4f count=%d\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,Num(Session,"left"),I(Session,"completed"));
    }
    if(Name.StartsWith("fault")&&Test.Hold==24){
        const auto Thermal=Obj(Car,"mechanical");
        const bool Chips=Name=="faultchip"||Name=="faultrear";
        const int Count=Debris&&Debris->IsVisible()&&Debris->GetNumSections()?Debris->GetProcMeshSection(0)->ProcVertexBuffer.Num():0;
        int Pieces=0;
        for(const auto& Entry:Arr(F,"cars"))Pieces+=Arr(Entry->AsObject(),"shards").Num();
        bool Good=Chips?Count==Pieces*24&&Arr(Car,"shards").Num()>=6&&Pieces>Arr(Car,"shards").Num():Count==0&&Pieces==0;
        if(Name=="faulthot")Good&=Num(Thermal,"reduction")>.20&&Num(Thermal,"temp")>118;
        if(Name=="faultservice")Good&=Str(Obj(Car,"pit"),"phase")=="cooling"&&PitShop.Root&&!PitShop.Root->IsHidden();
        if(Name=="faultstop"||Name=="faultdnf")Good&=Yes(Thermal,"failed")&&Str(Obj(Car,"crash"),"part")==TEXT("动力单元");
        Test.Report+=FString::Printf(TEXT("%s  %s component fragments=%d temp=%.2f powerloss=%.2f\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,Count/24,Num(Thermal,"temp"),Num(Thermal,"reduction"));
    }
    if((Name.StartsWith("force23")||Name.StartsWith("rimforce"))&&Test.Hold==24){
        const auto Gauge=Obj(F,"traction");
        const bool Legacy=Name.EndsWith("classic");
        bool Good=!G920.Device&&(!Name.StartsWith("rimforce")||RimMode());
        if(Name.EndsWith("grid")||Legacy){
            // The staged home screen puts the model switch on the right.
            // Exercise the same hit target as the full input replay.
            Good&=Str(Obj(F,"lobby"),"page")=="home"&&Pick({1420.,589.})=="F6"&&
                Pick({472.,546.})!="F6"&&Obj(F,"rig").IsValid()!=Legacy;
        }else if(Name.EndsWith("setup")){
            Good&=I(F,"menu")==13&&I(Obj(Obj(F,"draft"),"tuning"),"diffCoast")==30&&Pick({1396.,630.})=="tune:13:1";
        }else if(Name.EndsWith("road")){
            Good&=I(F,"menu")==11&&Pick({1396.,630.}).IsEmpty();
        }else if(Name.EndsWith("off"))Good&=!Gauge;
        else{
            Good&=Gauge.IsValid()&&Arr(Gauge,"wheels").Num()==4&&Num(Gauge,"load")>.01&&Pick({1448.,412.})=="H";
            if(Name=="force23spin")Good&=Yes(Gauge,"spinning")&&!Yes(Obj(F,"rig"),"tc");
            if(Name=="force23exit")Good&=Num(Obj(F,"rig"),"tcMod")>.02;
            if(Name=="force23hill"||Name=="rimforcehill")Good&=Num(Car,"v")>75&&Num(Car,"aero")<.08;
            if(Name=="rimforcehill"){
                const int From=Test.Report.Find(TEXT("hint rimforcehill "));
                const FString Hints=From<0?FString():Test.Report.Mid(From);
                Good&=Yes(F,"unrestricted")&&Hints.Contains(TEXT(" /    高速弯"))&&!Hints.Contains(TEXT(" /    360 KM/H"));
            }
            if(Name=="force23brake")Good&=Num(Gauge,"ax")< -1.5;
            if(Name=="rimforcebraking")Good&=Num(Gauge,"recovered")>300&&Test.Report.Contains(TEXT("hint rimforcebraking 回收 "));
            if(Name=="rimforcepower")Good&=Num(Gauge,"draw")>220&&Test.Report.Contains(TEXT("hint rimforcepower 放电 "));
            if(Name=="rimforcelock")Good&=Yes(Gauge,"locked")&&Test.Report.Contains(TEXT("hint rimforcelock 车轮抱死"));
            if(Name=="force23pouhon"||Name=="rimforcehot")Good&=Num(Gauge,"lat")< -3.;
        }
        Test.Report+=FString::Printf(TEXT("%s  %s grip kmh=%.2f lat=%.3f front=%.3f rear=%.3f load=%.3f power=%.2f torque=%.2f tc=%.4f\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,
            Num(Car,"v")*3.6,Num(Gauge,"lat"),Num(Gauge,"front"),Num(Gauge,"rear"),Num(Gauge,"load"),Num(Gauge,"power"),Num(Gauge,"torque"),Num(Obj(F,"rig"),"tcMod"));
    }
    if(Name.StartsWith("rig210")&&Test.Hold==19){
        const auto VehicleRig=Obj(F,"rig");
        const auto& Sensors=Arr(Car,"sensors");
        const bool Good=Name.Contains("setup")?I(Obj(Obj(F,"draft"),"tuning"),"frontP")==4:
            Sensors.Num()==4&&D(Sensors[0]->AsArray(),0)>120&&D(Sensors[0]->AsArray(),1)>45&&Num(VehicleRig,"frontG")>0.;
        Test.Report+=FString::Printf(TEXT("%s  %s pressure roll %.4f aero %.4f\n"),Good?TEXT("PASS"):TEXT("FAIL"),*Name,Num(VehicleRig,"roll"),Num(VehicleRig,"frontG"));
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
    const int Frames=Name=="controls"?973:Name.StartsWith("audio")?932:Record?415:Name.StartsWith("perf")?300:Test.Shot==0?80:Name.StartsWith("seat_")?9:40;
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
    auto RimTap=[&](int Code){
        G920.Connected=G920.Armed=true;
        G920.Held=G920.Pressed=Code;SampleWheel();G920.Held=G920.Pressed=0;
    };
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
    const auto Lobby=Obj(F,"lobby");
    const auto Page=Str(Lobby,"page"),Action=Str(Lobby,"action");
    auto Modes=[&](){Dispatch("navHome");Dispatch("prepare");Dispatch("modes");};
    auto StartMode=[&](){Modes();Dispatch("start");};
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
    case 19:Click(719,698,"light:sunset");break;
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
    case 28:TestValue(Page=="home"&&State=="ready","accelerator cannot launch from home");Tap(EKeys::Enter);break;
    case 29:TestValue(Page=="event"&&State=="ready","first confirmation opens event");Tap(EKeys::Enter);break;
    case 30:TestValue(Page=="modes"&&Action=="choose:race"&&State=="ready","second confirmation highlights mode");Tap(EKeys::Enter);break;
    case 31:TestValue(Page=="modes"&&Action=="start"&&State=="ready","explicit mode selection before starting");Tap(EKeys::Enter);break;
    case 32:Key(EKeys::W,false);break;
    case 34:Key(EKeys::W);break;
    case 38:TestValue(State=="countdown"&&Num(F,"gas")>.9,"throttle during countdown");break;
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
    case 247:TestValue(Page=="event"&&State=="ready","tab from grid enters preparation");Tap(EKeys::Tab);break;
    case 248:TestValue(Page=="modes","tab opens competition choices");Click(656,705,"choose:qualifying");break;
    case 249:TestValue(Str(F,"mode")=="qualifying"&&Arr(F,"cars").Num()==6&&State=="ready","qualifying has a timed field");Dispatch("navHome");break;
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
    case 309:Click(1353,710,"prepare");break;
    case 310:TestValue(Page=="event","weather shortcut in preparation");Tap(EKeys::Y);break;
    case 312:TestValue(U=="setup"&&I(F,"menu")==10,"weather focus");Click(1428,246,"weather:dynamic");break;
    case 314:Click(1302,314,"pattern:clearing");break;
    case 316:TestValue(Str(Obj(F,"draft"),"compound")=="wet"&&D(Arr(F,"forecast"),0)>.8,"rain forecasts");Tap(EKeys::Escape);break;
    case 318:Click(916,722,"shows");break;
    case 319:TestValue(Page=="shows","circuit instruction menu");Click(194,716,"U");break;
    case 321:TestValue(Obj(F,"tutorial").IsValid()&&Yes(F,"star"),"enter guided lap");Tap(EKeys::C);break;
    case 323:TestValue(Yes(Obj(F,"tutorial"),"tried"),"try camera");Tap(EKeys::H);break;
    case 325:TestValue(Yes(F,"tele"),"try telemetry");Tap(EKeys::T);break;
    case 327:TestValue(Yes(F,"radio"),"try radio");Tap(EKeys::Three);break;
    case 329:TestValue(!Str(F,"subtitle").IsEmpty(),"try tyre report");Tap(EKeys::P);break;
    case 331:TestValue(State=="paused","pause lesson");Tap(EKeys::Escape);break;
    case 333:TestValue(State=="ready"&&!Obj(F,"tutorial"),"leave lesson");Tap(EKeys::Gamepad_DPad_Left);break;
    case 334:TestValue(Page=="shows"&&Action=="F7","demonstration wrap");Tap(EKeys::Gamepad_DPad_Right);break;
    case 335:TestValue(Page=="shows"&&Action=="U","gamepad selects tutorial");Tap(EKeys::Gamepad_FaceButton_Bottom);break;
    case 337:TestValue(Obj(F,"tutorial").IsValid(),"gamepad start lesson");Tap(EKeys::Gamepad_FaceButton_Right);break;
    case 340:TestValue(State=="ready","gamepad leave lesson");Click(1413,721,"F7");break;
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
    case 390:Dispatch("navHome");Dispatch("settings");break;
    case 391:TestValue(Page=="settings","control settings in general menu");Click(675,735,"F9");break;
    case 393:TestValue(WheelPanel&&State=="ready"&&Pick({110.,715.}).IsEmpty(),"wheel page blocks grid clicks");Tap(EKeys::W);break;
    case 395:TestValue(WheelPanel&&State=="ready","pedal check cannot start race");Click(1250,792,"wheelClose");break;
    case 398:TestValue(State=="ready"&&!WheelPanel,"wheel returns to grid");Tap(EKeys::G);break;
    case 400:Tap(EKeys::Y);break;
    case 402:TestValue(U=="tune","wheel tuning context");Click(1171,154,"F9");break;
    case 404:TestValue(WheelPanel&&U=="tune","wheel tuning overlay");Tap(EKeys::Gamepad_FaceButton_Right);break;
    case 406:TestValue(!WheelPanel&&U=="tune","wheel returns to tuning");Tap(EKeys::Escape);break;
    case 408:Tap(EKeys::Escape);break;
    case 410:TestValue(State=="ready"&&U.IsEmpty(),"wheel to race");StartMode();break;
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
    case 452:TestValue(!G920.Connected&&!G920.Device&&!WheelPanel,"hardware isolation");StartMode();break;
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
    case 477:StartMode();break;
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
    case 514:TestValue(!Yes(Obj(F,"music"),"open")&&Str(Obj(F,"music"),"key")=="dawn","leaving preview returns to menu music");StartMode();break;
    case 516:TestValue(Str(Obj(F,"music"),"key")=="radar","race music ready");Tap(EKeys::RightBracket);break;
    case 518:TestValue(Str(Obj(F,"music"),"key")=="tunnel","next song");Tap(EKeys::F10);break;
    case 520:TestValue(State=="paused"&&Yes(Obj(F,"music"),"open"),"music screen stops car");G920.Connected=true;G920.Pressed=2;SampleWheel();break;
    case 522:TestValue(!Yes(Obj(F,"music"),"open")&&State=="countdown","wheel leaves music");Tap(EKeys::Backslash);break;
    case 524:TestValue(!Yes(Obj(F,"music"),"on"),"race radio off");Dispatch("home");break;
    case 526:TestValue(Yes(Obj(F,"music"),"on")&&State=="ready","menu channel remained on");Tap(EKeys::Backslash);break;
    case 528:Tap(EKeys::G);break;
    case 530:Tap(EKeys::Y);break;
    case 532:TestValue(U=="tune","extended chassis options");Click(1400,273,"tune:7:1");break;
    case 534:TestValue(I(Obj(Obj(F,"draft"),"tuning"),"trim")==1,"aerodynamic setup click");Tap(EKeys::Down);break;
    case 536:TestValue(I(F,"menu")==8,"select aero balance");Tap(EKeys::Right);break;
    case 538:TestValue(I(Obj(Obj(F,"draft"),"tuning"),"balance")==1,"balance input");Tap(EKeys::Escape);break;
    case 540:Tap(EKeys::Escape);break;
    case 542:TestValue(State=="ready"&&U.IsEmpty(),"return after tuning");break;
    case 544:Modes();break;
    case 545:Click(176,735,"choose:practice");break;
    case 546:TestValue(Obj(F,"session")&&Arr(F,"cars").Num()==1&&Str(F,"mode")=="practice","qualifying to practice");Tap(EKeys::G);break;
    case 548:TestValue(U=="setup","practice options");Click(646,205,"option:0:-1");break;
    case 550:TestValue(I(Obj(F,"draft"),"minutes")==10,"set practice clock");Tap(EKeys::Down);break;
    case 552:TestValue(I(F,"menu")==3,"no opponents in practice");Tap(EKeys::Enter);break;
    case 554:TestValue(Num(Obj(F,"session"),"left")==600,"saved practice length");Tap(EKeys::U);break;
    case 556:TestValue(Obj(F,"tutorial").IsValid(),"school from practice");Click(1274,63,"chapters");break;
    case 558:TestValue(U=="chapters"&&Arr(F,"chapters").Num()==10,"F1 chapter list");Click(281,356,"chapter:2");break;
    case 560:TestValue(I(F,"menu")==2,"click ERS node");Click(1350,701,"watch");break;
    case 562:TestValue(Str(Obj(F,"tutorial"),"stage")=="ers","watch selected ERS lesson");Click(1055,63,"handsOn");break;
    case 564:TestValue(Yes(Obj(F,"drill"),"waiting")&&!Yes(F,"demo")&&!Obj(F,"feedback"),"start interactive hands-on drill");Tap(EKeys::K);break;
    case 566:TestValue(U=="chapters"&&I(F,"menu")==2,"current objective remembered");Click(268,246,"chapter:0");break;
    case 568:Click(872,702,"handsOn");break;
    case 570:TestValue(Yes(Obj(F,"drill"),"waiting")&&Str(Obj(F,"drill"),"id")=="sight","wait for view action");Tap(EKeys::C);break;
    case 572:TestValue(Yes(Obj(F,"drill"),"done")&&State=="paused"&&!Obj(F,"summary"),"actual action completes only one goal");Tap(EKeys::Enter);break;
    case 574:TestValue(Str(Obj(F,"drill"),"id")=="grip","next exercise");Tap(EKeys::P);break;
    case 576:TestValue(State=="paused","pause interactive lesson");Tap(EKeys::N);break;
    case 578:TestValue(Yes(Obj(F,"drill"),"waiting")&&State=="running","retry current node");Tap(EKeys::Escape);break;
    case 580:TestValue(State=="ready"&&Num(Obj(F,"session"),"left")==600,"restore practice after school");StartMode();break;
    case 582:Tap(EKeys::P);break;
    case 584:TestValue(State=="paused"&&Obj(F,"session"),"pause timed session");Click(711,711,"sessionFinish");break;
    case 586:TestValue(State=="finished"&&Yes(Obj(F,"summary"),"practice")&&!Yes(Obj(F,"summary"),"valid"),"zero lap result");Tap(EKeys::N);break;
    case 588:TestValue(State=="countdown"&&Num(Obj(F,"session"),"left")==600,"restart clock");Dispatch("home");break;
    case 590:Dispatch("control:wheel");break;
    case 592:Tap(EKeys::U);break;
    case 594:G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=64;SampleWheel();break;
    case 596:TestValue(U=="chapters","G920 VIEW opens school nodes");G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=1;SampleWheel();break;
    case 598:TestValue(Yes(Obj(F,"drill"),"waiting"),"G920 starts hands-on lesson");G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=8;SampleWheel();break;
    case 600:TestValue(Yes(Obj(F,"drill"),"done"),"G920 camera completes lesson");G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=256;SampleWheel();break;
    case 602:TestValue(Yes(Obj(F,"drill"),"waiting"),"G920 LSB retries current lesson");Dispatch("home");break;
    case 604:StartMode();break;
    case 606:G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=2048;SampleWheel();break;
    case 608:TestValue(State!="paused","shifter slot cannot open pause menu");G920.Connected=G920.Armed=true;G920.Held=G920.Pressed=1024;SampleWheel();break;
    case 610:{
        G920.Connected=G920.Armed=true;
        const int Index=WheelCommands().IndexOfByPredicate([](const FRimCommand& Cmd){return Cmd.Action=="sessionFinish";});
        TestValue(Index>=0&&State=="paused"&&RimOverlay(),"G920 Xbox opens practice menu");
        if(Index>=0)SelectRimCommand(Index);
        break;
    }
    case 612:TestValue(State=="finished"&&Yes(Obj(F,"summary"),"practice"),"G920 can end practice");Dispatch("home");break;
    case 614:Dispatch("control:keyboard");break;
    case 616:TestValue(!Obj(F,"drill")&&!Obj(F,"tutorial")&&State=="ready","academy inputs isolated");break;
    case 618:Test.PhotoTime=Yes(Obj(Obj(F,"options"),"tuning"),"sim")?1.:0.;Tap(EKeys::F6);break;
    case 620:TestValue(Obj(F,"rig").IsValid()!=(Test.PhotoTime>.5),"F6 changes the actual driver model");Click(1420,589,"F6");break;
    case 622:TestValue(Obj(F,"rig").IsValid()==(Test.PhotoTime>.5),"F6 returns preferred model");Dispatch("control:wheel");break;
    case 624:G920.Connected=G920.Armed=true;G920.Pressed=G920.Held=256;SampleWheel();break;
    case 626:TestValue(Obj(F,"rig").IsValid()!=(Test.PhotoTime>.5),"G920 LSB model switch on grid");Dispatch("control:keyboard");break;
    case 628:if(!Obj(F,"rig"))Dispatch("F6");break;
    case 630:Tap(EKeys::G);break;
    case 632:Tap(EKeys::Y);break;
    case 634:TestValue(U=="tune","enter F1 setup");Click(1394,572,"tune:12:1");break;
    case 636:TestValue(I(Obj(Obj(F,"draft"),"tuning"),"diffDrive")==40,"F1 power diff setting");Tap(EKeys::Down);break;
    case 638:TestValue(I(F,"menu")==13,"F1 coast setting highlighted");Click(1167,630,"tune:13:-1");break;
    case 640:Tap(EKeys::Enter);break;
    case 642:Tap(EKeys::Enter);break;
    case 644:TestValue(I(Obj(F,"rig"),"diffCoast")==20&&I(Obj(F,"rig"),"diffDrive")==40,"F1 differential settings applied");StartMode();break;
    case 646:Tap(EKeys::H);break;
    case 648:TestValue(Obj(F,"traction").IsValid()&&Arr(Obj(F,"traction"),"wheels").Num()==4,"F1 wheel demands shown");Click(1448,412,"H");break;
    case 650:TestValue(!Yes(F,"tele")&&!Obj(F,"traction"),"close grip display");Dispatch("home");break;
    case 652:Test.QuitAccepted=false;Click(1491,56,"settings");break;
    case 653:TestValue(Page=="settings"&&State=="ready","home opens general settings");Click(1396,721,"more");break;
    case 654:TestValue(!ExitPrompt&&Page=="more"&&State=="ready","more settings subpage");Tap(EKeys::Up);break;
    case 656:TestValue(Action=="exit","exit is last item");Tap(EKeys::Enter);break;
    case 658:TestValue(ExitPrompt&&!ExitYes&&State=="ready","exit prompt defaults to continue");Tap(EKeys::Enter);break;
    case 660:TestValue(!ExitPrompt&&!Test.QuitAccepted&&Page=="more","enter continues safely");Tap(EKeys::Escape);break;
    case 661:TestValue(Page=="settings","back one level");Tap(EKeys::Escape);break;
    case 662:TestValue(Page=="home"&&!ExitPrompt,"back to grid from more");Tap(EKeys::Q);break;
    case 664:TestValue(Page=="home"&&!ExitPrompt&&State=="ready","no direct Q exit");Tap(EKeys::Escape);break;
    case 665:TestValue(Page=="settings"&&Action=="more","Escape opens remembered setting");Tap(EKeys::Enter);break;
    case 666:TestValue(Page=="more"&&Action=="exit"&&!ExitPrompt,"return to exit");Tap(EKeys::W);Tap(EKeys::Enter);break;
    case 668:TestValue(State=="ready"&&ExitPrompt&&!ExitYes,"more blocks launch");Click(662,516,"quitCancel");break;
    case 670:TestValue(!ExitPrompt&&Page=="more","cancel exit by click");Tap(EKeys::P);Dispatch("control:wheel");break;
    case 672:RimTap(128);break;
    case 674:TestValue(Page=="settings"&&!ExitPrompt,"G920 MENU opens settings");RimTap(1);break;
    case 675:TestValue(Page=="more"&&Action=="exit","G920 A opens more");RimTap(1);break;
    case 676:TestValue(ExitPrompt&&!ExitYes,"G920 exit in more");RimTap(8192);break;
    case 678:TestValue(ExitPrompt&&ExitYes,"D-pad selects exit");RimTap(2);break;
    case 680:TestValue(!ExitPrompt&&!Test.QuitAccepted,"G920 B cancels exit");RimTap(2);break;
    case 681:TestValue(Page=="settings","G920 B returns to general settings");RimTap(2);break;
    case 682:TestValue(Page=="home","B returns to grid");Dispatch("control:keyboard");break;
    case 684:Tap(EKeys::Gamepad_Special_Right);break;
    case 685:TestValue(Page=="settings","gamepad settings");Tap(EKeys::Gamepad_FaceButton_Bottom);break;
    case 686:TestValue(Page=="more","gamepad more");Tap(EKeys::Gamepad_FaceButton_Bottom);break;
    case 688:Click(947,519,"quitAccept");break;
    case 690:TestValue(Test.QuitAccepted&&!ExitPrompt,"explicit exit reaches platform request");Modes();break;
    case 691:Click(967,717,"choose:race");break;
    case 692:TestValue(Str(F,"mode")=="race","return to race for pre-race settings");Tap(EKeys::G);break;
    case 694:Click(839,294,"difficulty:ace");break;
    case 696:TestValue(Str(Obj(F,"draft"),"level")=="ace"&&I(F,"menu")==2,"mouse sets AI strength");Click(1467,245,"weather:dynamic");break;
    case 698:Click(1431,312,"pattern:random");break;
    case 700:TestValue(Arr(F,"forecast").IsEmpty()&&Str(Obj(F,"draft"),"pattern")=="random","random hides future curve");Click(842,742,"light:night");break;
    case 702:TestValue(Str(Obj(F,"draft"),"light")=="night","night without weather change");Tap(EKeys::Enter);break;
    case 704:TestValue(Yes(F,"night")&&Str(Obj(F,"options"),"level")=="ace"&&Str(Obj(F,"options"),"pattern")=="random","saved night random and AI");Dispatch("control:wheel");break;
    case 706:Tap(EKeys::G);break;
    case 708:RimTap(16384);RimTap(16384);RimTap(32768);break;
    case 710:TestValue(I(F,"menu")==2&&Str(Obj(F,"draft"),"level")=="pro","wheel changes opponent strength");RimTap(2);break;
    case 712:TestValue(Str(Obj(F,"options"),"level")=="ace","wheel cancel keeps AI strength");Dispatch("control:keyboard");Tap(EKeys::Y);break;
    case 714:Click(1133,244,"weather:overcast");Tap(EKeys::Enter);break;
    case 716:StartMode();break;
    case 881:TestValue(State=="running","night driver running");Tap(EKeys::T);break;
    case 883:TestValue(RadioChoices()==5&&RadioCommand(1)==2&&RadioCommand(2)==4&&RadioCommand(4)==7,"five combined TR commands");Click(122,529,"1");break;
    case 885:TestValue(Str(F,"subtitle").Contains(TEXT("胎温"))&&Str(F,"subtitle").Contains(TEXT("适合")),"vehicle and tyre report");Tap(EKeys::T);Tap(EKeys::Five);break;
    case 887:TestValue(Str(F,"subtitle").Contains(TEXT("前车"))||Str(F,"subtitle").Contains(TEXT("后车")),"gaps and lap report");Tap(EKeys::T);Tap(EKeys::Seven);break;
    case 889:TestValue(Str(F,"subtitle").Contains(TEXT("阴天"))&&Obj(F,"weatherTip"),"fixed forecast and advice");Tap(EKeys::T);Tap(EKeys::Four);break;
    case 891:TestValue(Obj(F,"strategy")&&RadioChoices()>=2,"pit options");Click(166,502,"2");break;
    case 893:TestValue(!Obj(F,"strategy")&&Yes(Obj(Car,"pit"),"planned"),"early pit option selected");Tap(EKeys::B);break;
    case 895:TestValue(!Yes(Obj(Car,"pit"),"planned"),"manual cancellation");RimTap(4096);break;
    case 897:TestValue(Yes(F,"radio"),"wheel radio opens");RimTap(16384);RimTap(16384);RimTap(1);break;
    case 899:TestValue(Obj(F,"strategy")&&RadioChoices()>=2,"wheel strategy choices");RimTap(2);break;
    case 901:TestValue(!Yes(F,"radio")&&!Obj(F,"strategy")&&!Rewind,"wheel strategy back cannot rewind");Dispatch("home");break;
    case 903:TestValue(Page=="home","grid is stage one");Dispatch("control:wheel");break;
    case 905:G920.Gas=.62;RimTap(0);break;
    case 906:TestValue(State=="ready"&&Page=="home","G920 throttle cannot start on home screen");G920.Gas=0;RimTap(1);break;
    case 908:TestValue(Page=="event"&&Action=="modes","G920 A prepares");RimTap(1);break;
    case 910:TestValue(Page=="modes"&&Action=="choose:race","G920 A enters modes without launching");RimTap(32768);break;
    case 912:TestValue(Action=="choose:qualifying","G920 selects qualifying");RimTap(1);break;
    case 914:TestValue(Action=="start"&&Str(F,"mode")=="qualifying"&&State=="ready","G920 must confirm launch");RimTap(16);break;
    case 916:TestValue(!Yes(Obj(F,"qual"),"short")&&Num(Obj(F,"qual"),"left")==1080,"right paddle changes format");RimTap(32);break;
    case 918:TestValue(Yes(Obj(F,"qual"),"short")&&State=="ready","left paddle returns short format");RimTap(1);break;
    case 920:TestValue(State=="countdown"&&Obj(F,"qual")&&Arr(F,"cars").Num()>=4,"G920 launches timed field");RimTap(1024);break;
    case 922:TestValue(State=="paused"&&Obj(F,"qual"),"G920 logo pauses qualifying");Dispatch("home");break;
    case 924:TestValue(Page=="home"&&State=="ready","restart returns home");Dispatch("control:keyboard");Tap(EKeys::N);Tap(EKeys::W);Dispatch("start");break;
    case 926:TestValue(Page=="home"&&State=="ready","home gate");Click(1319,719,"prepare");break;
    case 928:TestValue(Page=="event"&&State=="ready","stage 2");Tap(EKeys::N);Tap(EKeys::W);Dispatch("start");break;
    case 930:TestValue(Page=="event"&&State=="ready","stage 2 gate");Click(663,718,"settings");break;
    case 932:TestValue(Page=="settings"&&Str(Lobby,"origin")=="event","event settings origin");Click(964,723,"display");break;
    case 934:TestValue(Page=="display","nested graphics settings");Tap(EKeys::Escape);break;
    case 936:TestValue(Page=="settings","return to general settings");Tap(EKeys::Escape);break;
    case 938:TestValue(Page=="event","settings returns to original stage");Click(1352,716,"modes");break;
    case 940:TestValue(Page=="modes"&&State=="ready","stage 3");Tap(EKeys::Equals);break;
    case 942:TestValue(!Yes(Obj(F,"qual"),"short"),"keyboard format adjustment");Tap(EKeys::Hyphen);break;
    case 944:TestValue(Yes(Obj(F,"qual"),"short"),"keyboard reverses format");Click(1340,723,"start");break;
    case 946:TestValue(State=="countdown"&&Obj(F,"qual"),"mouse confirms qualifying");Tap(EKeys::P);break;
    case 948:TestValue(State=="paused","pause on release");Tap(EKeys::End);break;
    case 950:TestValue(Yes(Obj(F,"qual"),"waiting")&&State=="running","early return waits for the field");Tap(EKeys::P);break;
    case 952:TestValue(State=="paused"&&Yes(Obj(F,"qual"),"waiting"),"can pause classification");Tap(EKeys::Enter);break;
    case 954:TestValue(State=="running"&&Yes(Obj(F,"qual"),"waiting"),"resume classification");Dispatch("home");break;
    case 956:TestValue(Page=="home"&&State=="ready","leave classification");break;
    case 306:TestValue(U=="garage"&&Cam->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance==0,"photo to garage focus");Tap(EKeys::Escape);break;
    }
    Sample();
}
