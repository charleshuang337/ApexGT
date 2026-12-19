#include "ApexSession.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "Misc/App.h"

using namespace Apex;
double FMix::Play(int Id,double Rate)
{
    FClip& Loop=Tracks[Id];
    if(Loop.Length<2)return 0;
    const auto* Samples=reinterpret_cast<const int16*>(Library.GetData())+Loop.At;
    const int Index=int(Loop.Head);
    const int Next=Index+1==Loop.Length?0:Index+1;
    const double Value=FMath::Lerp(double(Samples[Index]),double(Samples[Next]),Loop.Head-Index);
    Loop.Head+=Rate;
    if(Loop.Head>=Loop.Length)Loop.Head-=Loop.Length;
    return Value*(1./32768);
}
double FMix::ImpactAt(int Slot,int Sample) const
{
    const auto& Clip=Tracks[Slot];
    if(Sample<0||Sample>=Clip.Length)return 0.;
    return reinterpret_cast<const int16*>(Library.GetData())[Clip.At+Sample]*(1./32768.);
}

void FMix::WriteTap(const FString& Target)
{
    if(!Capture||OutputTap.IsEmpty())return;
    // This is the exact stereo stream delivered to the sound component.
    TArray<uint8> Bytes;
    Bytes.Append(reinterpret_cast<const uint8*>("RIFF____WAVEfmt "),16);
    auto U32=[&](uint32 Val){Bytes.Append(reinterpret_cast<const uint8*>(&Val),4);};
    auto U16=[&](uint16 Val){Bytes.Append(reinterpret_cast<const uint8*>(&Val),2);};
    U32(16);U16(1);U16(2);U32(48000);U32(192000);U16(4);U16(16);
    Bytes.Append(reinterpret_cast<const uint8*>("data"),4);U32(OutputTap.Num());
    Bytes.Append(OutputTap);
    const int32 Size=Bytes.Num()-8;
    FMemory::Memcpy(Bytes.GetData()+4,&Size,4);
    FFileHelper::SaveArrayToFile(Bytes,*Target);
    OutputTap.Reset();
}
void FMix::Setup(AActor* Host)
{
    FString TestCase;
    Capture=FParse::Value(FCommandLine::Get(),TEXT("ApexTest="),TestCase,false)&&(TestCase.Contains(TEXT("audio"))||TestCase.Contains(TEXT("film")));
    MeasureMix=TestCase.Contains(TEXT("mixcost"));
    Capture|=MeasureMix;
    if(!Capture&&!Host->GetWorld()->AllowAudioPlayback())return;
    Echo.SetNumZeroed(2783);
    auto Clips=Read("recordings.json");
    const char* Keys[]={"idle","torque","clutch","honda","howl","jag","rev12","twelve","cuda","pulse","shout","crowd","formula","paddock","flyby","flyby","crowd"};
    FFileHelper::LoadFileToArray(Library,*DataPath("recordings.pcm"));
    for(int k=0;k<17;k++){
        auto& Region=Arr(Clips,Keys[k]);
        const int At=int(D(Region,0)),Len=int(D(Region,1));
        if(At>=0&&Len>4&&(At+Len)*2<=Library.Num())Tracks[k]={At,Len,double((k*4127)%Len)};
    }
    // Discrete license-bearing WAVs are staged next to the game content.
    // The original engine mix also works on its own if any file is missing.
    const TCHAR* Extras[]={TEXT("grid"),TEXT("pack"),TEXT("hybrid"),TEXT("remove"),TEXT("fasten"),TEXT("snap"),
        TEXT("shingle"),TEXT("brush"),TEXT("screech"),TEXT("glass-rain"),TEXT("roof-rain"),TEXT("splash")};
    FieldLoaded=TrackAudio=true;
    for(int k=0;k<12;k++){
        TArray<uint8> SoundBytes;
        const FString Path=FPaths::ProjectContentDir()/TEXT("FieldRecordings")/(FString(Extras[k])+TEXT(".wav"));
        if(!FFileHelper::LoadFileToArray(SoundBytes,*Path)||SoundBytes.Num()<1800||SoundBytes.Num()>1920044||SoundBytes.Num()%2){
            if(k<6)FieldLoaded=false;else TrackAudio=false;
            continue;
        }
        const uint8* Audio=SoundBytes.GetData();
        uint32 Hz=0,Size=0;
        FMemory::Memcpy(&Hz,Audio+24,4);FMemory::Memcpy(&Size,Audio+40,4);
        if(FMemory::Memcmp(Audio,"RIFF",4)||FMemory::Memcmp(Audio+8,"WAVEfmt ",8)||FMemory::Memcmp(Audio+36,"data",4)||
           Hz!=48000||Audio[20]!=1||Audio[22]!=1||Audio[34]!=16||Size!=uint32(SoundBytes.Num()-44)){
            if(k<6)FieldLoaded=false;else TrackAudio=false;
            continue;
        }
        Tracks[17+k]={Library.Num()/2,int(Size/2),0.};
        Library.Append(Audio+44,int(Size));
    }
    // One compact set of 48 kHz high-RPM textures. The per-car cut timing
    // is synthesized during playback rather than baked into a warning beep.
    RevBank=Read("limiter.json");
    TArray<uint8> HighRev;
    if(RevBank&&FFileHelper::LoadFileToArray(HighRev,*DataPath("limiter.pcm"))&&HighRev.Num()%2==0){
        RevStart=Library.Num()/2;RevSamples=HighRev.Num()/2;Library.Append(HighRev);
    }
    FFileHelper::LoadFileToArray(PCM,*DataPath("voice.pcm"));
    Bank=Read("voice.json");
    if(Capture)return;
    Motor=NewObject<USoundWaveProcedural>(Host);
    Motor->SetSampleRate(48000);
    Motor->NumChannels=2;
    Motor->Duration=INDEFINITELY_LOOPING_DURATION;
    Motor->bLooping=false;
    Motor->SoundGroup=SOUNDGROUP_Default;
    Motor->bProcedural=true;
    Motor->bCanProcessAsync=true;
    Speaker=NewObject<UAudioComponent>(Host);
    Speaker->bAutoActivate=false;Speaker->bAutoDestroy=false;
    Speaker->bAllowSpatialization=false;Speaker->bIsUISound=true;
    Speaker->SetSound(Motor);
    Speaker->SetupAttachment(Host->GetRootComponent());
    Host->AddInstanceComponent(Speaker);
    Speaker->RegisterComponent();Speaker->Play();
}
void FMix::Update(const J& F,const J& Car,const J& Model,bool Cockpit)
{
    if(!Capture&&(!Motor||!Speaker))return;
    const FString State=Str(F,"state");
    const bool Finish=State=="finished";
    const double Film=Num(Obj(F,"climate"),"water"),RainLevel=Num(Obj(F,"climate"),"rain");
    const auto Exercise=Obj(F,"drill");
    const bool Picker=Str(F,"ui")=="chapters";
    const bool Enabled=!Yes(F,"muted")&&!Yes(F,"rewind");
    const bool Active=(State=="running"||State=="countdown"||State=="retiring"||Finish)&&Enabled&&!Picker&&!Yes(Exercise,"waiting")&&!Yes(Obj(F,"qual"),"waiting");
    // A successful action freezes the car on the same tick that may have
    // queued an engineer reply. Keep this voice separate from engine gain.
    const bool Teaching=Exercise&&Enabled&&!Picker&&(State=="running"||Yes(Exercise,"done"));
    if((!Active&&!Teaching)||Yes(F,"reset")){
        if(!Picker||!Enabled||Yes(F,"reset")){VoiceIndex=Speech.Num();VoicePhase=0;}
        LastCount=-1;Shift=0;Crash=0;
        if(Yes(F,"reset")){
            LastGear=-1;ServiceHead=-1;Pulse=0;PreviousHit=0;
            if((Active||Teaching)&&Motor)Motor->ResetAudio();
        }
    }
    const auto& Words=Arr(F,"voice");
    if((Active||Teaching)&&Words.Num()){
        Speech.Reset();VoiceIndex=0;
        Speech.AddZeroed(1750);
        for(const auto& W:Words){
            const auto& Clip=Arr(Bank,W->AsString());
            int Start=int(D(Clip,0)),Length=int(D(Clip,1));
            if(Start>=0&&Length>0&&(Start+Length)*2<=PCM.Num())
                Speech.Append(reinterpret_cast<int16*>(PCM.GetData())+Start,Length);
        }
        Pulse=.98;SignalHz=990;
    }
    const int Countdown=FMath::CeilToInt(Num(F,"count"));
    if(Active&&!Finish&&LastCount!=Countdown){
        if(LastCount>=0||Countdown>0){Pulse=1.;SignalHz=Countdown>0?518:1090;}
        LastCount=Countdown;
    }
    const int Gear=FCString::Atoi(*Str(F,"gear"));
    if(Gear!=LastGear&&Active&&LastGear>0)Shift=Gear>LastGear?1.:-1.;
    LastGear=Gear;
    const double Impact=Num(F,"impact");
    if(Active&&Impact>PreviousHit+.13)Crash=FMath::Min(1.,.39+Impact);
    PreviousHit=Impact;
    const int Count=MeasureMix?FMath::Clamp(FMath::RoundToInt(FApp::GetDeltaTime()*48000.),1,9600):Capture?800:FMath::Min(9600,3328-Motor->GetAvailableAudioByteCount()/4);
    if(Count<=0)return;
    const double Speed=Sat(Num(Car,"v")/98.);
    const FString Engine=Str(Model,"engine");
    double Fire=Engine.StartsWith("V12")?6:Engine.StartsWith("V10")?5:Engine.StartsWith("V8")?4:Engine.StartsWith("V6")?3:Str(Model,"body")=="prototype"?4:2;
    const double Demand=Num(F,"gas");
    const int Profile=Str(Model,"category")=="f1"?0:Str(Model,"category")=="f2"?1:
        Str(Model,"category")=="jdm"?2:Fire>4?3:Str(Model,"category")=="nascar"?4:
        Str(Model,"category")=="lemans"?5:Str(Model,"category")=="sport"?6:7;
    const double Limit=Num(Model,"redline")/60;
    const FString Id=Str(Car,"vehicle");
    if(RevModel!=Id){
        RevModel=Id;LimiterMix=LimiterPhase=0.;CutSmooth=1.;Tracks[29]={};
        const auto& Data=Arr(RevBank,Id);
        if(Data.Num()==5){
            const int At=int(D(Data,0)),Length=int(D(Data,1));
            if(At>=0&&Length>8000&&Length<=RevSamples&&At<=RevSamples-Length){
                Tracks[29]={RevStart+At,Length,0.};
                CutRate=FMath::Clamp(D(Data,2),6.,21.);
                CutDuty=FMath::Clamp(D(Data,3),.20,.70);
                Ignitions=FMath::Clamp(D(Data,4),1.,8.);
            }
        }
    }
    if(!Active||Yes(F,"reset")){LimiterMix=LimiterPhase=0.;CutSmooth=1.;}
    const bool AtLimit=Active&&!Finish&&Yes(Obj(F,"revCue"),"limiter")&&Tracks[29].Length>8000;
    if(AtLimit&&LimiterMix<.001)LimiterPhase=0.;
    if(Tracks[29].Length>0)Fire=Ignitions;
    // The 120 Hz simulation already accounts for gear changes, clutch slip and limiter.
    // RPM is converted to revolutions per second exactly once before pitch modulation.
    const double Target=FMath::Clamp(Num(F,"rpm")/60.,0.,Limit*1.015);
    const FString Venue=Str(F,"track");
    const double Distance=Wrap(Num(Car,"s"),Venue=="spa"?7004:Venue=="sarthe"?13626:4023);
    const double StartAbs=FMath::Min(Distance,(Venue=="spa"?7004:Venue=="sarthe"?13626:4023)-Distance);
    double Stands=Sat(1.-(StartAbs-(Venue=="daytona"?480:175))/112.);
    if(Venue=="spa")for(double Mark:{689.,948.,3592.,6436.})
        Stands=FMath::Max(Stands,Sat(1.-FMath::Abs(Distance-Mark)/147));
    if(Venue=="sarthe")for(double Mark:{512.,1189.,7664.,9710.,10054.,13201.})
        Stands=FMath::Max(Stands,Sat(1.-FMath::Abs(Distance-Mark)/180));
    const double Reaction=Sat(Num(Obj(F,"venue"),"reaction"));
    const double WeatherGate=1.-.23*Sat(Num(Obj(F,"climate"),"rain"));
    const double CrowdTarget=Finish?.69:Stands*(State=="countdown"?.4:.145+.29*Reaction)*(Cockpit?.48:1.)*WeatherGate;
    const int Side=Venue=="daytona"?1:-1;
    const bool Open=Yes(Model,"open"),Boost=Yes(Car,"boost");
    const double Slip=Num(F,"skid"),Brake=Num(Car,"brake");
    const double TargetVol=(.091+.097*Demand)*(Cockpit?.93:1.);
    const double Stall=Obj(Car,"crash")?Sat(1-Num(Obj(Car,"crash"),"elapsed")/.81):1.;
    const auto Camera=Obj(F,"trackCam");
    double GapToCamera=0,Range=12;
    if(Camera){
        const FVector CameraDelta=(Vec(Arr(Camera,"pos"))-Vec(Arr(Car,"xyz")))*.01;
        const auto& Pose=Arr(Car,"pose");
        const FVector Travel=FRotator(Deg(D(Pose,1)),Deg(D(Pose,0)),0).Vector();
        Range=FMath::Max(1.,CameraDelta.Size());
        GapToCamera=FVector::DotProduct(CameraDelta,Travel);
    }
    const double Doppler=Camera?343./(343.-GapToCamera/Range*Num(Car,"v")):1.;
    const double CamGain=Camera?FMath::Min(1.,19./Range):1.;
    const double FlyPan=Camera?Num(Camera,"side")*GapToCamera/Range*.46:0.;
    const bool WheelView=I(F,"cam")==4&&!Camera;
    // Mix the actual contacts. Tarmac outside the line needs no gravel layer.
    double Goals[2][6]={};
    const auto& Patches=Arr(Car,"wheels");
    for(int j=0;j<Patches.Num();j++){
        const auto& P=Patches[j]->AsArray();
        const auto Ground=P[5]->AsString();
        const double Film0=Sat(D(P,11)),Weight=.28+.22*Sat(D(P,6)/3.2);
        double* Channel=Goals[j%2];
        if(Ground=="gravel")Channel[0]+=Weight*(1.-.33*Film0);
        else if(Ground=="grass")Channel[1]+=Weight;
        else if(Ground=="curb")Channel[2]+=Weight;
        else if(Ground=="concrete")Channel[3]+=Weight;
        if(D(P,8)>.5)Channel[4]+=Weight;
        Channel[5]+=Weight*Film0;
    }
    const double SurfaceSpeed=Sat(Speed*3.4),Rolling=FMath::Sqrt(Speed);
    const double GravelRate=.64+.91*Speed;
    const double RattleHz=Num(Car,"v")*.5;
    const double ContactVolume=SurfaceSpeed*(Camera?.29:WheelView?1.17:Cockpit?.72:1.);
    const double SkidPitch=.685+.17*Speed-.077*Slip;
    const bool RoofRain=Cockpit&&!Open&&!Camera;
    const double RainBed=RainLevel*(RoofRain?.258:.103);
    const double NumFlatHz=Num(Car,"v")/(UE_TWO_PI*.26);
    const double Ambient=Camera?.28:WheelView?1.31:1.;
    const double Stroke=FMath::Abs(FMath::Sin(UE_TWO_PI*Num(Obj(F,"climate"),"sweep")));
    const double RubTarget=(Cockpit&&!Open&&!Camera)?Sat(RainLevel*5.)*(.012+.057*Stroke):0.;
    const double ClackTarget=(Cockpit&&!Open&&!Camera&&RainLevel>.01)?Sat((.16-Stroke)*6.25):0.;
    double Near=0,Pan=0,OtherRev=0;
    for(auto& R:Arr(F,"cars")){
        auto O=R->AsObject();double Gap=Num(O,"gap");if(!I(O,"id")||FMath::Abs(Gap)>85)continue;
        double Power=Sat(1-FMath::Abs(Gap)/78);
        if(Power>Near){
            Near=Power;Pan=FMath::Clamp((Num(O,"x")-Num(Car,"x"))*.188,-.82,.82);
            OtherRev=(40+Num(O,"v")*1.7)*FMath::Clamp(1.-FMath::Sign(Gap)*(Num(O,"v")-Num(Car,"v"))/340.,.75,1.29);
        }
    }
    const bool Modern=FieldLoaded&&Profile==0;
    const bool Workshop=FieldLoaded&&Active&&Str(Car,"stage")=="box";
    const auto Pit=Obj(Car,"pit");
    const bool FixWing=Workshop&&Yes(Pit,"replacingWing");
    const int DuctStart=Workshop&&Yes(Pit,"cooling")?(FixWing?499200:124800):-1;
    if(Workshop){
        const int Current=FMath::RoundToInt((Num(Pit,"duration")-Num(Pit,"remain")-Num(Pit,"delay"))*48000.);
        if(Current<0)ServiceHead=-1;
        else if(ServiceHead<0||FMath::Abs(ServiceHead-Current)>5136)ServiceHead=Current;
    }else ServiceHead=-1;
    const double PackTarget=Modern&&Active&&!Finish?Near*Near*(State=="countdown"?.46:.225)*(Cockpit?.65:1.):0.;
    TArray<int16> Output;
    Output.SetNumUninitialized(Count*2);
    const bool WithMusic=ReadMusic(F,Count);
    constexpr double Step=2.*UE_PI/48000.;
    auto Sin=[](double V){return double(FMath::Sin(float(V)));};
    for(int i=0;i<Count;++i){
        const double Dirt=Noise.FRand()*2.-1.;
        Wind+=(Dirt-Wind)*.082;Hi+=(Dirt-Hi)*.52;
        Rev+=(Target*Doppler-Rev)*.00169;
        const double Hz=Rev*(1.+.002*Sin(Tick*19)+.007*Wind)*(1.-.134*Shift);
        Phase+=Step*Hz;OppPhase+=Step*OtherRev;Whine+=Step*(Speed*1587.+Rev*3.14);Turbo+=Step*(410+Rev*5.99);Tick+=Step;
        Slips+=Step*(768+246*Slip+47*Sin(Tick*12)+232*Wind);
        if(Phase>UE_PI*8)Phase-=UE_PI*8;
        if(OppPhase>UE_PI*8)OppPhase-=UE_PI*8;
        if(Tick>UE_PI*16)Tick-=UE_PI*16;
        if(Whine>UE_PI*2)Whine-=UE_PI*2;
        if(Turbo>UE_PI*2)Turbo-=UE_PI*2;
        if(Slips>UE_PI*2)Slips-=UE_PI*2;
        LimiterMix+=((AtLimit?1.:0.)-LimiterMix)*(AtLimit?.0031:.0058);
        double SparkLoss=0.,Bark=0.;
        if(LimiterMix>.0001&&Tracks[29].Length>0){
            const double Ratio=FMath::Clamp(Rev/Limit,.69,1.22);
            LimiterPhase+=CutRate*Ratio*(1.+.026*Sin(Tick*2.9))/48000.;
            if(LimiterPhase>=1.)LimiterPhase-=1.;
            // Combustion cuts alternate with firing pulses. Short envelopes
            // avoid discontinuities when RPM crosses the redline or shifts.
            const double Edge=Sat((LimiterPhase-(1.-CutDuty))/.036)*Sat((1.-LimiterPhase)/.023);
            const double Prior=CutSmooth;
            CutSmooth+=((1.-Edge)-CutSmooth)*.012;
            SparkLoss=LimiterMix*(1.-CutSmooth);
            const double Attack=FMath::Max(0.,CutSmooth-Prior)*31.;
            Bark=LimiterMix*(.64*Play(29,Ratio*(1.-.024*SparkLoss))*(.17+.83*CutSmooth)+
                 Attack*(.084*Hi+.08*Sin(Phase*Fire*1.5)));
        }
        const double Cycle=Phase*Fire+.077*Sin(Phase)+.041*Sin(Phase*1.5);
        const double Exhaust=Sin(Cycle)*.59+Sin(2*Cycle+.44)*.3+Sin(3*Cycle-.56)*.21+Sin(4*Cycle)*.12+Sin(6*Cycle+.15)*.083;
        const double SubOrder=Sin(Phase)*.25+Sin(Phase*1.5+.3)*.17+Sin(Phase*.5)*.073;
        const double Intake=(Open?.22:.37)*Sin(Cycle*.5+.118*Sin(Tick*5));
        const double Mechanical=(.028+.029*Speed)*Sin(Whine)+(.025*Demand+(Boost?.077:0))*Sin(Turbo);
        const double Cut=1.-.81*FMath::Max(0.,Shift);
        const double Valve=(Exhaust+SubOrder+Intake)*TargetVol*Cut+.035*Hi*(Demand+.22);
        const double Crackle=(.129*FMath::Abs(Shift)+.018*Brake*Speed)*(Hi+Sin(Phase)*.58);
        double Gravel=0.,Brush=0.,Scrub=0.,Roof=0.,Sluice=0.;
        if(TrackAudio){
            const bool Loose=Goals[0][0]+Goals[1][0]+Bed[0][0]+Bed[1][0]>.0001;
            const bool Soft=Goals[0][1]+Goals[1][1]+Bed[0][1]+Bed[1][1]>.0001;
            if(Loose)Gravel=Play(23,GravelRate);
            if(Soft)Brush=Play(24,.83+Speed*.58);
            if(Slip>.012)Scrub=Play(25,SkidPitch);
            if(RainLevel>.002){
               Roof=Play(26,.972+Speed*.04)*.71;
               if(RoofRain)Roof+=.61*Play(27,1.046);
            }
            if(Film>.01||Goals[0][5]+Goals[1][5]+Bed[0][5]+Bed[1][5]>.008)Sluice=Play(28,.78+.66*Speed);
        }
        // The pulse train follows physical curb spacing, with two harmonics for joints.
        const double CurbTone=Sin(RattlePhase)+.42*Sin(2.*RattlePhase+.347)+.22*Hi;
        RattlePhase+=Step*RattleHz;if(RattlePhase>UE_TWO_PI)RattlePhase-=UE_TWO_PI;
        TyreBeat+=Step*NumFlatHz;if(TyreBeat>UE_TWO_PI)TyreBeat-=UE_TWO_PI;
        const double Knock=Sin(TyreBeat)+.33*Sin(3.*TyreBeat);
        double Surface[2]={};
        for(int j=0;j<2;j++){
            double* Channel=Bed[j];
            for(int k=0;k<6;k++)Channel[k]+=(Goals[j][k]-Channel[k])*.00165;
            Surface[j]=ContactVolume*(Channel[0]*(Gravel*.64+Wind*.21+Hi*.087)+
                Channel[1]*(Brush*.51+Wind*.18+Hi*.125)+Channel[2]*CurbTone*.115+
                Channel[3]*(.032*Hi+.033*Wind)+Channel[4]*(.104*Knock+.061*Hi)+
                Channel[5]*Sluice*(.135+.14*Rolling));
        }
        const double Road=Speed*(.16+.13*Speed)*Wind+Roof*RainBed;
        const double Squeal=(.056*Sin(Slips)+.024*Sin(1.981*Slips)+.045*Hi+.276*Scrub)*Slip;
        const double Transient=(.39*Sin(Tick*82)+.32*Hi+.47*Wind)*Crash;
        // Layer exhaust orders, intake and road noise. No pitch adjustment is performed on speech.
        const double Normal=Sat(Rev/(Limit*Doppler)), Pitch=Normal*Doppler*(1.-.07*Shift+.002*Wind);
        Load+=(Demand-Load)*.00135;
        Stand+=(CrowdTarget-Stand)*.00028;
        OppSpeed+=(OtherRev-OppSpeed)*.00054;
        FarEngine+=((Finish?0.:Near*Near)-FarEngine)*.00056;
        OppSide+=(Pan-OppSide)*.00073;
        const double Idle=Play(Profile==2?2:0,.57+Pitch*1.64);
        double Body=0,Roar=0;
        switch(Profile){
        case 0: // Formula: low-order turbo pulse with a recorded high-rev harmonic layer.
            Body=Play(9,.39+Pitch*1.21)*.66+Play(1,.61+Pitch*1.26)*.48;
            Roar=Play(12,.24+Pitch*.94)*(Modern?.493:.71)+Play(13,.17+Pitch*1.05)*(Modern?.223:.34);
            if(Modern)Roar+=Play(19,.378+Pitch*.883)*.518;
            break;
        case 1: Body=Play(5,.41+Pitch*.86);Roar=Play(8,.22+Pitch*.84)*.89+Play(15,.33+Pitch*.61)*.27;break;
        case 2: Body=Play(3,.34+Pitch*.87);Roar=Play(4,.21+Pitch*.97);break;
        case 3: Body=Play(7,.32+Pitch*1.37);Roar=Play(10,.22+Pitch*1.35)*.74+Play(6,.4+Pitch*1.44)*.34;break;
        case 4: Body=Play(5,.28+Pitch*.73)*.88+Play(2,.53+Pitch*1.1)*.36;Roar=Play(8,.14+Pitch*.83)*.78+Play(1,.45+Pitch*.97)*.62;break;
        case 5: Body=Play(9,.32+Pitch*.87);Roar=Play(8,.18+Pitch*.83)*.74+Play(15,.23+Pitch*.72)*.42;break;
        case 6: Body=Play(1,.35+Pitch*1.37);Roar=Play(5,.24+Pitch*.93);break;
        default: Body=Play(7,.26+Pitch*1.06);Roar=Play(8,.16+Pitch*1.01)*.85+Play(10,.28+Pitch*.72)*.28;break;
        }
        const double Pull=Sat((Normal-.28)*2.2);
        const double OnCam=Sat((Normal-.57)*2.67);
        const double Field=(Idle*(1-.81*Pull)*.73+Body*Pull*(1.-OnCam*.64)+Roar*OnCam*.85)*
            (.49+.42*Load)*(.71+.29*Cut);
        Rain+=(Dirt-Rain)*.41;
        Wet+=((.064*RainLevel+.149*Film*Speed)-Wet)*.001;
        BladeRub+=(RubTarget-BladeRub)*.0016;
        BladeClack+=(ClackTarget-BladeClack)*.0028;
        const double Glass=BladeRub*(.73*Wind+.22*Hi)+BladeClack*(.035*Sin(Tick*137)+.093*Wind);
        const double Downpour=Wet*(Rain*.69+Wind+.32*(Dirt-Hi))*(Cockpit?.72:WheelView?1.24:1.)+Glass;
        const double EngineMix=Finish?0.:CamGain*Stall*((Field+.63*Valve)*(1.-.70*SparkLoss)+Mechanical*.61+Crackle+Bark)+Road*.7*Ambient+Squeal*CamGain+Transient+Downpour;
        Filter+=(EngineMix-Filter)*(Cockpit?.21:.62);
        Low+=(Filter-Low)*.019;
        GridBed+=(PackTarget-GridBed)*.00044;
        const double Surround=Modern?GridBed*((1.-Speed)*Play(17,.945+.095*Normal)+
            (.16+.72*Speed)*Play(18,.73+.0039*OppSpeed)):0.;
        const double Rival=Surround+FarEngine*(.037*(Sin(OppPhase*Fire)+.55*Sin(OppPhase*2))+
            .26*Play(14,.29+OppSpeed*.0043));
        double RoarCrowd=(Play(11,1)*.75+Play(16,.916)*.62)*Stand*(VoiceIndex<Speech.Num()?.46:1.);
        const bool Speaking=!Picker&&VoiceIndex<Speech.Num();
        const double Tx=Speaking?FMath::Tanh(Speech[VoiceIndex]/12800.)*.41:0.;
        if(Speaking&&++VoicePhase==3){++VoiceIndex;VoicePhase=0;}
        const double Radio=Tx+.109*Pulse*Sin(Tick*SignalHz);
        Level+=((Active?1.:0.)-Level)*.002;
        const double Dry=(Filter+Low*.22+Rival)*(VoiceIndex<Speech.Num()?.39:1.);
        const double Bounce=Echo[EchoIndex];Echo[EchoIndex]=float(Dry+.19*Bounce);
        const double Tail=Echo[(EchoIndex+711)%Echo.Num()];
        EchoIndex=(EchoIndex+1)%Echo.Num();
        double Inward=0,Outward=0;
        if(Workshop&&ServiceHead>=0){
            // Two staggered wheel guns per side. Their cursors advance at the
            // sample rate and realign only on a discontinuity such as rewind.
            const int P=ServiceHead;
            const double ReleaseL=ImpactAt(20,P-6240)+.63*ImpactAt(20,int((P-8157)*1.088));
            const double ReleaseR=ImpactAt(20,int((P-9161)*.972))+.67*ImpactAt(20,int((P-14354)*1.084));
            const double TightenL=ImpactAt(21,int((P-75936)*1.049))+.68*ImpactAt(21,int((P-82088)*1.142));
            const double TightenR=ImpactAt(21,P-78720)+.59*ImpactAt(21,int((P-84966)*1.158));
            const double Socket=ImpactAt(22,P-44231)+.85*ImpactAt(22,int((P-67032)*1.106));
            const double Gain=(Cockpit?.24:.43)*(VoiceIndex<Speech.Num()?.58:1.);
            const double Unbolt=FixWing?ImpactAt(20,int((P-131520)*1.07))+.75*ImpactAt(22,P-153600):0.;
            const double Latch=FixWing?ImpactAt(22,P-411840)+.68*ImpactAt(21,int((P-427200)*1.11)):0.;
            Inward=Gain*(ReleaseL+TightenL+.24*Socket+.48*Unbolt+.32*Latch);
            Outward=Gain*(ReleaseR+TightenR+.24*Socket+.33*Unbolt+.55*Latch);
            if(DuctStart>=0&&P>=DuctStart){
                const int C=P-DuctStart;
                Inward+=Gain*(.46*ImpactAt(22,C-37440)+.36*ImpactAt(22,int((C-135360)*.94)));
                Outward+=Gain*(.38*ImpactAt(22,int((C-48768)*1.06))+.39*ImpactAt(22,C-148800));
            }
        }
        if(Workshop)++ServiceHead;
        const double SurfaceGate=Finish?0.:VoiceIndex<Speech.Num()?.38:1.;
        const double Mid=Dry+(Teaching?0.:Radio);
        const double Guidance=Teaching?Radio:0.;
        // Lower the music only, ahead of the spoken radio samples. Track
        // speed is clocked at 48 kHz even in accelerated lap playback.
        const bool Talk=Speaking;
        Duck+=((Talk?.17:1.)-Duck)*(Talk?.0027:.000072);
        const double MusicL=WithMusic?Duck*MusicBed[2*i]:0.;
        const double MusicR=WithMusic?Duck*MusicBed[2*i+1]:0.;
        const double LSide=SurfaceGate*(Surface[0]+Surface[1]*.21),RSide=SurfaceGate*(Surface[1]+Surface[0]*.21);
        Output[2*i]=int16(FMath::Tanh(MusicL+Guidance+Level*(Mid+LSide+Inward+.21*Outward+Filter*FlyPan-Rival*OppSide+(.07+Stands*.136)*Bounce+RoarCrowd*(1-.38*Side)))*29000);
        Output[2*i+1]=int16(FMath::Tanh(MusicR+Guidance+Level*(Mid+RSide+Outward+.21*Inward-Filter*FlyPan+Rival*OppSide+(.07+Stands*.136)*Tail+RoarCrowd*(1+.38*Side)))*29000);
        Pulse*=SignalHz>1010?.99979:.99957;
        Shift*=.99948;Crash*=.99975;
    }
    if(MeasureMix){MixedSamples+=Count;return;}
    if(Capture){OutputTap.Append(reinterpret_cast<const uint8*>(Output.GetData()),Output.Num()*2);return;}
    Motor->QueueAudio(reinterpret_cast<uint8*>(Output.GetData()),Output.Num()*2);
}
