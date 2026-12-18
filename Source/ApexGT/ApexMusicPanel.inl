// Menu and car share the same list, but have independent enabled states,
// stations, track selections and mix levels.
void FBoard::DrawMusic()
{
    const auto ModeData=Obj(F,"music");
    const bool Home=Str(ModeData,"channel")=="menu";
    const int Index=I(ModeData,"index"),Cursor=I(ModeData,"cursor"),Volume=I(ModeData,"volume");
    const bool On=Yes(ModeData,"on"),Silent=Yes(F,"muted");
    const auto& Program=Arr(Data,"music");
    const Col Accent=Home?RGB(0x71e6d4):RGB(0xffbc64);
    Backdrop(Fade(Ink,.882));
    Gradient(Left,Top,Wide,390,RGB(0x1c3242,.68f),Fade(Ink,0),true);
    Insignia(63,53,.94);Box(251,38,1,27,Stroke);
    Label(TEXT("音乐与电台"),274,53,22);
    Button(1331,31,200,46,TEXT("返回"),"musicClose","ESC");
    Box(66,101,1465,1,Stroke);
    Label(Home?TEXT("主菜单音乐"):TEXT("车载电台"),64,165,43);
    Label(Home?"MENU MUSIC":"RACE RADIO",66,213,17,Accent,3);
    if(Silent)Label(TEXT("已全局静音"),655,161,20,Gold,0,1);
    auto Tab=[&](int k,double X,const FString& Title){
        const bool Focus=Home==(k==0);
        const bool Over=Hit(X,262,290,58,k?"audioTab:race":"audioTab:menu");
        Box(X,262,290,58,Focus?RGB(0x2d4656):Over?Panel2:Panel);
        Label(Title,X+145,291,20,Focus?White:Soft,0,.5);
        if(Focus)Box(X,317,290,3,Accent);
        if(Focus&&Cursor==0)Frame(X,262,290,58,White,1.);
    };
    Tab(0,68,TEXT("主菜单"));Tab(1,366,TEXT("驾驶"));
    auto Row=[&](int n,const FString& Caption,const FString& Value){
        const double Y=342+(n-1)*78;
        const bool Focus=Cursor==n;
        Box(68,Y,588,71,Focus?RGB(0x243747):Panel2);
        if(Focus)Box(68,Y,5,71,Accent);
        Label(Caption,96,Y+34,19,Focus?White:Soft);
        Button(315,Y+13,50,45,"<",TEXT("audioSetting:")+Dig(n)+TEXT(":-1"));
        Button(589,Y+13,50,45,">",TEXT("audioSetting:")+Dig(n)+TEXT(":1"));
        Label(Value,476,Y+34,19,Focus?Accent:White,0,.5,205);
        if(n==2){Box(386,Y+54,181,4,Stroke);Box(386,Y+54,1.81*Volume,4,Accent);}
    };
    Row(1,Home?TEXT("主菜单音乐"):TEXT("行驶中播放"),On?TEXT("开启"):TEXT("关闭"));
    Row(2,TEXT("音乐音量"),Dig(Volume)+TEXT("%"));
    if(!Home)Row(3,TEXT("电台"),Str(ModeData,"filter"));
    Row(Home?3:4,TEXT("曲目"),Str(ModeData,"title"));
    Label(TEXT("菜单和驾驶可分别开关，设置自动保存。"),68,694,18,Soft);
    Label(TEXT("TR 说话时，音乐音量会自动降低。"),68,730,18,Soft);
    Box(729,141,801,615,RGB(0x0d1925,.965f));
    Box(729,141,801,4,Accent);
    Label(Home?TEXT("主菜单精选"):TEXT("驾驶曲库"),762,186,24);
    Label(Home?TEXT("3 首原创音乐"):TEXT("4 个电台   /   8 首原创音乐"),1493,187,17,Soft,0,1);
    const int First=Home?0:3,N=Home?3:8;
    const double RowH=Home?76.:54.;
    for(int k=0;k<N;k++){
        const auto Track=At(Program,First+k);
        const bool Current=First+k==Index;
        const double Y=229+RowH*k,H=RowH-4;
        const bool Hot=Hit(750,Y,759,H,TEXT("audioPick:")+Str(Track,"key"));
        if(Hot||Current)Box(750,Y,759,H,Current?Fade(Accent,.132):Panel2);
        if(Current)Box(750,Y,3,H,Accent);
        Label(Two(k+1),779,Y+H*.5,16,Current?Accent:Muted,3);
        if(Current&&On&&!Silent){
            for(int j=0;j<4;j++){
                const double Pulse=5+18*S.Sound.MusicMeter[j];
                Box(818+j*5,Y+.5*H-Pulse*.5,3,Pulse,Accent);
            }
        }
        Label(Str(Track,"name"),857,Y+H*.5,19,Current?Accent:White,0,0,235);
        const Col Band=Home?Accent:First+k<5?Blue:First+k<7?RGB(0xf797bc):First+k<9?Gold:Green;
        Box(1094,Y+H*.5-7,4,14,Band,2);
        Label(Str(Track,"station"),1112,Y+H*.5,17,Soft,0,0,160);
        Label(Dig(I(Track,"bpm"))+" BPM",1353,Y+H*.5,16,Muted,3,1,92);
        const int Seconds=I(Track,"samples")/48000;
        Label(Dig(Seconds/60)+TEXT(":")+Two(Seconds%60),1483,Y+H*.5,19,White,3,1);
        Box(760,Y+H,737,1,Stroke);
    }
    const double Elapsed=S.Sound.MusicSeconds,Duration=Num(ModeData,"duration");
    const int Time=int(Elapsed);
    if(Home){
        const auto& Bars=Arr(Obj(Data,"musicLevels"),Str(ModeData,"key"));
        const double Len=732./FMath::Max(1,Bars.Num());
        Label(TEXT("当前曲目"),762,511,16,Muted);
        Label(Str(ModeData,"title"),762,548,25,White);
        Label(TEXT("APEX  GT    /    MENU SESSIONS"),1493,544,16,Soft,3,1);
        for(int j=0;j<Bars.Num();j++){
            const double Amp=2.6+53.*D(Bars,j)/255.;
            const bool Played=double(j)/Bars.Num()<Elapsed/FMath::Max(1.,Duration);
            Box(762+j*Len,620-Amp*.5,Len*.63,Amp,Played?Accent:Fade(Accent,.38));
        }
    }
    Box(762,689,732,4,Stroke);Box(762,689,732*Sat(Elapsed/FMath::Max(1.,Duration)),4,Accent);
    Label(!On?TEXT("未启用"):Silent?TEXT("静音"):!S.Sound.MusicReady()&&!S.Test.Active?TEXT("音频不可用"):TEXT("正在播放"),762,723,17,On&&!Silent?Accent:Muted);
    Label(Str(ModeData,"title"),900,723,19,White,0,0,360);
    Label(Dig(Time/60)+TEXT(":")+Two(Time%60),1494,723,18,White,3,1);
    Box(66,792,1464,1,Stroke);
    Label(Rim()?TEXT("十字键上下选择    /    左右调整    /    A 切换    /    B 返回"):
        TEXT("上下选择    /    左右调整    /    回车切换    /    F10 返回"),67,834,18,Soft);
    Label(Rim()?TEXT("比赛菜单可随时调整"):TEXT("驾驶时按 [  或  ] 切歌，反斜杠键开关音乐"),1533,834,17,Muted,2,1,690);
}
