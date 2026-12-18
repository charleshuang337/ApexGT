// Member functions of the in-game HUD. Both the coach and the player
// lessons use the current car's list of objectives from the simulation.
void FBoard::DrawAcademy(){
    const auto& Nodes=Arr(F,"chapters");
    if(!Nodes.Num())return;
    const int Focus=FMath::Clamp(I(F,"menu"),0,Nodes.Num()-1);
    int Done=0;
    for(int j=0;j<Nodes.Num();++j)Done+=int(Yes(At(Nodes,j),"passed"));
    const auto Node=At(Nodes,Focus);
    Gradient(Left,Top,Wide,Tall,Fade(Ink,.985),Fade(Ink,.62));
    Gradient(Left,612,Wide,288-Top,Fade(Ink,.04),Fade(Ink,.98),true);
    Box(Left,Top,Wide,109-Top,Fade(Ink,.93));
    Insignia(61,55,.93);
    Label(TEXT("驾驶学院"),286,53,24);
    Label("DRIVER    /    ACADEMY",421,56,16,Muted,1);
    Button(1369,31,164,47,TEXT("返回"),"back","ESC");
    Label(TEXT("选择教学关卡节点"),66,170,34);
    Label(Dig(Done)+TEXT(" / ")+Dig(Nodes.Num())+TEXT("  已完成"),621,173,18,Green,0,1);
    for(int j=0;j<Nodes.Num();++j){
        const auto Row=At(Nodes,j);
        const bool Clear=Yes(Row,"passed"),Active=j==Focus;
        const double Y=223.+j*57.;
        const bool Over=Hit(67,Y,555,53,FString("chapter:")+Dig(j));
        Box(67,Y,555,53,Active?RGB(0x303e51):Over?Panel2:Fade(Ink,.89));
        if(Active)Box(67,Y,4,53,Red);
        Label(Two(j+1),90,Y+26,19,Active?White:Muted,3);
        Label(Str(Row,"title"),146,Y+26,20,Active?White:Soft,0,0,338);
        if(Clear)Label(TEXT("已完成"),563,Y+26,15,Green,0,1);
        if(Active)Label(">",598,Y+26,24,White,0,1);
    }
    constexpr double X=687.,W=847.;
    Box(X,223,W,558,Fade(Ink,.931));
    Box(X,223,W,4,Yes(Node,"passed")?Green:Blue);
    Label(TEXT("实操  ")+Two(Focus+1)+TEXT("   /   ")+Two(Nodes.Num()),X+42,278,18,Yes(Node,"passed")?Green:Blue);
    Label(Str(Node,"title"),X+41,355,40,White,0,0,W-76);
    Label(Str(Node,"description"),X+43,420,21,Soft,0,0,W-81);
    Box(X+43,466,W-84,1,Stroke);
    Flag(T,X+45,508,30);
    Label(Str(T,"full"),X+94,518,22,White,0,0,412);
    Label(Str(V,"name"),X+44,563,18,Soft,0,0,435);
    Label(TEXT("辅助转向   /   自动换挡   /   不计入赛事纪录"),X+44,615,17,Muted,0,0,436);
    TrackMap(T,X+532,495,245,131,3.1,false,true);
    Button(X+43,663,397,76,TEXT("亲自操作学习"),"handsOn","ENTER",true);
    Button(X+455,663,348,76,TEXT("从这里观看示范"),"watch","SPACE");
    Label(Rim()?TEXT("十字键选关    /    A 实操    /    X 看示范"):TEXT("方向键选关    /    回车实操    /    空格看示范"),68,841,18,Soft);
    Label(TEXT("每关都可以单独重试。"),1532,841,17,Muted,0,1);
}
void FBoard::DrawExercise(){
    const auto Task=Obj(F,"drill");
    const bool Done=Yes(Task,"done"),Waiting=Yes(Task,"waiting"),Failed=Yes(Task,"retry")||State=="finished";
    const bool Paused=State=="paused"&&!Done;
    const Col Tone=Done?Green:Failed?Red:Paused?Gold:Blue;
    Gradient(Left,Top,Wide,173-Top,Fade(Ink,.78),Fade(Ink,0),true);
    DrawWheel();DrawTelemetry();DrawStatus();
    const auto Code=Str(Task,"id");
    const auto Value=Str(Task,"value"),Key=Str(Task,"key");
    Box(36,29,707,102,Fade(Ink,.95),4);Box(36,29,5,102,Tone,4);
    Label(Two(I(Task,"step"))+TEXT(" / ")+Two(I(Task,"count")),58,57,18,Tone,3);
    Label(Str(Task,"title"),168,57,22,White,0,0,370);
    Label(Value,713,57,20,Tone,3,1,160);
    if(Done||Paused)Label(Done?TEXT("练习完成"):TEXT("练习暂停"),59,97,18,Tone);
    else if(Rim()&&(Key=="X"||Key=="Y"||Key=="A"))RimGlyph(61,98,Key,33,Tone,28);
    else if(!Rim()&&Key.Len()<=2)Keycap(60,98,Key,34,Tone,26);
    else Label(Key,59,98,18,Tone,0,0,115);
    Label(Str(Task,"cue"),185,97,18,White,0,0,533);
    Box(46,131,694,4,Stroke);
    const double Progress=Sat(Num(Task,"progress"));
    if(Progress>0)Box(46,131,694*Progress,4,Tone);
    Button(1008,35,176,48,TEXT("重试"),"N","N");
    Button(1197,35,218,48,TEXT("选择关卡节点"),"chapters","K");
    if(!Rim()||Paused||Done||Failed)Button(1426,35,136,48,TEXT("退出"),"home","ESC");
    else Button(1426,35,136,48,TEXT("暂停"),"P","P");
    if(Done||Paused||Failed){
        Box(485,747,685,110,Fade(Ink,.95),5);
        Box(485,747,4,110,Tone);
        Button(511,768,316,66,Done?(Yes(Task,"complete")?TEXT("返回发车区"):TEXT("下一关")):Failed?TEXT("重新练习"):TEXT("继续练习"),"Enter","ENTER",true);
        if(Done)Button(846,768,301,66,TEXT("再看本段示范"),"SpaceBar","SPACE");
        else Button(846,768,301,66,TEXT("选择关卡节点"),"chapters","K");
    }else if(Waiting){
        Box(1041,97,520,39,Fade(Ink,.82));
        Label(TEXT("操作后开始    /    辅助转向与自动换挡"),1538,116,17,Soft,0,1,480);
    }else if(Code=="aero"){
        Box(1145,100,416,37,Fade(Ink,.83));
        Label(TEXT("前轴下压力    /    以整车车重为单位"),1543,118,16,Soft,0,1);
    }
}
void FBoard::DrawStint(){
    const auto Report=Obj(F,"summary"),Session=Obj(F,"session");
    const auto& Table=Arr(Report,"log");
    const double Best=Num(Report,"fast");
    const bool Valid=Yes(Report,"valid");
    Gradient(Left,Top,Wide,Tall,Fade(Ink,.97),Fade(Ink,.59));
    Gradient(Left,590,Wide,310-Top,Fade(Ink,0),Fade(Ink,.975),true);
    Insignia(71,65,.97);
    Label(TEXT("限时练习赛"),295,63,21,Soft);
    Label("FREE PRACTICE    /    RESULTS",1528,63,19,Muted,1,1);
    Box(71,112,1457,1,Stroke);
    Label(Num(Session,"left")<.01?TEXT("练习时间到"):TEXT("练习结束"),68,211,53,White);
    Label(Str(V,"name")+TEXT("    /    ")+Str(T,"full"),72,280,21,Soft,0,0,640);
    Label(TEXT("本次最快"),74,366,21,Green);
    if(Yes(F,"recordSet"))Label(TEXT("练习赛新纪录"),535,367,20,Green,0,1);
    Label(Valid?Clock(Best):Cn(TEXT("—")),69,446,72,White,3,0,601);
    Box(74,512,574,1,Stroke);
    const auto& Sectors=Arr(Report,"sectors");
    for(int k=0;k<3;k++){
        Label(FString("S")+Dig(k+1),75+k*192,546,17,Soft,1);
        Label(Valid?Clock(D(Sectors,k)):Cn(TEXT("—")),75+k*192,587,25,White,3);
    }
    Label(TEXT("完成  ")+Dig(I(Report,"laps"))+TEXT("  圈    /    用时  ")+Clock(Num(F,"t"),0),73,666,23,White);
    Label(TEXT("只计入结束前跑完的整圈。"),74,708,17,Soft);
    constexpr double X=782.;
    Box(X,167,747,566,Fade(Ink,.95));Box(X,167,747,4,Green);
    Label(TEXT("最近完成的圈"),X+36,215,24);
    Label(TEXT("圈次"),X+38,271,16,Muted);
    Label(TEXT("单圈时间"),X+383,271,16,Muted,0,1);
    Label(TEXT("与本次最快的差距"),X+697,271,16,Muted,0,1);
    if(!Valid)Label(TEXT("本次没有完成整圈"),X+369,482,25,Soft,0,.5);
    for(int k=0;k<Table.Num();k++){
        const auto& Row=Table[k]->AsArray();
        const double Y=316+k*51,Delta=D(Row,1)-Best;
        const auto Tone=Delta<.0005?Green:White;
        Box(X+28,Y-24,687,1,Stroke);
        Label(Two(int(D(Row,0))),X+40,Y,21,Tone,3);
        Label(Clock(D(Row,1)),X+383,Y,24,Tone,3,1);
        Label(Delta<.0005?Cn(TEXT("最快")):FString::Printf(TEXT("+%.3f"),Delta),X+695,Y,21,Tone,0,1);
    }
    Button(780,782,318,63,TEXT("返回发车区"),"home","ESC");
    Button(1118,782,412,63,TEXT("再练一次"),"N","N",true);
}
