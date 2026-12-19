// The stationary controls and the compact HUD use the same sampled axes.
// Settings are part of the player profile, independent of a race restart.
void FBoard::DrawWheelPanel(bool Small)
{
    const auto& D=S.G920;
    const auto Inputs=Obj(F,"controls"),Cfg=Obj(Inputs,"wheel"),Active=Obj(Inputs,"active");
    const bool Wheel=Str(Inputs,"mode")=="wheel";
    const bool Connected=D.Connected,Ready=Connected&&D.Armed,Reverse=Yes(Cfg,"swap");
    const bool Rumble=Yes(Obj(Opt,"tuning"),"rumble");
    const bool Manual=Yes(Active,"manual"),Shift=Yes(Active,"shift");
    const Col Tint=Ready?Green:Connected?Gold:Muted;
    const FString Status=!Connected?TEXT("未连接"):!Ready?TEXT("请松开踏板"):!Wheel?TEXT("已连接 · 待用"):D.Playing?TEXT("回正力工作中"):TEXT("已就绪");
    const double Degrees=Num(Inputs,"degrees");
    const double Steering=FMath::Clamp(Num(Inputs,"applied"),-1.,1.);
    const double Pedals[]={Sat(D.Gas),Sat(D.Brake),Sat(D.Clutch)};
    const Col Colors[]={Green,Red,Blue};
    const TCHAR* Axes[]={TEXT("油门"),TEXT("制动"),TEXT("离合")};
    const FString Readout=FMath::Abs(Steering)<.005?TEXT("居中"):Cn(Steering>0?TEXT("右 "):TEXT("左 "))+Pct(FMath::Abs(Steering));
    auto AxisBar=[&](double X,double Y,double W,double H){
        Box(X,Y,W,H,Stroke);
        Box(X+W*.5+W*.5*FMath::Min(0.,Steering),Y,W*.5*FMath::Abs(Steering),H,Blue);
        Box(X+W*.5-1,Y-3,2,H+6,White);
        Box(X+W*.5*(1.+Steering)-2,Y-2,4,H+4,White);
    };
    if(Small){
        const double X=39,Y=641,W=368;
        Box(X,Y,W,147,Fade(Ink,.88),5);Box(X,Y,4,147,Tint,5);
        Label("G920",X+20,Y+24,21,White,1);
        Disk({X+100,Y+24},3.7,Tint,12);Label(Status,X+113,Y+24,16,Tint);
        const auto Force=Obj(F,"feedback");
        if(Force&&D.Playing){
            const auto Strength=Sat(Num(Force,"coefficient"));
            Label(TEXT("回正"),X+249,Y+24,14,Soft);
            Box(X+287,Y+22,62,5,Stroke);Box(X+287,Y+22,62*Strength,5,Strength<.3?Gold:Green);
        }else Label(Rim()?"G920":"F9",X+W-20,Y+24,15,Soft,0,1);
        Box(X+20,Y+45,W-40,1,Stroke);
        Label(TEXT("转向"),X+20,Y+66,15,Soft);AxisBar(X+77,Y+63,171,5);
        Label(Readout,X+W-20,Y+66,16,White,0,1,92);
        for(int k=0;k<3;k++){
            const double A=X+20+113*k;
            Label(Axes[k],A,Y+101,15,Soft);
            Label(Connected?Pct(Pedals[k]):Cn(TEXT("—")),A+96,Y+101,15,White,3,1);
            Box(A,Y+120,96,6,Stroke);Box(A,Y+120,96*Pedals[k],6,Colors[k]);
        }
        return;
    }
    Backdrop(Fade(Ink,.83));
    Box(119,43,1362,815,RGB(0x0c131e,.988f));Box(119,43,1362,5,Red);
    Label(TEXT("控制设置"),166,98,34);
    Label("DRIVER   /   INPUT",362,103,16,Muted);
    Disk({1202,98},5,Tint,16);
    Label(TEXT("G920   ")+Status,1220,98,18,Tint,0,0,213);
    Button(165,155,293,57,TEXT("键盘与手柄"),"control:keyboard","",false,!Wheel);
    Button(469,155,293,57,TEXT("G920 方向盘"),"control:wheel","",false,Wheel);
    if(S.WheelRow==0)Box(Wheel?469:165,209,293,3,Red);
    auto Row=[&](int n,const FString& Name,const FString& Value,const FString& Field){
        const double Y=228+(n-1)*(Wheel?49:55);
        const bool Focus=S.WheelRow==n;
        Box(165,Y,597,Wheel?46:51,Focus?RGB(0x253748):RGB(0x131e2c));
        if(Focus)Box(165,Y,4,Wheel?46:51,Red);
        Label(Name,186,Y+25,18,Focus?White:Soft,0,0,273);
        Button(465,Y+5,46,41,"<",TEXT("control:")+Field+":-1");
        Button(707,Y+5,46,41,">",TEXT("control:")+Field+":1");
        Label(Value,609,Y+24,18,Green,0,.5,183);
    };
    Row(1,TEXT("转向方式"),Manual?TEXT("手动"):TEXT("辅助"),"manual");
    Row(2,TEXT("变速箱"),Shift?TEXT("手动挡"):TEXT("自动挡"),"shift");
    if(Wheel){
        Row(3,TEXT("有效转向总角度"),(I(Cfg,"range")?FString():Cn(TEXT("按车型  ")))+Dig(I(Inputs,"range"))+TEXT("°"),"range");
        Row(4,TEXT("转向灵敏度"),Dig(I(Cfg,"gain"))+"%","gain");
        Row(5,TEXT("中心死区"),FString::Printf(TEXT("%.1f°"),Num(Cfg,"dead")),"dead");
        Row(6,TEXT("G HUB 总转角"),Dig(I(Cfg,"source"))+TEXT("°"),"source");
        Row(7,TEXT("换挡拨片"),Reverse?TEXT("左升 · 右降"):TEXT("左降 · 右升"),"swap");
        Row(8,TEXT("抓地力反馈强度"),!Rumble?Cn(TEXT("已禁用")):Dig(I(Cfg,"feedback"))+"%","feedback");
        Label(TEXT("缩小有效角度，同一弯道需要转动的幅度更小。"),169,640,16,White);
        Label(TEXT("G HUB 总转角请与驱动设置一致。键盘仍可使用。"),169,676,16,Soft,2);
        if(I(Cfg,"source")<I(Inputs,"range"))
            Label(TEXT("已采用较小的驱动行程，保证左右都能打满。"),169,709,15,Gold);
        else Label(Shift?TEXT("手动挡保留降挡保护。"):TEXT("改为手动挡后，可用方向盘拨片换挡。"),169,709,15,Muted);
    }else{
        const TCHAR* Keys[]={TEXT("W / S"),TEXT("A / D"),TEXT("E / Z"),TEXT("空格"),TEXT("R"),TEXT("C / F8")};
        const TCHAR* Descriptions[]={TEXT("油门 / 制动"),TEXT("转向"),TEXT("升挡 / 降挡"),TEXT("释放 ERS"),TEXT("按住回溯"),TEXT("视角 / 手部近景")};
        const TCHAR* Pad[]={TEXT("RT / LT"),TEXT("左摇杆"),TEXT("十字键右 / 左"),TEXT("X"),TEXT("LB"),TEXT("Y / 按左摇杆")};
        Label(TEXT("键盘"),187,372,16,Muted);Label(TEXT("操作"),348,372,16,Muted);Label(TEXT("手柄"),552,372,16,Muted);
        for(int k=0;k<6;k++){
            if(!Yes(V,"manualERS")&&k==3)continue;
            const double H=414+43*k;Box(166,H+22,596,1,Stroke);
            Label(Keys[k],187,H,17,Blue);
            Label(Descriptions[k],348,H,17,White);
            Label(Pad[k],552,H,16,Soft);
        }
        Label(TEXT("此配置不读取方向盘轴，方向盘按键仍可切换设置。"),167,695,16,Soft,2,0,590);
    }
    Box(789,155,646,317,RGB(0x121e2c));
    Label(TEXT("实时输入"),817,190,21);
    Label(Connected?FString::Printf(TEXT("%.1f°"),Degrees):Cn(TEXT("—")),1040,190,19,Blue,3,1,125);
    const Pt Center(925,313);
    const double Turn=Degrees*UE_PI/180.;
    auto Rad=[&](double A,double R){return Center+Pt(FMath::Sin(A),-FMath::Cos(A))*R;};
    for(int j=-14;j<=14;j++){
        const double A=j*UE_PI/20.;
        Line(Rad(A,91),Rad(A,j%5?96:102),j%5?1.35:2.4,Fade(Soft,j%5?.33:.75));
    }
    for(int k=0;k<74;k++){
        const double a=k*UE_TWO_PI/74.+Turn,b=a+UE_TWO_PI/74.;
        Line(Rad(a,73),Rad(b,73),17,RGB(0x253344));
        Line(Rad(a,74),Rad(b,74),10,Connected?RGB(0x738499):RGB(0x424f60));
    }
    for(const double A:{Turn-UE_PI*.49,Turn+UE_PI*.49,Turn+UE_PI}){
        Line(Rad(A,12),Rad(A,72),16,RGB(0x55677c));
        Line(Rad(A,28),Rad(A,62),5,RGB(0x2a374a));
    }
    Disk(Center,32,RGB(0x637284),32);Disk(Center,29,RGB(0x0f1621),32);
    Label("GT",926,312,20,Tint,1,.5);
    Line(Rad(Turn,65),Rad(Turn,82),10,Ready?Red:Soft);
    Line(Rad(Turn-.047,65),Rad(Turn-.047,82),2,White);
    AxisBar(822,416,207,6);
    Label(Readout,925,444,16,Soft,0,.5);
    Box(1064,184,1,250,Stroke);
    for(int k=0;k<3;k++){
        const double Y=215+83*k;
        Label(Axes[k],1096,Y,20,White);
        Label(Connected?Pct(Pedals[k]):Cn(TEXT("—")),1404,Y,25,Connected?Colors[k]:Muted,3,1);
        Box(1096,Y+31,308,10,Stroke);Box(1096,Y+31,308*Pedals[k],10,Colors[k]);
        for(int t=1;t<10;t++)Box(1096+30.8*t,Y+31,1.7,10,Fade(Ink,.65));
    }
    Label(TEXT("方向盘按键"),792,506,20,White);
    const FString Feedback=!Connected?TEXT("请连接方向盘并打开 G HUB"):!Ready?TEXT("三个踏板都回零后可驾驶"):
        !Wheel?TEXT("选择方向盘配置后可用"):(!Rumble||I(Cfg,"feedback")==0)?TEXT("力反馈关闭"):D.Feedback?TEXT("回正力就绪"):TEXT("仅输入 · 无回正力");
    Label(Feedback,1432,506,16,Tint,2,1,387);
    auto Key=[&](double X,double Y,const FString& Code,const FString& Name,int Bit,Col Color){
        const bool Down=D.Connected&&(D.Held&(1u<<Bit));
        Box(X,Y-16,88,32,Down?Color:Fade(Color,.13));Frame(X,Y-16,88,32,Fade(Color,.49));
        Label(Code,X+44,Y-1,15,Down?Ink:Color,0,.5,81);
        Label(Name,X+103,Y,16,White,0,0,204);
    };
    Key(793,554,"A",TEXT("确认 / 发车"),0,Green);
    Key(793,598,"B",TEXT("返回 / 按住回溯"),1,RGB(0xff7888));
    Key(793,642,"X",Yes(V,"manualERS")?TEXT("按住释放 ERS"):TEXT("此车型无主动 ERS"),2,Blue);
    Key(793,686,"Y",TEXT("切换视角"),3,Gold);
    Key(1123,554,TEXT("右拨片"),Reverse?TEXT("手动降挡"):TEXT("手动升挡"),4,Soft);
    Key(1123,598,TEXT("左拨片"),Reverse?TEXT("手动升挡"):TEXT("手动降挡"),5,Soft);
    Key(1123,642,"VIEW",TEXT("控制设置 / 后视"),6,Soft);
    Key(1123,686,"XBOX",TEXT("菜单 / 继续   ·   同 MENU"),D.Held&128?7:10,Soft);
    Box(165,735,1269,1,Stroke);
    Label(TEXT("十字键选择和调整    ·    立即保存    ·    检查踏板时不会发车"),169,791,17,Soft,2,0,825);
    Button(1150,758,281,65,TEXT("返回"),"wheelClose","ESC",true);
}

