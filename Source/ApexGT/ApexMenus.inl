void FBoard::DrawMoments(){
    const TCHAR* Title[]={TEXT("一条直道，极速争锋"),TEXT("倾角弯道，并肩而行"),TEXT("追到最后一米")};
    const TCHAR* Scene[]={TEXT("斯帕    /    F1"),TEXT("戴通纳    /    MUSTANG"),TEXT("萨尔特    /    499P")};
    const TCHAR* Note[]={TEXT("跟住尾流，抽头超车，再回到赛车线。"),TEXT("贴着对手的外侧，留出一辆车的空间。"),TEXT("过最后一组弯，抢在前车之前冲线。")};
    if(Menu=="moments"){
        Backdrop(Fade(Ink,.91));
        Gradient(Left,Top,Wide,370,Fade(Panel2,.88),Fade(Panel,0),true);
        Insignia(66,53,.94);Box(256,38,1,27,Stroke);
        Label(TEXT("实战演示"),277,53,22);
        Button(1338,32,192,46,TEXT("返回发车区"),"back","ESC");
        Box(67,101,1464,1,Stroke);
        Label(TEXT("选择对决"),67,152,39);
        Label(Rim()?TEXT("十字键选择    /    A 观看    /    X 驾驶"):TEXT("左右选择     /     回车观看     /     空格驾驶"),1528,157,18,Soft,2,1);
        for(int k=0;k<3;k++){
            const bool On=k==I(F,"menu");
            const double X=69+496*k,Y=213,W=467,H=470;
            const bool Over=Hit(X,Y,W,H,TEXT("moment:")+Dig(k));
            const auto Bg=On?RGB(0x1a293b):Over?RGB(0x1d2a3b):RGB(0x121c2a);
            Box(X,Y,W,H,Bg);
            auto& Preview=S.Posters[3+k];
            if(Preview.IsValid()&&Preview->GetResource()){
                Flush();
                FCanvasTileItem Item(Convert(Pt(X,Y)),Preview->GetResource(),Pt(W*SX,263*SX),FLinearColor::White);
                Item.BlendMode=SE_BLEND_Opaque;Canvas->DrawItem(Item);
            }
            Gradient(X,Y,W,102,Fade(Ink,.9),Fade(Ink,0),true);
            Gradient(X,Y+198,W,66,Fade(Ink,0),Bg,true);
            Label(Two(k+1),X+25,Y+36,28,White,3);
            Label(Scene[k],X+W-24,Y+36,18,White,0,1,W-95,true);
            Label(Title[k],X+25,Y+306,31,White,0,0,W-48);
            Label(Note[k],X+26,Y+361,19,Soft,2,0,W-52);
            Box(X+26,Y+400,W-52,1,Stroke);
            Label(k==0?TEXT("尾流与超车"):k==1?TEXT("弯中控线"):TEXT("冲线时机"),X+26,Y+433,18,On?Green:Soft);
            Label(k==0?"6.5 S":k==1?"4.4 S":"4.8 S",X+W-26,Y+433,20,White,3,1);
            Frame(X,Y,W,H,On?Red:Over?Soft:Stroke,On?2:1);
            Box(X,Y,W,4,On?Red:Fade(White,.13));
        }
        Label(Rim()?TEXT("观看时按 A，随时接管赛车"):TEXT("观看时按回车，随时接管赛车"),69,756,24);
        Label(TEXT("使用预设起步位置和车速，驾驶成绩不计入个人纪录。"),69,803,18,Muted,2);
        Button(906,748,283,68,TEXT("直接驾驶"),"take","SPACE");
        Button(1207,748,316,68,TEXT("观看演示"),"watch","ENTER",true);
        return;
    }
    const auto M=Obj(F,"moment");
    const int Id=FMath::Clamp(I(M,"id"),0,2),Rank=I(F,"rank");
    const bool Driving=Yes(M,"drive"),Done=Menu=="momentend",Frozen=!Done&&State=="paused";
    const double Lead=Num(M,"advantage");
    const auto Diff=FString::Printf(TEXT("%s %.1f M"),Lead<0?TEXT("落后"):TEXT("领先"),FMath::Abs(Lead));
    Gradient(Left,Top,Wide,166-Top,Fade(Ink,.85),Fade(Ink,0),true);
    Gradient(Left,716,Wide,184-Top,Fade(Ink,0),Fade(Ink,.92),true);
    Box(61,45,58,52,Driving?Green:Red,6);
    Label(Two(Id+1),93,71,26,Driving?Ink:White,3,.5);
    Label(Title[Id],146,55,27,White,0,0,442,true);
    Label(Scene[Id],147,91,17,Soft,0,0,436,true);
    Label(Driving?TEXT("驾驶中"):TEXT("实战演示"),1537,54,21,Driving?Green:White,0,1,220,true);
    Label(Rim()?TEXT("Y   切换视角"):TEXT("C / F4   切换视角"),1537,90,17,Soft,0,1,260,true);
    if(Done||Frozen){
        Gradient(Left,542,Wide,358-Top,Fade(Ink,0),Fade(Ink,.99),true);
        const bool Crossed=Num(C,"finish")>0.;
        const auto Status=Frozen?Cn(TEXT("已暂停")):State=="retired"?Cn(TEXT("退赛")):
            (Crossed?Cn(TEXT("冲线")):Id==2?Cn(TEXT("未冲线")):Cn(TEXT("对决结束")))+TEXT("    /    P")+Dig(Rank);
        Label(Status,62,678,23,Green,0,0,660,true);
        FString Result=Diff;
        if(Id==2&&Crossed){
            double Delta=Num(M,"gap");
            Result=Delta==0.?(Rank==1?TEXT("率先冲线"):TEXT("同时冲线")):
                FString::Printf(TEXT("%s %.3f 秒"),Delta<0?TEXT("领先"):TEXT("落后"),FMath::Abs(Delta));
        }
        if(Frozen)Result=Title[Id];
        if(State=="retired")Result=TEXT("赛车无法继续行驶");
        Label(Result,59,740,47,White,0,0,608,true);
        Label(TEXT("演示场次不计入个人纪录"),62,802,18,Muted);
        Button(717,757,212,56,TEXT("选择对决"),"F7","F7");
        Button(941,757,252,56,Frozen?TEXT("继续"):Driving?TEXT("再次驾驶"):TEXT("重新观看"),Frozen?"P":"Enter",Frozen?"P":"ENTER");
        Button(1206,757,315,56,Frozen?(Driving?TEXT("重新驾驶"):TEXT("接管赛车")):(Driving?TEXT("观看演示"):TEXT("自己驾驶")),
            Frozen?(Driving?"N":"Enter"):(Driving?"watch":"take"),Frozen?(Driving?"N":"ENTER"):(Driving?"":"SPACE"),true);
        Button(1334,133,202,42,TEXT("返回发车区"),"home","ESC");
    }else{
        Label(Dig(FMath::RoundToInt(Num(C,"v")*3.6)),61,796,51,White,3,0,144,true);
        Label("KM/H",188,809,19,Soft,3);
        Label(TEXT("P")+Dig(Rank)+TEXT("   /   ")+Diff,285,803,21,White,0,0,300,true);
        if(Id==0)Label(FString::Printf(TEXT("尾流   %.0f%%"),Num(F,"tow")*100),589,803,20,Green,0,0,203,true);
        Button(981,779,160,46,TEXT("退出"),"home","ESC");
        Button(1151,779,138,46,TEXT("暂停"),"P","P");
        Button(1302,779,227,46,Driving?TEXT("重新驾驶"):TEXT("接管赛车"),Driving?"N":"Enter",Driving?"N":"ENTER",!Driving);
    }
    Box(63,850,1474,3,Stroke);
    Box(63,850,1474*Sat(Num(M,"progress")),3,Driving?Green:Red);
}
void FBoard::DrawTrack(){
    Backdrop(Fade(Ink,.878));
    Gradient(Left,Top,Wide,420,Fade(Panel2,.83),Fade(Panel,0),true);
    Insignia(66,53,.94);Box(256,38,1,27,Stroke);
    Label(TEXT("赛道选择"),277,53,22);
    Button(1360,32,166,46,TEXT("返回"),"back","ESC");
    Box(67,101,1464,1,Stroke);
    Label(TEXT("选择赛道"),67,152,39);
    Label(Rim()?TEXT("十字键切换    /    A 确认"):TEXT("上下或左右切换    /    回车确认"),1525,159,17,Soft,2,1);
    const auto& List=Arr(Data,"tracks");
    for(int k=0;k<List.Num();k++){
        auto A0=At(List,k);const auto Id=Str(A0,"id");
        const bool On=Id==Str(Draft,"track");
        const double X=69+496*k,Y=213,W=467,H=487;
        const bool Over=Hit(X,Y,W,H,TEXT("track:")+Id);
        Box(X,Y,W,H,On?RGB(0x1a293b):Over?RGB(0x1d2a3b):RGB(0x121c2a));
        const int Card=Id=="spa"?0:Id=="sarthe"?1:2;
        if(S.Posters[Card].IsValid()&&S.Posters[Card]->GetResource()){
            Flush();
            FCanvasTileItem Item(Convert(Pt(X,Y)),S.Posters[Card]->GetResource(),Pt(W*SX,263*SX),FLinearColor::White);
            Item.BlendMode=SE_BLEND_Opaque;Canvas->DrawItem(Item);
        }
        Gradient(X,Y,W,124,Fade(Ink,.88),Fade(Ink,0),true);
        Gradient(X,Y+193,W,72,Fade(Ink,0),On?RGB(0x1a293b):Over?RGB(0x1d2a3b):RGB(0x121c2a),true);
        Frame(X,Y,W,H,On?Red:Over?Soft:Stroke,On?2:1);
        Box(X,Y,W,4,On?Red:Fade(White,.13));
        Flag(A0,X+26,Y+27,34);Label(Str(A0,"country"),X+73,Y+36,18,White);
        Label(Two(k+1),X+W-23,Y+36,27,White,3,1);
        Label(Id=="spa"?TEXT("斯帕"):Id=="sarthe"?TEXT("勒芒 · 萨尔特"):TEXT("戴通纳"),X+25,Y+305,32,White,0,0,231);
        Label(Str(A0,"full"),X+27,Y+352,20,Soft,3,0,226);
        TrackMap(A0,X+260,Y+261,178,117,3.3,false,true);
        Box(X+26,Y+399,W-52,1,Stroke);
        Label(Km(Num(A0,"length")),X+26,Y+442,19,White,3);
        Label(Dig(Arr(A0,"corners").Num())+TEXT(" 个弯道"),X+180,Y+442,18,Soft);
        Label(Id=="daytona"?"PIT  55 MPH":TEXT("PIT  ")+Dig(I(A0,"limit"))+TEXT(" KM/H"),X+W-25,Y+442,18,White,3,1);
    }
    for(auto& R:List)if(Str(R->AsObject(),"id")==Str(Draft,"track")){
        Label(TEXT("进站路线"),69,751,19,Red);
        Label(Str(R->AsObject(),"detail"),69,793,21,Soft,2,0,1012);
    }
    Button(1153,750,370,66,TEXT("选用赛道"),"confirm","ENTER",true);
}
void FBoard::DrawGarage(){
    Gradient(Left,Top,Wide,265,Fade(Ink,.96),Fade(Ink,.04),true);
    Gradient(Left,618,Wide,282-Top,Fade(Ink,.03),Fade(Ink,.99),true);
    Gradient(975,Top,174,Tall,Fade(Ink,0),Fade(Ink,.97));
    Box(1149,Top,451-Left,Tall,Fade(Ink,.97));
    Insignia(64,54,.9);Label(TEXT("车库"),267,54,26);Label("GARAGE   /   37",354,55,16,Muted);
    Button(1365,26,170,43,TEXT("返回"),"back","ESC");
    J Selected=S.Vehicle(Str(Draft,"vehicle"));
    auto Group=Cat(Selected);
    int k=0;
    for(auto& R:Arr(Data,"groups")){
        const auto Id=R->AsString();
        auto G=Obj(Obj(Data,"series"),Id);
        const bool On=Id==Group;
        const double W=210,X=64+W*k;
        bool Over=Hit(X,91,W-2,54,TEXT("series:")+Id);
        Box(X,91,W-2,54,On?RGB(0xe92437):Over?RGB(0x34404f):Fade(RGB(0x18222f),.94));
        Label(Str(G,"label"),X+W*.5,117,21,On?White:Soft,0,.5,W-26);
        k++;
    }
    Label(Str(Selected,"title")+TEXT("    /    ")+Str(Selected,"event")+TEXT("    /    ")+HashNum(I(Draft,"number")),68,193,19,White,0,0,980,true);
    Label(Str(Selected,"name"),65,243,45,White,0,0,948,true);
    const auto& List=Arr(Obj(Data,"arrays"),Group);
    Label(TEXT("车型"),1167,181,18,Soft);
    Label(Two(List.Num()),1535,180,18,Muted,0,1);
    const bool HasDrivers=Group=="f1";
    const double Row=HasDrivers?36:43;
    for(int j=0;j<List.Num();j++){
        const auto K=List[j]->AsString();auto M=S.Vehicle(K);
        const double Y=206+Row*j;
        const bool On=K==Str(Draft,"vehicle"),Over=Hit(1163,Y,371,Row-3,TEXT("car:")+K);
        Box(1163,Y,371,Row-3,On?RGB(0x5c1b2a):Over?RGB(0x2b394b):RGB(0x171f2a));
        if(On){Frame(1163,Y,371,Row-3,Red);Box(1163,Y,4,Row-3,Red);}
        Box(1179,Y+10,19,Row-22,RGB(I(M,"color")),5);
        Box(1201,Y+10,5,Row-22,RGB(I(M,"accent")),5);
        Label(Str(M,"name"),1220,Y+Row*.5-2,17,On?White:Soft,0,0,248);
        Label(HashNum(On?I(Draft,"number"):I(M,"number")),1519,Y+Row*.5-2,16,On?White:Muted,1,1);
    }
    if(HasDrivers){
        const auto& Choices=Arr(Obj(Data,"drivers"),Str(Selected,"key"));
        for(int j=0;j<Choices.Num();j++){
            const auto& DR=Choices[j]->AsArray();int N=int(D(DR,0));
            Button(1163+190*j,617,181,41,HashNum(N)+TEXT("   ")+DR[1]->AsString(),TEXT("num:")+Dig(N),"",false,N==I(Draft,"number"));
        }
    }
    Label(TEXT("车号"),1167,704,19);
    Button(1337,681,51,47,"-","dec");
    Button(1483,681,51,47,"+","inc");
    Box(1394,681,83,47,RGB(0x232e3d));
    Label(Two(I(Draft,"number")),1435,704,30,White,1,.5);
    Label(Rim()?TEXT("左右拨片  1–99"):TEXT("可直接输入 1–99"),1167,735,14,Muted);
    Button(1162,768,367,63,TEXT("选用赛车"),"confirm","ENTER",true);
    Button(67,644,148,39,S.Rotating?TEXT("暂停旋转"):TEXT("自动旋转"),"rotate");
    Label(Rim()?TEXT("十字键选车    /    拨片改车号"):TEXT("拖动转动视角    /    滚轮缩放"),237,663,16,Soft,2,0,500,true);
    Box(65,709,965,1,Stroke);
    const auto& Reference=Arr(Obj(Data,"lapData"),Str(T,"id")+TEXT("/")+Str(Selected,"key")+LapKey(Opt));
    const FString Items[]={TEXT("动力系统"),TEXT("变速箱"),TEXT("参考极速"),TEXT("神手圈速"),TEXT("星辰一圈")};
    const FString Info[]={Str(Selected,"engine"),Dig(Arr(Selected,"gears").Num())+TEXT(" 速"),Dig(I(Selected,"max"))+TEXT(" KM/H"),Clock(D(Reference,0)),Clock(D(Reference,1))};
    for(int j=0;j<5;j++){
        const double X=68+198*j;
        Label(Items[j],X,740,17,Muted);
        Label(Info[j],X,781,25,j==4?Blue:White,j>=2?3:0,0,186);
    }
    Label(Str(Selected,"note"),69,843,17,Soft,2,0,982);
    Label(TEXT("左右选组别    /    上下选车"),1166,864,15,Muted,2);
}
void FBoard::DrawSetup(){
    Backdrop(Fade(Ink,.85));
    Gradient(Left,Top,Wide,Tall,Fade(Ink,.78),Fade(Ink,.30));
    Insignia(62,55,.9);
    Box(243,39,1,30,Stroke);Label(TEXT("赛前设置"),265,54,24);
    Button(899,32,220,47,TEXT("控制设置"),"F9","F9");
    Button(1132,32,208,47,TEXT("驾驶调校"),"tuning","Y");
    Button(1352,32,180,47,TEXT("返回"),"back","ESC");
    Box(64,104,1469,1,Stroke);
    Label(TEXT("比赛与辅助"),70,147,28);
    Label(Yes(Obj(Draft,"tuning"),"sim")?TEXT("模拟驾驶"):TEXT("经典驾驶"),904,150,18,Green,0,1);
    const bool Timed=Mode=="practice",Q=Mode=="qualifying";
    const bool Solo=!Q&&Mode!="race"&&Str(Obj(F,"lobby"),"page")!="event";
    const FString Titles[]={Q?TEXT("排位赛时长"):Timed?TEXT("练习时长"):TEXT("比赛圈数"),TEXT("AI 对手数量"),TEXT("AI 对手强度"),TEXT("起步轮胎"),TEXT("转向方式"),TEXT("轮胎磨耗"),TEXT("碰撞损伤"),TEXT("尾流减阻"),TEXT("跟车乱流"),TEXT("建议走线"),TEXT("赛道天气"),TEXT("天气过程"),TEXT("环境光照")};
    const FString Notes[]={Q?TEXT("Q1  /  Q2  /  Q3"):Timed?TEXT("5–90 分钟  ·  单人不限圈"):TEXT("每场 1–20 圈"),Q?TEXT("至少 3 辆对手同场排位"):Timed?TEXT("正赛和排位赛生效"):TEXT("0–11 辆同组别对手"),TEXT("影响走线、制动和超车"),TEXT("软胎升温快，硬胎更耐用"),TEXT("辅助转向仍需控制车速"),TEXT("四个车轮分别计算"),TEXT("前翼可以更换，结构损坏可能退赛"),TEXT("跟车时降低空气阻力"),TEXT("跟车时损失部分下压力"),Rim()?TEXT("驾驶时也可以按 A 切换"):TEXT("驾驶时也可以按 I 切换"),TEXT("同步选择推荐起步轮胎"),TEXT("按预计赛长推进天气变化"),TEXT("自动时，耐力赛逐渐进入黄昏")};
    const FString Toggle[]={"wear","damage","tow","dirty"};
    const FString L=Str(Draft,"level"),K=Str(Draft,"compound"),Wth=Str(Draft,"weather"),Kind=Str(Draft,"pattern");
    const bool Dynamic=Wth=="dynamic";
    int RowIndex=0;
    for(int j=0;j<13;j++){
        if((j==11&&!Dynamic)||(Solo&&(j==1||j==2)))continue;
        const double Y=183+RowIndex++*45;
        bool Current=j==I(F,"menu");
        bool Over=Hit(65,Y,850,43,TEXT("option:")+Dig(j)+TEXT(":1"));
        Box(65,Y,850,43,Current?RGB(0x263a52):Over?Panel2:j%2?RGB(0x141e2c,.97f):RGB(0x111925,.97f));
        if(Current)Box(65,Y,4,43,Red);
        Label(Titles[j],88,Y+21,20,Current?White:Soft);
        if(j==2||j==12){
            const FString Difficulty[]={"easy","normal","pro","ace"},Daylight[]={"auto","day","sunset","night"};
            const auto SelectedKey=j==2?L:Str(Draft,"light");
            if(j==2)Label(Q||I(Draft,"opponents")?TEXT("制动与超车"):TEXT("下次有对手时生效"),266,Y+21,15,Muted,2,0,136);
            else Label(SelectedKey=="auto"?TEXT("耐力赛渐入黄昏"):SelectedKey=="night"?TEXT("赛道灯光开启"):TEXT("固定光照"),266,Y+21,15,Muted,2,0,136);
            for(int n=0;n<4;n++){
                const auto Key=j==2?Difficulty[n]:Daylight[n];
                const double Slot=411+n*124;
                const bool Chosen=SelectedKey==Key;
                const auto Cmd=(j==2?Cn(TEXT("difficulty:")):Cn(TEXT("light:")))+Key;
                const bool Hot=Hit(Slot,Y+4,119,35,Cmd);
                Box(Slot,Y+4,119,35,Chosen?RGB(0x176087):Hot?RGB(0x384c66):RGB(0x1d2a3a));
                if(Chosen)Box(Slot,Y+36,119,3,Blue);
                Label(j==2?AILevelName(Key):TimeOfDayName(Key),Slot+59.5,Y+21,17,Chosen?White:Soft,0,.5,111);
            }
            continue;
        }
        Label(j==3?(K=="wet"?TEXT("深水排水，干地磨耗快"):K=="inter"?TEXT("小雨或雨后过渡"):Notes[j]):Notes[j],300,Y+21,16,Current?Soft:Muted,2,0,306);
        FString Value;
        if(j==0)Value=Q?(Str(Draft,"qualFormat")=="full"?Cn(TEXT("标准")):Cn(TEXT("短程"))):Timed?Dig(I(Draft,"minutes"))+TEXT(" 分钟"):Dig(I(Draft,"laps"));
        else if(j==1)Value=Dig(Q?FMath::Max(3,I(Draft,"opponents")):I(Draft,"opponents"));
        else if(j==3)Value=TyreName(Data,K);
        else if(j==4)Value=Yes(Draft,"manual")?TEXT("手动"):TEXT("辅助");
        else if(j==10)Value=Weather(Wth);
        else if(j==11)Value=Pattern(Kind);
        else if(j==9)Value=Str(Draft,"line")=="all"?TEXT("全开"):Str(Draft,"line")=="corners"?TEXT("弯道显示"):TEXT("全关");
        else Value=Yes(Draft,Toggle[j-5])?TEXT("开启"):TEXT("关闭");
        Button(618,Y+4,46,35,"<",TEXT("option:")+Dig(j)+TEXT(":-1"));
        Button(858,Y+4,46,35,">",TEXT("option:")+Dig(j)+TEXT(":1"));
        Label(Value,760,Y+21,j<2?23:19,j==3?TireColor(K):j>4&&j<9&&Yes(Draft,Toggle[j-5])?Green:White,0,.5,168);
    }
    constexpr double X=950,W=583;
    Box(X,133,W,629,RGB(0x101a28,.98f));
    Box(X,133,W,4,Blue);
    Label(TEXT("赛道天气"),X+29,182,29);
    Label(Str(T,"code")+TEXT("     /     ")+(Q?Cn(TEXT("Q1   Q2   Q3")):Timed?Dig(I(Draft,"minutes"))+TEXT(" 分钟"):Dig(I(Draft,"laps"))+TEXT(" 圈")),X+W-29,182,19,Soft,0,1);
    FString Conditions[]={"clear","overcast","drizzle","rain","dynamic"};
    auto Tile=[&](int j,double Y,double Width,FString Title,FString Key,bool Active){
        const double Lx=X+28+j*(Width+8);
        bool Hot=Hit(Lx,Y,Width,53,Key);
        Box(Lx,Y,Width,53,Active?RGB(0x18617c):Hot?RGB(0x2d4359):RGB(0x1c2a3c));
        if(Active)Box(Lx,Y+50,Width,3,Blue);
        Label(Title,Lx+Width*.5,Y+26,19,Active?White:Soft,0,.5,Width-10);
    };
    for(int k=0;k<5;k++)Tile(k,222,99,Weather(Conditions[k]),TEXT("weather:")+Conditions[k],Wth==Conditions[k]);
    if(Dynamic){
       FString Shapes[]={"shower","front","clearing","random"};
       for(int k=0;k<4;k++)Tile(k,289,125,Pattern(Shapes[k]),TEXT("pattern:")+Shapes[k],Kind==Shapes[k]);
    }else if(Wth=="drizzle"){
        Disk({X+43,318},11,TireColor("inter"),28);
        Label("I",X+43,317,15,Ink,1,.5);
        Label(TEXT("推荐半雨胎   /   INTERMEDIATE"),X+68,318,18,TireColor("inter"),2);
    }else Label(TEXT("选择动态天气，设置比赛中的降雨过程。"),X+29,318,18,Muted,2);
    const auto Tyre=Str(F,"startTyre");
    const bool Surprise=Dynamic&&Kind=="random";
    if(Surprise){
        Label(TEXT("发车时"),X+29,386,19,White);
        Label(Str(F,"startWeather")+TEXT("   ·   ")+TimeOfDayName(Str(Draft,"light")),X+W-29,386,19,Blue,0,1,308);
        Box(X+29,416,W-58,177,RGB(0x132636));
        Box(X+29,416,4,177,Blue);
        Label(TEXT("每场随机生成天气过程"),X+56,454,23,White);
        Label(TEXT("雨量、下雨和停雨时刻会变化。"),X+56,496,18,Soft);
        Label(TEXT("发车后可听预报。重新发车保留本场天气。"),X+56,532,17,Soft,0,0,W-101);
        Label(TEXT("结束本场返回发车区，将生成下一场天气。"),X+56,566,17,Muted,0,0,W-101);
    }else{
    Label(Dynamic?TEXT("预计雨量"):TEXT("雨量"),X+29,386,19,White);
    Label(ClimateName(Draft),X+W-29,386,19,Blue,0,1);
    const auto& Series=Arr(F,"forecast");
    for(int k=0;k<3;k++){
        const double Y=432+k*59;
        Label(k==0?TEXT("100%"):k==1?TEXT("50%"):TEXT("0%"),X+73,Y,15,Muted,0,1);
        Box(X+88,Y,460,1,Stroke);
    }
    if(Series.Num()>1){
        for(int i=1;i<Series.Num();i++){
            const double Span=460./(Series.Num()-1);
            const Pt A1(X+88+(i-1)*Span,550-118*D(Series,i-1)),B1(X+88+i*Span,550-118*D(Series,i));
            Quad(A1,B1,Pt(B1.X,550),Pt(A1.X,550),Fade(Blue,.36),Fade(Blue,.36),Fade(Blue,.02),Fade(Blue,.02));
            Line(A1,B1,3,Blue);
        }
    }
    Label(TEXT("发车"),X+88,578,16,Muted);
    Label(TEXT("半程"),X+318,578,16,Muted,0,.5);
    Label(TEXT("完赛"),X+548,578,16,Muted,0,1);
    }
    Box(X+28,616,W-56,1,Stroke);
    const bool Wet=Wth=="rain"||(Dynamic&&Kind=="clearing");
    Label(TEXT("起步轮胎"),X+29,661,20,Soft);
    Label(TyreName(Data,K),X+W-29,661,22,TireColor(K),0,1);
    if(Surprise){
       const bool Match=Tyre=="medium"?K!="wet"&&K!="inter":K==Tyre;
       const auto Family=Tyre=="medium"?Cn(TEXT("干胎")):TyreName(Data,Tyre);
       Label(Cn(TEXT("起步建议使用"))+Family+(Match?TEXT("，当前选择合适。"):TEXT("，已保留你的选择。")),X+29,704,18,Match?Green:Gold,2,0,W-60);
    }else Label(Wth=="drizzle"?TEXT("持续小雨，浅积水。半雨胎兼顾排水和制动。"):Wet?TEXT("潮湿起步，深水使用全雨胎。雨后观察赛车线。"):
       Dynamic?TEXT("干地起步，雨量增大时留意电台的换胎提醒。"):
       Wth=="overcast"?TEXT("阴天是干地，路面温度较低，注意暖胎。"):TEXT("干地起步，选择适合赛程的干胎。"),X+29,Dynamic?704:716,18,Soft,2,0,W-60);
    if(Dynamic)Label(Rim()?TEXT("十字键上打开电台，选「天气预报」听换胎建议。"):
        TEXT("驾驶中按 T 再按 7，查询雨势、积水和换胎时机。"),X+29,736,17,Blue,2,0,W-60);
    Label(Rim()?TEXT("十字键上下选择    /    左右调整    /    A 保存"):TEXT("上下选择    /    左右调整    /    回车保存"),66,821,18,Soft);
    Button(1147,788,384,66,TEXT("保存设置"),"confirm","ENTER",true);
}
void FBoard::DrawHelp(){
    Backdrop(Fade(Ink,.86));
    Box(336,104,928,692,Panel);Box(336,104,928,4,Red);
    const auto Qual=Obj(F,"qual");
    Label(Qual?TEXT("排位暂停"):Obj(F,"session")?TEXT("练习暂停"):TEXT("比赛暂停"),390,166,39);
    Flag(T,916,152,32);Label(Str(T,"full"),966,162,22,White,3,0,260);
    const FString A0[]={TEXT("油门 / 制动"),TEXT("左转 / 右转"),TEXT("切换视角"),TEXT("按住向后看"),TEXT("按住回溯"),TEXT("回到赛道"),Qual?TEXT("从 Q1 重新开始"):TEXT("重新发车")};
    const FString B[]={TEXT("W / S"),TEXT("A / D"),TEXT("C"),TEXT("Q"),TEXT("R"),TEXT("X"),TEXT("N")};
    const FString A1[]={TEXT("进站预约"),TEXT("选择下一套胎"),TEXT("车辆数据"),TEXT("车队无线电"),TEXT("静音 / 全屏"),TEXT("切换画质"),Yes(V,"manualERS")?TEXT("释放 ERS"):TEXT("隐藏界面")};
    const FString RadioKeys=Qual?TEXT("T  1–8"):Obj(F,"tutorial")?TEXT("T  1–5"):TEXT("T  1–7");
    const FString B1[]={"B","V","H",RadioKeys,"M / F","F1",Yes(V,"manualERS")?"SPACE":"F2"};
    for(int k=0;k<7;k++){
        const double Y=246+k*50;
        Box(394,Y+24,811,1,Stroke);
        Label(A0[k],395,Y,19);Keycap(660,Y,B[k],84);
        Label(A1[k],848,Y,19);Keycap(1117,Y,B1[k],84);
    }
    Label(Qual?TEXT("TAB 看排名   ·   T 后按 8 切换飞驰与冷却   ·   冷却圈给快车让行"):TEXT("手柄  RT / LT  油门与制动    ·    Y  视角    ·    LB  回溯    ·    按左摇杆看手部"),395,613,15,Soft,2,0,605);
    Button(1027,594,170,40,TEXT("控制设置"),"F9","F9");
    Button(392,676,211,63,TEXT("返回发车区"),"home");
    if(Qual&&!Yes(Qual,"waiting"))Button(618,676,217,63,TEXT("本节提前收车"),"sessionFinish","END");
    else if(Obj(F,"session"))Button(618,676,217,63,TEXT("结束练习"),"sessionFinish","END");
    else if(!Qual)Button(618,676,199,63,TEXT("重新发车"),"N","N");
    Button(851,676,346,63,Qual?(Yes(Qual,"waiting")?TEXT("继续结算"):TEXT("继续排位")):Obj(F,"session")?TEXT("继续练习"):TEXT("继续比赛"),"Enter","ENTER",true);
}

