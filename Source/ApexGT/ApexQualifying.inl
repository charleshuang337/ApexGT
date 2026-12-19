// Qualifying positions always use the fastest valid time from this period.
// The circuit map is still the same live field as the driving view.
void FBoard::DrawQualTiming(){
    const auto Q=Obj(F,"qual");
    const auto Kind=Str(Q,"phase"),Invalid=Str(Q,"invalid");
    const double LeftTime=Num(Q,"left"),Best=Num(Q,"best"),Lead=Num(Q,"leader");
    const int Round=I(Q,"round"),Cut=I(Q,"cutoff"),Pos=I(Q,"position");
    const bool In=Round==3||Pos<=Cut;
    const auto Tint=!Invalid.IsEmpty()?Red:Kind=="hot"?Green:Kind=="cool"?Blue:Gold;
    const auto TimeTone=LeftTime<=30?Red:LeftTime<=60?Gold:White;
    const auto Violet=RGB(0xc996ff);
    Box(35,34,413,89,Panel);
    Box(35,34,6,89,Tint);
    Box(42,34,66,89,RGB(0x25344b));
    Label(TEXT("Q")+Dig(Round),74,65,27,Violet,1,.5,60);
    Label(Rim()?(Yes(F,"radio")?TEXT(""):TEXT("RSB")):TEXT("TAB"),74,99,13,Soft,3,.5);
    Label(Yes(Q,"flag")?Cn(TEXT("方格旗")):Clock(FMath::CeilToDouble(LeftTime),0),123,60,26,TimeTone,3,0,130);
    Label(!Invalid.IsEmpty()?Cn(TEXT("本圈无效")):Str(Q,"label"),124,98,17,Tint,0,0,118);
    Label(Best>0?TEXT("P")+Dig(Pos):Cn(TEXT("暂无成绩")),276,59,Best>0?24:18,Best?In?Green:Gold:Muted,Best?1:0,0,104);
    Label(Kind=="pit"?Cn(TEXT("出站再计时")):Clock(Num(Q,"elapsed")),250,98,Kind=="pit"?16:21,White,Kind=="pit"?0:3,0,132);
    const auto Tyre=Str(C,"compound");
    Disk({414,78},22,TireColor(Tyre),32);Disk({414,78},19,Ink,32);
    Label(Str(Obj(Obj(Data,"tyres"),Tyre),"letter"),414,76,24,TireColor(Tyre),1,.5);
    Box(35,126,413,40,Fade(Ink,.92));
    Label(TEXT("最快"),51,146,15,Muted);
    Label(Best>0?Clock(Best):Cn(TEXT("—")),98,146,18,Best>0?Green:Soft,3,0,133);
    const double Border=Num(Q,"cutTime");
    if(Round==3)Label(Lead>0?TEXT("杆位   ")+Clock(Lead):Cn(TEXT("争夺杆位")),432,146,15,Violet,0,1,180);
    else Label(TEXT("前 ")+Dig(Cut)+TEXT(" 晋级   ")+(Border>0?Clock(Border):Cn(TEXT("—"))),432,146,15,Best>0&&!In?Gold:Soft,0,1,207);
    Hit(35,34,360,131,"rank");Hit(393,34,54,89,"H");
    if(!Yes(Q,"table")&&!Yes(F,"tele")&&!Yes(F,"radio")&&State=="running"){
        FString Tag;
        auto Tone=Soft;
        if(Yes(Q,"flag")){Tag=TEXT("方格旗已出   /   完成本圈");Tone=Gold;}
        else if(!Invalid.IsEmpty()){Tag=Invalid+TEXT("    /    本圈成绩无效");Tone=Red;}
        else if(Kind=="out"||Kind=="cool"){Tag=Yes(Q,"next")?TEXT("过线开始飞驰圈"):TEXT("过线继续冷却");Tone=Blue;}
        else if(Best>0&&Round!=3&&Pos>Cut&&Border>0){
            Tag=FString::Printf(TEXT("距晋级区    +%.3f s"),FMath::Max(0.,FMath::RoundToDouble(Best*1000.)-FMath::RoundToDouble(Border*1000.))*.001);Tone=Gold;
        }else if(Best>0&&Lead>0){
            Tag=Pos==1?Cn(TEXT("暂列第一")):FString::Printf(TEXT("距最快圈    +%.3f s"),FMath::Max(0.,FMath::RoundToDouble(Best*1000.)-FMath::RoundToDouble(Lead*1000.))*.001);
            Tone=Pos==1?Violet:Soft;
        }
        if(!Tag.IsEmpty()){
            Box(35,170,267,35,Fade(Ink,.84));Label(Tag,48,187,15,Tone,0,0,241);
        }
    }
}

