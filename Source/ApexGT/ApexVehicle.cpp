#include "ApexSession.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/BlueprintFunctionLibrary.h"

using namespace Apex;
namespace
{
void Fill(UCanvas* C,float X,float Y,float W,float H,FLinearColor Color)
{
    FCanvasTileItem Rect(FVector2D(X,Y),FVector2D(W,H),Color);
    Rect.BlendMode=SE_BLEND_Opaque;
    C->DrawItem(Rect);
}
void Damped(double& Pos,double& Speed,double Target,double Dt,double Omega)
{
    // Critically damped suspension. Closed form also stays stable at a long frame.
    const double Offset=Pos-Target,B=Speed+Omega*Offset,A=FMath::Exp(-Dt*Omega);
    Pos=Target+(Offset+B*Dt)*A;
    Speed=(Speed-Omega*B*Dt)*A;
}
}
void FApexSession::Label(FRig& Rig,const J& Driver)
{
    Rig.Number=I(Driver,"number");
    const auto& Field=Arr(F,"cars");
    const auto& Places=Arr(Obj(F,"summary"),"podium");
    TSet<int> Taken;
    for(auto& R:Field)Taken.Add(I(R->AsObject(),"number"));
    int Empty=1;
    TMap<int,int> Boxes;
    for(int j=0;j<12;j++){
        while(Taken.Contains(Empty))++Empty;
        Boxes.Add(j,j<Field.Num()?I(At(Field,j),"number"):Empty++);
    }
    for(auto& B:Rig.Materials){
        const FString Tag=B.Fx;
        if(Tag=="eventboard"&&EventDisplay.IsValid()){
            B.MID->SetTextureParameterValue("Base",EventDisplay.Get());
            B.Color(FLinearColor(1.7f,1.72f,1.78f));continue;
        }
        if(Tag=="mirror"||Tag=="dash"||Tag=="aux"){
            B.MID->SetTextureParameterValue("Base",Tag=="mirror"?Rear:Display);
            B.Color(Tag!="mirror"?FLinearColor(1.58f,1.67f,1.8f):FLinearColor(.83f,.86f,.88f));continue;
        }
        bool Box=Tag.StartsWith("box"),Pod=Tag.StartsWith("podplace"),Bib=Tag.StartsWith("bib"),Suit=Tag.StartsWith("overall");
        if(Tag!="chassisnumber"&&Tag!="door"&&Tag!="license"&&!Box&&!Pod&&!Bib&&!Suit)continue;
        const int Index=Box?FCString::Atoi(*Tag.Mid(3)):FCString::Atoi(*Tag.Right(1));
        J Person=Pod||Bib||Suit?At(Places,Index):Driver;
        if(!Person)continue;
        const auto V=Vehicle(Str(Person,"vehicle"));
        const int Number=Box?Boxes.FindRef(Index):I(Person,"number");
        const FLinearColor Team=RGB(I(V,"color"));
        if(Suit){B.Color(Team);continue;}
        const FLinearColor White=RGB(0xf6f7f7),Black=RGB(0x101421);
        const bool License=Tag=="license";
        FLinearColor BG=License?White:Box?(Index?RGB(0x26374b):RGB(0xda0d25)):FLinearColor::Black;
        const int H=Box||Bib||Pod?256:License||Tag=="door"?172:512;
        if(Tag=="door"&&Str(V,"category")=="lemans")BG=White;
        auto* RT=UKismetRenderingLibrary::CreateRenderTarget2D(PC,512,H,RTF_RGBA8,BG);
        UKismetRenderingLibrary::ClearRenderTarget2D(PC,RT,BG);
        FDrawToRenderTargetContext Ctx;FVector2D Size;UCanvas* C=nullptr;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(PC,RT,C,Size,Ctx);
        if(C){
            if(Pod){
                Text(C,Dig(Index+1),256,90,175,Index==0?RGB(0xffd256):White,1,.5,476);
                Text(C,Str(V,"mark")+TEXT("    #")+Two(Number),256,209,42,White,1,.5,490);
            }else if(Box)Text(C,TEXT("BOX  ")+Two(Number),256,124,113,White,1,.5,485);
            else if(License)Text(C,Str(V,"key").ToUpper()+TEXT("   ")+Two(Number),256,83,77,Black,1,.5,474);
            else{
                const bool Dark=(Team.GetLuminance()>.44f||BG==White)&&!Bib;
                if(Dark&&BG!=White)B.Color(RGB(0x0d1821));
                Text(C,Dig(Number),256,H*(Tag=="chassisnumber"?.417:.5),H*.84,BG==White?Black:White,1,.5,474);
                if(Tag=="chassisnumber")Fill(C,48,414,416,36,RGB(I(V,"accent")));
            }
        }
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(PC,Ctx);
        B.MID->SetTextureParameterValue("Base",RT);
    }
}
void FApexSession::UpdateTimingDisplay()
{
    if(!EventDisplay.IsValid()||Str(F,"track")!="spa")return;
    // A single display drives the LED screens. Use the race clock, so the
    // picture freezes when paused and can go backwards during flashback.
    const int Tick=FMath::FloorToInt(Num(F,"t")*4);
    const auto State=Str(F,"state");
    if(Tick==LastBoardTick&&State==BoardState&&!Yes(F,"reset"))return;
    BoardState=State;LastBoardTick=Tick;
    const auto& Runners=Arr(F,"cars");
    TArray<int32, TInlineAllocator<12>> Positions;
    for(int k=0;k<Runners.Num();++k)Positions.Add(k);
    Positions.StableSort([&](int32 A0,int32 B){
        const auto ACar=At(Runners,A0),BCar=At(Runners,B);
        if(Yes(ACar,"retired")!=Yes(BCar,"retired"))return !Yes(ACar,"retired");
        if(Num(ACar,"finish")&&Num(BCar,"finish"))return Num(ACar,"finish")<Num(BCar,"finish");
        return Num(ACar,"s")>Num(BCar,"s");
    });
    const double Rain=Num(Obj(F,"climate"),"rain");
    const bool Wet=Rain>.05;
    const auto Accent=Yes(F,"blue")?RGB(0x4487fa):Wet?RGB(0x53d3ff):RGB(0x43dca3);
    const auto White=RGB(0xfff7e6),Muted=RGB(0xb3c6d4),Bright=RGB(0xfccd50);
    FDrawToRenderTargetContext Context;
    FVector2D Size;
    UCanvas* C=nullptr;
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(PC,EventDisplay.Get(),C,Size,Context);
    if(C){
        Fill(C,0,0,1024,512,RGB(0x09121c));
        Fill(C,0,0,1024,13,Accent);
        Fill(C,0,13,1024,90,RGB(0x1a2734));
        Text(C,TEXT("SPA"),37,55,56,White,1);
        Text(C,TEXT("LAP  ")+Dig(I(F,"lap"))+TEXT(" / ")+Dig(I(F,"laps")),500,56,46,White,3,.5);
        Text(C,Wet?TEXT("WET"):TEXT("DRY"),975,54,41,Accent,3,1);
        if(Runners.Num()<=1){
            Text(C,Str(Model,"mark"),42,186,55,Muted,3,0,764);
            Text(C,TEXT("#")+Two(I(Car,"number")),970,185,61,Bright,3,1);
            Text(C,Clock(Num(F,"lapTime")),512,324,121,White,3,.5,955);
        }else{
            for(int n=0;n<FMath::Min(3,Positions.Num());n++){
                const int K=Positions[n];
                const auto Driver=At(Runners,K),Spec=Vehicle(Str(Driver,"vehicle"));
                const double Row=164+103*n;
                Fill(C,20,Row-47,984,97,K==0?RGB(0x243c48):RGB(0x121e2c));
                Fill(C,160,Row-31,16,62,RGB(I(Spec,"color")));
                Text(C,Dig(n+1),80,Row,65,n==0?Bright:White,3,.5);
                Text(C,Str(Spec,"mark"),214,Row,51,White,1,0,506);
                Text(C,TEXT("#")+Two(I(Driver,"number")),969,Row,61,White,3,1);
            }
        }
        Fill(C,0,437,1024,2,Accent);
        Text(C,Yes(F,"star")?TEXT("STAR LAP"):State=="ready"?TEXT("STARTING GRID"):TEXT("SPA  -  FRANCORCHAMPS"),512,474,35,Muted,3,.5);
    }
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(PC,Context);
    // The canvas resolves mip zero. Refresh the smaller levels also sampled
    // by screens 50-200 m ahead of the driver, retaining the drawing.
    EventDisplay->UpdateResourceImmediate(false);
}
void FApexSession::Dashboard()
{
    if(Elapsed-LastDash<.031)return;
    LastDash=Elapsed;
    const auto V=Vehicle(Str(Car,"vehicle")),Compound=Obj(Obj(Catalog,"tyres"),Str(Car,"compound"));
    const bool ERS=Yes(V,"manualERS"),BrakeOn=Num(Car,"brake")>.01;
    const auto Electric=Yes(Car,"boost")?RGB(0x37d9ff):RGB(0x32f3b7);
    const double Meter=ERS?Num(F,"power"):BrakeOn?Num(Car,"brake"):Num(F,"gas");
    const int Rpm=I(F,"rpm"),Kph=FMath::RoundToInt(Num(Car,"v")*3.6);
    const float Rev=float(Rpm)/FMath::Max(1,I(V,"redline"));
    const auto White=RGB(0xfafcff),Ice=RGB(0x9fb9cf),Green=RGB(0x32f3b7),Red=RGB(0xff3043);
    FDrawToRenderTargetContext Ctx;FVector2D Size;UCanvas* C=nullptr;
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(PC,Display,C,Size,Ctx);
    if(C){
        Fill(C,0,0,512,320,RGB(0x080b10));
        const auto Cue=Obj(F,"revCue");
        const int Band=I(Cue,"band");const bool Bright=Yes(Cue,"bright");
        for(int i=0;i<15;i++)Fill(C,18.f+32*i,14,26,Band?21:15,RevLamp(i,Rev,Band,Bright));
        if(ERS){
            // Central wheel display: gear remains the visual anchor. The outer
            // fields come from the current lap, battery and four contact patches.
            Fill(C,15,50,15,213,RGB(0x192634));
            const int Blocks=FMath::Clamp(FMath::RoundToInt(Meter*22.),0,22);
            for(int j=0;j<Blocks;j++)Fill(C,15,251-j*9,15,7,Yes(Car,"boost")?Electric:RGB(0x4282ef));
            Text(C,Dig(Kph),103,85,68,White,0,.5,127);
            Text(C,"KM/H",105,132,25,Ice,0,.5,112);
            Text(C,GearName(F),230,129,148,White,0,.5,124);
            Text(C,Str(Compound,"letter"),225,224,43,FLinearColor::FromSRGBColor(FColor::FromHex(Str(Compound,"color"))),0,.5);
            Text(C,Clock(Num(F,"lapTime")),486,73,39,White,0,1,184);
            const int Delta=FMath::RoundToInt(Num(Car,"frontG")*100.);
            Text(C,FString::Printf(TEXT("F  %.2f G"),Delta/100.),485,121,26,RGB(0xfbe170),0,1,174);
            Text(C,TEXT("L")+Dig(I(F,"lap")),45,183,31,White,0,0,104);
            Text(C,TEXT("P")+Dig(FMath::Max(1,I(F,"rank"))),45,227,31,Ice,0,0,104);
            const auto& TyresNow=Arr(Car,"wheels");
            for(int k=0;k<TyresNow.Num()&&k<4;k++){
                const double Temp=D(TyresNow[k]->AsArray(),3);
                const float A=318+(k%2)*85,B=150+(k/2)*45;
                const auto Color=Temp>123.?Red:Temp<58.?RGB(0x6ec7ff):Green;
                Fill(C,A,B,80,40,Color);
                Text(C,Dig(FMath::RoundToInt(Temp)),A+40,B+20,33,RGB(0x06121a),0,.5,75);
            }
            Text(C,Pct(Meter),51,285,32,Electric,0,0,116);
            Text(C,Dig(Rpm/10*10)+TEXT(" RPM"),489,285,32,Rev>.86?RGB(0xffcf51):White,0,1,223);
            Fill(C,165,281,123,7,RGB(0x243043));
            Fill(C,165,281,123*Sat(BrakeOn?Num(Car,"brake"):Num(F,"gas")),7,BrakeOn?Red:Green);
        }else{
        Fill(C,174,48,164,184,RGB(0x21303a));
        Text(C,GearName(F),256,133,174,White,0,.5);
        Text(C,Dig(Kph),85,116,69,White,0,.5,155);Text(C,"KM/H",85,177,30,Ice,0,.5);
        Text(C,"LAP",424,96,32,Ice,0,.5);
        Text(C,Dig(I(F,"lap"))+TEXT("/")+Dig(I(F,"laps")),424,161,54,White,0,.5,154);
        Text(C,Str(Compound,"letter"),40,264,44,FLinearColor::FromSRGBColor(FColor::FromHex(Str(Compound,"color"))),0,.5);
        Text(C,ERS?TEXT("ERS ")+Pct(Meter):TEXT("#")+Two(I(Car,"number")),155,267,35,Electric,0,.5,182);
        Text(C,Dig(Rpm/10*10)+TEXT(" RPM"),385,265,37,Rev>.86?RGB(0xffcf51):White,0,.5,228);
        Fill(C,13,298,486,9,RGB(0x223440));Fill(C,13,298,float(486*Meter),9,BrakeOn&&!ERS?Red:Electric);
        }
        // Adjacent halves of one texture keep both displays synchronized without an extra scene capture.
        if(!Yes(V,"open")){
            const FString Body=Str(V,"body"),Id=Str(V,"key");
            const bool Sport=Body=="prototype"||Body=="stock";
            const bool Analogue=Body=="jdm"||Id=="cgt"||Id=="f40"||Id=="mcf1";
            const auto Accent=Sport?RGB(0x67f2d6):Analogue?RGB(0xfba845):RGB(0x83cff9);
            Fill(C,512,0,512,320,RGB(0x070d16));
            Fill(C,512,0,512,53,RGB(0x14212c));
            Text(C,Str(V,"mark").ToUpper(),533,25,31,White,1,0,213);
            Text(C,Sport?"TYRE TEMP":Analogue?"ENGINE":"SPORT",994,25,29,Accent,0,1,196);
            Fill(C,532,51,471,3,Accent);
            if(Sport){
                const auto& W=Arr(Car,"wheels");
                for(int k=0;k<4&&k<W.Num();k++){
                    const auto& Values=W[k]->AsArray();
                    const double Temp=D(Values,3),Wear=D(Values,1);
                    const int X=536+235*(k%2),Y=70+97*(k/2);
                    const auto Color=Wear>.8||Temp>119||D(Values,8)>.5?Red:Temp<68?RGB(0x63b1ff):Green;
                    Fill(C,X,Y,219,86,RGB(0x14202c));Fill(C,X,Y,6,86,Color);
                    Text(C,k==0?"FL":k==1?"FR":k==2?"RL":"RR",X+20,Y+36,33,Ice,0);
                    Text(C,Dig(FMath::RoundToInt(Temp))+TEXT("°"),X+195,Y+36,55,White,0,1,116);
                    Fill(C,X+15,Y+69,184,7,RGB(0x384454));Fill(C,X+15,Y+69,float(184*(1.-Sat(Wear))),7,Color);
                }
                Text(C,"P"+Dig(I(F,"rank")),534,287,36,White,0);
                Text(C,Clock(Num(F,"lapTime"),2),1000,287,39,Accent,0,1);
            }else{
                auto Stroke=[&](FVector2D A,FVector2D B,float Width,FLinearColor Color){
                    FCanvasLineItem Item(A,B);
                    Item.SetColor(Color);Item.LineThickness=Width;C->DrawItem(Item);
                };
                const int Ceiling=FMath::Max(250,((I(V,"max")+49)/50)*50);
                for(int k=0;k<2;k++){
                    const FVector2D Center(647+k*240,174);
                    const auto Direction=[](double Ratio){
                        const double Theta=UE_PI*(.75+1.5*Ratio);
                        return FVector2D(FMath::Cos(Theta),FMath::Sin(Theta));
                    };
                    const double Ratio=Sat(k?Rev:double(Kph)/Ceiling);
                    const int N=Analogue?44:54;
                    for(int j=0;j<=N;j++){
                        const double T=double(j)/N;
                        const FVector2D Radial=Direction(T);
                        auto Color=T>.83&&k?Red:T<=Ratio?Accent:RGB(0x4c5e6b);
                        Stroke(Center+Radial*double(j%(Analogue?4:6)?89:79),Center+Radial*98.,j%4?4:6,Color);
                    }
                    if(Analogue)Stroke(Center-Direction(Ratio)*15.,Center+Direction(Ratio)*74.,5,Red);
                    Fill(C,Center.X-4,Center.Y-4,8,8,White);
                    Text(C,Dig(k?Rpm/10*10:Kph),Center.X,217,k?34:44,White,0,.5,126);
                    Text(C,k?"RPM":"KM/H",Center.X,265,25,Ice,0,.5,118);
                }
                Fill(C,535,301,465,6,RGB(0x243443));Fill(C,535,301,float(Meter*465),6,BrakeOn?Red:Accent);
            }
        }
    }
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(PC,Ctx);
}
namespace {
double PitBlend(double A,double B,double T)
{
    const double R=Sat((T-A)/(B-A));
    return R*R*(3.-2.*R);
}
struct FServiceMotion {
    double Work=-1,Raise=0,WheelOut=0,Travel=0,Pull=0,Carry=0,Meet=0;
    bool NewSet=false,Wing=false,NewWing=false,Present=false;
    FVector WingOffset=FVector::ZeroVector;
    FServiceMotion(bool InBox,const J& Pit,double Garage)
    {
        if(!InBox)return;
        const double Left=Num(Pit,"remain");
        Work=Num(Pit,"duration")-Left-Num(Pit,"delay");
        if(Work<0)return;
        Present=true;
        Raise=8.*PitBlend(.08,.39,Work)*PitBlend(.02,.32,Left);
        WheelOut=PitBlend(.45,1.,Work)*(1.-PitBlend(1.61,2.06,Work));
        Travel=PitBlend(.87,1.29,Work)*(1.-PitBlend(1.33,1.71,Work));
        NewSet=Work>=1.31;
        Wing=Yes(Pit,"replacingWing");
        if(!Wing)return;
        NewWing=Work>=5.45;
        Pull=PitBlend(3.25,4.15,Work)*(1.-PitBlend(7.56,8.73,Work));
        Carry=PitBlend(4.02,5.42,Work)*(1.-PitBlend(5.75,7.57,Work));
        Meet=PitBlend(2.03,2.78,Work)*(1.-PitBlend(9.39,10.32,Work));
        WingOffset=FVector(109*Pull,Garage*395*Carry,19*Pull+8*Carry);
    }
};
}
// The crew animate in the car's local frame. The socket, wheel and hand
// positions share the stop clock, including unannounced stops and replay.
void FApexSession::ServicePeople(FRig& Rig,const J& Pit,bool Open)
{
    const double Garage=Str(F,"track")=="daytona"?-1.:1.;
    const auto Bay=Obj(Car,"bay");
    if(!Bay){PitShop.Show(false);return;}
    const bool InBox=Str(Car,"stage")=="box";
    const FServiceMotion Move(InBox,Pit,Garage);
    const double T=Num(Bay,"work");
    // The group is already standing on the apron before the close view.
    // Everyone, including the tyres, stays in the scene on the return walk.
    PitShop.Show(true);
    // World-space stall anchor, independent of the approaching car's pose.
    const auto& Axis=Arr(Bay,"pose");
    const FQuat Pad=FRotator(Deg(D(Axis,1)),Deg(D(Axis,0)),-Deg(D(Axis,2))).Quaternion();
    PitShop.Root->SetActorLocationAndRotation(Vec(Arr(Bay,"xyz")),Pad);
    const double Arrive=PitBlend(-.68,.19,T)*(1.-PitBlend(2.19,2.81,T));
    const double Nose=Open?249.:Rig.WheelState[0].Mount.X+87.;
    const auto OtherTyre=T>=1.31?(Str(Pit,"previousCompound").IsEmpty()?Str(Car,"compound"):Str(Pit,"previousCompound")):Str(Pit,"next");
    const auto Stripe=FLinearColor::FromSRGBColor(FColor::FromHex(Str(Obj(Obj(Catalog,"tyres"),OtherTyre),"color")));
    for(auto& Tag:PitShop.Materials)if(Tag.Fx=="stripe")Tag.Color(Stripe);
    // Body and limbs are solved once per person. The feet lower into the
    // kneeling pose and step sideways as the fitters carry the assembly.
    struct FPose {
        bool Visible=false;
        FTransform Waist,Shirt,Tool,Spare,Thigh[2],Shin[2],Boot[2],Sleeve[2],Wrist[2],Finger[2];
    } Body[10];
    auto Segment=[](const FVector& A,const FVector& B){
        const auto Delta=B-A;
        return FTransform(FQuat::FindBetweenNormals(FVector::UpVector,Delta.GetSafeNormal()),
            A,FVector(1.,1.,FMath::Max(.03,Delta.Size()*.01)));
    };
    auto Joint=[](const FVector& A,const FVector& B,const FVector& Bend,double First,double Second){
        const auto Span=B-A;
        const double D0=FMath::Max(.02,Span.Length());
        const auto Axis=Span/D0;
        const double Along=FMath::Clamp((First*First-Second*Second+D0*D0)/(2*D0),.1,D0-.01);
        const auto Pole=FVector::VectorPlaneProject(Bend,Axis).GetSafeNormal();
        return A+Along*Axis+Pole*FMath::Sqrt(FMath::Max(0.,First*First-Along*Along));
    };
    // The far-side team runs around the nose on arrival and behind the
    // car on departure. A turn is described by a position curve, so feet
    // keep moving as the technicians change direction. The four routes
    // have distinct offsets to leave a passage for the gun operators.
    auto TravelRoute=[&](int Corner,bool Carry,double Side,const FVector& Ready,double Alpha,bool Leaving){
        const bool Across=Garage*Side<0;
        const bool RearCorner=Corner>=2;
        const double Radius=Carry?254.:164.;
        // The person walking farthest along the car takes the inside turn.
        // Two gun operators and two tyre carriers have four separate lanes.
        const double Offset=Leaving==RearCorner?(Carry?72.:75.):0.;
        const double Gate=(Leaving?-1.:1.)*((Carry?504.:349.)+Offset);
        const double Origin=Across?Gate:(RearCorner?-1.:1.)*(Carry?267.:170.);
        const double Depth=Across?455.:Carry?444.:415.;
        const FVector Start(Origin,Garage*Depth,0);
        const FVector Waypoint(Origin,Side*Radius,0);
        if(!Across)return FMath::Lerp(Start,Ready,Alpha);
        const double Split=(Depth+Radius)/(Depth+Radius+FMath::Abs(Gate-Ready.X));
        const double Bend=.103;
        if(Alpha<Split-Bend)return FMath::Lerp(Start,Waypoint,Alpha/Split);
        if(Alpha>Split+Bend)return FMath::Lerp(Waypoint,Ready,(Alpha-Split)/(1.-Split));
        const auto A0=FMath::Lerp(Start,Waypoint,(Split-Bend)/Split);
        const auto A1=FMath::Lerp(Waypoint,Ready,Bend/(1.-Split));
        const double U=(Alpha-Split+Bend)/(2.*Bend);
        return A0*(1.-U)*(1.-U)+Waypoint*2.*(1.-U)*U+A1*U*U;
    };
    for(int Index=0;Index<10;Index++){
        FPose& Pose=Body[Index];
        const double Side=Index%2?1.:-1.;
        const bool Carrying=Index>=6,Fitting=Index>=4&&!Carrying;
        const int Corner=Carrying?Index-6:Index;
        const bool Far=Garage*Side<0;
        const double RepairTime=T-(Move.Wing?10.4:2.6);
        const bool Cooling=Fitting&&Move.Present&&Yes(Pit,"cooling")&&RepairTime>=0.;
        // The near-side pair gives way to the gun on arrival and to the
        // mechanic with the old tyre on departure. Times use the work clock.
        const bool RearCorner=Corner>=2;
        const double Start=Far?(Carrying?(RearCorner?-4.2:-3.8):(RearCorner?-4.03:-3.6)):
            (Carrying?(RearCorner?-1.52:-2.1):(RearCorner?-2.45:-2.08));
        const double Leaving=Carrying?2.12:2.32;
        const double End=Far?(Carrying?(RearCorner?5.39:5.93):(RearCorner?5.12:5.67)):
            (Carrying?(RearCorner?4.29:3.73):(RearCorner?4.2:4.86));
        Pose.Visible=!Fitting||Cooling||(Move.Wing&&Move.Meet>.0001);
        if(!Pose.Visible)continue;
        double Walk=0,Yaw=0,GripHeight=0,Path=0,Stance=0,Grasp=0,Stride=1.,ReachStep=18.;
        FVector Where;
        if(Cooling){
            const double Work=PitBlend(.0,.57,RepairTime)*(1.-PitBlend(3.49,4.19,RepairTime));
            const double Reach=PitBlend(.67,1.13,RepairTime)*(1.-PitBlend(3.06,3.43,RepairTime));
            const double Offset=76.*(1.-Work);
            const double Check=Reach*FMath::Sin(RepairTime*12.+Side*1.9);
            Yaw=-90.*Side+Side*(3.+Check*7.);
            Where=FVector(-45.+Reach*8.+Side*14.,Side*((Open?123.:138.)+Offset-Reach*9.),0.);
            GripHeight=(Open?13.:25.)+3.7*Check+4.*(1.-Work);
            Walk=.79*(1.-Work);Path=Offset;Stance=Reach;
        }else if(Fitting){
            const double Approach=1.-Move.Meet;
            const double Flex=PitBlend(2.42,3.05,T)*(1.-PitBlend(9.35,9.94,T));
            const double Pulse=1.2*FMath::Sin(T*35.)*PitBlend(8.57,8.96,T)*(1.-PitBlend(9.15,9.52,T));
            Walk=Sat(.68*Approach+.77*Move.Pull);
            Yaw=180.+Side*(27.+6.*Move.Pull);
            Where=FVector(Nose+34+65*Approach,Side*(91+46*Approach),0)+Move.WingOffset;
            Where.Z=0;
            GripHeight=Move.WingOffset.Z-5*Flex+(Open?0.:14.)+Pulse;
            Path=Move.WingOffset.Y+Move.WingOffset.X*.63+96*Approach;
            Stance=Move.Pull;
        }else{
            const FVector Hub=Rig.WheelState[Corner].Mount;
            const double Back=Move.WheelOut*37.;
            const bool Going=T>=Leaving;
            // Ease only at the endpoints: this gives a running stride over
            // the open apron rather than a slide out of the garage.
            auto EaseFeet=[](double U){return U+.075*FMath::Sin(UE_PI*(2.*U-1.));};
            const double Approach=EaseFeet(Going?1.-Sat((T-Leaving)/(End-Leaving)):Sat((T-Start)/(-Start+.05)));
            const double Shuffle=PitBlend(.28,1.91,T);
            const double Clearance=FMath::Sin(UE_PI*Shuffle);
            const double StayBack=Carrying?(158.+Clearance*56.):77.+Back;
            const double Advance=Carrying?87.-174.*Shuffle:0.;
            const FVector StanceAt(Hub.X+Advance,Hub.Y+Side*StayBack,0.);
            Where=TravelRoute(Corner,Carrying,Side,StanceAt,Approach,Going);
            const double Run=1.-PitBlend(.76,1.,Approach);
            Stride=PitBlend(Start,Start+.3,T)*(1.-PitBlend(End-.28,End,T));
            ReachStep=FMath::Lerp(16.,Far?36.:24.,Run);
            const FVector Tangent=TravelRoute(Corner,Carrying,Side,StanceAt,FMath::Min(1.,Approach+.016),Going)-
                 TravelRoute(Corner,Carrying,Side,StanceAt,FMath::Max(0.,Approach-.016),Going);
            const double Heading=(Going?-Tangent:Tangent).Rotation().Yaw;
            Yaw=-90.*Side+FMath::FindDeltaAngleDegrees(-90.*Side,Heading)*Run;
            Walk=Carrying?FMath::Max(Run,.32+.55*Clearance):FMath::Max(Run,.68*(1.-Arrive)+.17*Move.WheelOut);
            Walk=Sat(Walk);Stance=Move.WheelOut;
            // A continuous step phase on both sides of the handoff.
            Path=(T*13.2+Corner*1.7)*(1./.0806);
            GripHeight=Hub.Z+Move.Raise-42.+Walk*37.;
            if(Carrying){
                const double R=Rig.WheelState[Corner].Radius;
                const double Bob=Stride*Run*2.2*FMath::Sin(T*26.4+Corner);
                const FQuat Facing=FRotator(0.,Yaw,0.).Quaternion();
                const double Pick=Going?PitBlend(2.12,2.54,T):1.-PitBlend(-.37,.07,T);
                const FVector Carried=Where+Facing.RotateVector(FVector(47.,0.,R+43.+Bob));
                // The mounted and detached wheel swap mesh ownership at the
                // same physical positions. The mechanic walks between them.
                const double Which=T>=1.31?1.:-1.;
                const double Handling=Move.Travel;
                const FVector SetDown=FVector(Hub.X-Which*(87.-19.*Handling),Hub.Y+Side*(65.+46.*(1.-Handling)),Hub.Z+Move.Raise*Handling);
                const FVector Tyre=FMath::Lerp(SetDown,Carried,Pick);
                const double AngleWheel=FMath::FindDeltaAngleDegrees(-90.*Side,Yaw)*Pick;
                Pose.Spare=FTransform(FRotator(0.,AngleWheel,0.).Quaternion(),Tyre,FVector(R/36.9));
                Grasp=1.-PitBlend(.08,.38,T)+PitBlend(1.79,2.12,T);
            }
        }
        const FQuat Root=FRotator(0.,Yaw,0.).Quaternion();
        const FQuat Lean=Root*FRotator(-6.-Walk*17.-2.2*FMath::Sin(3*T+.6*Index),0.,0.).Quaternion();
        const double Cycle=Path*.0806+Index*1.701;
        const FVector Waist(-9.6,0.,46.);
        const double Rise=Walk*34.+1.6*Walk*Stride*FMath::Cos(2*Cycle);
        const FVector Hips=Where+FVector(0.,0.,Rise);
        Pose.Waist=FTransform(Root,Hips);
        Pose.Shirt=FTransform(Lean,Hips+Root.RotateVector(Waist)-Lean.RotateVector(Waist));
        Pose.Tool=FTransform(Root,Where+FVector(0.,0.,GripHeight));
        for(int K=0;K<2;K++){
            const double Sign=K?1.:-1.;
            const double Step=Stride*Sign*FMath::Sin(Cycle),Heel=Stride*FMath::Max(0.,Sign*FMath::Cos(Cycle));
            const double Lift=Heel*Walk*8.;
            const FVector Boot(FMath::Lerp(K?7.:-49.,-6.,Walk)+Walk*Step*(Fitting?7.:ReachStep),
                Sign*(15.+Stance*3.)+(Fitting?Walk*Step*13.:0.),7.+Lift);
            const FVector Ankle=Where+Root.RotateVector(Boot);
            Pose.Boot[K]=FTransform(Root*FRotator(!K?-34.*(1.-Walk):0.,Sign*9.,0.).Quaternion(),Ankle);
            const FVector Hip=Hips+Root.RotateVector(FVector(-9.6,9.*Sign,46.));
            const FVector Knee=Joint(Hip,Ankle,Root.RotateVector(FVector(1.,.08*Sign,-.2)),42.,41.);
            Pose.Thigh[K]=Segment(Hip,Knee); Pose.Shin[K]=Segment(Knee,Ankle);
            const FVector Shoulder=Pose.Shirt.TransformPosition(FVector(1.9,Sign*18.,81.5));
            FVector Hand=Pose.Tool.TransformPosition(FVector(Fitting?38.4:39.1,Sign*(Fitting?10.7:5.5),Fitting?35.9:41.7));
            if(Carrying){
                const double Ratio=Rig.WheelState[Corner].Radius/36.9;
                const FVector Contact=Pose.Spare.GetTranslation()+Root.RotateVector(FVector(-10.5,Sign*30.7,16.2)*Ratio);
                const FVector Free=Hips+Root.RotateVector(FVector(22.-Step*9.,Sign*26.,56.+Step*4.));
                Hand=FMath::Lerp(Free,Contact,Grasp);
                Pose.Finger[K]=FTransform(Root*FRotator(-26.,-Sign*16.,Sign*41.).Quaternion(),Hand);
            }
            const FVector Elbow=Joint(Shoulder,Hand,Root.RotateVector(FVector(-.61,.49*Sign,-.78)),32.,30.);
            Pose.Sleeve[K]=Segment(Shoulder,Elbow);Pose.Wrist[K]=Segment(Elbow,Hand);
        }
    }
    for(auto& Part:PitShop.Parts){
        const FString& Role=Part.Role;
        if(Role=="bayjack"){
            Part.Show(T>-.44&&InBox);
            Part.Mesh->SetRelativeLocation(FVector(Rig.WheelState[2].Mount.X-119-123*(1.-PitBlend(-.08,.21,T)),0,0));
            continue;
        }
        int Index=FCString::Atoi(*Role.Right(1));
        if(Role.StartsWith("bayrubber"))Index+=6;
        if(Index<0||Index>=10)continue;
        const auto& Pose=Body[Index];
        Part.Show(Pose.Visible);if(!Pose.Visible)continue;
        const int K=Role[Role.Len()-2]=='R'?1:0;
        const FTransform& PosePart=Role.StartsWith("bayleg")?Pose.Waist:Role.StartsWith("baybody")?Pose.Shirt:
            Role.StartsWith("baytool")?Pose.Tool:Role.StartsWith("bayrubber")?Pose.Spare:
            Role.StartsWith("baythigh")?Pose.Thigh[K]:Role.StartsWith("baycalf")?Pose.Shin[K]:
            Role.StartsWith("bayboot")?Pose.Boot[K]:Role.StartsWith("baygrip")?Pose.Finger[K]:Role.StartsWith("baysleeve")?Pose.Sleeve[K]:Pose.Wrist[K];
        Part.Mesh->SetRelativeTransform(PosePart);
    }
}

