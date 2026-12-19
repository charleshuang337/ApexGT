void FBoard::DrawWheel(){
    const bool ERS=Yes(V,"manualERS"),Seat=I(F,"cam")==1;
    const double X=Seat?1440:1391,Y=Seat?701:681;
    const double Speed=Num(C,"v")*3.6,Rev=Sat(Num(F,"rpm")/Num(V,"redline",9000));
    const auto Tyre=Str(C,"compound");
    const double Charge=Sat(Num(F,"power"));
    const bool Flow=ERS&&Yes(C,"boost");
    const double Seconds=Num(F,"renderTime");
    const double Phase=Wrap(Seconds*1.44,1.);
    const Col Arc=RGB(0x36e4ff),Azure=RGB(0x327aff),Core=RGB(0xeaffff);
    const double ScaleDial=Seat?.707:1.;
    const double MinAngle=UE_PI*.802,MaxAngle=UE_PI*2.198;
    auto Polar=[&](double a,double r){return Pt(X+FMath::Cos(a)*r*ScaleDial,Y+FMath::Sin(a)*r*ScaleDial);};
    auto Sweep=[&](double v,double r){return Polar(FMath::Lerp(MinAngle,MaxAngle,v),r);};
    if(!Seat||ERS){
        for(int j=0;j<11;j++)Disk({X,Y-3},ScaleDial*(166-j*5),Fade(Ink,.095),46);
        if(Flow){
            Disk({X,Y},ScaleDial*132,Fade(Azure,.14),46);
            // The travelling highlight is phase-locked to simulation time. Its
            // brightness is continuous, including at a rewind or a paused frame.
            for(int j=0;j<72;j++){
                const double P0=j/72.,P1=(j+1)/72.;
                const double D0=Wrap(Phase-P0,1.),D1=Wrap(Phase-P1,1.);
                const double Peak=FMath::Exp(-8.*D0)+.4*FMath::Exp(-12.*Wrap(Phase-P0+.5,1.));
                const double Peak1=FMath::Exp(-8.*D1)+.4*FMath::Exp(-12.*Wrap(Phase-P1+.5,1.));
                Quad(Sweep(P0,112),Sweep(P0,147),Sweep(P1,147),Sweep(P1,112),
                    Fade(Azure,.05),Fade(Arc,.21+.53*Peak),Fade(Arc,.21+.53*Peak1),Fade(Azure,.05));
                Quad(Sweep(P0,147),Sweep(P0,166),Sweep(P1,166),Sweep(P1,147),
                    Fade(Azure,.19+.51*Peak),Fade(Azure,0),Fade(Azure,0),Fade(Azure,.19+.51*Peak1));
            }
            // An uneven, moving filament stays outside the rev markings.
            for(int n=0;n<2;n++){
                const double Lead=Wrap(Phase+n*.5,1.);
                Pt Last=Pt::ZeroVector;
                for(int j=0;j<=18;j++){
                    const double A=Lead-.0098*j;
                    const double Fizz=FMath::Sin(j*16.+Seconds*7.)*3.5+FMath::Cos(j*2.42-Seconds*9.)*1.7;
                    const Pt To=Sweep(A,149+Fizz);
                    if(A>=0&&j>0){
                        Line(Last,To,4.8*ScaleDial,Fade(Arc,.34*(1.-j/19.)));
                        Line(Last,To,1.9*ScaleDial,Fade(Core,.93*(1.-j/19.)));
                    }
                    Last=To;
                }
            }
        }
        for(int j=0;j<52;j++){
            const double Ratio=j/52.;
            const Col Lit=Flow?Blend(Azure,Arc,Ratio):White;
            const Col Tint=Ratio<Rev?(j>=43?Red:j>=37?Gold:Lit):Fade(Flow?Arc:j>=43?Red:Muted,Flow?.58:.37);
            const double R=j>=43?140:136;
            Quad(Sweep(Ratio,124),Sweep(Ratio,R),Sweep(Ratio+.0163,R),Sweep(Ratio+.0163,124),Tint,Tint,Tint,Tint);
        }
        for(int j=0;j<14;j++)Line(Sweep(j/13.,115),Sweep(j/13.,121),1.55,Soft);
        Label(Dig(FMath::RoundToInt(Speed)),X-3,Y-33*ScaleDial,97*ScaleDial,White,3,.5,184*ScaleDial,true);
        Label("KM/H",X-3,Y+19*ScaleDial,Seat?13:16,Flow?Arc:Soft,0,.5);
        Box(X-36*ScaleDial,Y+40*ScaleDial,64*ScaleDial,59*ScaleDial,Rev>.91?Red:Flow?Arc:RGB(0xf2f4f6),11*ScaleDial);
        Label(GearName(F),X+1,Y+68*ScaleDial,52*ScaleDial,Rev>.91?White:Ink,1,.5);
        Label(Dig(I(F,"rpm"))+TEXT(" RPM"),X+48*ScaleDial,Y+67*ScaleDial,Seat?14:17,Soft,3,0,102*ScaleDial);
        Label(Str(Obj(Obj(Data,"tyres"),Tyre),"letter"),X-65*ScaleDial,Y+67*ScaleDial,Seat?23:29,TireColor(Tyre),1,1);
    }else{
        Box(X-115,Y-11,240,48,Fade(Ink,.75));
        Label(Dig(FMath::RoundToInt(Speed))+TEXT(" KM/H"),X-99,Y+11,24,White,3);
        Label(TEXT("GEAR  ")+GearName(F),X+103,Y+11,19,Green,1,1);
    }
    if(const auto Cue=Obj(F,"revCue");Cue&&I(Cue,"band")>0){
        const bool Bright=Yes(Cue,"bright");
        const int StageNow=I(Cue,"band");
        const double W=Seat?6.8:9.2,TopLamp=Seat&&!ERS?Y-33:Y-103*ScaleDial;
        Box(X-W*7.5-6,TopLamp-8,W*15+12,16,Fade(Ink,.97));
        for(int j=0;j<15;j++){
            const auto Light=RevLamp(j,Rev,StageNow,Bright);
            Box(X+(j-7.5)*W,TopLamp-4,W-1.5,8,Light);
        }
    }
    const double Y0=Seat?(ERS?Y+104:Y+65):Y+128;
    const double Level=ERS?Charge:Rev;
    const Col Tone=ERS?Flow?Arc:Green:Rev>.91?Red:Blue;
    Box(X-133,Y0-17,269,34,Fade(Ink,.92),7);
    if(ERS){
        const Pt Centre(X-102,Y0);
        if(Flow){
            for(int n=0;n<4;n++)Disk(Centre,22.-3*n,Fade(n<2?Azure:Arc,.112),16);
        }
        const Col Bolt=Flow?Core:Green;
        const Pt A0=Centre+Pt(2,-13),A1=Centre+Pt(10,-13),A2=Centre+Pt(1,-1),A3=Centre+Pt(9,-1);
        const Pt A4=Centre+Pt(-6,14),A5=Centre+Pt(-2,3),A6=Centre+Pt(-10,3);
        Quad(A0,A1,A2,A6,Bolt,Bolt,Bolt,Bolt);
        Quad(A2,A3,A5,A6,Bolt,Bolt,Bolt,Bolt);
        Tri(A3,A4,A5,Bolt,Bolt,Bolt);
    }else Label("RPM",X-122,Y0,16,Tone);
    Box(X-75,Y0-4,145,8,Fade(Soft,.2));
    if(ERS){
        for(int j=0;j<18;j++){
            const double U=j/18.,Remaining=Sat(18*Level-j);
            const Col Show=Flow?Blend(Azure,Core,.18+.8*FMath::Exp(-9.*Wrap(Phase-U,1.))):Tone;
            Box(X-75+j*8.1,Y0-4,6.6*Remaining,8,Show,1.8);
        }
    }else Box(X-75,Y0-4,145*Level,8,Tone);
    Label(Pct(Level),X+124,Y0,17,Flow?Core:White,0,1);
    // Actual commands after brake priority and pedal dead zones. Keep both
    // visible below the battery, with a numeric readout as well as colour.
    Box(X-133,Y0+19,269,50,Fade(Ink,.90),5);
    for(int k=0;k<2;k++){
        const double Value=Sat(k?Num(C,"brake"):Num(F,"gas")),LevelY=Y0+32+23*k;
        const Col Signal=k?RGB(0xff394a):RGB(0x37eb78);
        Label(k?TEXT("制动"):TEXT("油门"),X-116,LevelY,15,Signal,0,0,39);
        Box(X-75,LevelY-4,145,8,Fade(Soft,.19));
        Box(X-75,LevelY-4,145*Value,8,Signal);
        Label(Pct(Value),X+124,LevelY,15,White,3,1,49);
    }
}
void FBoard::DrawTelemetry(){
    if(Yes(F,"radio"))return;
    if(Yes(Obj(F,"qual"),"table")){DrawQualTable();return;}
    auto& Order=Arr(F,"order");
    if(Order.Num()&&Obj(F,"session")){
        const auto Session=Obj(F,"session");
        const auto& Laps=Arr(Session,"log");
        const double H=87+FMath::Max(1,Laps.Num())*40;
        Box(36,175,430,H,Fade(Ink,.95));
        Label(TEXT("本次练习   /   单圈成绩"),58,204,18,White);
        Label("DELTA",438,204,16,Muted,3,1);
        if(!Laps.Num())Label(TEXT("过线后显示本圈成绩"),57,260,17,Soft);
        for(int k=0;k<Laps.Num();++k){
            const auto& Row=Laps[k]->AsArray();
            const double Y=249+40*k,Delta=D(Row,1)-Num(Session,"best");
            const auto Tone=Delta<.0005?Green:White;
            Box(56,Y-21,383,1,Stroke);
            Label(Two(int(D(Row,0))),58,Y,17,Soft,3);
            Label(Clock(D(Row,1)),139,Y,21,Tone,3);
            Label(Delta<.0005?Cn(TEXT("最快")):FString::Printf(TEXT("+%.3f"),Delta),438,Y,17,Tone,0,1);
        }
        Hit(36,175,430,H,"rank");
        return;
    }
    if(Order.Num()){
        const int Count=Order.Num();
        const double X=34,Y=(Num(F,"best")>0||Num(Obj(F,"session"),"best")>0||Num(F,"flash")>0)?171:142,W=575;
        Box(X,Y,W,54+Count*36,Fade(Ink,.95));
        Label("POS",X+15,Y+21,14,Muted);Label(TEXT("车手"),X+77,Y+21,15,Muted);
        Label(TEXT("距首车"),X+288,Y+21,15,Muted,0,1);Label(TEXT("上圈"),X+428,Y+21,15,Muted,0,1);
        Label("DELTA",X+551,Y+21,15,Muted,0,1);
        for(int k=0;k<Count;k++){
            auto O=At(Order,k);double PY=Y+61+k*36;
            const bool Player=!I(O,"id"),Ret=Yes(O,"retired");
            auto M=S.Vehicle(Str(O,"vehicle"));const int N=I(O,"number");
            if(Player)Box(X,PY-17,W,34,RGB(0x942039,.75f));
            else if(k%2)Box(X,PY-17,W,34,Fade(White,.048));
            const Col TextColor=Ret?Muted:White;
            Label(Ret?TEXT("-"):Dig(k+1),X+28,PY,19,TextColor,1,.5);Box(X+53,PY-10,5,20,RGB(I(M,"color")));
            auto Driver=Str(M,"mark");
            for(auto& D0:Arr(Obj(Data,"drivers"),Str(O,"vehicle")))if(int(D(D0->AsArray(),0))==N)Driver=D0->AsArray()[1]->AsString();
            Label(HashNum(N)+TEXT("  ")+Driver,X+72,PY,16,TextColor,0,0,151);
            const int Down=int(Num(O,"gap")/Num(T,"length"));
            auto Gap=Ret?Cn(TEXT("退赛")):Yes(O,"finish")?Cn(TEXT("冲线")):Yes(O,"pit")?Cn(TEXT("PIT")):!k?Cn(TEXT("领跑")):
                Down?TEXT("+")+Dig(Down)+TEXT(" 圈"):Dig(FMath::RoundToInt(Num(O,"gap")))+TEXT(" m");
            Label(Gap,X+288,PY,15,Soft,0,1,60);
            const double Last=Num(O,"last"),Delta=Num(O,"delta");
            Label(Last>0?Clock(Last):TEXT("--"),X+428,PY,17,TextColor,0,1);
            bool Timed=Last&&Num(F,"lastLap")&&!Ret;
            Label(Timed?FString::Printf(TEXT("%+.3f"),Delta):TEXT("--"),X+551,PY,17,!Timed||Player?Soft:Delta<0?Green:Gold,0,1);
        }
        Hit(X,Y,W,54+Count*36,"rank");
        return;
    }
    if(!Yes(F,"tele"))return;
    const double X=34,Y=(Obj(F,"qual")||Num(F,"best")>0||Num(Obj(F,"session"),"best")>0||Num(F,"flash")>0)?171:143,W=418;
    const auto Rig=Obj(F,"rig");
    const bool ShowWater=Yes(Obj(F,"climate"),"dynamic")||Num(Obj(F,"climate"),"mean")>.003;
    // A single scale for the four contact patches. Side force points to the
    // left/right, drive up, braking down. The ring is the current tyre limit.
    if(const auto Gauge=Obj(F,"traction"); Gauge&&!(Yes(F,"radio")&&Obj(F,"radar"))){
        const auto& Forces=Arr(Gauge,"wheels");
        if(Forces.Num()==4){
            const auto Sky=Obj(F,"climate");
            const double GX=1222,GY=(Yes(Sky,"dynamic")||Num(Sky,"rain")>.01)?333.:264.,GW=338;
            const bool Hot=Hit(GX,GY,GW,176,"H");
            const double Front=Num(Gauge,"front"),Rear=Num(Gauge,"rear");
            auto Tone=[&](double Use){return Use>=.985?RGB(0xff8060):Use>=.91?Gold:Green;};
            const bool TC=Num(Rig,"tcMod")>.04,ABS=Num(Rig,"absMod")>.045;
            const bool Spin=Yes(Gauge,"spinning"),Push=Yes(Gauge,"sliding"),Tail=Yes(Gauge,"tail");
            const bool Locked=Yes(Gauge,"locked"),Flat=Yes(Gauge,"flat");
            const double Electric=Num(Gauge,"draw")-Num(Gauge,"recovered");
            const auto Status=Flat?TEXT("轮胎失压"):Locked?TEXT("车轮抱死"):ABS?TEXT("ABS 介入"):TC?TEXT("TC 介入"):
                Spin?TEXT("后轮空转"):Tail?TEXT("后轴滑移"):Push?TEXT("前轮滑移"):
                Front>=.975||Rear>=.975?TEXT("接近极限"):Front>=.91||Rear>=.91?TEXT("高负荷"):TEXT("稳定");
            Box(GX,GY,GW,176,Hot?Panel2:Fade(Ink,.912));
            Box(GX,GY,4,34,Blue);
            Label(TEXT("抓地用量"),GX+16,GY+18,18,White);
            if(FMath::Abs(Electric)>=3.)
                Label(FString::Printf(TEXT("%s %.0f kW"),Electric>0?TEXT("放电"):TEXT("回收"),FMath::Abs(Electric)),
                    GX+166,GY+18,15,Electric>0?Blue:Green,0,.5,119);
            const auto Warning=RGB(0xff8060);
            Label(Status,GX+GW-14,GY+18,16,Flat||Locked?Warning:TC||ABS?Blue:Spin||Push||Tail?Warning:Tone(FMath::Max(Front,Rear)),0,1,91);
            Box(GX+14,GY+35,GW-28,1,Stroke);
            bool Warn[2]={false,false};
            for(int k=0;k<4;k++){
                const auto& Pair=Forces[k]->AsArray();
                const Pt Hub(GX+39+56*(k%2),GY+72+63*(k/2));
                const Pt Vector(D(Pair,1),-D(Pair,0));
                const bool Over=D(Pair,4)>0;
                Warn[k/2]|=Over;
                const Col Color=Over?Warning:Tone(Vector.Size());
                const Pt Tip=Hub+Vector.GetClampedToMaxSize(1.)*22.;
                Disk(Hub,24,Fade(Color,.75),36);Disk(Hub,22,RGB(0x111c29),36);
                Line(Hub-Pt(22,0),Hub+Pt(22,0),1,Stroke);Line(Hub-Pt(0,22),Hub+Pt(0,22),1,Stroke);
                Line(Hub,Tip,2.2,Color);Disk(Tip,3.7,Color,14);
            }
            const double A0=GX+137,A1=GX+GW-15;
            for(int j=0;j<2;j++){
                const double Use=Sat(j?Rear:Front),Y1=GY+53+31*j;
                const Col UseTone=Warn[j]?Warning:Tone(Use);
                Label(j?TEXT("后轴"):TEXT("前轴"),A0,Y1,15,Warn[j]?Warning:Soft);
                Box(A0+43,Y1-3,78,6,Stroke);Box(A0+43,Y1-3,78*Use,6,UseTone);
                Label(Pct(Use),A1,Y1,16,UseTone,1,1,55);
            }
            Label(TEXT("横向"),A0,GY+110,15,Soft);
            Label(FString::Printf(TEXT("%.2f g"),FMath::Abs(Num(Gauge,"lat"))),A1,GY+110,17,White,1,1);
            Label(TEXT("下压力"),A0,GY+134,15,Soft);
            Label(FString::Printf(TEXT("%.2f 倍车重"),Num(Gauge,"load")),A1,GY+134,15,Blue,0,1,115);
            Label(TEXT("后轴扭矩"),A0,GY+157,15,Soft);
            Label(FString::Printf(TEXT("%.0f Nm"),Num(Gauge,"torque")),A1,GY+157,16,White,1,1,105);
        }
    }
    const bool Wings=Str(V,"category")=="f1";
    const auto& Sensors=Arr(C,"sensors");
    const bool Diagnostics=Rig&&Sensors.Num()==4;
    const auto Cooling=Obj(C,"mechanical");
    const double PanelH=403+(Cooling?29:0)+(Rig?71:0)+(Diagnostics?62:0)+(ShowWater?39:0)+(Wings?37:0);
    Box(X,Y,W,PanelH,Fade(Ink,.936));
    Label(TEXT("车辆数据"),X+18,Y+25,21);Label("TELEMETRY",X+W-18,Y+25,15,Muted,0,1);
    const TCHAR* Names[]={TEXT("左前"),TEXT("右前"),TEXT("左后"),TEXT("右后")};
    for(int k=0;k<4;k++){
        const auto& R=Arr(C,"wheels")[k]->AsArray();
        const double X1=X+15+(k%2)*197,Y1=Y+53+(k/2)*99;
        const bool Flat=D(R,8)>0;
        Box(X1,Y1,191,94,Flat?RGB(0x73192d):Panel2);
        Label(Names[k],X1+12,Y1+18,16);
        Label(Dig(FMath::RoundToInt(D(R,3)))+TEXT("°C"),X1+177,Y1+18,18,D(R,3)>115?Red:D(R,3)<72?Blue:Green,0,1);
        Label(Flat?TEXT("爆胎"):Str(Obj(Obj(Data,"surfaces"),R[5]->AsString()),"name"),X1+12,Y1+47,16,Flat?White:Soft);
        Label(TEXT("磨耗 ")+Pct(D(R,1)),X1+178,Y1+47,15,Soft,0,1);
        Label(TEXT("抓地损失 ")+Dig(int(D(R,9)))+TEXT("%"),X1+12,Y1+74,15,D(R,9)>16?Gold:Soft);
        Box(X1+124,Y1+72,53,5,Stroke);Box(X1+124,Y1+72,53*Sat(D(R,4)),5,Green);
    }
    J Loss=Obj(C,"damage");
    FString Keys[]={"front","nose","rear","body"};
    const TCHAR* Section[]={TEXT("前翼"),TEXT("车头"),TEXT("后翼"),TEXT("车身")};
    for(int k=0;k<4;k++){
        auto Amount=Num(Loss,Keys[k]);
        double X2=X+17+98*k;
        Label(Section[k],X2,Y+281,16,Soft);Label(Pct(Amount),X2+88,Y+281,16,Amount>.7?Red:White,0,1);
        Box(X2,Y+303,88,5,Stroke);Box(X2,Y+303,88*Amount,5,Amount>.7?Red:Gold);
    }
    const auto& Pose=Arr(C,"pose");
    Label(FString::Printf(TEXT("纵坡   %+.1f%%       横倾   %+.1f°"),FMath::Tan(D(Pose,1))*100,Deg(D(Pose,2))),X+17,Y+339,17);
    Label(TEXT("尾流   ")+Pct(Num(F,"tow"))+TEXT("         乱流   ")+Pct(Num(F,"turbulence")),X+17,Y+375,16,Soft);
    if(ShowWater){
        FString Name=TEXT("轮下积水  ");
        for(int k=0;k<4;k++)Name+=Pct(D(Arr(C,"wheels")[k]->AsArray(),11))+TEXT("    ");
        Label(Name,X+18,Y+410,16,Blue,0,0,390);
    }
    if(Rig){
        const double Y1=Y+403+(ShowWater?39:0);
        Label(TEXT("制动盘"),X+17,Y1+14,16,Gold);
        for(int k=0;k<4;k++){
            const int Temp=FMath::RoundToInt(D(Arr(Rig,"disc"),k));
            Label(Dig(Temp)+TEXT("°"),X+106+k*83,Y1+14,17,Temp>650?Red:Soft);
        }
        Label(TEXT("前制动 ")+Dig(I(Rig,"bias"))+TEXT("%    /    ")+(Yes(Rig,"shift")?TEXT("手动"):TEXT("自动"))+TEXT("    /    ABS ")+(Yes(Rig,"abs")?TEXT("开"):TEXT("关"))+TEXT("    TC ")+(Yes(Rig,"tc")?TEXT("开"):TEXT("关")),X+18,Y1+46,16,White,0,0,380);
    }
    if(Diagnostics){
        const double RowY=Y+403+(ShowWater?39:0)+71;
        Label(TEXT("胎压 kPa"),X+17,RowY+11,15,Soft);
        Label(TEXT("胎体 °C"),X+17,RowY+39,15,Soft);
        for(int k=0;k<4;k++){
            const auto& DataRow=Sensors[k]->AsArray();
            const double Pressure=D(DataRow,0),Ideal=D(DataRow,3),Core=D(DataRow,1);
            const auto Tone=Pressure<35?Red:FMath::Abs(Pressure-Ideal)>18.?Gold:Green;
            Label(Pressure>0.?Dig(FMath::RoundToInt(Pressure)):Cn(D(Arr(C,"wheels")[k]->AsArray(),8)>0?TEXT("0"):TEXT("—")),X+113+k*79,RowY+11,16,Tone,3);
            Label(Dig(FMath::RoundToInt(Core))+TEXT("°"),X+113+k*79,RowY+39,16,Core>106.?Red:White);
        }
    }
    if(Cooling){
        const double CT=Num(Cooling,"temp"),Drop=Num(Cooling,"reduction");
        const auto Tone=Drop>0.?Red:Num(Cooling,"leak")>0.?Gold:Green;
        const double Ycool=Y+PanelH-(Wings?58.:21.);
        Label(TEXT("水温"),X+18,Ycool,16,Soft);
        Label(Dig(FMath::RoundToInt(CT))+TEXT("°C"),X+111,Ycool,16,Tone);
        Label(Drop>0.?TEXT("限功率  ")+Pct(Drop):Cn(Num(Cooling,"leak")>0.?TEXT("散热泄漏"):TEXT("散热正常")),X+W-20,Ycool,16,Tone,0,1);
    }
    if(Wings){
        const double Q=Sat(Num(C,"aero"));
        const auto Tone=Q>.95?Green:Q>.01?Gold:Soft;
        Label(TEXT("主动翼面"),X+18,Y+PanelH-24,16,Soft);
        Box(X+111,Y+PanelH-27,121,6,Stroke);
        if(Q>.01)Box(X+111,Y+PanelH-27,121*Q,6,Tone);
        Label(Q>.95?TEXT("直道模式"):Q>.01?TEXT("调整中"):TEXT("弯道模式"),X+W-20,Y+PanelH-24,16,Tone,0,1);
    }
    Hit(X,Y,W,PanelH,"H");
}
void FBoard::DrawStatus(){
    const auto Pit=Obj(C,"pit");
    const auto Stage=Str(C,"stage");
    const double Seconds=Num(F,"t");
    const auto Qual=Obj(F,"qual");
    const auto Traffic=Obj(Qual,"traffic");
    const bool Warn=Traffic&&Num(Traffic,"gap")>0&&!Yes(Pit,"planned")&&Str(Pit,"weatherChoice").IsEmpty()&&Stage.IsEmpty()&&State=="running";
    const bool Rewinding=Yes(F,"rewind"),Demo=Yes(F,"demo");
    auto Notice=[&](FString Msg,Col Color,double Y,double Width=488,int Size=22){
        const double X=800-Width*.5;
        if(Obj(F,"drill")&&Y<170.)Y=174.;
        Box(X,Y-23,Width,48,Fade(Ink,.92),6);Box(X,Y-23,5,48,Color,6);
        Label(Msg,802,Y,Size,Color,0,.5,Width-24);
    };
    if(Rewinding){
        Backdrop(Fade(Blue,.065));Notice(FString::Printf(TEXT("回溯     /     剩余  %.1f s"),Num(F,"available")),Blue,202,390);
        Box(610,229,380,5,Stroke);Box(610,229,380*Sat(Num(F,"available")/12.),5,Blue);
        return;
    }
    if(Warn){
        const auto Side=Yes(Traffic,"behind")?(I(Traffic,"side")>0?TEXT("靠右让行"):TEXT("靠左让行")):
            (I(Traffic,"side")>0?TEXT("正向右让行"):TEXT("正向左让行"));
        const auto CarId=HashNum(I(Traffic,"number"));
        const auto Gap=Dig(FMath::CeilToInt(Num(Traffic,"gap")))+TEXT(" m");
        const auto TrafficText=Yes(Traffic,"behind")?TEXT("后方 ")+Gap+TEXT("    ")+CarId+TEXT(" 飞驰圈    /    ")+Side:
            TEXT("前方 ")+Gap+TEXT("    ")+CarId+TEXT(" 慢车    /    ")+Side;
        Notice(TrafficText,Blue,142,515,19);
    }
    if(State=="countdown"&&Qual){
        Notice(Yes(Qual,"short")?TEXT("准备出场    /    过线开始计时"):TEXT("维修区发车    /    自动驶出车位"),White,173,532,20);
    }else if(State=="countdown"){
        const int Lit=FMath::Min(5,1+FMath::FloorToInt((2.6-Num(F,"count"))/.432));
        Box(586,84,428,92,Fade(Ink,.95));
        for(int k=0;k<5;k++){
            Pt P(640+80*k,130);Disk(P,34,RGB(0x292f39),32);Disk(P,29,RGB(0x030607),32);
            if(k<Lit){Disk(P,36,Fade(Red,.3),36);Disk(P,26,RGB(0xfa152d),36);Disk(P+Pt(-5,-8),13,Fade(White,.13));}
        }
        Notice(Yes(F,"rolling")?TEXT("滚动发车   /   80 KM/H"):Rim()?TEXT("踩油门预热引擎，熄灯发车"):TEXT("按住 W 预热引擎，熄灯发车"),White,218,433,19);
    }
    if(Seconds>0&&Seconds<.82&&!Demo&&!Qual&&State=="running")Notice("G O",Green,150,169,32);
    else if(!Stage.IsEmpty()||Yes(Pit,"queue")){
        bool Stop=Stage=="waiting"||Yes(Pit,"queue"),Exit=Stage=="exit"||Stage=="out";
        const auto Phase=Str(Pit,"phase");
        const auto Work=Phase=="waitingCrew"?TEXT("  未预约 · 等待车组  "):Phase=="remove"?TEXT("  拆除旧前翼  "):
            Phase=="cooling"?TEXT("  修复散热回路  "):Phase=="replace"?TEXT("  安装新前翼  "):Phase=="lock"?TEXT("  锁紧并检查前翼  "):TEXT("  更换轮胎  ");
        auto Msg=Stage=="box"?TEXT("BOX ")+Two(I(C,"number"))+Work+FString::Printf(TEXT("剩余 %.1f s"),Num(Pit,"remain")):
            Stop?Cn(Str(Pit,"conflict")=="rear"?TEXT("红灯等待    /    后方来车"):TEXT("保持停车    /    等待通行道空出")):
            Stage=="in"?TEXT("驶入专属车位    BOX ")+Two(I(C,"number")):
            Stage=="out"?Cn(TEXT("绿灯放车    /    驶入通行道")):Stage=="exit"?Cn(TEXT("检查来车    /    自动并回赛道")):
            TEXT("进站接管    /    ")+(Str(T,"id")=="daytona"?FString("55 MPH"):Dig(I(T,"limit"))+TEXT(" KM/H"));
        Notice(Msg,Stop?Red:Exit?Green:Gold,142,578,23);
        if(Stop||Exit)Disk(Pt(551,142),10,Stop?Red:Green);
    }else if(Yes(Pit,"planned")){
        Notice(TEXT("已预约   ")+TyreName(Data,Str(Pit,"next"))+TEXT("   /   距入口 ")+Dig(FMath::CeilToInt(Num(F,"pitDist")))+(Rim()?TEXT(" m   十字键下取消"):TEXT(" m     [B] 取消")),Gold,145,560,18);
    }
    if(!Demo&&State=="running"&&Stage.IsEmpty()){
        if(!Str(Pit,"weatherChoice").IsEmpty()&&!Yes(Pit,"planned")&&I(Pit,"cancelled",-1)!=I(F,"lap")-1)
            Notice(TEXT("建议换 ")+TyreName(Data,Str(Pit,"weatherChoice"))+(Rim()?TEXT("   /   十字键下确认进站"):TEXT("   /   [B] 确认进站")),Blue,145,446,18);
        if((Num(Obj(F,"rig"),"rejected")>0||Num(Obj(F,"manualBox"),"rejected")>0))Notice(TEXT("降挡保护    /    转速过高"),Gold,567,338,18);
        const auto& Wheels=Arr(C,"wheels");
        const TCHAR* WN[]={TEXT("左前"),TEXT("右前"),TEXT("左后"),TEXT("右后")};
        FString Flat;
        const double Nose=Num(Obj(C,"damage"),"nose");
        double Loss=FMath::Max(Nose,FMath::Max(Num(Obj(C,"damage"),"body"),Num(Obj(C,"damage"),"rear")));
        for(int i=0;i<4;i++){
            const auto& W=Wheels[i]->AsArray();
            if(D(W,8)>0)Flat+=FString(WN[i])+TEXT(" ");
            Loss=FMath::Max(Loss,D(W,2));
        }
        if(!Flat.IsEmpty())Notice(Flat+TEXT("爆胎    /    减速进站换胎"),Red,208,484);
        else if(Num(Obj(C,"mechanical"),"reduction")>.01)Notice(TEXT("动力单元过热   /   限功率  ")+Pct(Num(Obj(C,"mechanical"),"reduction"))+TEXT("    松油降温"),Red,207,495,20);
        else if(Num(Obj(C,"mechanical"),"leak")>.08&&!Yes(Pit,"planned"))Notice(TEXT("散热回路泄漏    /    请进站检修"),Gold,207,424,20);
        else if(Loss>.7&&!Yes(Pit,"planned"))Notice(TEXT("严重车损   ")+Pct(Loss)+TEXT("    /    90% 强制退赛"),Red,207);
        else if(Num(Obj(C,"damage"),"front")>=.25&&!Yes(Pit,"planned"))Notice(Rim()?TEXT("前翼已备好    /    十字键下预约进站"):TEXT("前翼已备好    /    按 B 预约进站"),Gold,208);
        if(J B=Obj(F,"blue"))Notice(TEXT("蓝旗   ")+HashNum(I(B,"number"))+TEXT("  即将套圈    ")+Dig(I(B,"gap"))+TEXT(" m   /   保持一侧，松油让行"),Blue,Flat.IsEmpty()&&Loss<.7&&Num(Obj(C,"mechanical"),"leak")<.08&&Num(Obj(C,"damage"),"front")<.25?206:260,562,19);
        if(Yes(F,"blocked")||FMath::Abs(D(Arr(C,"pose"),3))>1.46)Notice(Rim()?TEXT("车辆失控     B 回溯     LSB 复位"):TEXT("车辆失控     [R]  回溯     [X]  复位"),Red,638);
        else if(Yes(F,"off"))Notice(TEXT("驶出赛道     /     减速回正"),Gold,638,371,20);
        else if(Num(F,"notice")>0)Notice(TEXT("已回到赛道，保留车辆损伤"),White,638);
        else if(!Warn&&Yes(F,"slow")&&Num(F,"distance")<600&&!Yes(Pit,"planned")&&Str(Pit,"weatherChoice").IsEmpty())Notice(TEXT("制动    /    建议  ")+Dig(I(F,"target"))+TEXT(" KM/H"),Red,155,332,22);
    }
    if(!Str(F,"spokenLine").IsEmpty()&&(!Yes(F,"radio")||Obj(F,"strategy"))){
        const FString Msg=Str(F,"spokenLine");
        const int Width=Msg.Len()>36?958:744;
        const int Lines=Msg.Len()>81?3:Msg.Len()>36?2:1;
        const double X=800-Width*.5,Y=Lines==3?666:Lines==2?690:712;
        Box(X,Y,Width,Lines*27+27,Fade(Ink,.94));
        Box(X,Y,5,Lines*27+27,Green);
        Label("TR",X+22,Y+24,22,Green,1);
        int From=0;
        for(int k=0;k<Lines;k++){
            int Cut=Msg.Len();
            if(k+1<Lines){
                const int Centre=From+(Msg.Len()-From+Lines-k-1)/(Lines-k);
                Cut=Centre;
                for(int n=0;n<=10;n++){
                    const int AtIndex=Centre+(n%2?-(n+1)/2:n/2);
                    if(AtIndex<=From||AtIndex>=Msg.Len())continue;
                    const TCHAR Sep=Msg[AtIndex-1];
                    if(Sep==TEXT('。')||Sep==TEXT('，')||Sep==TEXT('！')){Cut=AtIndex;break;}
                }
            }
            Label(Msg.Mid(From,Cut-From).TrimStartAndEnd(),X+74,Y+25+k*27,19,White,0,0,Width-94);
            From=Cut;
        }
    }
    if(Yes(F,"radio")){
        const bool Auto=Num(Obj(C,"damage"),"front")>=.25;
        const bool Locked=Stage=="box"||Stage=="waiting"||Stage=="out"||Stage=="lane"||Stage=="exit";
        const TCHAR* Titles[]={TEXT("车损与轮胎"),Qual?TEXT("最快圈与晋级差距"):TEXT("差距与圈速"),TEXT("进站策略"),
            Locked?TEXT("维修已锁定"):Auto?TEXT("确认更换前翼"):Yes(Pit,"wingRequested")?TEXT("取消换翼"):TEXT("要求更换前翼"),TEXT("天气预报"),
            !Stage.IsEmpty()?TEXT("出站后可选圈型"):Str(Qual,"phase")=="hot"?TEXT("放弃计时，转入冷却"):Yes(Qual,"next")?TEXT("下一圈继续冷却"):TEXT("下一圈开始飞驰")};
        const int Count=S.RadioChoices();
        const auto Plan=Obj(F,"strategy");
        const double Rx=46;
        if(Plan){
            const auto& Choices=Arr(Plan,"options");
            const double W=384,Y0=275;
            Box(Rx,Y0,W,399,Fade(Ink,.96));Box(Rx,Y0,W,3,Blue);
            Label(TEXT("进站策略"),Rx+16,Y0+32,22,White);
            Label(Str(Plan,"cause"),Rx+W-15,Y0+32,16,Yes(Plan,"urgent")?Gold:Green,0,1,213);
            Label(TEXT("进站损失"),Rx+17,Y0+70,16,Muted);
            Label(FString::Printf(TEXT("%.1f s"),Num(Plan,"loss")),Rx+138,Y0+70,20,White,3,1);
            Label(TEXT("停车"),Rx+209,Y0+70,16,Muted);
            Label(FString::Printf(TEXT("%.1f s"),Num(Plan,"work")),Rx+W-17,Y0+70,20,White,3,1);
            const double Life=Num(Plan,"life",-1.);
            Label(Life<0.?(Yes(Opt,"wear")?Cn(TEXT("胎耗估计    待采样")):Cn(TEXT("轮胎磨耗关闭"))):FString::Printf(TEXT("预计可用   %.1f 圈"),Life),Rx+17,Y0+103,16,Soft,0,0,174);
            const bool HasGap=Plan->HasTypedField<EJson::Number>(TEXT("margin"));
            const double Buffer=Num(Plan,"margin");
            Label(HasGap?FString::Printf(TEXT("窗口   %+.1f s"),Buffer):Cn(TEXT("窗口   待采样")),Rx+W-17,Y0+103,16,HasGap?(Buffer>=.5?Green:Gold):Muted,0,1,170);
            Box(Rx+16,Y0+124,W-32,1,Stroke);
            for(int j=0;j<Choices.Num();j++){
                const auto Option=At(Choices,j);const auto Code=Dig(j+1);
                const bool Focus=Rim()&&S.WheelRadio==j;
                const double X0=Rx+12,Y=Y0+135+j*70.;
                const bool Over=Hit(X0,Y,W-24,65,Code);
                Box(X0,Y,W-24,65,Focus?RGB(0x32495d):Over?RGB(0x2b3a4a):RGB(0x182431));
                if(Focus)Frame(X0,Y,W-24,65,White);
                Box(X0,Y,4,65,j==0?Green:Fade(White,.19));
                const auto K=Str(Option,"tyre");
                const auto Tone=K.IsEmpty()?White:TireColor(K);
                Label(Str(Option,"title"),X0+15,Y+19,18,Tone,0,0,272);
                Label((!j?Cn(TEXT("推荐  ·  ")):FString())+Str(Option,"note"),X0+15,Y+45,14,Soft,0,0,281);
                if(!Rim())Keycap(X0+W-78,Y+32,Code,36);
                else if(Focus)RimGlyph(X0+W-78,Y+32,"A",32);
            }
            const bool Back=Hit(Rx+10,Y0+350,W-20,40,"T");
            Label(Rim()?TEXT("十字键选择   /   A 采纳   /   B 返回"):TEXT("按数字键采纳    /    Esc 返回，不改预约"),Rx+W*.5,Y0+373,15,Back?White:Soft,0,.5,W-25);
        }else{
            const double Offset=753-Count*49.;
            Box(Rx,Offset-43,277,40,Panel);
            Label(Rim()?TEXT("十字键选择   /   A 确认   /   B 返回"):TEXT("车队电台    /    数字键提问"),Rx+13,Offset-23,15,Soft,0,0,249);
            for(int j=0;j<Count;j++){
                const auto Key=Dig(S.RadioCommand(j));
                const auto Hint=j==0?Cn(TEXT("1 / 3")):j==1?Cn(TEXT("2 / 5")):Key;
                Button(Rx,Offset+49*j,277,45,Titles[j],Key,Hint,false,Rim()&&S.WheelRadio==j);
            }
        }
    }
}

