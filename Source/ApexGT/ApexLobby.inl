// Three gates, one live grid. Selection remains visible when a sub-page
// closes, and only the third gate contains a start action.
void FBoard::DrawReady(){
    const auto Navigation=Obj(F,"lobby");
    const auto Page=Str(Navigation,"page");
    const int Step=I(Navigation,"step",1),Focus=I(Navigation,"focus",3);
    const bool Home=Page=="home",Prepare=Page=="event",Sessions=Page=="modes",Demos=Page=="shows";
    const bool General=Page=="settings",Display=Page=="display",More=Page=="more";
    const bool Timed=Mode=="practice",Qual=Mode=="qualifying";
    const auto Sky=Str(Opt,"weather"),PatternKey=Str(Opt,"pattern");
    const bool RandomSky=Sky=="dynamic"&&PatternKey=="random";
    const auto Id=Str(T,"id"),Tyre=Str(C,"compound");
    const auto Circuit=Id=="spa"?Cn(TEXT("斯帕")):Id=="sarthe"?Cn(TEXT("勒芒 · 萨尔特")):Cn(TEXT("戴通纳"));
    const auto Time=TimeOfDayName(Str(Opt,"light")),Level=AILevelName(Str(Opt,"level"));
    const FString Condition=RandomSky?Cn(TEXT("随机"))+TEXT("  ·  ")+Str(F,"startWeather"):ClimateName(Opt);
    const auto Event=Qual?Cn(TEXT("排位赛")):Timed?Cn(TEXT("练习赛")):Cn(TEXT("正赛"));
    const auto Gear=Yes(Obj(Opt,"tuning"),"shift")?Cn(TEXT("手动挡")):Cn(TEXT("自动挡"));
    const auto Profile=Yes(Obj(Opt,"tuning"),"sim")?Cn(TEXT("模拟驾驶")):Cn(TEXT("经典驾驶"));
    const auto Device=Rim()?Cn(TEXT("G920")):Cn(TEXT("键盘与手柄"));
    const auto Quality=I(F,"quality")==3?Cn(TEXT("LUMEN")):I(F,"quality")==2?Cn(TEXT("极致")):I(F,"quality")?Cn(TEXT("高清")):Cn(TEXT("流畅"));
    const Col Back=RGB(0x080f19),Signal=RGB(0xf3213e),Dim=RGB(0x98aec4);
    const auto& Actions=Arr(Navigation,"actions");
    const auto& Clocks=Arr(Obj(F,"qual"),"minutes");
    const auto& Counts=Arr(Obj(F,"qual"),"counts");
    const int Machines=FMath::Max(4,1+I(Opt,"opponents"));
    const auto RaceGrid=I(F,"gridPlace");
    const FString StartFrom=RaceGrid>0?FString::Printf(TEXT("排位成绩   /   P%d 发车"),RaceGrid):I(Opt,"opponents")?Dig(I(Opt,"opponents"))+TEXT(" 位对手    ·    ")+Level:TEXT("单车参赛");
    Gradient(Left,Top,Wide,220-Top,Fade(Back,.98),Fade(Back,0),true);
    Gradient(Left,Top,300-Left,Tall,Fade(Back,.976),Fade(Back,.84));
    Gradient(300,Top,460,Tall,Fade(Back,.84),Fade(Back,0));
    Gradient(Left,465,Wide,255,Fade(Back,0),Fade(Back,.99),true);
    Box(Left,720,Wide,180-Top,Fade(Back,.996));
    Box(Left,Top,Wide,99-Top,RGB(0x080e17,.74f));
    Box(62,98,1476,1,Stroke);
    Insignia(65,53,.98);Box(290,35,1,33,Stroke);

    // Completed steps can be revisited. Future steps are labels, not
    // shortcuts around the confirmation gate.
    const TCHAR* Steps[]={TEXT("发车区"),TEXT("赛道学习准备"),TEXT("比赛模式确认")};
    for(int k=0;k<3;k++){
        const double X=339+k*228.;
        const bool Active=Step==k+1,Previous=Step>k+1;
        const bool Hot=Previous&&Hit(X-15,18,191,73,k==0?"navHome":"navEvent");
        if(Hot)Box(X-13,23,187,56,Fade(White,.09));
        Label(Two(k+1),X,53,18,Active?Signal:Previous?Green:Muted,3);
        Label(Steps[k],X+37,53,21,Active||Hot?White:Previous?Soft:Dim,0,0,134);
        if(Active)Box(X-1,95,k==0?122:167,4,Signal,3.);
        if(k<2)Line({X+189,61},{X+197,43},1.6,Stroke);
    }
    const double DotX=1188;
    Disk({DotX,53},4.5,Rim()?(S.G920.Armed?Green:Gold):Soft);
    Label(Device,DotX+15,53,16,Soft,0,0,135);
    if(Home){
        const bool Hot=Hit(1372,29,162,48,"settings");
        Box(1372,29,162,48,Hot?RGB(0x364759):Fade(White,.075));
        Label(TEXT("设置"),1392,53,18,White);
        if(Rim())RimGlyph(1459,53,"MENU",61);
        else Keycap(1459,53,"ESC",61);
    }else Button(1372,29,162,48,TEXT("返回"),"back","ESC");

    if(Home||Prepare){
        Flag(T,66,147,40);
        Label(Str(T,"country")+TEXT("    /    ")+Str(T,"code"),122,159,20,Soft,3,0,480);
        if(Home){
            Label(Circuit,59,229,Id=="sarthe"?63:79,White,0,0,598);
            Label(Str(T,"full"),65,293,25,Soft,1,0,548);
        }else{
            Label(TEXT("赛道学习准备"),60,224,61,White,0,0,568);
            Label(Circuit+TEXT("    /    ")+Str(V,"name"),67,288,22,Soft,0,0,580);
        }
        Box(66,332,500,1.5,Stroke);
        if(Home){
            TrackMap(T,64,352,208,123,3.2,false,true);
            Box(299,360,1,108,Stroke);
            Label(Km(Num(T,"length")),328,369,25,White,3);
            Label(Dig(Arr(T,"corners").Num())+TEXT(" 个弯道"),328,411,18,Soft);
            Label(Condition+TEXT("    /    ")+Time,328,452,17,Soft,0,0,247);
        }else{
            Label(TEXT("赛道天气"),66,369,17,Dim);
            Label(Condition,66,412,30,White,0,0,227);
            Label(TEXT("光照"),325,369,17,Dim);
            Label(Time,325,412,30,White,0,0,230);
            Box(298,361,1,65,Stroke);
            const auto Count=Qual?Machines-1:I(Opt,"opponents");
            Label(Timed?TEXT("单人练习    /    不限圈"):Count?TEXT("AI  ")+Level+TEXT("    /    ")+Dig(Count)+TEXT(" 位对手"):Cn(TEXT("无 AI 对手")),67,462,18,Soft,0,0,507);
        }
        Box(66,508,5,81,Signal,3);
        Label(Str(V,"label")+TEXT("    /    ")+HashNum(I(C,"number")),88,522,19,Soft,3,0,161);
        Disk({272,522},11,TireColor(Tyre),24);Disk({272,522},8,Ink,24);
        Label(Str(Obj(Obj(Data,"tyres"),Tyre),"letter"),272,522,12,TireColor(Tyre),1,.5);
        Label(TyreName(Data,Tyre),292,522,16,Soft);
        Label(Home?Str(V,"name"):Profile+TEXT("    /    ")+Gear,86,567,Home?35:29,White,0,0,557);
    }else if(Sessions){
        Flag(T,66,143,38);
        Label(Circuit+TEXT("   /   ")+Str(V,"name"),121,155,19,Soft,0,0,544);
        Label(Event,59,228,72,White);
        const FString Format=Qual?(Str(Opt,"qualFormat")=="full"?Cn(TEXT("标准时长    /    从维修区驶出")):Cn(TEXT("短程排位    /    最后路段起步"))):
           Timed?Cn(TEXT("个人计时    /    时间内不限圈")):StartFrom;
        Label(Format,66,294,21,Soft,0,0,563);
        Box(65,333,536,1,Stroke);
        if(Qual){
            for(int k=0;k<3;k++){
                const double X=66+k*179.;
                Label(TEXT("Q")+Dig(k+1),X,367,21,k==2?Gold:Green,1);
                Label(Two(int(D(Clocks,k)))+TEXT(":00"),X,409,34,White,3);
                Label(Dig(int(D(Counts,k)))+TEXT(" 辆"),X,454,17,Soft);
                if(k<2)Box(X+149,356,1,105,Stroke);
            }
        }else{
            Label(Timed?TEXT("练习时间"):TEXT("比赛长度"),68,372,16,Dim);
            Label(Timed?Dig(I(Opt,"minutes"))+TEXT(" 分钟"):Dig(I(Opt,"laps"))+TEXT(" 圈"),65,423,42,White,0,0,200);
            Box(263,358,1,98,Stroke);
            Label(Timed?TEXT("计时方式"):TEXT("里程"),293,372,16,Dim);
            Label(Timed?Cn(TEXT("最快有效圈")):FString::Printf(TEXT("%.2f KM"),Num(T,"length")*I(Opt,"laps")*.001),291,423,31,White,0,0,306);
        }
        Button(67,505,58,56,"<","duration:-1");
        Button(538,505,58,56,">","duration:1");
        Box(130,505,403,56,Panel2);
        Label(Qual?Cn(TEXT("切换短程 / 标准时长")):Timed?Cn(TEXT("调整练习时间")):Cn(TEXT("调整比赛圈数")),331,533,19,White,0,.5,370);
        Label(Condition+TEXT("   /   ")+Time+TEXT("   /   ")+TyreName(Data,Tyre)+TEXT("   /   ")+Gear,67,601,17,Soft,0,0,570);
    }else{
        const auto Title=Demos?Cn(TEXT("赛道演示")):General?(Str(Navigation,"origin")=="home"?Cn(TEXT("设置")):Cn(TEXT("通用设置"))):Display?Cn(TEXT("画面与声音")):Cn(TEXT("更多设置"));
        const auto Kicker=Demos?"DRIVING ACADEMY":General?"PREFERENCES":Display?"VIDEO   /   AUDIO":"OPTIONS";
        Label(Kicker,66,162,18,Dim,3);
        Label(Title,60,239,63,White);
        Label(Demos?Circuit+TEXT("    /    ")+Str(V,"name"):Device+TEXT("    /    ")+Profile+TEXT("    /    ")+Gear,66,306,20,Soft,0,0,547);
        Box(65,349,499,1,Stroke);
        if(Demos){
            const auto& Lap=Arr(Obj(Data,"lapData"),Id+TEXT("/")+Str(C,"vehicle")+LapKey(Opt));
            Label(TEXT("神手一圈"),67,395,17,Dim);
            Label(TEXT("星辰一圈"),328,395,17,Dim);
            Label(Clock(D(Lap,0)),65,441,32,White,3);
            Label(Clock(D(Lap,1)),326,441,32,Green,3);
            Label(TEXT("实战演示中可随时接管赛车"),67,521,18,Soft);
        }else{
            const auto Music=Obj(F,"music");
            Label(TEXT("当前画质"),68,392,17,Dim);Label(Quality,66,439,30,White);
            Label(TEXT("音乐"),313,392,17,Dim);
            Label(Yes(F,"muted")?TEXT("已静音"):Yes(Music,"on")?TEXT("播放中"):TEXT("关闭"),310,439,30,White);
            Label(More?TEXT("退出游戏需要再次确认"):TEXT("控制、音乐与画面偏好自动保存"),66,511,18,Soft,0,0,527);
        }
    }
    if(Sessions)Button(1315,565,216,50,TEXT("赛前设置"),"G","G");
    else if(Home||Prepare){
        if(Cat(V)=="f1")Button(1297,556,235,49,Profile,"F6","F6");
    }

    // Dedicated line icons share a baseline and the same visual weight.
    auto Glyph=[&](const FString& Act,double X,double Y,Col Tint){
        auto L=[&](double X0,double Y0,double X1,double Y1,double W=2.25){Line({X+X0,Y+Y0},{X+X1,Y+Y1},W,Tint);};
        auto Arc=[&](double U,double D0,double Radius,double A0,double B){
            for(int j=0;j<26;j++){
                const double A1=A0+(B-A0)*j/26.,Z=A0+(B-A0)*(j+1)/26.;
                L(U+Radius*FMath::Cos(A1),D0+Radius*FMath::Sin(A1),U+Radius*FMath::Cos(Z),D0+Radius*FMath::Sin(Z));
            }
        };
        if(Act=="J"){
            L(-17,5,-16,-2);L(-16,-2,-8,-8);L(-8,-8,5,-8);L(5,-8,11,-3);L(11,-3,17,-1);L(17,-1,17,5);
            L(-17,5,-14,5);L(-6,5,6,5);L(14,5,17,5);L(-1,-7,-1,-3);L(-10,-2,9,-2);
            for(int U:{-10,10})Arc(U,5,3.5,0,UE_TWO_PI);
        }else if(Act=="K"||Act=="M"||Act=="choose:race"){
            if(Act=="M"){L(-11,-4,-4,-4);L(-4,-4,4,-11);L(4,-11,4,11);L(4,11,-4,4);L(-4,4,-11,4);L(-11,4,-11,-4);Arc(4,0,9,-.93,.93);}
            else {L(-12,-13,-12,14);for(int j=0;j<4;j++)for(int k=0;k<6;k++)if((k+j)%2==0)Box(X-10+k*4.45,Y-12+j*4.45,4.46,4.46,Tint);}
        }else if(Act=="settings"||Act=="G"){
            for(int j=0;j<3;j++){
                const int Q=j==1?6:-7+j*2;
                L(-13,-10+j*10,Q-4,-10+j*10);L(Q+4,-10+j*10,13,-10+j*10);
                Arc(Q,-10+j*10,3.2,0,UE_TWO_PI);
            }
        }else if(Act=="F9"){
            Arc(0,0,14,0,UE_TWO_PI);Arc(0,0,4,0,UE_TWO_PI);L(-13,-4,-4,-1,3);L(13,-4,4,-1,3);L(0,5,0,13,3);
        }else if(Act=="F10"){
            for(int k=0;k<5;k++){const double H0=k==1?13:k==3?9:k==2?6:4;L(-12+k*6,-H0,-12+k*6,H0,3.);}
        }else if(Act=="display"||Act=="quality"||Act=="F"){
            Frame(X-15,Y-11,30,20,Tint,2);L(-9,13,9,13);L(0,9,0,13);
        }else if(Act=="choose:qualifying"){
            L(-14,-7,14,-7);L(-14,0,9,0);L(-14,7,3,7);
            L(4,11,14,0);L(14,0,14,6);
        }else if(Act=="more"){
            for(int k=-1;k<=1;k++)Disk({X+10*k,Y},3,Tint);
        }else if(Act=="exit"){
            Arc(0,1,12,-.87,4.02);L(0,-15,0,0,3);
        }else if(Act=="shows"||Act=="F7"||Act=="U"||Act=="F5"){
            Arc(0,0,14,0,UE_TWO_PI);Tri({X-4,Y-7},{X+7,Y},{X-4,Y+7},Tint,Tint,Tint);
        }else if(Act=="O"){
            for(int j=0;j<5;j++){const double A=j*UE_TWO_PI/5-UE_PI*.5,B=A+UE_TWO_PI*2./5.;L(15*FMath::Cos(A),15*FMath::Sin(A),15*FMath::Cos(B),15*FMath::Sin(B));}
        }else{
            Arc(0,1,12.,0,UE_TWO_PI);L(0,1,6,-5);L(-3,-15,3,-15);L(0,-15,0,-11);L(-12,-9,-8,-5);
        }
    };
    const FString Cards[][4]={
        {TEXT("赛车选择"),TEXT("赛道选择"),TEXT("设置"),TEXT("赛道学习准备")},
        {TEXT("赛前设置"),TEXT("通用设置"),TEXT("赛道演示"),TEXT("比赛模式确认")},
        {TEXT("练习赛"),TEXT("排位赛"),TEXT("正赛"),TEXT("确认开赛")},
        {TEXT("音乐与电台"),TEXT("控制设置"),TEXT("画面与声音"),TEXT("更多设置")},
        {TEXT("画质等级"),TEXT("切换全屏"),TEXT("游戏声音"),TEXT("驾驶视角")},
        {TEXT("摄影模式"),TEXT("高位 / 前轮"),TEXT("后轮视角"),TEXT("退出游戏")},
        {TEXT("新手教程"),TEXT("神手一圈"),TEXT("星辰一圈"),TEXT("实战演示")}
    };
    const int Layout=Home?0:Prepare?1:Sessions?2:General?3:Display?4:More?5:6;
    const FString Descriptions[][4]={
        {Str(V,"name"),Circuit,Device+TEXT("   /   ")+Quality,TEXT("赛前设置与赛道演示")},
        {TEXT("天气、难度与驾驶调校"),TEXT("音乐、控制与画面"),TEXT("教程、示范与实战"),TEXT("练习、排位或正赛")},
        {TEXT("限时自由练习"),TEXT("Q1   /   Q2   /   Q3"),StartFrom,Event+TEXT("   /   ")+Str(T,"code")},
        {TEXT("主菜单音乐与车载电台"),Device+TEXT("   /   ")+Gear,TEXT("画质、视角与静音"),TEXT("摄影、轮侧与退出游戏")},
        {Quality,TEXT("全屏或窗口"),Yes(F,"muted")?TEXT("已静音"):TEXT("开启"),TEXT("切换跟车、车内、车鼻")},
        {TEXT("选机位与保存照片"),TEXT("切换高位或轮侧机位"),TEXT("查看后轮运动"),TEXT("返回桌面")},
        {TEXT("观看示范或亲自练习"),TEXT("跟随专业车手"),TEXT("学习理想走线"),TEXT("直道超车与并排入弯")}
    };
    const FString ShortcutHome[4]={"J","K","ESC",""};
    const FString ShortcutEvent[4]={"G","P","","TAB"};
    const FString ShortcutShows[4]={"U","L","O","F7"};
    constexpr double Y=653,H=140;
    for(int j=0;j<4&&Actions.IsValidIndex(j);j++){
        const FString Action=Actions[j]->AsString();
        const bool Forward=j==3&&(Home||Prepare||Sessions);
        const bool Selected=Sessions&&I(Navigation,"selected")==j;
        const bool Focused=j==Focus;
        const double X=64+j*370.,W=360.;
        const bool Hover=Hit(X,Y,W,H,Action);
        const Col Bg=Forward?(Hover?RGB(0xff4455):Focused?RGB(0xeb1733):RGB(0xc81832)):
          Hover?RGB(0x303e52):Selected?RGB(0x15333c):Focused?RGB(0x27384c):RGB(0x151f2e,.975f);
        const Col Bright=Selected?Green:Action=="exit"?RGB(0xff6b7e):White;
        Box(X,Y,W,H,Bg);
        if(Focused&&!Forward)Frame(X,Y,W,H,White,1.8);
        else if(Hover)Frame(X,Y,W,H,Fade(White,.56));
        if(Forward){
            for(int k=0;k<3;k++)Box(X+W-100+23*k,Y,13,H,Fade(White,k==2?.13:.055),35.);
            Line({X+W-72,Y+75},{X+W-32,Y+75},3,White);
            Line({X+W-46,Y+61},{X+W-32,Y+75},3,White);
            Line({X+W-46,Y+89},{X+W-32,Y+75},3,White);
            Label(Cards[Layout][j],X+26,Y+49,32,White,0,0,235);
            Label(Descriptions[Layout][j],X+28,Y+103,17,White,0,0,270);
        }else{
            Box(X,Y,W,3.2,Selected?Green:Focused?Signal:Fade(White,.16));
            Glyph(Action,X+35,Y+43,Bright);
            Label(Cards[Layout][j],X+69,Y+43,24,Bright,0,0,211);
            Label(Descriptions[Layout][j],X+22,Y+102,17,Selected?Green:Soft,0,0,W-42);
            const auto Key=Home?ShortcutHome[j]:Prepare?ShortcutEvent[j]:Demos?ShortcutShows[j]:FString();
            if(Selected)Label(TEXT("已选"),X+W-24,Y+42,16,Green,0,1);
            else if(Rim()&&Focused)RimGlyph(X+W-53,Y+42,"A",31,White,28);
            else if(!Rim()&&!Key.IsEmpty())Keycap(X+W-67,Y+42,Key,45,Dim);
        }
    }
    Box(64,821,1470,1,Stroke);
    if(Sessions){
        Label(Rim()?TEXT("左右拨片调整时长或圈数"):TEXT("− / + 调整时长或圈数"),65,853,16,Soft);
        if(Qual)Label(TEXT("计时结束后可完成已开始的飞驰圈"),359,853,16,Dim,0,0,464);
    }else if(Home||Prepare)Label(Prepare?TEXT("设置将保留到下一场比赛"):TEXT("赛道极速   /   PC  2.6.0"),65,853,17,Dim);
    else Label(Circuit+TEXT("    /    ")+Event,65,853,17,Dim);
    if(Rim()){
        RimGlyph(1064,852,"_+",31);Label(TEXT("选择"),1104,853,16,Soft);
        RimGlyph(1193,852,"A",27);Label(TEXT("确认"),1231,853,16,Soft);
        RimGlyph(1314,852,"B",27);Label(Home?TEXT("设置"):TEXT("返回"),1350,853,16,Soft);
        RimGlyph(1440,852,"MENU",59);Label(TEXT("设置"),1507,853,15,Soft);
    }else{
        Label(TEXT("方向键选择"),1059,853,16,Dim);
        Keycap(1195,853,"ENTER",70);Label(TEXT("确认"),1278,853,16,Soft);
        Keycap(1379,853,"ESC",52);Label(Home?TEXT("设置"):TEXT("返回"),1444,853,16,Soft);
    }
}