void FApexSession::Animate(FRig& Rig,const J& C,bool Seat,float Dt)
{
    const auto& Pose=Arr(C,"pose");const FVector Position=Vec(Arr(C,"xyz"));
    const FQuat Q=FRotator(Deg(D(Pose,1)),Deg(D(Pose,0)),-Deg(D(Pose,2))).Quaternion()*FQuat(FVector::UpVector,D(Pose,3));
    Rig.Root->SetActorLocationAndRotation(Position,Q);
    const J Pit=Obj(C,"pit"),Loss=Obj(C,"damage"),Crash=Obj(C,"crash");
    const auto V=Vehicle(Str(C,"vehicle"));
    const bool NightLamps=Yes(F,"night");
    const bool Open=Yes(V,"open"),Box=Str(C,"stage")=="box";
    const FServiceMotion PitWork(Box,Pit,Str(F,"track")=="daytona"?-1.:1.);
    const double Progress=PitWork.Work,Pull=PitWork.WheelOut,Lift=PitWork.Raise;
    const bool Swap=PitWork.NewSet;
    if(!I(C,"id"))ServicePeople(Rig,Pit,Open);
    const double Age=Num(Crash,"elapsed"),Settle=1-FMath::Exp(-Age*4);
    const double Front=PitWork.NewWing?0.:Num(Loss,"front");
    const double RearDamage=Num(Loss,"rear"),Angle=Num(C,"angle");
    const bool Jump=FMath::Abs(Rig.LastS-Num(C,"s"))>40||Yes(F,"reset")||Yes(F,"rewind");
    Rig.LastS=Num(C,"s");
    const double Speed=Sat(Num(C,"v")/96),PitchTarget=Num(C,"acc")*(Open?.026:.065);
    const double RollTarget=Num(C,"lat")*(Open?-.023:-.082);
    if(Jump){Rig.Pitch=PitchTarget;Rig.Roll=RollTarget;Rig.RollRate=Rig.PitchRate=0;}
    else if(Str(F,"state")!="paused"){
        Damped(Rig.Pitch,Rig.PitchRate,PitchTarget,Dt,Open?27:14);
        Damped(Rig.Roll,Rig.RollRate,RollTarget,Dt,Open?24:12);
    }
    const int Spokes=Open?14:Str(V,"body")=="jdm"?6:Str(V,"key")=="gt3rs"?12:10;
    const auto& Wheels=Arr(C,"wheels");
    double Sag=0,Lean=0,Dive=0,BodyTravel=0;
    const bool Physical=I(C,"id")==0&&Obj(F,"rig").IsValid();
    const double Cycle=Num(F,"renderTime"),Tick=Str(F,"state")=="paused"?0:FMath::Min(double(Dt),.04);
    const int NumWheels=FMath::Min(4,Wheels.Num());
    for(int k=0;k<NumWheels;k++){
        auto& Spring=Rig.WheelState[k];const auto& Value=Wheels[k]->AsArray();
        const double Normal=D(Value,6),Slip=D(Value,7);
        const bool Locked=D(Value,10)>.5;
        const double Omega=Photo.Active||Locked||Box||Yes(F,"rewind")?0.:FMath::Abs(D(Value,14));
        const double Delta=Cycle-Spring.LastTime;
        const bool Contiguous=!Jump&&Delta>0.0001&&Delta<.09;
        const double Interval=Contiguous?Delta:FMath::Clamp(double(Dt),1./240.,1./30.);
        const double Aperture=Omega*FMath::Clamp(Interval*.84,1./120.,1./30.);
        Spring.LastTime=Cycle;
        Spring.Phase=Wrap(D(Value,0),UE_TWO_PI);
        Spring.Deflation=Swap?0.:Sat(D(Value,15));
        // Sample angular occupancy per spoke pitch. A small dead band prevents
        // rapid switching as measured frame times straddle the Nyquist limit.
        const double PitchCoverage=Sat(Aperture*Spokes/UE_TWO_PI);
        Spring.Shutter=Omega<.01?0.:Contiguous?FMath::Lerp(Spring.Shutter,PitchCoverage,1.-FMath::Exp(-Delta*39.)):PitchCoverage;
        Spring.Integrated=Spring.Shutter>(Spring.Integrated?.28:.39);
        const double TargetBlur=Sat((Aperture-.065)/.94);
        Spring.Angular=Omega<.01?0.:Contiguous?FMath::Lerp(Spring.Angular,TargetBlur,1.-FMath::Exp(-Delta*38.)):TargetBlur;
        const auto Surface=Value[5]->AsString();
        const double Offset=FMath::Abs(D(Value,12))-Num(Venue,"half");
        const double Curb=Surface=="curb"?FMath::Max(0.,Offset<.86?.4+6.5*Offset/.86:.6+6.3*(1.04-Offset)/.18):0.;
        const double Roughness=Surface=="gravel"?2.5:Surface=="grass"?1.17:Surface=="curb"?.43:Surface=="concrete"?.14:.042;
        const double Station=D(Value,13);
        const double Target=Box?0.:Curb+Roughness*Speed*(.64*FMath::Sin(Station*1.24+(k%2))+.36*FMath::Cos(Station*2.83+(k%2)*2.87));
        const double Load=Box?0.:FMath::Clamp(.51+Normal*.115+.095*Slip,.45,1.7)*(1.-.68*Spring.Deflation);
        if(Jump){
            Spring.Rise=Target;Spring.Compression=Load;Spring.Velocity=Spring.Spring=0;
        }else if(Tick>0){
            Damped(Spring.Compression,Spring.Velocity,Load,Tick,38);
            Damped(Spring.Rise,Spring.Spring,Target,Tick,84);
        }
        BodyTravel+=Spring.Rise*.164;
        if(Physical)Spring.Temp=D(Arr(Obj(F,"rig"),"disc"),k);
        else{
            const double Work=Num(C,"brake")*Num(C,"v")*(k<2?3.8:2.5);
            const double Dissipation=(Spring.Temp-46)*(.042+Speed*.151+Num(C,"water")*.097);
            Spring.Temp=Jump?74.:FMath::Clamp(Spring.Temp+Tick*(Work-Dissipation),39.,1090.);
        }
    }
    for(int k=0;k<NumWheels;k++){
        const double Lost=Rig.WheelState[k].Deflation;
        Sag+=2.4*Lost;Lean+=Lost*(k%2?1.78:-1.78);Dive+=Lost*(k<2?-1.03:1.03);
    }
    const auto Suspension=Obj(F,"rig");
    const double Heave=Lift+BodyTravel-Sag-Settle*4-(Physical?.1*Num(Suspension,"squat"):Speed*Speed*(Open?1.3:.75));
    const double Pitch=(Physical?Num(Suspension,"pitch"):Rig.Pitch)+Dive+1.92*FMath::Sin(Age*20)*FMath::Exp(-Age*3);
    const double Roll=(Physical?Num(Suspension,"roll"):Rig.Roll)+Lean+Num(Crash,"side")*Settle*2.1;
    const FQuat BodyR=FRotator(Pitch,0,Roll).Quaternion();
    const FQuat Yoke(FVector(.987227,0,-.159318),-FMath::Clamp(Num(C,"handwheel",Angle*6.8),-1.31,1.31));
    const auto Compound=Swap?Str(Pit,"next"):Str(C,"compound");
    const auto Rubber=FLinearColor::FromSRGBColor(FColor::FromHex(Str(Obj(Obj(Catalog,"tyres"),Compound),"color")));
    const FVector UP=FVector::UpVector;
    FVector Hub=FVector::ZeroVector;
    if(Seat)for(auto& P:Rig.Parts)if(P.Role=="steeringWheel")Hub=P.Pivot;
    const J Hands=Seat?Obj(F,"hands"):J{};
    const FQuat Grip=Yoke*FQuat(FVector::RightVector,.16);
    if(!I(C,"id")){
        for(int j=0;j<2;j++)Rig.Gloves[j].Pose(Obj(Hands,j?"right":"left"),Hub,Grip,Num(Hands,j?"up":"down"));
    }
    for(auto& P:Rig.Parts){
        const int Wheel=P.Wheel;
        if(Wheel>=0){
            const auto& W=Wheels[Wheel]->AsArray();
            auto& Spring=Rig.WheelState[Wheel];
            const bool BrakeAssembly=P.Role.StartsWith("brake"),SpinCover=P.Role.StartsWith("blur"),Rotor=P.Role.StartsWith("rotor");
            const double Spin=Spring.Phase,Damage=D(W,2),Side=Wheel%2?1.:-1.;
            const bool Selected=SpinCover?Spring.Integrated:Rotor?!Spring.Integrated:true;
            P.Show(Selected);if(!Selected)continue;
            const double Struck=Crash&&I(Crash,"wheel")==Wheel?Settle:0;
            const double Toe=(Wheel<2?Angle:0)+Side*.014*Damage-.32*Struck;
            const double Camber=Side*(Damage*.105+.54*Struck+(Open?.029:.013)+Spring.Rise*.002);
            FVector Pivot=P.Pivot+FVector((Swap?1:-1)*68*PitWork.Travel,Side*Pull*65,Lift);
            Pivot.Z+=Spring.Rise-Spring.Compression-Spring.Radius*.267*Spring.Deflation;
            if(BrakeAssembly){Pivot.X=P.Pivot.X;Pivot.Y=P.Pivot.Y;}
            const FQuat Steered=FQuat(UP,Toe)*FQuat(FVector::ForwardVector,Camber);
            if(!BrakeAssembly&&!SpinCover&&!Rotor){
                Spring.Hub=Position+Q.RotateVector(Pivot);
                Spring.Axle=Q.RotateVector(Steered.GetRightVector());
            }
            // The casing is axisymmetric. Its UVs move by the integrated tyre
            // angle while the silhouette retains pure suspension velocity.
            const FQuat Rotation=Rotor?Steered*FQuat(FVector::RightVector,Spin):Steered;
            P.Mesh->SetRelativeLocationAndRotation(Pivot,Rotation);
        }else if(P.Role.StartsWith("crew")){
            const bool UseCrew=Box&&I(C,"id")>0&&Progress>=0&&Progress<=2.6;
            P.Show(UseCrew);
            if(UseCrew){
                const double Side=FMath::Sign(P.Pivot.Y),Reach=Sat(FMath::Min(Progress,2.6-Progress)*3.8);
                P.Mesh->SetRelativeLocationAndRotation(P.Pivot+FVector(0,Side*(-42*Reach+30*Pull),0),FRotator(0,0,-Side*(5*Reach-5.7*Pull)));
            }
        }else if(P.Role=="wiper"){
            const auto Climate=Obj(F,"climate");
            const double Rain=Num(Climate,"screen",Num(Climate,"rain"));
            P.Show(Seat&&Rain>.009);
            if(Seat){
                const double Angle0=-.944+1.102*(1.-FMath::Cos(UE_TWO_PI*BladeCycle));
                P.Mesh->SetRelativeRotation(FQuat(FVector(.938,0,.345),Angle0));
            }
        }else if(P.Role=="cockpit")P.Show(Seat);
        else if(P.Role=="steeringWheel"){
            P.Show(Seat);if(Seat)P.Mesh->SetRelativeRotation(Yoke);
        }else if(P.Role.StartsWith("hand")){
            P.Show(Seat&&Hands.IsValid());
            if(!Seat||!Hands)continue;
            const bool Right=P.Role[4]=='R';
            const double Side=Right?1.:-1.;
            const auto PoseData=Obj(Hands,Right?"right":"left");
            FVector AtHub=Hub+Yoke.RotateVector(P.Pivot-Hub);
            FQuat Rotation=Yoke;
            if(P.Role.Mid(5,3)=="cap"){
                if(I(PoseData,"row")==P.Role[8]-'0')
                    AtHub+=Grip.GetForwardVector()*(.35*Num(PoseData,"pressure"));
            }else if(P.Role.EndsWith("paddle")){
                const double PullAngle=Side*Num(Hands,Right?"up":"down")*.157;
                Rotation=FQuat(Grip.GetUpVector(),PullAngle)*Yoke;
            }else if(P.Role.EndsWith("encoder")){
                Rotation=FQuat(Grip.GetRightVector(),.33*Num(PoseData,"reach"))*Yoke;
            }
            P.Mesh->SetRelativeLocationAndRotation(AtHub,Rotation);
        }else if(P.Role.StartsWith("arm")){
            P.Show(Seat);
            if(Seat){
                const double Side=P.Role=="arm0"?-1:1;
                const FVector Cuff=Hub+Grip.RotateVector(FVector(-11.8,20.2*Side,-6.7));
                // Constrain both bones: a fixed elbow used to stretch the sleeve
                // by nearly twenty centimetres at full lock.
                const FVector Shoulder=Rig.Eye+FVector(-2.8,20.3*Side,-22.3);
                const FVector Reach=Cuff-Shoulder;
                const double Span=FMath::Max(1.,Reach.Size());
                const FVector Direction=Reach/Span;
                const FVector Pole=FVector(-.12,.64*Side,-.81);
                const FVector Out=FVector::VectorPlaneProject(Pole,Direction).GetSafeNormal();
                constexpr double Humerus=31.8,Forearm=29.5;
                const double Along=(Humerus*Humerus-Forearm*Forearm+Span*Span)/(2.*Span);
                const FVector Elbow=Shoulder+Direction*Along+Out*FMath::Sqrt(FMath::Max(0.,Humerus*Humerus-Along*Along));
                const FVector Axis=Elbow-Cuff;
                P.Mesh->SetRelativeLocationAndRotation((Cuff+Elbow)*.5,FRotationMatrix::MakeFromZX(Axis,FVector::UpVector).Rotator());
                P.Mesh->SetRelativeScale3D(FVector(1,1,(Axis.Size()+3.3)*.01));
            }
        }else{
            FVector Displace(0,0,Heave);
            FQuat Rotation=BodyR;
            if(Test.Active&&P.Role=="body")P.Show(true);
            if(P.Role=="driver"||P.Role=="pilotHead")P.Show(!Seat);
            const bool FrontPlane=P.Role.StartsWith("aeroFront");
            const bool RearPlane=P.Role.StartsWith("aeroRear")||P.Role=="aeroBoard";
            if(P.Role=="tail"||RearPlane){
                P.Show(RearDamage<.94);Displace.Z-=RearDamage*18.5;
                Rotation*=FQuat(FVector::ForwardVector,RearDamage*.32);
            }
            if(P.Role=="nose"||FrontPlane){
                P.Show(Front<.92&&(!PitWork.Wing||PitWork.Carry<.999));Displace.Z-=Front*4.5;
                Displace+=PitWork.WingOffset;
                Rotation*=FQuat(FVector::ForwardVector,-Front*.11);
            }
            const auto Attachment=Rotation.RotateVector(P.Pivot);
            if(P.Role=="pilotHead"){
                // Look towards the bend, with a small load-dependent roll and braking nod.
                const double HeadYaw=FMath::Clamp(Angle*61.+Num(C,"lat")*.081,-14.,14.);
                const double HeadPitch=FMath::Clamp(Rig.Pitch*1.47,-4.,2.5);
                Rotation*=FRotator(HeadPitch,HeadYaw,FMath::Clamp(Rig.Roll*2.1,-5.,5.)).Quaternion();
            }
            if(FrontPlane||RearPlane){
                const double MaxTravel=P.Role=="aeroBoard"?-.87:P.Role=="aeroFront3"?-.245:FrontPlane?-.191:P.Role=="aeroRear2"?-.22:-.156;
                Rotation*=FQuat(FVector::RightVector,Num(C,"aero")*MaxTravel);
            }
            P.Mesh->SetRelativeLocationAndRotation(Attachment+Displace,Rotation);
        }
    }
    for(auto& M:Rig.Materials){
        if(M.Fx=="ring")M.Color(Open||Str(V,"category")=="lemans"||Compound=="wet"||Compound=="inter"?Rubber:RGB(0x5c6067));
        if(M.Wheel>=0&&M.Wheel<NumWheels){
            const auto& WL=Rig.WheelState[M.Wheel];
            if(M.Fx=="spin"&&WL.Integrated){
                M.MID->SetScalarParameterValue("Shutter",WL.Shutter);
                M.MID->SetScalarParameterValue("Angle",WL.Phase);
                M.MID->SetScalarParameterValue("Side",M.Wheel%2?1.:-1.);
                M.MID->SetScalarParameterValue("Spokes",Spokes);
            }
            if(M.Fx=="link"){
                // Weight zero stays bolted to the chassis. Weight one shares the
                // transform of the brake upright, even during wheel removal.
                const int K=M.Wheel;
                const double Side=K%2?1.:-1.;
                const double Damage=D(Wheels[K]->AsArray(),2);
                const double Struck=Crash&&I(Crash,"wheel")==K?Settle:0;
                const FQuat Steered=FQuat(UP,(K<2?Angle:0)+Side*.014*Damage-.32*Struck)*
                    FQuat(FVector::ForwardVector,Side*(Damage*.105+.54*Struck+.029+WL.Rise*.002));
                const FVector Centre=WL.Mount+UP*(Lift+WL.Rise-WL.Compression-WL.Radius*.267*WL.Deflation);
                auto VectorParameter=[&](const TCHAR* Key,const FVector& Value){
                    const FVector W=Q.RotateVector(Value);
                    M.MID->SetVectorParameterValue(Key,FLinearColor(W.X,W.Y,W.Z,1));
                };
                VectorParameter(TEXT("Upright"),Centre-BodyR.RotateVector(WL.Mount)-UP*Heave);
                VectorParameter(TEXT("LinkX"),Steered.GetForwardVector()-BodyR.GetForwardVector());
                VectorParameter(TEXT("LinkY"),Steered.GetRightVector()-BodyR.GetRightVector());
                VectorParameter(TEXT("LinkZ"),Steered.GetUpVector()-BodyR.GetUpVector());
            }
            if(M.Fx=="disc"){
                M.Color(RGB(0x625d55));
                const float Embers=Sat((WL.Temp-355.)/431.);
                M.MID->SetVectorParameterValue("Heat",FLinearColor(4.9f*Embers*Embers,.33f*Embers*Embers*Embers,.011f*Embers));
            }
            if(M.Fx=="inscription")M.MID->SetScalarParameterValue("Opacity",Sat(1.-WL.Shutter*2.8)*Sat(1.-WL.Deflation*6.5));
        }
        if(M.Fx=="stop"){
            const float Wet=Num(C,"water");
            bool Lit=Crash?FMath::Fmod(Age,.57)<.29:Num(C,"brake")>.05;
            const float Beacon=Wet>.18f?float(1.4+8.3*FMath::Pow(.5+.5*FMath::Cos(UE_TWO_PI*(1.45*Cycle+.14*I(C,"id"))),3.)):0;
            M.Color(Lit?FLinearColor(NightLamps?13.5f:8.2f,.063f,.008f):FLinearColor(Wet>.18?Beacon:Yes(C,"boost")?2.1f:NightLamps?1.74f:.61f,.004f,.008f));
        }
        if(M.Fx=="head")M.Color(FLinearColor(1.7f,1.93f,2.4f)*(NightLamps?4.75f:1+float(Num(F,"twilight"))));
        if(M.Fx=="wear"&&Wheels.IsValidIndex(M.Wheel)){
            const int GrooveKind=Compound=="wet"?2:Compound=="inter"?1:0;
            if(M.Tread!=GrooveKind){
                if(GrooveKind)M.MID->SetTextureParameterValue("Base",GrooveKind==1?InterTread.Get():WetTread.Get());
                else if(M.Tread>=0)M.MID->ClearParameterValues();
                M.MID->SetScalarParameterValue("TreadKind",float(GrooveKind));
                M.Tread=GrooveKind;M.Wear=-1;
            }
            const auto& WL=Rig.WheelState[M.Wheel];
            const auto& W=Wheels[M.Wheel]->AsArray();
            auto Color3=[](const FVector& A0){return FLinearColor(float(A0.X),float(A0.Y),float(A0.Z),1.f);};
            const bool ShowColor=Open||Str(V,"category")=="lemans"||Compound=="wet"||Compound=="inter";
            M.MID->SetVectorParameterValue("Stripe",ShowColor?Rubber:RGB(0x444448));
            M.MID->SetScalarParameterValue("Turn",-WL.Phase/UE_TWO_PI);
            M.MID->SetScalarParameterValue("Film",Sat(D(W,11)));
            M.MID->SetScalarParameterValue("Deflation",WL.Deflation);
            M.MID->SetVectorParameterValue("Vertical",Color3(Q.GetUpVector()));
            M.MID->SetVectorParameterValue("Axle",Color3(WL.Axle));
            M.MID->SetScalarParameterValue("Radius",WL.Radius);
            M.MID->SetScalarParameterValue("Sink",WL.Compression);
            M.MID->SetScalarParameterValue("Lateral",FMath::Clamp(Num(C,"lat")*-.012,-.72,.72));
            M.MID->SetTextureParameterValue("Swept",Swept[GrooveKind].Get());
            M.MID->SetScalarParameterValue("Angular",WL.Angular);
            const float Wear=Swap?0:D(W,8)>0?1:float(Sat(D(W,1)*1.4+D(W,2)*.73));
            if(FMath::Abs(M.Wear-Wear)>.012f){M.MID->SetScalarParameterValue("Wear",Wear*(GrooveKind?.52f:1.f));M.Wear=Wear;}
        }
    }
}