void FBoard::DrawDemo(){
    const bool Star=Yes(F,"star"),Paused=State=="paused";
    const Col Tint=Star?Blue:Green;
    const double Rate=Num(F,"rate");
    FString Speed=Rate==.25?TEXT("0.25x"):Rate==.5?TEXT("0.5x"):Dig(int(Rate))+TEXT("x");
    Box(36,646,379,210,Fade(Ink,.9));Box(36,646,379,3,Tint);
    Label(Star?TEXT("星辰一圈"):TEXT("神手示范圈"),54,677,21,Tint);Label(Star?"STAR LAP":"PRO LAP",390,677,15,Muted,1,1);
    const bool Braking=Yes(F,"braking")&&Num(F,"brakeDist")<380;
    Label(Braking?TEXT("制动点    /    弯心前 ")+Dig(I(F,"brakeDist"))+TEXT(" m"):TEXT("入弯参考    /    ")+Dig(I(F,"target"))+TEXT(" KM/H"),55,710,17,Braking?Red:Soft);
    for(int k=0;k<3;k++){
        const auto Value=k==0?Num(F,"gas"):k==1?Num(C,"brake"):Num(F,"steer");
        const double Y=752+37*k;
        Label(k==0?TEXT("油门"):k==1?TEXT("制动"):TEXT("转向"),53,Y,16,Soft);
        Box(112,Y-5,208,11,Fade(White,.17));
        if(k<2)Box(112,Y-5,208*Sat(Value),11,k==0?Green:Red);
        else{Box(215,Y-8,2,17,White);Box(216+104*FMath::Min(0.,Value),Y-5,FMath::Abs(Value)*104,11,Blue);}
        Label(Pct(Value),396,Y,17,White,0,1);
    }
    const double BarY=813;
    Button(442,BarY-50,184,41,Obj(F,"trackCam")?TEXT("返回车载"):TEXT("赛道机位"),"F3","F3",false,Obj(F,"trackCam").IsValid());
    if(Rim()){
        Box(442,BarY,724,48,Fade(Ink,.92));
        Label(FString(TEXT("X  "))+ (Paused?TEXT("继续"):TEXT("暂停")) + TEXT("    左拨片  回看    右拨片  ")+Speed+
            TEXT("    十字键上  选弯    右  走线    A  驾驶    B  退出"),460,BarY+23,16,Soft,0,0,686);
        return;
    }
    Button(442,BarY,105,42,TEXT("回看 5 s"),"jump");
    Button(552,BarY,88,42,Paused?TEXT("继续"):TEXT("暂停"),"SpaceBar","",false,Paused);
    Button(645,BarY,82,42,Speed,"rate");
    Button(732,BarY,115,42,TEXT("跳转弯道"),"lesson");
    Button(852,BarY,85,42,TEXT("走线"),"I","",false,Yes(F,"showLine"));
    Button(942,BarY,113,42,TEXT("自己驾驶"),"practice");
    Button(1060,BarY,95,42,TEXT("退出"),"home");
    if(Paused)Label(TEXT("回放暂停     /     SPACE"),800,712,24,White,0,.5,440,true);
    if(Menu=="lesson"){
        Backdrop(Fade(Ink,.86));S.Buttons.Reset();
        const auto& Turns=Arr(T,"corners");int Cols=Turns.Num()<=4?1:3,Rows=(Turns.Num()+Cols-1)/Cols;
        const double W=Cols*350+76,H=Rows*64+170,X=800-W*.5,Y=450-H*.5;
        Box(X,Y,W,H,Panel);Box(X,Y,W,4,Tint);
        Label(TEXT("选择弯道"),X+44,Y+60,28);
        Button(X+W-200,Y+36,157,44,TEXT("返回"),"back","ESC");
        for(int j=0;j<Turns.Num();j++){
            auto& Turn=Turns[j]->AsArray();const FString Name=TEXT("T")+Two(j+1)+TEXT("    ")+Turn[2]->AsString();
            Button(X+42+(j/Rows)*350,Y+110+(j%Rows)*64,337,55,Name,TEXT("turn:")+Dig(j+1),"",false,I(F,"lesson")==j+1);
        }
    }
}
void FBoard::DrawMobile(){
    if(!S.TouchMode||Yes(F,"demo"))return;
    auto Mobile=[&](double X,double Y,double W,FString LabelText,FString Key,bool Pressed){
        Hit(X,Y,W,92,Key,true);
        Box(X,Y,W,92,Pressed?Fade(Red,.84):Fade(Ink,.62));Frame(X,Y,W,92,Stroke,2);
        Label(LabelText,X+.5*W,Y+45,22,White,0,.5);
    };
    Mobile(32,699,117,"<","left",S.Steer<0);Mobile(162,699,117,">","right",S.Steer>0);
    Mobile(1398,463,160,TEXT("油门"),"gas",S.Gas>0);Mobile(1231,463,151,TEXT("制动"),"brake",S.Brake>0);
    if(Yes(V,"manualERS"))Mobile(1231,358,151,"ERS","ers",S.Boost);
    Mobile(32,592,117,TEXT("回溯"),"rewind",S.Rewind);
}
void FBoard::DrawRace(){
    const auto& Field=Arr(F,"cars");const bool Demo=Yes(F,"demo");
    Gradient(Left,Top,Wide,156-Top,Fade(Ink,.46),Fade(Ink,0),true);
    Gradient(Left,745,Wide,155-Top,Fade(Ink,0),Fade(Ink,.52),true);
    const auto Session=Obj(F,"session"),Qual=Obj(F,"qual");
    if(Qual)DrawQualTiming();
    else{
    const double X=36,Y=34;
    bool Over=Hit(X,Y,132,88,"rank");
    Box(X,Y,132,88,Over?RGB(0x822435):Panel);Box(X,Y,5,88,Red);
    if(Session){
        const double Remain=Num(Session,"left");
        const auto Tone=Remain<=30?Red:Remain<=60?Gold:Green;
        Box(X,Y,5,88,Tone);
        Label(TEXT("练习剩余"),X+65,Y+15,14,Soft,0,.5);
        Label(Clock(FMath::CeilToDouble(Remain),0),X+66,Y+43,30,Tone,3,.5,116);
        Label(Rim()?TEXT("圈速    RSB"):TEXT("圈速    TAB"),X+66,Y+74,12,Muted,0,.5);
    }else{
    Label("P",X+19,Y+39,26,Red,1);
    Label(Dig(I(F,"rank")),X+47,Y+40,55,White,3,0,49);
    Label(TEXT("/ ")+Dig(Field.Num()),X+119,Y+50,17,Soft,0,1);
    Label(Demo?TEXT("排名"):Rim()?TEXT("排名    RSB"):TEXT("排名    TAB"),X+66,Y+74,12,Muted,0,.5);
    }
    Box(172,Y,231,88,Panel);Box(172,Y,230,2,Stroke);
    Label(Session?TEXT("第 ")+Dig(I(F,"lap"))+TEXT(" 圈  ·  不限圈"):TEXT("第 ")+Dig(I(F,"lap"))+TEXT(" / ")+Dig(I(F,"laps"))+TEXT(" 圈"),188,55,17,White,0,0,143);
    Label(Clock(Num(F,"lapTime")),186,88,34,White,3);
    const auto Tyre=Str(C,"compound");
    Hit(332,Y,71,86,"H");
    Disk({365,76},23,TireColor(Tyre),32);Disk({365,76},20,Ink,32);
    Label(Str(Obj(Obj(Data,"tyres"),Tyre),"letter"),365,74,25,TireColor(Tyre),1,.5);
    const double Best=Session?Num(Session,"best"):Num(F,"best");
    for(int j=0;j<3;j++)Box(173+j*78,119,74,4,I(F,"sector")>j?Green:Fade(White,.35));
    if(Best>0||Num(F,"flash")>0){
        Box(36,127,368,38,Panel);
        Label(Num(F,"flash")>0?TEXT("分段用时"):Session?TEXT("本次最快"):TEXT("个人最佳"),50,145,16,Soft);
        Label(Clock(Num(F,"flash")>0?Num(F,"lastSplit"):Best),388,145,21,Green,1,1);
    }
    }
    const auto Job=Obj(C,"pit");
    const bool Boxed=Str(C,"stage")=="box",InLane=!Str(C,"stage").IsEmpty();
    if(Boxed){
        const double Time=Num(Job,"duration")-Num(Job,"remain");
        const double Delay=Num(Job,"delay");
        const bool Wing=Yes(Job,"replacingWing"),Cooling=Yes(Job,"cooling");
        const double W=Cooling?560.:Wing?508.:329.,X0=800-W*.5;
        const bool Waiting=Time<Delay;
        const auto Accent=Waiting?Gold:Time<Delay+2.6?Green:Blue;
        Box(X0,32,W,70,Panel,5);Box(X0,32,4,70,Accent,5);
        Label(Waiting?TEXT("等待车组"):TEXT("停车用时"),X0+20,61,17,Soft);
        Label(FString::Printf(TEXT("%.2f s"),Time),X0+116,60,24,White,3,0,121);
        Label(TyreName(Data,Str(Job,"next")),X0+W-19,60,18,TireColor(Str(Job,"next")),0,1,104);
        if(Wing)Label(TEXT("+  前翼"),X0+W-134,60,18,Blue,0,1,96);
        if(Cooling)Label(TEXT("+  散热"),X0+W-(Wing?225:134),60,18,Gold,0,1,91);
        double Stops[]={0.,Delay,Delay+2.6,Delay+5.45,Delay+8.97,Delay+10.4,0.};
        const int Work=Wing?5:2;
        if(Cooling)Stops[Work+1]=Num(Job,"duration");
        for(int j=0;j<Work+int(Cooling);j++){
            const double A=Stops[j],B=Stops[j+1];
            if(B-A<=.001)continue;
            const double Step=(W-38)/Num(Job,"duration");
            const double Length=FMath::Max(1.,(B-A)*Step-3.);
            Box(X0+20+A*Step,88,Length,5,Stroke);
            Box(X0+20+A*Step,88,Length*Sat((Time-A)/(B-A)),5,j==0||j==Work?Gold:j==1?Green:Blue);
        }
    }else if(!InLane){
        const auto& Turns=Arr(T,"corners");int TI=I(F,"turn");
        const double Station=Wrap(Num(C,"s"),Num(T,"length"));
        const bool End=Station>D(Turns.Last()->AsArray(),0)+8;
        const auto& Turn=Turns[FMath::Clamp(TI-1,0,Turns.Num()-1)]->AsArray();
        const double Remain=End?Num(T,"length")-Station:Num(F,"distance");
        const bool Slow=Yes(F,"slow")&&!End;
        Box(624,32,353,64,Panel,9);Box(623,32,6,64,Slow?Red:White,9);
        Label(End?Cn(Session||Qual?TEXT("LAP"):TEXT("FIN")):TEXT("T")+Two(TI),647,63,26,Slow?Red:White,3);
        Label(End?(!Qual&&I(F,"lap")==I(F,"laps")?TEXT("终点线"):TEXT("计时线")):Turn[2]->AsString(),711,52,20,White,0,0,173);
        Label(Dig(FMath::CeilToInt(Remain))+TEXT(" M")+(End?Cn(TEXT("")):Yes(F,"unrestricted")?Cn(TEXT("    /    高速弯")):TEXT("    /    ")+Dig(I(F,"target"))+TEXT(" KM/H")),710,78,16,Slow?Red:Soft,0,0,197);
        if(!End){
            const double Side=D(Turn,3);
            Line({938,79},{938,55},5,White);Line({938,55},{938+Side*15,55},5,White);
            Line({938+Side*15,55},{938+Side*7,46},5,White);Line({938+Side*15,55},{938+Side*7,64},5,White);
        }
    }
    Gradient(1231,Top,369-Left,270,Fade(Ink,0),Fade(Ink,.57));
    TrackMap(T,1302,47,232,152,4.1,true);
    Flag(T,1330,226,23);Label(Str(T,"code"),1368,233,17,White,1);
    Label(Km(Num(T,"length")),1523,234,16,Soft,0,1);
    Button(Rim()?1103:1197,35,Rim()?153:59,42,Demo?TEXT("返回"):Rim()?TEXT("菜单"):TEXT("II"),Demo?"home":"P");
    // The D-pad and A/B belong to radio selection while the G920 list is open.
    if(!Demo&&!(Rim()&&Yes(F,"radio"))){
        const auto Next=TyreName(Data,Str(Obj(C,"pit"),"next"));
        if(!S.TouchMode){
            Button(39,805,152,48,TEXT("无线电"),"T","T",false,Yes(F,"radio"));
            Button(198,805,135,48,TEXT("数据"),"H","H",false,Yes(F,"tele"));
            Button(340,805,135,48,TEXT("视角"),"C","C");
            Button(482,805,136,48,TEXT("走线"),"I","I",false,Str(Opt,"line")!="off");
        }
        if(!Boxed&&Str(C,"stage")!="waiting"&&Str(C,"stage")!="lane"&&Str(C,"stage")!="out"&&Str(C,"stage")!="exit"){
            Button(918,805,162,48,Next,"V","V");
            if(!InLane){
                const int PlanLap=I(Job,"strategyLap");
                const auto Act=PlanLap?Cn(TEXT("取消 L"))+Dig(PlanLap):Yes(Job,"planned")?Cn(TEXT("取消")):Cn(TEXT("预约"));
                Button(1088,805,134,48,Act,"B","B",false,Yes(Job,"planned")||PlanLap>0);
            }
        }
        if(Yes(F,"blocked")||FMath::Abs(D(Arr(C,"pose"),3))>.86||Yes(F,"off")&&Num(C,"v")<5)
            Button(681,785,224,53,TEXT("回到赛道"),"X","X");
    }
    const auto Tunes=Obj(F,"music");
    if(!Qual&&Yes(Tunes,"on")&&!Yes(F,"muted")&&!Yes(F,"radio")&&!Yes(F,"tele")&&!Arr(F,"order").Num()&&!S.WheelDock()&&!Demo){
        const double Bar=Yes(F,"rolling")&&State=="countdown"?231:183;
        Box(38,Bar,286,46,Fade(Ink,.83),4);
        const bool Hot=Hit(38,Bar,286,46,"F10");
        for(int j=0;j<5;j++){
            const double Peak=5.+18.*S.Sound.MusicMeter[j];
            Box(56+5*j,Bar+23-Peak*.5,3.,Peak,Hot?White:Green);
        }
        Label(Str(Tunes,"station"),97,Bar+23,15,Green,0,0,84);
        Label(Str(Tunes,"title"),299,Bar+23,16,White,0,1,115);
    }
    const auto Sky=Obj(F,"climate"),Radar=Obj(F,"radar");
    const auto Advice=Obj(F,"weatherTip");
    const bool ShowRadar=Radar&&Yes(F,"radio");
    auto Guidance=[&](double X0,double Y0,double W){
        const auto Target=Str(Advice,"next");
        const auto Name=Target=="inter"?TEXT("半雨胎"):Target=="wet"?TEXT("全雨胎"):TEXT("干胎");
        const auto Tint=Target=="inter"?Green:Target=="wet"?Blue:White;
        Label(Yes(Advice,"fit")?TEXT("当前胎合适"):TEXT("当前胎不合适"),X0+16,Y0,15,Yes(Advice,"fit")?Green:Gold,0,0,116);
        Label(Str(Advice,"when")+TEXT("  ·  ")+Name,X0+W-15,Y0,16,Tint,0,1,203);
    };
    auto WeatherTime=[](double Seconds){
        if(Seconds<0.)return Cn(TEXT("—"));
        const int Value=FMath::Max(1,FMath::RoundToInt(Seconds));
        return Value>=60?Dig(Value/60)+TEXT(" 分 ")+Two(Value%60)+TEXT(" 秒"):Dig(Value)+TEXT(" 秒");
    };
    const auto Kind=Str(Radar,"kind");
    const auto SkyTitle=Kind=="on"?TEXT("预计下雨"):Kind=="off"?TEXT("预计停雨"):Kind=="heavy"?TEXT("预计转大雨"):
        Kind=="continues"?TEXT("降雨持续"):Kind=="stopped"?TEXT("雨已停"):TEXT("暂无新雨");
    const double AirETA=Kind=="on"||Kind=="off"||Kind=="heavy"?Num(Radar,Kind,-1.):-1.;
    const bool Drying=Kind=="off"||Kind=="stopped";
    const double Damp=Num(Radar,"damp",-1.),Deep=Num(Radar,"deep",-1.),Dry=Num(Radar,"dry",-1.);
    const auto RoadTitle=Drying?TEXT("赛车线转干"):Damp>0?TEXT("赛车线湿滑"):Deep>0?TEXT("积水加深"):TEXT("赛车线");
    const double RoadETA=Drying?Dry:Damp>0?Damp:Deep;
    if(ShowRadar){
        const double X1=1198,Y1=256,W=362;
        Box(X1,Y1,W,248,Fade(Ink,.95));Box(X1,Y1,5,42,Blue);
        Label(TEXT("天气雷达"),X1+16,Y1+21,19);
        Label(Str(Sky,"label")+TEXT("   /   ")+Pct(Num(Sky,"rain")),X1+W-15,Y1+21,16,Blue,0,1,194);
        Label(TEXT("雨量"),X1+17,Y1+52,14,Blue);
        Label(TEXT("赛车线积水"),X1+78,Y1+52,14,Green);
        Label(TEXT("未来 ")+WeatherTime(Num(Radar,"span")),X1+W-15,Y1+52,14,Muted,0,1,146);
        const double L=X1+18,T0=Y1+71,PlotW=W-36,PlotH=64;
        Box(L,T0,PlotW,PlotH,RGB(0x162436));
        for(int i=0;i<=4;i++)Line({L+PlotW*i/4.,T0},{L+PlotW*i/4.,T0+PlotH},1,Stroke);
        for(int i=0;i<=2;i++)Line({L,T0+PlotH*i/2.},{L+PlotW,T0+PlotH*i/2.},1,Stroke);
        const auto& Curve=Arr(Radar,"plot");
        for(int j=0;j<2;j++){
            Pt PrevPoint(0,0);
            for(int k=0;k<Curve.Num();k++){
                const Pt P0(L+PlotW*k/FMath::Max(1,Curve.Num()-1),T0+PlotH*(1.-Sat(D(Curve[k]->AsArray(),j))));
                if(k>0)Line(PrevPoint,P0,2.6,j?Green:Blue);
                if(!k)Disk(P0,3.4,j?Green:Blue,10);
                PrevPoint=P0;
            }
        }
        auto Row=[&](double Y2,const FString& Caption,const FString& Value,Col Tint){
            Label(Caption,X1+17,Y1+Y2,16,Soft,0,0,149);
            Label(Value,X1+W-15,Y1+Y2,16,Tint,0,1,175);
        };
        Row(158,SkyTitle,AirETA>0?TEXT("约 ")+WeatherTime(AirETA)+TEXT(" 后"):Cn(TEXT("当前趋势")),Blue);
        Row(189,RoadTitle,RoadETA>0?TEXT("约 ")+WeatherTime(RoadETA)+TEXT(" 后"):Pct(Num(Sky,"line")),Green);
        Box(L,Y1+207,PlotW,1,Stroke);
        if(Advice)Guidance(X1,Y1+226,W);
    }else if(Advice&&Yes(F,"radio")){
        const double X1=1198,Y1=265,W=362;
        Box(X1,Y1,W,90,Fade(Ink,.95));Box(X1,Y1,5,41,Blue);
        Label(TEXT("天气预报"),X1+17,Y1+21,18);
        Label(Str(Sky,"label")+TEXT("  ·  赛车线积水 ")+Pct(Num(Sky,"line")),X1+W-15,Y1+21,16,Blue,0,1,222);
        Box(X1+16,Y1+42,W-32,1,Stroke);Guidance(X1,Y1+65,W);
    }else if(Yes(Sky,"dynamic")||Num(Sky,"rain")>.01){
        const bool Compact=Obj(F,"traction").IsValid()&&!Arr(F,"order").Num();
        const double W=Compact?338:261,X1=1560-W,Y1=Compact?258:I(F,"cam")==1?426:267;
        Box(X1,Y1,W,Compact?66:Radar?154:124,Fade(Ink,.86));
        if(Radar&&!Compact){
            const bool RoadFirst=RoadETA>0&&(AirETA<0||RoadETA<AirETA);
            const double Soon=RoadFirst?RoadETA:AirETA;
            Label(RoadFirst?RoadTitle:SkyTitle,X1+16,Y1+136,15,Soft);
            Label(Soon>0?TEXT("约 ")+WeatherTime(Soon)+TEXT(" 后"):Cn(TEXT("—")),X1+W-17,Y1+136,15,Green,0,1,127);
        }
        Label(Str(Sky,"label"),X1+16,Y1+21,17,White);
        Label(TEXT("雨量  ")+Pct(Num(Sky,"rain")),X1+W-17,Y1+21,16,Blue,0,1);
        const TCHAR* Names[]={TEXT("赛车线"),TEXT("线外"),TEXT("轮下")};
        const FString Keys[]={"line","edge","water"};
        for(int k=0;k<3;k++){
            const double Depth=Num(Sky,Keys[k]),Y2=Y1+50+k*27;
            if(Compact){
                Label(FString(Names[k])+TEXT("  ")+Pct(Depth),X1+16+k*108,Y1+46,15,Soft,0,0,100);
                continue;
            }
            Label(Names[k],X1+16,Y2,14,Soft);Box(X1+85,Y2-3,104,7,Stroke);Box(X1+85,Y2-3,104*Depth,7,Blue);
            Label(Pct(Depth),X1+W-17,Y2,15,White,0,1);
        }
    }
    if(auto Rig=Obj(F,"rig")){
        const double X1=1161,Y1=753;
        const auto ShiftHint=Rim()?(Yes(Obj(Obj(F,"controls"),"wheel"),"swap")?TEXT("手动  左升 · 右降"):TEXT("手动  左降 · 右升")):TEXT("手动   Z / E");
        Label(Yes(Rig,"shift")?ShiftHint:TEXT("自动"),X1,Y1,16,White,0,1,155,true);
        if(Yes(Rig,"abs"))Label("ABS",X1-39,Y1+26,15,Num(Rig,"absMod")>.1?Gold:Soft,1,1,70,true);
        if(Yes(Rig,"tc"))Label("TC",X1,Y1+26,15,Num(Rig,"tcMod")>.1?Gold:Soft,1,1,45,true);
    }
    DrawWheel();DrawTelemetry();DrawStatus();DrawMobile();
    if(Demo)DrawDemo();
}
void FBoard::DrawFinish(){
    bool DNF=State!="finished";
    J Crash=Obj(C,"crash"),Report=Obj(F,"summary");
    bool Demo=Yes(F,"demo");
    if(State=="retiring"){
        Box(Left,Top,Wide,87-Top,Ink);Box(Left,799,Wide,101-Top,Ink);
        const double Loss=Num(Crash,"loss");
        Box(Left,797,Wide*Sat(Num(Crash,"elapsed")/4.8),4,Red);
        Label(TEXT("强制退赛    /    ")+Str(Crash,"part")+TEXT("损伤  ")+Pct(Loss),65,43,23,White);
        Label("RETIREMENT",1535,44,25,Red,1,1);
        Label(TEXT("车队无线电    /    ")+Str(F,"spokenLine"),65,848,21,White,0,0,973);
        Button(1215,821,320,57,TEXT("回溯事故"),"R","R",true);return;
    }
    Gradient(837,Top,217,Tall,Fade(Ink,0),Fade(Ink,.985));
    Box(1053,Top,547-Left,Tall,Fade(Ink,.985));Insignia(1092,78,.93);
    Label(DNF?"DNF":Demo?Yes(F,"star")?"STAR LAP":"PRO LAP":"FINISH",1090,180,63,DNF?Red:Gold,1);
    Label(DNF?TEXT("强制退赛"):Demo?TEXT("示范完成"):Mode=="time"?TEXT("计时完成"):TEXT("完赛  ·  第 ")+Dig(I(F,"rank"))+TEXT(" 名"),1092,252,35);
    Label(Str(V,"name")+TEXT("    /    ")+HashNum(I(C,"number")),1094,303,20,Soft,0,0,418);
    Box(1093,337,418,1,Stroke);
    if(DNF){
        Label(Str(Crash,"part")+TEXT("损伤   ")+Pct(Num(Crash,"loss")),1093,395,24,White);
        Box(1093,442,418,8,Panel2);Box(1093,442,418*Num(Crash,"loss"),8,Red);
        Label(TEXT("未计入个人成绩"),1093,496,18,Soft);
        Label(TEXT("事故时间    ")+Clock(Num(Crash,"time")),1093,551,21);
    }else{
        Label(TEXT("总时间"),1093,379,19,Soft);Label(Clock(Num(C,"finish")),1512,378,34,White,3,1);
        Label(Yes(F,"recordSet")?TEXT("新个人纪录"):Yes(Report,"valid")?TEXT("最快圈"):TEXT("起跑圈"),1093,431,19,Soft);
        Label(Clock(Num(Report,"fast")),1512,431,30,Green,3,1);
        const auto& Splits=Arr(Report,"sectors");
        for(int k=0;k<3;k++){
            const double X=1094+143*k;
            Label(TEXT("S")+Dig(k+1),X,493,16,Muted);
            Label(Clock(D(Splits,k)),X,530,23,White,3);
        }
        Label(TEXT("进站 ")+Dig(I(Obj(C,"pit"),"count"))+TEXT(" 次     /     极速 ")+Dig(FMath::RoundToInt(Num(F,"max")))+TEXT(" KM/H"),1094,588,19,Soft);
        if(Yes(Report,"pending"))Label(TEXT("正在等待其余赛车冲线"),1094,622,16,Gold);
    }
    Button(1093,671,411,65,DNF?TEXT("回溯事故"):Demo?TEXT("自己驾驶"):TEXT("再来一场"),DNF?"R":Demo?"practice":"N",DNF?"R":Demo?"W":"N",true);
    Button(1092,755,414,57,TEXT("返回发车区"),"home","ESC");
    if(!DNF)Label(Str(T,"full")+TEXT("    /    ")+Str(T,"country"),62,849,23,White,1,0,780,true);
}
void FBoard::Draw(){
    if(Menu=="chapters")DrawAcademy();
    else if(Obj(F,"drill"))DrawExercise();
    else if(Obj(F,"session")&&State=="finished")DrawStint();
    else if(Menu=="welcome"||Menu=="learned")DrawWelcome(Menu=="learned");
    else if(Obj(F,"tutorial"))DrawCoach();
    else if(Menu=="moments"||Obj(F,"moment"))DrawMoments();
    else if(Menu=="tune")DrawTuning();
    else if(Menu=="garage")DrawGarage();
    else if(Menu=="setup")DrawSetup();
    else if(Menu=="track")DrawTrack();
    else if(State=="qualResults"||(State=="running"&&Yes(Obj(F,"qual"),"waiting")))DrawQualResults();
    else if(State=="ready")DrawReady();
    else if(State=="finished"||State=="retired"||State=="retiring")DrawFinish();
    else if(State=="paused"&&!Yes(F,"demo"))DrawHelp();
    else DrawRace();
}

