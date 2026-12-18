void FBoard::DrawTrack(){
    Backdrop(Fade(Ink,.9));Insignia(66,61);
    Label(TEXT("选择赛道"),67,139,42);Label("CIRCUITS    /    03",69,187,17,Muted);
    Button(1360,48,166,48,TEXT("返回"),"back","ESC");
    const auto& List=Arr(Data,"tracks");
    for(int k=0;k<List.Num();k++){
        auto A0=At(List,k);auto Id=Str(A0,"id");
        bool On=Id==Str(Draft,"track");
        const double X=69+496*k,Y=235,W=467,H=457;
        bool Over=Hit(X,Y,W,H,TEXT("track:")+Id);
        Box(X,Y,W,H,On?RGB(0x1e2b3e):Over?RGB(0x1b2735):RGB(0x131c27));
        Gradient(X,Y,W,230,Fade(On?RGB(0x53687f):RGB(0x2a3c52),.4),Fade(Ink,0),true);
        Frame(X,Y,W,H,On?Red:Over?Soft:Stroke,On?2:1);
        Box(X,Y,W,4,On?Red:Fade(White,.13));
        Flag(A0,X+26,Y+28,31);Label(Str(A0,"country"),X+72,Y+36,17,White,0);
        Label(Two(k+1),X+W-23,Y+36,27,On?White:Muted,3,1);
        TrackMap(A0,X+63,Y+78,W-126,185,5,false,true);
        Label(Id=="spa"?TEXT("斯帕"):Id=="sarthe"?TEXT("勒芒 · 萨尔特"):TEXT("戴通纳"),X+25,Y+317,31);
        Label(Str(A0,"full"),X+27,Y+356,22,Soft,3,0,W-47);
        Box(X+26,Y+388,W-52,1,Stroke);
        Label(Km(Num(A0,"length")),X+25,Y+421,19,White,0);
        Label(Dig(Arr(A0,"corners").Num())+TEXT(" 个弯道"),X+186,Y+421,18,Soft);
        Label(Id=="daytona"?"PIT  55 MPH":TEXT("PIT  ")+Dig(I(A0,"limit"))+TEXT(" KM/H"),X+W-25,Y+421,17,White,0,1);
    }
    for(auto& R:List)if(Str(R->AsObject(),"id")==Str(Draft,"track")){
        Label(TEXT("进站路线"),69,751,19,Red);
        Label(Str(R->AsObject(),"detail"),69,793,21,Soft,2,0,1012);
    }
    Button(1153,750,370,66,TEXT("选用赛道"),"confirm","ENTER",true);
    Label(TEXT("方向键切换赛道    /    回车确认"),69,860,16,Muted,2);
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
    Label(TEXT("可直接输入 1–99"),1167,735,14,Muted);
    Button(1162,768,367,63,TEXT("选用赛车"),"confirm","ENTER",true);
    Button(67,644,148,39,S.Rotating?TEXT("暂停旋转"):TEXT("自动旋转"),"rotate");
    Label(TEXT("拖动转动视角    /    滚轮缩放"),237,663,16,Soft,2,0,500,true);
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
    Backdrop(Fade(Ink,.71));
    Box(295,63,1010,776,RGB(0x0c121c,.984f));Box(295,63,1010,5,Red);
    Label(TEXT("赛前设置"),343,119,33);
    Label("SESSION SETUP",560,125,16,Muted,0);
    Button(900,99,200,41,TEXT("驾驶调校"),"tuning","Y");
    Button(1113,99,151,41,TEXT("返回"),"back","ESC");
    const FString Titles[]={TEXT("比赛圈数"),TEXT("对手数量"),TEXT("对手水平"),TEXT("起步轮胎"),TEXT("转向方式"),TEXT("轮胎磨耗"),TEXT("碰撞损伤"),TEXT("尾流减阻"),TEXT("跟车乱流"),TEXT("建议走线"),TEXT("赛道天气"),TEXT("天气过程"),TEXT("环境光照")};
    const FString Notes[]={TEXT("每场 1–20 圈"),TEXT("0–11 辆同组别对手"),TEXT("影响走线、制动和超车"),TEXT("软胎升温快，硬胎更耐用"),TEXT("辅助转向仍需自己控制车速"),TEXT("四个车轮分别计算"),TEXT("严重损伤会强制退赛"),TEXT("跟车时降低空气阻力"),TEXT("跟车时损失部分下压力"),TEXT("可在驾驶时按 I 切换"),TEXT("根据天气预选起步轮胎"),TEXT("按预计赛长推进天气变化"),TEXT("自动时，耐力赛从白天逐渐进入黄昏")};
    const FString Toggle[]={"wear","damage","tow","dirty"};
    const FString L=Str(Draft,"level"),K=Str(Draft,"compound");
    int RowIndex=0;
    for(int j=0;j<13;j++){
        if(j==11&&Str(Draft,"weather")!="dynamic")continue;
        double Y=148+RowIndex++*44;
        bool Current=j==I(F,"menu");
        bool Over=Hit(336,Y,928,42,TEXT("option:")+Dig(j)+TEXT(":1"));
        Box(336,Y,928,42,Current?RGB(0x233245):Over?Panel2:RGB(0x131c29));
        if(Current)Box(336,Y,4,45,Red);
        Label(Titles[j],363,Y+22,20,White);
        Label(j==3?(K=="wet"?TEXT("深水排水，干地磨耗快"):K=="inter"?TEXT("小雨或雨后过渡"):Notes[j]):Notes[j],580,Y+22,16,Muted,2,0,325);
        FString Value;
        if(j==0)Value=Dig(I(Draft,"laps"));
        else if(j==1)Value=Dig(I(Draft,"opponents"));
        else if(j==2)Value=L=="ace"?TEXT("神手"):L=="pro"?TEXT("专业"):L=="easy"?TEXT("新手"):TEXT("标准");
        else if(j==3)Value=TyreName(Data,K);
        else if(j==4)Value=Yes(Draft,"manual")?TEXT("手动"):TEXT("辅助");
        else if(j==10)Value=Weather(Str(Draft,"weather"));
        else if(j==12)Value=Str(Draft,"light")=="sunset"?TEXT("黄昏"):Str(Draft,"light")=="day"?TEXT("白天"):TEXT("自动");
        else if(j==11)Value=Pattern(Str(Draft,"pattern"));
        else if(j==9)Value=Str(Draft,"line")=="all"?TEXT("全开"):Str(Draft,"line")=="corners"?TEXT("弯道显示"):TEXT("全关");
        else Value=Yes(Draft,Toggle[j-5])?TEXT("开启"):TEXT("关闭");
        Button(949,Y+5,47,35,"<",TEXT("option:")+Dig(j)+TEXT(":-1"));
        Button(1200,Y+5,47,35,">",TEXT("option:")+Dig(j)+TEXT(":1"));
        Label(Value,1098,Y+22,j<2?23:18,j==3?TireColor(K):j>4&&j<9&&Yes(Draft,Toggle[j-5])?Green:White,0,.5,175);
    }
    Label(Yes(Obj(Draft,"tuning"),"sim")?TEXT("模拟驾驶"):TEXT("经典驾驶"),343,754,19,White);
    Label(Str(Draft,"weather")=="dynamic"?TEXT("轮胎建议会随雨势和积水调整"):TEXT("上下选择    /    左右调整"),343,790,16,Soft,2);
    Button(913,738,344,66,TEXT("保存设置"),"confirm","ENTER",true);
}
void FBoard::DrawHelp(){
    Backdrop(Fade(Ink,.86));
    Box(336,104,928,692,Panel);Box(336,104,928,4,Red);
    Label(TEXT("比赛暂停"),390,166,39);
    Flag(T,916,152,32);Label(Str(T,"full"),966,162,22,White,3,0,260);
    const FString A0[]={TEXT("油门 / 制动"),TEXT("左转 / 右转"),TEXT("切换视角"),TEXT("按住向后看"),TEXT("按住回溯"),TEXT("回到赛道"),TEXT("重新发车")};
    const FString B[]={TEXT("W / S"),TEXT("A / D"),TEXT("C"),TEXT("Q"),TEXT("R"),TEXT("X"),TEXT("N")};
    const FString A1[]={TEXT("进站预约"),TEXT("选择下一套胎"),TEXT("车辆数据"),TEXT("车队无线电"),TEXT("静音 / 全屏"),TEXT("切换画质"),Yes(V,"manualERS")?TEXT("释放 ERS"):TEXT("隐藏界面")};
    const FString B1[]={"B","V","H","T  1–5","M / F","F1",Yes(V,"manualERS")?"SPACE":"F2"};
    for(int k=0;k<7;k++){
        const double Y=246+k*50;
        Box(394,Y+24,811,1,Stroke);
        Label(A0[k],395,Y,19);Keycap(660,Y,B[k],84);
        Label(A1[k],848,Y,19);Keycap(1117,Y,B1[k],84);
    }
    Label(TEXT("手柄   RT / LT  油门与刹车      左摇杆  转向      Y  视角      LB  回溯      X  ERS"),395,610,16,Soft,2,0,819);
    Button(392,676,211,63,TEXT("返回发车区"),"home");
    Button(618,676,199,63,TEXT("重新发车"),"N","N");
    Button(851,676,346,63,TEXT("继续比赛"),"Enter","ENTER",true);
}