void FBoard::DrawQualTable(){
    const auto Q=Obj(F,"qual");const auto& Order=Arr(Q,"rows");
    const int Cut=I(Q,"cutoff");
    const double H=72+Order.Num()*36;
    Box(35,172,538,H,Fade(Ink,.955));
    Box(35,172,538,3,RGB(0xbe97f7));
    Label(TEXT("名次"),52,199,14,Muted);Label(TEXT("车手"),106,199,14,Muted);
    Label(TEXT("状态"),282,199,14,Muted);
    Label(TEXT("本节最快"),445,199,14,Muted,0,1);
    Label(TEXT("距第一"),551,199,14,Muted,0,1);
    const double Fast=Num(Q,"leader");
    for(int k=0;k<Order.Num();k++){
        const auto O=At(Order,k),Model=S.Vehicle(Str(O,"vehicle"));
        const auto Role=Str(O,"phase");
        const bool Me=I(O,"slot")==0;
        const double Best=Num(O,"best"),Y=234+36*k;
        if(Me)Box(36,Y-17,536,34,RGB(0x83253d,.85f));
        else if(k%2)Box(36,Y-17,536,34,Fade(White,.052));
        Label(Dig(k+1),69,Y,18,k==0?Green:k>=Cut?Gold:White,3,.5);
        Box(92,Y-10,4,20,RGB(I(Model,"color")));
        const auto No=I(O,"number");
        auto Driver=Str(Model,"mark");
        for(auto& D0:Arr(Obj(Data,"drivers"),Str(O,"vehicle")))if(int(D(D0->AsArray(),0))==No)Driver=D0->AsArray()[1]->AsString();
        Label(HashNum(No)+TEXT("  ")+(Me?Cn(TEXT("你")):Driver),106,Y,15,White,0,0,155);
        const bool Bad=Role=="hot"&&!Str(O,"invalid").IsEmpty();
        const auto StateName=Yes(O,"retired")?TEXT("退赛"):Role=="done"?TEXT("收车"):Role=="pit"?TEXT("进站"):
            Bad?TEXT("无效"):Role=="hot"?TEXT("飞驰"):Role=="cool"?TEXT("冷却"):TEXT("出场");
        Label(StateName,282,Y,15,Bad?Red:Role=="hot"?Green:Role=="cool"?Blue:Soft,0,0,69);
        Label(Best>0?Clock(Best):Cn(TEXT("—")),448,Y,17,White,3,1,109);
        Label(Best>0&&Fast>0?FString::Printf(TEXT("+%.3f"),FMath::Max(0.,FMath::RoundToDouble(Best*1000.)-FMath::RoundToDouble(Fast*1000.))*.001):Cn(TEXT("—")),551,Y,17,k?Soft:Green,3,1,93);
        if(k+1==Cut&&I(Q,"round")<3)Box(40,Y+17,530,2,Gold);
    }
    Hit(35,172,538,H,"rank");
}