void FBoard::DrawTuning(){
    Backdrop(Fade(Ink,.856));
    Box(126,74,1348,752,RGB(0x0d1420,.982f));Box(126,74,1348,4,Red);
    Label(TEXT("驾驶调校"),167,146,34);Label("DRIVING   /   SETUP",409,151,16,Muted,3);
    Button(1099,119,295,57,TEXT("控制设置"),"F9","F9");
    const auto Setup=Obj(Draft,"tuning");
    const bool Sim=Yes(Setup,"sim");
    const bool Formula=Cat(S.Vehicle(Str(Draft,"vehicle")))=="f1";
    const TCHAR* Names[]={TEXT("驾驶模型"),TEXT("变速箱"),TEXT("防抱死制动  ABS"),TEXT("牵引力控制  TC"),TEXT("前轮制动力"),TEXT("手柄转向灵敏度"),TEXT("振动与回正力"),
        TEXT("空气动力套件"),TEXT("气动平衡"),TEXT("悬架硬度"),TEXT("前轮胎压偏移"),TEXT("后轮胎压偏移"),
        TEXT("差速器 · 加速锁止"),TEXT("差速器 · 滑行锁止")};
    const TCHAR* Desc[]={TEXT("模拟模式计算瞬态载荷、胎压和制动温度"),Rim()?TEXT("左右拨片可在控制设置中对调"):TEXT("E 升挡，Z 降挡。手动挡保留降挡保护。"),
        TEXT("重刹时分别调节各轮制动力，减少锁死。"),TEXT("出弯加速时限制驱动轮过度打滑。"),TEXT("调高时制动偏向前轴。过高会让前轮先抱死。"),
        TEXT("只影响摇杆，方向盘转角请在控制设置中调整。"),TEXT("启用手柄振动和 G920 的抓地力反馈。"),
        TEXT("增加下压力改善高速弯抓地，也会增加直道风阻。"),TEXT("向前分配增加前轴载荷，同时降低后轴载荷。"),
        TEXT("偏软更容易吸收路肩起伏。偏硬可减小侧倾。"),TEXT("以默认值为基准。偏低增加滚阻，偏高减小抓地。"),TEXT("升温会抬高胎压。过高时后轮更容易打滑。"),
        TEXT("加大锁止可抑制出弯内侧后轮空转。过高会使小弯转向更费力。"),
        TEXT("加大锁止可让收油入弯更稳。降低锁止有助于车头转入弯心。")};
    const FString Keys[]={"sim","shift","abs","tc","bias","stick","rumble","trim","balance","spring","frontP","rearP","diffDrive","diffCoast"};
    const int Count=Formula?14:12;
    const int Selected=FMath::Clamp(I(F,"menu"),0,Count-1);
    Label(TEXT("驾驶与辅助"),171,216,19,Soft);
    Label(Formula?TEXT("底盘、轮胎与差速器"):TEXT("底盘与轮胎"),828,216,19,Soft);
    Label(Sim?TEXT("模拟"):TEXT("启用模拟驾驶后生效"),1429,216,16,Sim?Green:Gold,0,1);
    for(int j=0;j<Count;j++){
        const double X=j<7?167:824,Y=249+(j<7?j:j-7)*59;
        const bool On=j==Selected,Disabled=!Sim&&((j>=2&&j<=4)||j>=7);
        const bool Hot=Hit(X,Y,609,54,TEXT("tune:")+Dig(j)+TEXT(":1"));
        Box(X,Y,609,54,On?RGB(0x273a4a):Hot?Panel2:RGB(0x171f2d));
        if(On)Box(X,Y,4,54,Red);
        Label(Names[j],X+19,Y+26,18,Disabled?Muted:White);
        const int N=I(Setup,Keys[j]);
        FString Value;
        if(j==0)Value=Sim?TEXT("模拟"):TEXT("经典");
        else if(j==1)Value=Yes(Setup,"shift")?TEXT("手动"):TEXT("自动");
        else if(j==4||j==5||j>=12)Value=Dig(N)+TEXT("%");
        else if(j>=10)Value=FString::Printf(TEXT("%+d kPa"),N);
        else if(j>=7){
            Value=N==0?Cn(TEXT("均衡")):Cn(j==7?(N>0?TEXT("高下压力"):TEXT("低阻")):j==8?(N>0?TEXT("偏前"):TEXT("偏后")):N>0?TEXT("偏硬"):TEXT("偏软"))+TEXT("  ")+Dig(FMath::Abs(N));
        }else Value=Yes(Setup,Keys[j])?TEXT("开启"):TEXT("关闭");
        Button(X+321,Y+7,47,40,"<",TEXT("tune:")+Dig(j)+TEXT(":-1"));
        Button(X+546,Y+7,47,40,">",TEXT("tune:")+Dig(j)+TEXT(":1"));
        Label(Value,X+457,Y+26,18,Disabled?Muted:Green,0,.5,167);
    }
    if(Formula){
        Box(167,674,897,53,RGB(0x112539));
        Label(Names[Selected],184,700,16,Blue,0,0,171);
        Label(Desc[Selected],370,700,17,Soft,2,0,675);
        Label(Rim()?TEXT("十字键上下选择，左右调整，A 返回"):TEXT("上下选择，左右调整，回车返回"),170,757,18,White);
        Label(TEXT("在赛前设置中保存后生效"),1045,757,16,Muted,0,1);
    }else{
        Box(825,557,608,99,RGB(0x112539));
        Label(Names[Selected],846,581,18,Blue);
        Label(Desc[Selected],846,622,17,Soft,2,0,568);
        Box(167,691,1266,1,Stroke);
        Label(Rim()?TEXT("十字键上下选择，左右调整，A 返回。"):TEXT("上下选择，左右调整，回车返回。"),170,728,18,White);
        Label(TEXT("在赛前设置中保存后生效。胎压和悬架只用于本游戏。"),170,770,16,Muted);
    }
    Button(1097,713,335,64,TEXT("返回设置"),"confirm","ENTER",true);
}
