#include "ApexSession.h"
#include "Camera/CameraActor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace Apex;
namespace
{
struct FQuads
{
    TArray<FVector> Points;
    TArray<FColor> Colors;
    TArray<FVector2D> UVs;
    TArray<int32> Idx;
    bool HasFans=false;
    void Quad(FVector A0,FVector B,FVector C,FVector D0,FColor Tint){
        Points.Append({A0,B,C,D0});
        for(int j=0;j<4;j++)Colors.Add(Tint);
    }
    void Strip(FVector A0,FVector B,FVector C,FVector D0,FColor Tint){
        Quad(A0,B,C,D0,Tint);
        UVs.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
    }
    void Sheet(FVector A0,FVector B,FVector C,FVector D0,int Segment,double T0,double T1,FColor Tint){
        Quad(A0,B,C,D0,Tint);
        const double S0=Segment*2.;
        UVs.Append({FVector2D(S0,T0),FVector2D(S0+1.,T0),FVector2D(S0+1.,T1),FVector2D(S0,T1)});
    }
    void Puff(FVector P,FVector X,FVector Y,FColor Tint){
        Quad(P-X-Y,P+X-Y,P+X+Y,P-X+Y,Tint);
        UVs.Append({FVector2D(0,1),FVector2D(1,1),FVector2D(1,0),FVector2D(0,0)});
    }
    void Cloud(FVector P,FVector X,FVector Y,FColor Tint)
    {
        HasFans=true;
        int K=Points.Add(P);Colors.Add(Tint);Tint.A=0;
        for(int j=0;j<12;++j){
            const double Phase=UE_PI*j/6.;
            const double R=.93+.09*FMath::Sin(Phase*5+K*.14);
            Points.Add(P+R*(X*FMath::Cos(Phase)+Y*FMath::Sin(Phase)));
            Colors.Add(Tint);
            Idx.Append({K,K+1+j,K+1+(j+1)%12});
        }
    }
    void Render(UProceduralMeshComponent* C){
        const int32 Count=Points.Num();
        if(C->IsVisible()!=(Count!=0))C->SetVisibility(Count!=0);
        if(!Count)return;
        // Keep the index buffer and scene proxy when the number of visible particles
        // changes. Unused quads collapse at a nearby point with zero opacity.
        if(HasFans){ C->CreateMeshSection(0,Points,Idx,{},UVs,Colors,{},false);return; }
        auto* Old=C->GetNumSections()?C->GetProcMeshSection(0):nullptr;
        int32 Size=Old?Old->ProcVertexBuffer.Num():0;
        const bool Rebuild=Count>Size||Count*3<Size;
        if(Rebuild)Size=FMath::DivideAndRoundUp(Count+Count/8,64)*64;
        const auto Origin=Points[0];
        Points.SetNumUninitialized(Size);Colors.SetNumUninitialized(Size);
        for(int j=Count;j<Size;j++){Points[j]=Origin;Colors[j]=FColor(0,0,0,0);}
        if(UVs.Num())UVs.SetNumZeroed(Size);
        if(!Rebuild){
            C->UpdateMeshSection(0,Points,{},UVs,Colors,{});
        }else{
            Idx.Reserve(Size*3/2);
            for(int i=0;i<Size;i+=4)Idx.Append({i,i+1,i+2,i,i+2,i+3});
            C->CreateMeshSection(0,Points,Idx,{},UVs,Colors,{},false);
        }
    }
};
}
void FApexSession::Guide()
{
    if((Yes(F,"demo")?!Yes(F,"showLine"):Str(Obj(F,"options"),"line")=="off")||!Str(Car,"stage").IsEmpty()||Obj(Car,"crash")){Line->SetVisibility(false);return;}
    const auto& List=Arr(F,"guide");
    const int Count=bCompactField?I(F,"guide"):List.Num();
    if(Count==0)return;
    double Data[52*13];
    if(bCompactField){
        if(!drive_read_guide(VM,Data,UE_ARRAY_COUNT(Data),Count)){
            Failure=TEXT("Mismatched driving line buffer");return;
        }
    }else{
        if(Count>int(UE_ARRAY_COUNT(Data))){Failure=TEXT("Invalid driving line size");return;}
        for(int j=0;j<Count;j++)Data[j]=D(List,j);
    }
    FQuads Q;
    Q.Points.Reserve(52*4);Q.Colors.Reserve(52*4);
    auto Pos=[&](int j){return FVector(-Data[j+2],Data[j],Data[j+1])*100.;};
    for(int j=0;j+12<Count;j+=13){
        const int Packed=int(Data[j]);
        const FColor C(Packed>>16,(Packed>>8)&255,Packed&255);
        Q.Quad(Pos(j+1),Pos(j+4),Pos(j+7),Pos(j+10),C);
    }
    Q.Render(Line);
}
// Two skins and four exposed edges per free piece. These are lit solids.
// Initial speed, drag, bounce and contact with the road are replayed by
// the vehicle solver. Reuse the existing mesh between consecutive samples.
void FApexSession::Fragments()
{
    const auto& Grid=Arr(F,"cars");
    int Count=0;
    for(int n=0;n<Grid.Num();n++)Count+=Arr(At(Grid,n),"shards").Num();
    if(!Count){if(Debris->IsVisible())Debris->SetVisibility(false);return;}
    TArray<FVector> Points,Normals;
    TArray<FVector2D> Uvs;
    TArray<FColor> Colors;
    TArray<int32> Indices;
    const auto* Prev=Debris->GetNumSections()?Debris->GetProcMeshSection(0):nullptr;
    const bool Build=!Prev||Prev->ProcVertexBuffer.Num()!=Count*24;
    Points.Reserve(24*Count);Normals.Reserve(24*Count);Colors.Reserve(24*Count);Uvs.Reserve(24*Count);
    if(Build)Indices.Reserve(36*Count);
    for(int n=0;n<Grid.Num();n++){
        const auto Driver=At(Grid,n);
        const auto& Pieces=Arr(Driver,"shards");
        if(Pieces.IsEmpty())continue;
        const FColor Paint=RGB(I(Vehicle(Str(Driver,"vehicle")),"color")).ToFColorSRGB();
        for(const auto& Piece:Pieces){
            const auto& M=Piece->AsArray();
            const FVector P=Vec(M);
            const FQuat R=FRotator(Deg(D(M,4)),Deg(D(M,3)),Deg(D(M,5))).Quaternion();
            const FVector U=R.GetForwardVector()*D(M,6),V=R.GetRightVector()*D(M,7);
            const FVector H=R.GetUpVector()*(.032*D(M,6));
            const FVector Q[]={P-U-V*.63,P+U*.65-V*.86,P+U+V,P-U*(.69+D(M,9))+V*.73};
            const auto Face=[&](FVector A0,FVector B,FVector C,FVector E,FColor Tone){
                const int32 J0=Points.Num();
                const FVector N=((B-A0)^(C-A0)).GetSafeNormal();
                Points.Append({A0,B,C,E});
                for(int K=0;K<4;++K){Normals.Add(N);Colors.Add(Tone);}
                Uvs.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
                if(Build)Indices.Append({J0,J0+2,J0+1,J0,J0+3,J0+2});
            };
            const int Pattern=int(D(M,8));
            Face(Q[0]+H,Q[1]+H,Q[2]+H,Q[3]+H,!Pattern?Paint:Pattern==3?FColor(87,94,108):FColor(35,38,43));
            Face(Q[3]-H,Q[2]-H,Q[1]-H,Q[0]-H,FColor(43,46,53));
            for(int K=0;K<4;++K){
                const int B=(K+1)%4;
                Face(Q[K]-H,Q[B]-H,Q[B]+H,Q[K]+H,K==2?FColor(162,166,176):FColor(80,82,88));
            }
        }
    }
    if(Build)Debris->CreateMeshSection(0,Points,Indices,Normals,Uvs,Colors,{},false);
    else Debris->UpdateMeshSection(0,Points,Normals,Uvs,Colors,{});
    if(!Debris->IsVisible())Debris->SetVisibility(true);
}
void FApexSession::Particles()
{
    Fragments();
    const auto R=Obj(Car,"crash"),System=Obj(Car,"mechanical");
    const bool Thermal=Yes(System,"failed");
    const double Steam=Thermal?1.:Sat(Num(System,"leak")*1.44)*Sat((Num(System,"temp")-103.)/23.);
    const double Intensity=FMath::Max(Num(F,"impact"),Num(F,"skid"));
    bool Loose=false;
    for(const auto& Item:Arr(Car,"wheels")){
        const auto& Ring=Item->AsArray();
        const FString Ground=Ring[5]->AsString();
        Loose|=Ground=="grass"||Ground=="gravel"||D(Ring,8)>.5||D(Ring,7)>.21;
    }
    if(!R&&!Loose&&Steam<=.01&&Intensity<.36){Sparks->SetVisibility(false);Smoke->SetVisibility(false);return;}
    const double T=Num(F,"t"),Speed=Num(Car,"v");
    const auto* Root=Cars[0].Root;
    const FVector Base=Root->GetActorLocation(),FW=Root->GetActorForwardVector(),Side=Root->GetActorRightVector(),Up=Root->GetActorUpVector();
    const FVector X=Cam->GetActorRightVector(),Y=Cam->GetActorUpVector();
    FQuads Hot,Dust;
    FRandomStream Stream(152);
    auto Rand=[&]{return double(Stream.FRand());};
    if(R&&!Thermal){
        const double Age=Num(R,"elapsed"),Sign=-Num(R,"side");
        const FVector Hub=Base+Side*Sign*84+FW*(I(R,"wheel")<2?142:-147)+Up*21;
        for(int i=0;i<108;++i){
            const double Delay=Rand()*.29,A0=FMath::Max(0.,Age-Delay),VX=1055*(Rand()-.72),VY=-Sign*530*(Rand()-.16),VZ=140+464*Rand();
            if(A0<=0||A0>1.24)continue;
            auto AtT=[&](double U){
                return Hub+FW*VX*U+Side*VY*U+Up*FMath::Max(-19.,U*(VZ-594.*U));
            };
            const FVector A1=AtT(A0),B=AtT(A0-.021);
            Hot.Quad(A1,A1+Up*1.3,B+Up*.5,B,FColor(255,uint8(84+Rand()*165),25));
        }
        for(int i=0;i<52;i++){
            const double A0=Age-Rand()*2.92;
            const FVector Spread=FW*(Rand()-.5)*96+Side*(Rand()-.5)*82;
            const double Radius=(39+Rand()*48)*(1.+A0*.8);
            if(A0<=0||A0>3.45)continue;
            FVector P=Hub+Spread+Up*(43+76*A0)+FVector(74,-45,0)*A0;
            Dust.Cloud(P,X*Radius,Y*Radius,FColor(99,103,111,uint8(100*Sat(A0*5)*Sat(1.-A0/3.45))));
        }
    }else if(Speed>3.){
        const auto& Patches=Arr(Car,"wheels");
        for(int j=0;j<Patches.Num()&&j<4;j++){
            const auto& W=Patches[j]->AsArray();const auto& Corner=Cars[0].WheelState[j];
            const auto Surface=W[5]->AsString();
            const bool Dirt=Surface=="gravel",Grass=Surface=="grass",Rubber=Corner.Deflation>.005;
            const double Drift=Sat((D(W,7)-.21)*1.47),Water=Sat(D(W,11));
            if(!Dirt&&!Grass&&!Rubber&&Drift<.015)continue;
            const double Sign=j%2?1.:-1.,SlipSpeed=Sat(Speed/32.);
            const FVector Out=Corner.Axle*Sign,Ahead=(Corner.Axle^Up).GetSafeNormal();
            const FVector Patch=Corner.Hub-Up*(Corner.Radius*(1.-Corner.Deflation*.267)-Corner.Compression-1.4);
            FRandomStream WheelRng(967+j*57);
            if((Dirt||Grass||Rubber)&&LastQuality>0){
                const double Release=Rubber?(.12+.88*Sat((1.-Corner.Deflation)*2.)):1.;
                const int MaterialCount=int((Dirt?26:Grass?16:12)*Release);
                for(int n=0;n<MaterialCount;n++){
                    const double Phase=WheelRng.FRand(),B=WheelRng.FRand(),K=WheelRng.FRand();
                    const double Age=Wrap(T*(1.7+.58*K)+Phase,1.)*(Rubber?.31:.44);
                    const double VX=Speed*(67.+32.*B),VZ=(Dirt?126:Grass?97:201)*(.51+K)*SlipSpeed;
                    const double H=Age*(VZ-490.*Age);
                    if(H<0)continue;
                    const FVector P=Patch+Out*(14.+(97.+117.*Phase)*Age)-Ahead*(7+VX*Age)+Up*H;
                    const double Radius=Rubber?1.24+3.2*K:Grass?.41+.64*K:.41+1.22*K;
                    const double Tilt=B*19.+Age*24;
                    const FVector U=(X*FMath::Cos(Tilt)+Y*FMath::Sin(Tilt))*Radius;
                    const FVector V=(Y*FMath::Cos(Tilt)-X*FMath::Sin(Tilt))*Radius*(Grass?3.4:Rubber?1.9:.73);
                    FColor Color=Dirt?FColor(93+62*B,76+53*B,55+46*B):Grass?FColor(50+38*B,70+48*B,29+39*B):FColor(28,29,30);
                    Hot.Quad(P-U,P+V,P+U,P-V,Color);
                }
            }
            // Concrete and painted shoulders only generate tyre smoke when sliding.
            const double Density=(Dirt?.84:Grass?.28:Rubber?.46:Drift*.55)*(1.-.93*Water)*SlipSpeed;
            if(Density<.01)continue;
            for(int n=0;n<10;n++){
                const double A0=Wrap(T*1.82+WheelRng.FRand(),1.)*.45;
                const double Bias=WheelRng.FRand();
                const FVector P=Patch-Ahead*(18.+A0*Speed*83.)+Out*(11+Bias*15+A0*75)+Up*(7.+A0*(76+Bias*64));
                const double Size=11+145*A0;
                FColor C=Dirt?FColor(179,157,120):Grass?FColor(141,137,81):FColor(194,198,207);
                C.A=uint8(129.*Density*Sat(1.-A0/.45));
                Dust.Cloud(P,X*Size,Y*Size*.88,C);
            }
        }
    }
    if(Steam>.01){
        // Attach steam to the side intake. Let wind take it backwards as
        // the vehicle moves, and upwards after coming to rest.
        const double Clock=T+Num(R,"elapsed"),Exhaust=Sat(Speed*.04);
        FRandomStream Mist(658);
        for(int j=0;j<33;++j){
            const double Seed=Mist.FRand(),Drift=Mist.FRand(),Offset=Mist.FRand();
            const double Time=Wrap(Clock*(.83+.41*Seed)+Offset,1.);
            const double Age=Time*(1.41-.87*Exhaust);
            const double Radius=10+Age*(29.+41.*Seed);
            const FVector P=Base-FW*(63.+Age*(32.+Speed*54.))+Side*(39.+Seed*37.+Age*(Drift-.21)*95.)+Up*(56.+Age*(94.+Seed*46.));
            if(FVector::DistSquared(P,Cam->GetActorLocation())<135.*135.)continue;
            const double Mix=Steam*Sat(Time*8.)*Sat((1.-Time)*1.7);
            Dust.Cloud(P,X*Radius,Y*Radius,FColor(203,214,218,uint8(70*Mix)));
        }
    }
    Hot.Render(Sparks);Dust.Render(Smoke);
}