void FBoard::DrawTuning(){
    Backdrop(Fade(Ink,.79));
    Box(248,97,1104,705,RGB(0x0c121c,.985f));Box(248,97,1104,5,Red);
    Label(TEXT("驾驶调校"),299,155,34);Label("DRIVING   /   SETUP",545,162,17,Muted,0);
    const auto Setup=Obj(Draft,"tuning");
    const bool Sim=Yes(Setup,"sim");
    const TCHAR* Names[]={TEXT("驾驶模型"),TEXT("变速箱"),TEXT("防抱死制动  ABS"),TEXT("牵引力控制  TC"),TEXT("前轮制动力"),TEXT("手柄转向灵敏度"),TEXT("手柄振动")};
    const TCHAR* Desc[]={TEXT("经典沿用网页版参数，模拟增加滑移和制动温度"),TEXT("E 升挡、Z 降挡，手柄十字键右升左降"),TEXT("重刹时调节单轮制动力，降低车轮抱死风险"),TEXT("出弯时抑制过度驱动轮空转"),TEXT("过高易锁前轮，过低会减弱车尾稳定性"),TEXT("在摇杆死区之外调整转向增益"),TEXT("反馈路肩、失去抓地、ABS 和碰撞")};
    const FString Keys[]={"sim","shift","abs","tc","bias","stick","rumble"};
    for(int j=0;j<7;j++){
        double Y=215+j*61;
        bool On=j==I(F,"menu"),Disabled=!Sim&&j>0&&j<5;
        bool Over=Hit(294,Y,1010,57,TEXT("tune:")+Dig(j)+TEXT(":1"));
        Box(294,Y,1010,57,On?RGB(0x243548):Over?Panel2:RGB(0x131c29));
        if(On)Box(294,Y,4,57,Red);
        Label(Names[j],316,Y+27,18,Disabled?Muted:White);
        Label(Desc[j],538,Y+27,16,Muted,2,0,428);
        FString Value=j==0?(Sim?TEXT("模拟"):TEXT("经典")):
            j==1?(Yes(Setup,"shift")?TEXT("手动"):TEXT("自动")):
            j==4||j==5?Dig(I(Setup,Keys[j]))+TEXT("%"):Yes(Setup,Keys[j])?TEXT("开启"):TEXT("关闭");
        Button(1003,Y+8,45,41,"<",TEXT("tune:")+Dig(j)+TEXT(":-1"));
        Button(1240,Y+8,45,41,">",TEXT("tune:")+Dig(j)+TEXT(":1"));
        Label(Value,1144,Y+28,20,Disabled?Muted:Green,0,.5,171);
    }
    Label(Sim?TEXT("两种驾驶模型的最快圈分开保存。"):TEXT("变速箱、ABS、TC 与制动分配在模拟模式生效。"),301,708,18,Soft);
    Label(TEXT("返回赛前设置后，选择保存设置以应用调校。"),301,748,16,Muted,2);
    Button(980,685,318,64,TEXT("返回设置"),"confirm","ENTER",true);
}