// The same command list drives focus, click regions and wheel dispatch.
void FBoard::DrawRimMenu(){
    const bool Grid=State=="ready";
    Backdrop(Fade(Ink,.82));
    constexpr double X=180,Y=70,W=1240,H=760;
    Box(X,Y,W,H,Panel);Box(X,Y,W,4,Red);
    Label(Grid?TEXT("更多设置"):Obj(F,"qual")?TEXT("排位暂停"):Obj(F,"session")?TEXT("练习暂停"):TEXT("比赛暂停"),228,132,36);
    Label(Str(T,"code")+TEXT("     /     ")+Str(V,"name"),226,178,17,Soft,2,0,492);
    const bool Wheel=Rim();
    if(Wheel){
        Label("G920",1346,137,27,White,1,1);
        Disk({1367,136},5,S.G920.Armed?Green:Gold,16);
    }else Button(1220,106,152,45,TEXT("返回"),"rim:0","ESC");
    Label(Wheel?TEXT("方向盘操作"):TEXT("键盘操作"),1338,183,17,Soft,0,1);
    const auto Items=S.WheelCommands();
    const int Selected=FMath::Clamp(S.WheelChoice,0,Items.Num()-1);
    const double Dy=FMath::Min(53.,509./Items.Num());
    for(int j=0;j<Items.Num();j++){
        const double Y0=215+j*Dy;
        const bool Hot=Hit(222,Y0,430,Dy-3,TEXT("rim:")+Dig(j)),On=j==Selected;
        Box(222,Y0,430,Dy-3,On?Red:Hot?RGB(0x304254):RGB(0x172334));
        if(On){
            Box(222,Y0,4,Dy-3,White);
            if(Wheel)RimGlyph(601,Y0+Dy*.5-1,"A",27);else Keycap(568,Y0+Dy*.5-1,"ENTER",64);
        }
        const bool LastExit=Items[j].Action=="exit";
        Label(Items[j].Caption,246,Y0+Dy*.5-2,18,On?White:LastExit?RGB(0xff8990):Soft,0,0,311);
    }
    const bool Swap=Yes(Obj(Obj(F,"controls"),"wheel"),"swap");
    const FString Command[]={TEXT("转向"),TEXT("油门 / 制动"),TEXT("手动升挡"),TEXT("手动降挡"),TEXT("切换视角"),TEXT("按住后视"),TEXT("按住回溯"),TEXT("车队电台 TR"),TEXT("车辆数据"),TEXT("选择轮胎"),TEXT("预约或取消进站"),TEXT("建议走线"),TEXT("回到赛道"),Obj(F,"session")?TEXT("最近八圈"):TEXT("排名与圈速"),Yes(V,"manualERS")?TEXT("按住释放 ERS"):TEXT("控制设置"),TEXT("暂停与继续")};
    const FString Buttons[]={TEXT("盘面"),TEXT("踏板"),Swap?TEXT("左拨片"):TEXT("右拨片"),Swap?TEXT("右拨片"):TEXT("左拨片"),"Y","VIEW","B","_U","_R","_L","_D","A","LSB","RSB",Yes(V,"manualERS")?"X":"VIEW","XBOX"};
    const TCHAR* Keys[]={TEXT("A / D"),TEXT("W / S"),TEXT("E"),TEXT("Z"),TEXT("C"),TEXT("Q"),TEXT("R"),TEXT("T"),
        TEXT("H"),TEXT("V"),TEXT("B"),TEXT("I"),TEXT("X"),TEXT("TAB"),Yes(V,"manualERS")?TEXT("SPACE"):TEXT("F9"),TEXT("P")};
    for(int j=0;j<16;j++){
        const double X0=705+340*(j/8),Y0=244+58*(j%8);
        if(Wheel)RimGlyph(X0,Y0,Buttons[j],74,White,27);else Keycap(X0,Y0,Keys[j],74,White,27);
        Label(Command[j],X0+94,Y0,18,White,0,0,223);
        Box(X0,Y0+29,307,1,Stroke);
    }
    Box(223,746,1155,1,Stroke);
    Label(Wheel?TEXT("十字键选择   /   A 确认   /   B 返回"):TEXT("方向键选择   /   回车确认   /   Esc 返回"),226,786,17,Soft);
    Label(Wheel?TEXT("Xbox 键或 MENU 返回   /   VIEW 控制设置"):TEXT("手柄   十字键选择   /   A 确认   /   B 返回"),1372,786,17,Soft,0,1);
}