void FBoard::Visor(){
    const auto Sky=Obj(F,"climate");
    const double Rain=Num(Sky,"rain");
    if(S.VisorGlass||I(F,"cam")!=1||Obj(F,"trackCam")||Rain<.015||S.LookRear||Obj(C,"crash"))return;
    const double RainTime=State=="ready"?S.Elapsed:Num(F,"renderTime");
    FRandomStream Random(875);
    for(int k=0;k<330*Rain;k++){
        const double X=Left+Wide*Random.FRand(),Phase=Random.FRand();
        const double Time=Wrap(RainTime*(.18+Random.FRand()*.53)+Phase,1);
        const double Y=Top+Tall*Random.FRand()+Time*Time*(46+Phase*49);
        const double Edge=Sat((FMath::Abs(X-800)-270)/390.+FMath::Abs(Y-365)/405.-.26);
        if(Edge<.1||Y>700||Y>413&&X>522&&X<1078)continue;
        const double R=(.85+4.45*Phase*Phase)*Edge;
        const double Gain=Sat(Time*7)*Sat((1.-Time)*4)*.79;
        const Pt P(X+Phase*Time*4,Y);
        Disk(P,R*1.12,Fade(Ink,Gain*.31),9);
        Disk(P+Pt(0,.6),R*.87,Fade(RGB(0xb9d5db),Gain*.24),9);
        Line(P+Pt(-R*.38,R*.53),P+Pt(R*.35,R*.69),.79,Fade(White,Gain*.47));
        Disk(P-Pt(R*.27,R*.38),.23*R+.43,Fade(White,Gain*.81),7);
        if(Phase>.8)Line(P-Pt(.2,R*.78),P-Pt(Phase*3,R*3.64),R*.36,Fade(Soft,Gain*.18));
    }
}