void FBoard::DrawQualResults(){
    const auto Q=Obj(F,"qual");const int Period=I(Q,"round"),Cut=I(Q,"cutoff");
    const bool Pending=Yes(Q,"waiting"),Next=Yes(Q,"advanced"),Final=Yes(Q,"complete");
    const auto& Rows=Arr(Q,Pending?"rows":"grid");
    const int Pos=I(Q,"rank");
    const Col Violet=RGB(0xc49bfd);
    const auto Tone=Pending?Blue:Next?Green:Final?Violet:Gold;
    Backdrop(Fade(Ink,.8));
    Gradient(Left,Top,Wide,Tall,Fade(Ink,.97),Fade(Ink,.31));
    Insignia(64,56);Box(289,38,1,35,Stroke);
    Label(TEXT("排位赛     /     ")+Str(T,"code")+TEXT("     /     Q")+Dig(Period),314,56,21,Soft,0,0,704);
    Label(Yes(Q,"short")?TEXT("短程排位"):TEXT("标准排位"),1530,56,18,Muted,0,1);
    Box(65,99,1469,1,Stroke);
    const FString Title=Pending?Cn(TEXT("等待冲线")):Next?TEXT("晋级 Q")+Dig(Period+1):Final?(Pos==1&&Num(Q,"best")>0?Cn(TEXT("拿下杆位")):Cn(TEXT("排位结束"))):Cn(TEXT("止步 Q"))+Dig(Period);
    Label(Title,60,182,52,Tone,0,0,440);
    Label(Str(V,"name"),67,245,23,White,0,0,414);
    Label(Pending?TEXT("暂列"):TEXT("本节名次"),69,313,17,Muted);
    Label(Pending&&Num(Q,"best")<=0?Cn(TEXT("—")):TEXT("P")+Dig(Pos),64,382,79,White,1,0,202);
    Label(TEXT("/   ")+Dig(I(Q,"count")),258,395,22,Soft,3);
    Box(68,460,388,1,Stroke);
    Label(TEXT("本节个人最快"),69,494,17,Muted);
    const double Best=Num(Q,"best");
    Label(Best>0?Clock(Best):Cn(TEXT("无有效成绩")),67,544,37,Best>0?Green:Gold,Best>0?3:0);
    if(Pending){
        Label(Dig(I(Q,"remainingCars"))+TEXT(" 辆车仍在赛道上"),69,619,22,White);
        Label(TEXT("以 3 倍速度完成剩余模拟"),69,658,17,Soft);
    }else{
        const auto Advice=Next?TEXT("下一节重新计时，保留晋级车手。"):Final?TEXT("可沿用排位顺序准备正赛。"):TEXT("可按本节排名准备正赛，或重试排位。");
        Label(Advice,69,621,17,Soft,0,0,414);
        if(Next)Label(TEXT("本节前 ")+Dig(Cut)+TEXT(" 名晋级"),69,663,19,Green);
    }
    constexpr double X=510,W=1024,Y=139;
    Box(X,Y,W,568,RGB(0x101a29,.97f));Box(X,Y,W,4,Tone);
    Label(TEXT("名次"),X+20,Y+35,15,Muted);Label(TEXT("赛车 / 车手"),X+87,Y+35,15,Muted);
    for(int k=0;k<3;k++)Label(TEXT("Q")+Dig(k+1),X+529+161*k,Y+35,19,k+1==Period?Tone:Muted,1,1);
    Label(TEXT("状态"),X+W-27,Y+35,15,Muted,0,1);
    for(int j=0;j<Rows.Num()&&j<12;j++){
        const auto O=At(Rows,j),Model=S.Vehicle(Str(O,"vehicle"));
        const auto& Times=Arr(O,"periods");
        const double RowY=Y+80+41*j;
        const bool Me=!I(O,"slot"),Retired=Yes(O,"retired");
        if(Me)Box(X+1,RowY-19,W-2,39,RGB(0x8f223c,.86f));
        else if(j%2)Box(X+1,RowY-19,W-2,39,Fade(White,.037));
        Label(Two(j+1),X+36,RowY,19,White,3,.5);Box(X+67,RowY-12,4,24,RGB(I(Model,"color")));
        Label(HashNum(I(O,"number"))+TEXT("    ")+Str(Model,"name")+(Me?TEXT("    你"):TEXT("")),X+87,RowY,17,White,0,0,309);
        for(int k=0;k<3;k++){
            const double Time=Pending&&k+1==Period?Num(O,"best"):D(Times,k);
            Label(Time>0?Clock(Time):Cn(TEXT("—")),X+529+k*161,RowY,19,Time>0&&k+1==Period?White:Muted,3,1,135);
        }
        const bool Advance=j<Cut&&Num(O,"best")>0&&!Retired;
        const auto Status=Pending?(Str(O,"phase")=="done"?TEXT("收车"):Str(O,"phase")=="cool"?TEXT("冷却"):
            Str(O,"phase")=="out"?TEXT("出场"):Str(O,"phase")=="pit"?TEXT("进站"):Str(O,"invalid").IsEmpty()?TEXT("飞驰"):TEXT("无效")):
            Retired?TEXT("退赛"):j>=I(Q,"count")?TEXT("已淘汰"):!Num(O,"best")?TEXT("无成绩"):
            Final?(j?TEXT("完赛"):TEXT("杆位")):Advance?TEXT("晋级"):TEXT("淘汰");
        Label(Status,X+W-27,RowY,16,Pending?Blue:Advance?Green:Gold,0,1,103);
        if(Period!=3&&j+1==Cut&&Rows.Num()>Cut)Box(X+12,RowY+19,W-24,2,Gold);
    }
    if(Pending){
        Button(67,775,272,66,TEXT("返回发车区"),"home");
        Button(1170,775,360,66,TEXT("暂停结算"),"P","P");
    }else{
        Button(67,775,248,66,TEXT("返回发车区"),"home","ESC");
        Button(330,775,288,66,TEXT("重新排位"),"N","N");
        Button(1097,767,431,79,Next?TEXT("进入 Q")+Dig(Period+1):Cn(TEXT("准备正赛")),Next?"nextQual":"toRace","ENTER",true);
    }
}