void FApexSession::RainEffects()
{
    const auto Climate=Obj(F,"climate");
    const bool AfterDark=Yes(F,"night");
    const double Rain=Num(Climate,"rain"),Film=Num(Climate,"water");
    if(Rain<.005&&Num(Climate,"mean")<.012){
        for(auto& Rig:Cars)for(auto& Contact:Rig.WheelState)Contact.Discharge=0;
        Shower->SetVisibility(false);Spray->SetVisibility(false);Glints->SetVisibility(false);WaterSheet->SetVisibility(false);return;
    }
    const double T=Str(F,"state")=="ready"?Elapsed:Num(F,"renderTime")+3-Num(F,"count");
    const FVector Eye=Cam->GetActorLocation(),A0=Cam->GetActorForwardVector(),R=Cam->GetActorRightVector(),U=Cam->GetActorUpVector();
    const FVector Floor=Cars[0].Root->GetActorLocation(),N=Cars[0].Root->GetActorUpVector();
    const double Speed=Num(Car,"v");
    const bool TrackShot=Photo.Active||Obj(F,"trackCam").IsValid();
    const FVector Flow=FVector(-123,232,-1150)-(TrackShot?FVector::ZeroVector:Cars[0].Root->GetActorForwardVector()*Speed*100);
    FQuads Drops,Mist,Trails,Sheets;
    if(JetSurface)JetSurface->SetScalarParameterValue("RaceTime",T);
    FRandomStream Rng(8756);
    auto Rand=[&]{return double(Rng.FRand());};
    const int Max=int((LastQuality==0?2100:4200)*Rain);
    for(int k=0;k<Max;++k){
        const FVector P=Eye+FVector(Wrap(Rand()*3200-123*T-Eye.X,3200)-1600,
            Wrap(Rand()*3200+232*T-Eye.Y,3200)-1600,
            Wrap(Rand()*1800-(955+Rand()*380)*T-Eye.Z,1800)-900);
        // Draw the same number of random values even when a drop is culled, or the
        // whole visible set reshuffles every time one drop leaves the frustum.
        const double Life=Rand(),Light=Rand();
        const double Depth=(P-Eye)|A0;
        if(Depth<154||((P-Floor)|N)<0)continue;
        const FVector D0=Flow*(.0065+Life*.0083);
        const FVector Width=(Flow^(P-Eye)).GetSafeNormal(UE_SMALL_NUMBER,R)*(.27+Depth*.00034);
        const uint8 Alpha=uint8((35+Light*90)*Sat((Depth-110)/324.));
        Drops.Strip(P-D0-Width,P-D0+Width,P+Width,P-Width,FColor(177,202,225,Alpha));
    }
    const auto& Field=Arr(F,"cars");
    for(int i=0;i<Field.Num()&&i<Cars.Num();++i){
        auto D0=At(Field,i);
        if(Cars[i].Root->IsHidden()||!Yes(D0,"visible")||Obj(D0,"crash"))continue;
        auto* Root=Cars[i].Root;
        const FVector P=Root->GetActorLocation(),Fwd=Root->GetActorForwardVector(),Side=Root->GetActorRightVector(),Up=Root->GetActorUpVector();
        if((P-Eye).SizeSquared()>FMath::Square(14500.))continue;
        const double V0=Num(D0,"v"),Local=Num(D0,"water",Film);
        const auto& Wheels=Arr(D0,"wheels");
        if(Wheels.Num()!=4)continue;
        const bool Open=Yes(Vehicle(Str(D0,"vehicle")),"open");
        const double TyreFlow=Str(D0,"compound")=="wet"?1.13:Str(D0,"compound")=="inter"?1.04:.92;
        double Power=0;
        for(int w=0;w<4;w++){
            auto& W=Cars[i].WheelState[w];
            const auto& Contact=Wheels[w]->AsArray();
            const double Water=Sat(D(Contact,11)),SpeedFactor=Sat((V0-3.)/43.);
            const double Shoulder=D(Contact,8)>.5?.65:D(Contact,10)>.5?.83:1.;
            W.Discharge=Sat((Water-.022)*1.21*TyreFlow)*SpeedFactor*Shoulder;
            if(w>=2)Power+=W.Discharge*.5;
        }
        const bool NearHelmet=!i&&!TrackShot&&!LookRear;
        const auto& Recent=Cars[i].History;
        const double FloorFlow=Sat(Local*1.33)*Sat((V0-9.)/48.);
        bool TailWet=Power>.02||FloorFlow>.015;
        if(!TailWet&&V0>3)for(int Prev=Recent.Num()-1;Prev>=0;--Prev){
            const auto& H=Recent[Prev];if(Num(F,"renderTime")-H.T>.63)break;
            if(H.Contact[2].Water>.036||H.Contact[3].Water>.036){TailWet=true;break;}
        }
        if(TailWet){
            const int Count=LastQuality==0?36:LastQuality==1?78:107;
            const auto& FilmHistory=Cars[i].History;
            for(int k=0;k<Count;++k){
                const double Phase=k*12.63+i*14.321;
                const double Unit=Wrap(k*.618034+T*(1.3+.126*FMath::Sin(Phase)),1.);
                const double Age=Unit*.628,Back=(1.88+Age*V0)*100;
                const double Side0=k%2?1.:-1.;
                const bool Central=k%5<2;
                if(NearHelmet&&Back>516&&LastCam!=4)continue;
                if(NearHelmet&&LastCam==1&&V0>2)continue;
                // Position the emitter at its historical rear contact point.
                const int Wheel=k%2?3:2;
                FVector Source=P-Fwd*(Back-188);
                FVector EmitSide=Side,EmitUp=Up,EmitFwd=Fwd;
                double Released=Cars[i].WheelState[Wheel].Discharge;
                double FieldPower=FloorFlow;
                bool FromTyre=false;
                if(FilmHistory.Num()>2){
                    int Lo=0,Hi=FilmHistory.Num()-1;
                    const double Wanted=Num(F,"renderTime")-Age;
                    while(Hi-Lo>1){
                        const int M=(Hi+Lo)>>1;
                        if(FilmHistory[M].T<Wanted)Lo=M;else Hi=M;
                    }
                    const auto& A1=FilmHistory[Lo];const auto& A2=FilmHistory[Hi];
                    if(Wanted>=A1.T){
                        const double Blend=Sat((Wanted-A1.T)/FMath::Max(.0001,A2.T-A1.T));
                        FromTyre=!Central;
                        Source=FromTyre?FMath::Lerp(A1.Contact[Wheel].P,A2.Contact[Wheel].P,Blend):FMath::Lerp(A1.Base,A2.Base,Blend);
                        EmitSide=FMath::Lerp(A1.Side,A2.Side,Blend);
                        EmitFwd=FMath::Lerp(A1.Forward,A2.Forward,Blend);EmitUp=FMath::Lerp(A1.Up,A2.Up,Blend);
                        Released=Sat((FMath::Lerp(A1.Contact[Wheel].Water,A2.Contact[Wheel].Water,Blend)-.022)*1.21*TyreFlow)*Sat((V0-3.)/43.);
                        FieldPower=Sat(FMath::Lerp(A1.Water,A2.Water,Blend)*1.25)*Sat((V0-5.)/38);
                    }
                }
                // Underfloor airflow lifts water in a narrower, higher wake.
                const double Strength=Central?FieldPower*Sat(V0/51.)*(Open?1.:.71):Released;
                if(Strength<.012)continue;
                const double Drift=Age*(151+66*FMath::Sin(Phase))*(.68+.64*Strength);
                const double Across=Side0*((FromTyre?3.:Central?16.:78.)+Drift)+Age*44*FMath::Sin(Phase*.47+1.8*Age);
                const double Lift=FMath::Max(12.,16.+Age*(Central?613.:377.+120*FMath::Sin(Phase*2.3))-390.*Age*Age);
                const FVector WorldPos=Source-EmitFwd*((FromTyre?23.:182.)+38*Strength)+EmitSide*Across+EmitUp*Lift+FVector(57,-21,0)*Age;
                if((WorldPos-Eye).SizeSquared()<FMath::Square(131.))continue;
                const double Radius=FMath::Sqrt(Strength)*(.81+.16*FMath::Sin(Phase))*(46.+Age*(Central?738.:585.));
                const double Mask=Sat((1.-Unit)*2.65)*Sat(.56+Unit*5);
                const double CameraFade=.15+.85*Sat((FVector::Distance(WorldPos,Eye)-136.)/264.);
                const double Density=(NearHelmet?.141:.415)*(LastQuality==0?1.44:LastQuality>=2?.75:1.)*CameraFade;
                const double Opacity=Mask*(.56+.39*FMath::Square(FMath::Cos(Phase)))*Density*Strength*(Central?1.06:.90);
                const double Angle=Phase+Age*(1.2+.82*FMath::Sin(Phase));
                const FVector X0=R*FMath::Cos(Angle)+U*FMath::Sin(Angle);
                const FVector Y0=U*FMath::Cos(Angle)-R*FMath::Sin(Angle);
                Mist.Puff(WorldPos,X0*Radius*1.24,Y0*Radius,AfterDark?FColor(106,126,153,uint8(Sat(Opacity*.305)*255)):FColor(169,185,201,uint8(Sat(Opacity*.63)*255)));
            }
        }
        // Short water sheets are attached to the real four wheel hubs. Above the
        // drainage limit the rolling tread also releases short ballistic streaks.
        if(V0>3.&&(P-Eye).SizeSquared()<FMath::Square(6500.)){
            const int Count=LastQuality==0?6:LastQuality==1?10:14;
            for(int w=0;w<4;w++){
                const auto& W=Cars[i].WheelState[w];
                const double Q=W.Discharge;
                if(Q<.012||W.Hub.IsNearlyZero())continue;
                const double Side0=w%2?1.:-1.;
                const FVector Out=W.Axle*Side0,Along=(W.Axle^Up).GetSafeNormal();
                const auto& Values=Wheels[w]->AsArray();
                const double Rad=W.Radius*(1.-.267*W.Deflation);
                const FVector Patch=W.Hub-Up*(Rad-W.Compression-2.);
                const double Bias=w<2?(Open?.81:.54):1.;
                // The pressure wave at the contact patch first forms a thin sheet.
                // Each tire has its own depth, width, orientation and discharge.
                const double Half=Open?(w<2?14.7:19.25):13.1;
                const double RadiusScale=Sat(Rad/36.);
                const double Eject=FMath::Min(V0*1.25,FMath::Abs(D(Values,14))*Rad*.01);
                const double Force=Sat(Eject/62.);
                const double Slip=Sat(D(Values,7)*.59+FMath::Abs(FMath::Sin(Num(D0,"angle")))*1.14);
                const bool Near=FVector::DistSquared(W.Hub,Eye)<FMath::Square(2300.);
                if(Near||LastQuality>0){
                    const int Rings=Near?(LastQuality>=2?10:7):4;
                    const double Arc=V0*.79+Eject*.47;
                    const double Wing=Half*(.68+.25*RadiusScale);
                    const double Fold=.76+.22*TyreFlow;
                    const double VelocityWing=V0*(.24+.14*Slip);
                    const double SprayTime=Num(F,"renderTime");
                    const double Seed=w*1.51+i*.678;
                    auto WakePoint=[&](double Fraction,double Fan){
                        const double Fleck=FMath::Sin(6.5*Fraction-13.*SprayTime+Seed);
                        const double Span=Fraction*Arc*(.94+.22*Fan+.066*Fleck);
                        const double Lateral=Wing*(.48+.55*Fan)+Fraction*((.31+.57*Fan)*Half+VelocityWing*Fan);
                        const double Lift=1.15+Fraction*(5.2+Force*12.+Slip*4.7+Fan*4.3)*Fold+Fraction*Fleck*2.6;
                        return Patch-Along*(Rad*.31+Span)+Out*Lateral+Up*Lift;
                    };
                    for(int ring=0;ring<Rings;++ring){
                        const double u=double(ring)/Rings,v=double(ring+1)/Rings;
                        const double Layer=Q*(1.-.28*W.Deflation)*(.68+.23*Force);
                        const int SeedId=i*4+w;
                        const FVector P0=WakePoint(u,0.),P1=WakePoint(u,1.),P2=WakePoint(v,1.),P3=WakePoint(v,0.);
                        Sheets.Sheet(P0,P1,P2,P3,SeedId,u,v,AfterDark?FColor(144,173,207,uint8(225.*Sat(Layer))):FColor(201,219,235,uint8(241.*Sat(Layer))));
                    }
                }
                // Break up the surface in fine parcels released from both sidewalls.
                // Age and curl are continuous in simulation time. A locked wheel still
                // ploughs water to the side but no longer spins a plume off its crown.
                if(Near&&LastQuality>0){
                    const int Jets=LastQuality>1?36:23;
                    for(int j=0;j<Jets;j++){
                        const double S0=j*31.4189+w*5.73+i*1.86;
                        const double C0=.5+.5*FMath::Sin(S0*3.27);
                        const double U0=Wrap(T*(7.17+C0*2.9)+j*.381966+w*.44,1.);
                        const double Momentum=V0*(.68+.28*C0);
                        const double Lifetime=.072+.062*C0;
                        const double Flight=Lifetime*U0,AirLoss=1.-FMath::Exp(-Flight*15.);
                        const double Direction=j%5?1.:-1.;
                        const FVector Seat0=Patch+Out*(Direction*Half*(.68+.29*C0))-Along*(Rad*.11)+Up*.5;
                        const FVector J0=Out*(Direction*Momentum*(4.4+Slip*6.8+C0*7.2))+
                            Up*((2.6+4.4*C0)*Momentum+64.)-Along*(Momentum*(24.+32.*C0));
                        const FVector Point=Seat0+J0*(AirLoss/15.)-Up*(490.*Flight*Flight);
                        const FVector Delta=(J0*(1.-AirLoss)-Up*(980.*Flight))*(.00086+.0019*C0);
                        const FVector Width=(Delta^(Point-Eye)).GetSafeNormal(UE_SMALL_NUMBER,R)*(.075+.19*C0+.07*U0);
                        const int Glow=FMath::Clamp(int(238.*Q*(1.-U0*U0)*(.58+.42*C0)),0,246);
                        Drops.Strip(Point-Width,Point+Width,Point+Width+Delta,Point-Width+Delta,FColor(191,215,233,uint8(Glow)));
                        if(j%6==0){
                            const double R0=2.+Flight*117.;
                            Mist.Puff(Point,R*R0*1.5,U*R0*.72,FColor(213,225,237,uint8(Glow*.32)));
                        }
                    }
                }


                for(int n=0;n<Count;++n){
                    const double Tag=3.78*w+2.*i+17.29*n;
                    const double Age=Wrap(T*(5.67+FMath::Cos(Tag)*.52)+n*.38196+w*.26,1.);
                    const double Len=Age*(45+V0*2.78);
                    const double Height=6+Age*(12+.49*V0)*(.81+.19*FMath::Sin(Tag));
                    const FVector Birth=Patch+Out*(12+Age*(15.+.38*V0))-Along*(Rad*.47+Len)+Up*Height;
                    const double Density=Bias*Q*(1.-Age)*FMath::Min(1.32,10./Count);
                    Mist.Puff(Birth,R*(10.+21*Age)-Along*(11.+Age*27.),U*(6.5+19*Age),AfterDark?FColor(135,155,181,uint8(68.*Density)):FColor(179,195,212,uint8(99.*Density)));
                    // The sheet first fans out from the tyre shoulder. The fine
                    // droplets then leave the trailing quadrant tangentially.
                    if(LastQuality==0||W.Angular<.016||Age>.82||V0<9)continue;
                    const double Theta=.53+.61*(.5+.5*FMath::Sin(Tag*2.1));
                    const double AlongSpeed=FMath::Min(1.2*V0*100.,Rad*FMath::Abs(D(Values,14)));
                    if(AlongSpeed<75.)continue;
                    const double TimeOfFlight=Age*.043;
                    const double Drag=1.-FMath::Exp(-TimeOfFlight*22.);
                    const double OutSpeed=(.056+.115*FMath::Square(FMath::Cos(Tag)))*AlongSpeed;
                    const double HalfWidth=Open?(w<2?14.4:18.8):13.1;
                    const FVector Start=W.Hub+Out*(HalfWidth*(.71+.23*FMath::Sin(Tag*2.)))-Along*(Rad*FMath::Sin(Theta))-Up*(Rad*FMath::Cos(Theta));
                    const FVector Jet=Out*OutSpeed-Along*(AlongSpeed*FMath::Cos(Theta))+
                        Up*(AlongSpeed*(.27+.24*FMath::Sin(Tag))*FMath::Sin(Theta));
                    const FVector Point=Start+Jet*(Drag/22.)-Up*(490.*TimeOfFlight*TimeOfFlight);
                    const FVector Span=R*(.18+.42*Age);
                    const FVector A1=Point+(.0009+.0014*FMath::Abs(FMath::Cos(Tag)))*(Jet*(1.-Drag)-Up*(980.*TimeOfFlight));
                    Drops.Strip(Point-Span,Point+Span,A1+Span,A1-Span,FColor(199,217,231,uint8(109*Density)));
                    if(n%3==0){
                        const double Radius=2.2+8.2*Age;
                        Mist.Puff(Point,R*Radius*1.5,U*Radius,FColor(184,202,217,uint8(64.*Density)));
                    }
                }
            }
        }
        if(Local>.11){
            const double BrakeLevel=Num(D0,"brake");
            if(Open&&Local>.21&&((Eye-P)|Fwd)<0){
                const double Flash=FMath::Pow(.5+.5*FMath::Cos(UE_TWO_PI*(1.45*Num(F,"renderTime")+.14*i)),3.);
                for(const int Side0:{-1,0,1}){
                    const double Size=Side0==0?32:26;
                    const FVector Origin=P-Fwd*252+Side*(Side0*60)+Up*(Side0?79.:32.);
                    Mist.Puff(Origin,R*Size*1.45,U*Size,FColor(255,37,21,uint8(Local*(103+145*Flash))));
                }
            }
            const double Power0=(.48+.45*BrakeLevel+.35*Rain)*Local;
            for(int k=0;k<(Open?1:2);++k){
                const FVector Base=P-Fwd*(Open?262.:244.)+Side*(Open?0.:(k?-62.:62.))+Up*3.8;
                const double Len=(Open?137.:154.)+49*BrakeLevel+V0*.44+(AfterDark?83.:0.);
                // A sampled radiance profile replaces dozens of overlapping triangle fans.
                // Keep the footprint on the road, aligned to the bank and the emitter.
                const double Width=(Open?21.:30.)*(1.-.16*Local);
                const double Offset=FMath::Sin(Num(D0,"s")*1.61)*1.9;
                const FVector Center=Base-Fwd*Len*.5+Side*Offset;
                const FVector X=Side*Width,Y=Fwd*Len*.5;
                Trails.Puff(Center,X,Y,FColor(255,86,27,uint8(229*Sat(Power0))));
            }
        }
    }
    if(Test.SkipRain)Shower->SetVisibility(false);else Drops.Render(Shower);
    if(Test.SkipFogSprites){Spray->SetVisibility(false);WaterSheet->SetVisibility(false);}
    else{
        Mist.Render(Spray);
        if(Test.Active&&Test.Sequence.IsValidIndex(Test.Shot)&&Test.Sequence[Test.Shot].Contains("nosheet"))WaterSheet->SetVisibility(false);
        else Sheets.Render(WaterSheet);
    }
    if(Test.SkipGlints)Glints->SetVisibility(false);else Trails.Render(Glints);
}
// Retain wheel-contact history in world space. Particles and wet tyre prints stay
// in the corner after the car turns. Undoing time discards the abandoned branch.
void FApexSession::ContactHistory()
{
    const auto& Field=Arr(F,"cars");
    const double Time=Num(F,"renderTime");
    FQuads Stains;
    for(int i=0;i<Field.Num()&&i<Cars.Num();++i){
        const auto C=At(Field,i);auto& Rig=Cars[i];
        auto& H=Rig.History;
        if(Yes(F,"reset")||Time<0||Yes(F,"rewind")||!Yes(C,"visible")||Rig.Root->IsHidden()){
            H.Reset();continue;
        }
        auto* Root=Rig.Root;const FVector Base=Root->GetActorLocation();
        if(H.Num()&&(Time<H.Last().T||FVector::DistSquared(H.Last().Base,Base)>FMath::Square(1400.)))H.Reset();
        const double Speed=Num(C,"v"),Water=Num(C,"water");
        const auto& Wheels=Arr(C,"wheels");
        if(Wheels.Num()!=4)continue;
        if(H.IsEmpty()||Time>H.Last().T+.015){
            if(H.Num()>145)H.RemoveAt(0,16,EAllowShrinking::No);
            auto& Now=H.AddDefaulted_GetRef();
            Now.T=Time;Now.Speed=Speed;Now.Water=Water;Now.Base=Base;
            Now.Forward=Root->GetActorForwardVector();Now.Side=Root->GetActorRightVector();Now.Up=Root->GetActorUpVector();
            const bool Open=Yes(Vehicle(Str(C,"vehicle")),"open");
            for(int j=0;j<4;j++){
                auto& Q=Now.Contact[j];const auto& WL=Rig.WheelState[j];
                const auto& W=Wheels[j]->AsArray();
                Q.Water=Sat(D(W,11));
                Q.Slip=FMath::Max(D(W,7),D(W,10)>.5?.97:D(W,8)>.5?.64:0.);
                Q.P=WL.Hub+Now.Up*(1.5+WL.Rise-((WL.Hub-Base)|Now.Up));
                Q.Axis=WL.Axle;
                Q.Width=(Open?(j<2?13.2:17.3):12.8)*(D(W,8)>.5?1.17:1.);
            }
        }
        if(H.Num()<2||FMath::Abs(Num(C,"gap"))>175)continue;
        for(int k=H.Num()-1;k>0;){
            const auto& A0=H[k];--k;
            while(k>0&&A0.T-H[k].T<.052&&FVector::DistSquared(A0.Base,H[k].Base)<FMath::Square(161.)&&
                FMath::Abs(A0.Water-H[k].Water)<.072&&((A0.Forward|H[k].Forward)>.9993))--k;
            const auto& B=H[k];
            const double Age=Time-A0.T;
            if(Age>2.1)break;
            if(A0.Speed<5)continue;
            for(int j=0;j<4;j++){
                const auto& CurrentPatch=A0.Contact[j];const auto& LastPatch=B.Contact[j];
                const double Print=Sat((CurrentPatch.Slip-.33)*1.4)*(1.-CurrentPatch.Water)+.153*CurrentPatch.Water;
                const double Fade=Sat(1.-Age/(CurrentPatch.Water>.12?1.37:2.1));
                if(Print*Fade<.016)continue;
                const auto A1=CurrentPatch.Axis*CurrentPatch.Width,B1=LastPatch.Axis*LastPatch.Width;
                Stains.Quad(CurrentPatch.P-A1,CurrentPatch.P+A1,LastPatch.P+B1,LastPatch.P-B1,FColor(12,16,20,uint8(Sat(Print*Fade)*166)));
            }
        }
    }
    Stains.Render(Tracks);
}
