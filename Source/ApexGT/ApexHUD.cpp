#include "ApexSession.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#include "Fonts/SlateFontInfo.h"

using namespace Apex;
void FApexSession::Text(UCanvas* Canvas,const FString& Value,double X,double Y,double Size,FLinearColor Color,int Face,double Align,double Width,bool Shadow)
{
    if(!Canvas||Value.IsEmpty())return;
    FSlateFontInfo Info(Font[Face].Get(),float(FMath::Max(6.,FMath::RoundToDouble(Size*.75))),FName("Regular"));
    struct FMeasuredItem : FCanvasTextItem {
        using FCanvasTextItem::FCanvasTextItem;
        using FCanvasTextItem::GetTextSize;
    };
    FMeasuredItem Item(FVector2D::ZeroVector,FText::FromString(Value),Info,Color);
    Item.bCentreX=Item.bCentreY=false;
    const auto Dim=Item.GetTextSize(1.f);
    const double Fit=Width>0&&Dim.X>Width?Width/Dim.X:1;
    Item.Scale=FVector2D(Fit,Fit);
    Item.Position=FVector2D(FMath::RoundToDouble(X-Align*Dim.X*Fit),FMath::RoundToDouble(Y-Dim.Y*Fit*.5));
    if(Shadow)Item.EnableShadow(FLinearColor(0,0,0,.78f),FVector2D(1,1));
    Canvas->DrawItem(Item);
}

namespace
{
using Pt=FVector2D;
using Col=FLinearColor;
const Col White=RGB(0xf7f8fc),Soft=RGB(0xc7cfdc),Muted=RGB(0x95a5ba),Red=RGB(0xf32c41),
    Green=RGB(0x42e5ba),Blue=RGB(0x58cdff),Gold=RGB(0xffcb4d),Ink=RGB(0x090e16),
    Panel=RGB(0x0e1521,.94f),Panel2=RGB(0x1b2432,.92f),Stroke=RGB(0xbfd1ea,.21f);
Col Fade(Col C,double Alpha){C.A=Alpha;return C;}
FString Cn(const TCHAR* S){return FString(S);}
FString Km(double Length){return FString::Printf(TEXT("%.3f KM"),Length*.001);}
FString HashNum(int Id){return TEXT("#")+Two(Id);}
FString Cat(const J& V){return Str(V,"category");}
FString TyreName(const J& Data,const FString& T){return Str(Obj(Obj(Data,"tyres"),T),"name");}
Col TireColor(const FString& Id){return Id=="wet"?Blue:Id=="inter"?Green:Id=="soft"?Red:Id=="medium"?Gold:White;}
FString AILevelName(const FString& Key){
    return Key=="ace"?TEXT("神手"):Key=="pro"?TEXT("专业"):Key=="easy"?TEXT("新手"):TEXT("标准");
}
FString TimeOfDayName(const FString& Key){
    return Key=="night"?TEXT("夜间"):Key=="sunset"?TEXT("黄昏"):Key=="day"?TEXT("白天"):TEXT("自动");
}
FString Pattern(const FString& Id){return Id=="random"?TEXT("随机"):Id=="front"?TEXT("晴转雨"):Id=="clearing"?TEXT("先雨后晴"):TEXT("阵雨");}
FString Weather(const FString& Id){return Id=="dynamic"?TEXT("动态"):Id=="drizzle"?TEXT("小雨"):Id=="rain"?TEXT("雨天"):Id=="overcast"?TEXT("阴天"):TEXT("晴天");}
FString ClimateName(const J& Opt){return Str(Opt,"weather")=="dynamic"?Pattern(Str(Opt,"pattern")):Weather(Str(Opt,"weather"));}
FString LapKey(const J& Opt){return Str(Opt,"weather")=="drizzle"?TEXT("/drizzle"):Str(Opt,"weather")=="rain"?TEXT("/rain"):TEXT("");}
struct FBoard
{
    FApexSession& S;
    UCanvas* Canvas;
    J F,C,V,T,Data,Opt,Draft;
    FString State,Menu,Mode;
    double SX,OX,OY,Wide,Tall,Left,Top;
    TArray<FCanvasUVTri> Tris;
    FBoard(FApexSession& In,UCanvas* View):S(In),Canvas(View),F(In.F),C(In.Car),V(In.Model),T(In.Venue),Data(In.Catalog),
        Opt(Obj(F,"options")),Draft(Obj(F,"draft")),State(Str(F,"state")),Menu(Str(F,"ui")),Mode(Str(F,"mode")){
        SX=FMath::Max(.01,FMath::Min(Canvas->SizeX/1600.,Canvas->SizeY/900.));
        OX=(Canvas->SizeX-SX*1600)*.5;OY=(Canvas->SizeY-SX*900)*.5;
        S.Scale=SX;S.Left=OX;S.Top=OY;
        Left=-OX/SX;Top=-OY/SX;Wide=1600.-2.*Left;Tall=900.-2.*Top;
        S.Buttons.Reset();Tris.Reserve(256);
    }
    ~FBoard(){Flush();}
    Pt Convert(Pt P)const{return P*SX+Pt(OX,OY);}
    void Flush(){
        if(!Tris.Num())return;
        FCanvasTriangleItem Draw(Tris,GWhiteTexture);
        Draw.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Draw);Tris.Reset();
    }
    void Tri(Pt P,Pt Q,Pt R,Col A0,Col B,Col D0){
        FCanvasUVTri& UV=Tris.AddDefaulted_GetRef();UV.V0_Pos=Convert(P);UV.V1_Pos=Convert(Q);UV.V2_Pos=Convert(R);
        UV.V0_UV=UV.V1_UV=UV.V2_UV=Pt::ZeroVector;
        UV.V0_Color=A0;UV.V1_Color=B;UV.V2_Color=D0;
    }
    void Quad(Pt P,Pt Q,Pt R,Pt Z,Col A0,Col B,Col D0,Col E){
        Tri(P,Q,R,A0,B,D0);Tri(P,R,Z,A0,D0,E);
    }
    void Box(double X,double Y,double W,double H,Col A0,double Slope=0){
        if(W<=0||H<=0)return;
        Quad({X+Slope,Y},{X+W+Slope,Y},{X+W,Y+H},{X,Y+H},A0,A0,A0,A0);
    }
    void Gradient(double X,double Y,double W,double H,Col A0,Col B,bool Vert=false){
        Quad({X,Y},{X+W,Y},{X+W,Y+H},{X,Y+H},A0,Vert?A0:B,B,Vert?B:A0);
    }
    void Frame(double X,double Y,double W,double H,Col Color,double Thickness=1){
        Box(X,Y,W,Thickness,Color);Box(X,Y+H-Thickness,W,Thickness,Color);
        Box(X,Y,Thickness,H,Color);Box(X+W-Thickness,Y,Thickness,H,Color);
    }
    void Line(Pt P,Pt Q,double Width,Col Color){
        auto D0=(Q-P).GetSafeNormal();
        auto Normal=Pt(-D0.Y,D0.X)*Width*.5;
        P-=D0*.45;Q+=D0*.45;
        Quad(P+Normal,Q+Normal,Q-Normal,P-Normal,Color,Color,Color,Color);
    }
    void Disk(Pt P,double R,Col Color,int N=20){
        for(int k=0;k<N;k++){
            const double A0=UE_TWO_PI*k/N,A1=UE_TWO_PI*(k+1)/N;
            Tri(P,P+R*Pt(FMath::Cos(A0),FMath::Sin(A0)),P+R*Pt(FMath::Cos(A1),FMath::Sin(A1)),Color,Color,Color);
        }
    }
    void Label(FString Msg,double X,double Y,double Sz,Col Color=White,int Face=0,double Align=0,double Width=0,bool Shadow=false){
        if(S.Test.Active&&S.Test.Hold==22&&S.Test.Sequence.IsValidIndex(S.Test.Shot)&&S.Test.Sequence[S.Test.Shot].StartsWith("rim")){
            S.Test.Report+=TEXT("hint ")+S.Test.Sequence[S.Test.Shot]+TEXT(" ")+Msg.Replace(TEXT("\n"),TEXT(" "))+TEXT("\n");
        }
        Flush();S.Text(Canvas,Msg,OX+SX*X,OY+SX*Y,SX*Sz,Color,Face,Align,SX*Width,Shadow);
    }
    bool Hit(double X,double Y,double W,double H,const FString& K,bool Held=false){
        if(K.IsEmpty())return false;
        FBox2D Bounds(Pt(X,Y),Pt(X+W,Y+H));
        S.Buttons.Add({Bounds,K,Held});
        return Bounds.IsInsideOrOn(S.Pointer)&&!S.Test.Active;
    }
    bool Rim() const {return S.RimMode();}
    FString WheelCap(const FString& Act,const FString& Normal,bool Focus) const {
        if(!Rim())return Normal;
        if(Act=="quitCancel")return S.ExitYes?"B":"A";
        if(Act=="quitAccept")return S.ExitYes?"A":"";
        if(Act=="chapters")return "VIEW";
        if(Act=="handsOn")return Menu=="welcome"?"X":"A";
        if(Act=="retry"||(Act=="F6"&&!S.Photo.Active&&State=="ready"))return "LSB";
        if(Act=="resumeLesson")return "A";
        if(Act=="learn"&&Menu=="learned")return "X";
        if(Act=="backCourse")return "B";
        if(Act=="musicClose")return "B";
        if(Act=="wheelClose"||Act=="back"||Act=="skip"||Act=="home"||Act=="F5")return "B";
        if(Act=="F9")return "VIEW";
        if(Act=="F7")return Menu=="momentend"?"Y":Obj(F,"moment")?"VIEW":"X";
        if(Act=="C"||Act=="tuning")return "Y";
        if(Act=="take"||Act=="watch")return Normal=="ENTER"?"A":"X";
        if(Act=="nextQual"||Act=="toRace")return "A";
        if(Act=="N"&&State=="qualResults")return "X";
        if(Act=="N")return Obj(F,"drill")||(Obj(F,"moment")&&Menu!="momentend")?"LSB":"A";
        if(Act=="P")return "MENU";
        if(Act=="D"||Act=="rotate")return "X";
        if(Act=="F3")return S.Photo.Active?"MENU":"VIEW";
        if(Act=="H")return "_R";
        if(Act=="T")return "_U";
        if(Act=="V")return "_L";
        if(Act=="B")return "_D";
        if(Act=="X")return "LSB";
        if(Act=="I")return Obj(F,"tutorial")?TEXT("左拨片"):Yes(F,"demo")?TEXT("_R"):TEXT("A");
        if(Act=="SpaceBar")return "X";
        if(Act=="practice"||Act=="learn"||Act=="confirm"||Act=="Enter"||Act=="R"||Act=="F6")return "A";
        if(Act.IsNumeric()&&Yes(F,"radio"))return Focus?TEXT("A"):TEXT("");
        if(Act=="rimMenu")return "MENU";
        return "";
    }
    void RimGlyph(double X,double Y,const FString& Key,double W=28,Col Color=Soft,double H=25){
        if(Key=="A"||Key=="B"||Key=="X"||Key=="Y"){
            const auto Fill=Key=="A"?RGB(0x69eca9):Key=="B"?RGB(0xff727d):Key=="X"?RGB(0x63bfff):RGB(0xffd55f);
            const double R=FMath::Min(W,H)*.483;
            Disk({X+.5*W,Y},R+1.2,Ink,32);Disk({X+.5*W,Y},R,Fill,32);
            Label(Key,X+.5*W,Y-1,R*1.25,Ink,1,.5,W-1);
        }else if(Key.StartsWith("_")){
            const double U=FMath::Min(W,H)*.318,Cx=X+W*.5;
            const auto Core=RGB(0x506378);
            Box(Cx-U*1.49,Y-U*.459,U*2.98,U*.918,Core);
            Box(Cx-U*.459,Y-1.49*U,U*.918,U*2.98,Core);
            if(Key=="_U"||Key=="_D"){
                Box(Cx-U*.459,Y+(Key=="_U"?-1.49:.5)*U,.918*U,U,Green);
            }else if(Key=="_R"||Key=="_L"){
                Box(Cx+(Key=="_L"?-1.49:.5)*U,Y-.459*U,U,.918*U,Green);
            }
            if(Key!="_+")Disk({Cx+(Key=="_R"?1.:Key=="_L"?-1.:0.)*U,Y+(Key=="_D"?1.:Key=="_U"?-1.:0.)*U},U*.49,White,12);
        }else{
            Box(X,Y-H*.5,W,H,Fade(White,.094));Frame(X,Y-H*.5,W,H,Fade(Color,.45));
            Label(Key,X+W*.5,Y-1,14,Color,0,.5,W-5);
        }
    }
    void Keycap(double X,double Y,FString Key,double W=28,Col Color=Soft,double H=25){
        Box(X,Y-H*.5,W,H,Fade(White,.094));Frame(X,Y-H*.5,W,H,Fade(Color,.45));
        Label(Key,X+W*.5,Y-1,14,Color,0,.5,W-6);
    }
    void Button(double X,double Y,double W,double H,const FString& Name,const FString& Act,FString Key="",bool Primary=false,bool On=false){
        bool Hover=Hit(X,Y,W,H,Act);
        Key=WheelCap(Act,Key,On);
        auto Bg=Primary?(Hover?RGB(0xff4a56):RGB(0xe81d35)):
            Hover?RGB(0x3b4859,.98f):On?RGB(0x253449):Panel2;
        Box(X,Y,W,H,Bg,Primary?8:0);
        if(!Primary)Frame(X,Y,W,H,On?Red:Hover?Fade(White,.55):Stroke);
        if(On)Box(X,Y,4,H,Red);
        const auto K=Key.Len()>1&&!Key.StartsWith("_")?FMath::Max(52,Key.Len()*9+14):28;
        if(Key.IsEmpty())Label(Name,X+W*.5,Y+H*.5-1,Primary?23:18,White,0,.5,W-13);
        else{
            Label(Name,X+(Primary?28:17),Y+H*.5-1,Primary?25:18,White,0,0,W-K-(Primary?68:45));
            if(Rim())RimGlyph(X+W-K-12,Y+H*.5,Key,K,White);
            else Keycap(X+W-K-14,Y+H*.5,Key,K,White);
        }
    }
    void Insignia(double X,double Y,double Scale=1){
        for(int k=0;k<3;k++)Box(X+k*14*Scale,Y-14*Scale,10*Scale,28*Scale,k==2?White:Red,14*Scale);
        Label("APEX",X+63*Scale,Y-1,34*Scale,White,1);
        Label("GT",X+150*Scale,Y-1,34*Scale,Red,1);
    }
    void Flag(const J& Venue,double X,double Y,double Width){
        if(Str(Venue,"id")=="daytona"){
            Box(X,Y,Width,Width*.63,White);
            for(int i=0;i<7;i++)Box(X,Y+i*Width*.09,Width,Width*.045,Red);
            Box(X,Y,Width*.48,Width*.34,RGB(0x254c95));
        }else{
            const bool Spa=Str(Venue,"id")=="spa";
            Box(X,Y,Width/3,Width*.63,Spa?RGB(0x161b24):RGB(0x205acd));
            Box(X+Width/3,Y,Width/3,Width*.63,Spa?Gold:White);
            Box(X+Width*2/3,Y,Width/3,Width*.63,Red);
        }
        Frame(X,Y,Width,Width*.63,Stroke);
    }
    void TrackMap(J Venue,double X,double Y,double Width,double Height,double Thickness,bool Live,bool Colorful=false){
        const auto& Points=Arr(Venue,"layout");
        if(!Points.Num())return;
        const double DX=Num(Venue,"w"),DY=Num(Venue,"h"),Scale=FMath::Min(Width/DX,Height/DY);
        const double L=Num(Venue,"length");
        auto P=[&](int K){
            const auto& V0=Points[K%Points.Num()]->AsArray();
            return Pt(X+(Width-DX*Scale)*.5+D(V0,0)*Scale*.01,Y+(Height-DY*Scale)*.5+D(V0,1)*Scale*.01);
        };
        for(int Pass=0;Pass<2;Pass++){
            int Step=Live?2:1;
            for(int K=0;K<Points.Num();K+=Step){
                const double Dist=L*K/Points.Num();
                const auto& Splits=Arr(Venue,"splits");
                Col Tint=Colorful?(Dist<D(Splits,0)?Red:Dist<D(Splits,1)?Gold:Blue):White;
                Line(P(K),P(K+Step),Thickness+(Pass?0:3),Pass?Tint:Fade(Ink,.82));
            }
        }
        if(!Live){
            Disk(P(0),Thickness+4,Ink);Disk(P(0),Thickness+2,White);Disk(P(0),Thickness-.5,Red);
        }else{
            auto& Field=Arr(F,"cars");
            for(int k=Field.Num()-1;k>=0;k--){
                auto Driver=At(Field,k);
                const double Position=Wrap(Num(Driver,"s"),L)/L*Points.Num();
                const int First=int(Position);
                Pt Marker=FMath::Lerp(P(First),P(First+1),Position-First);
                Disk(Marker,k?5.6:8.2,Ink);
                Disk(Marker,k?3.7:6.5,k?RGB(I(S.Vehicle(Str(Driver,"vehicle")),"color")):Red);
                if(!k)Disk(Marker,2.6,White);
            }
        }
    }
    void Backdrop(Col Color){Box(Left,Top,Wide,Tall,Color);}
    void DrawReady();
    void DrawCoach();
    void DrawWelcome(bool Done);
    void DrawAcademy();
    void DrawExercise();
    void DrawStint();
    void DrawTrack();
    void DrawMoments();
    void DrawSetup();
    void DrawGarage();
    void DrawRace();
    void DrawQualTiming();
    void DrawQualTable();
    void DrawQualResults();
    void DrawTuning();
    void Visor();
    void DrawRimMenu();
    void DrawHelp();
    void DrawFinish();
    void DrawDemo();
    void DrawMusic();
    void DrawTelemetry();
    void DrawStatus();
    void DrawWheel();
    void DrawWheelPanel(bool Small);
    void DrawMobile();
    void Draw();
};

#include "ApexLobby.inl"

void FBoard::DrawWelcome(bool Done){
    const auto Tint=Done?Green:Blue;
    if(Done)Gradient(1191,Top,409-Left,Tall,Fade(Ink,0),Fade(Ink,.97));
    const bool Skip=!Done&&I(F,"menu")==1;
    Gradient(Left,Top,Wide,Tall,Fade(Ink,.97),Fade(Ink,.17));
    Gradient(Left,Top,682-Left,Tall,Fade(Ink,.96),Fade(Ink,.07));
    Gradient(Left,Top,Wide,275,Fade(Ink,.76),Fade(Ink,0),true);
    Gradient(Left,644,Wide,256-Top,Fade(Ink,0),Fade(Ink,.88),true);
    Insignia(68,66,1.03);
    Label(TEXT("赛道极速"),294,65,22);
    Label(Done?"STAR LAP   /   COMPLETE":"STAR LAP   /   DRIVER SCHOOL",Done?1525:1294,64,19,Soft,1,1,348);
    Box(69,112,1462,1,Stroke);
    Box(72,215,47,5,Tint,2);
    Label(Done?TEXT("星辰一圈    /    教学完成"):TEXT("首次驾驶    /    星辰一圈"),72,255,23,Tint);
    Label(Done?TEXT("现在，轮到你了"):TEXT("先熟悉赛道吗？"),67,338,62,White,0,0,710);
    Label(Done?TEXT("选一段亲自驾驶，完成动作就能进入下一关。"):TEXT("跟着示范车跑一圈，听工程师讲解。"),72,432,25);
    Label(Done&&Rim()?TEXT("十字键向右查看数据，向上呼叫工程师。"):Done?TEXT("随时按 H 查看车辆数据，按 T 呼叫工程师。"):TEXT("试着切换视角，查看四轮抓地和下压力。"),72,481,23,Soft);
    Label(Done&&Rim()?TEXT("赛前设置可更换轮胎、调整辅助和天气。"):Done?TEXT("在赛前设置中更换轮胎、调整辅助和天气。"):
      Yes(V,"manualERS")?TEXT("还可以练习 ERS、车队电台和进站操作。"):TEXT("还可以练习车队电台和进站操作。"),72,525,23,Soft);
    const FString Detail=Str(V,"name")+TEXT("   /   ")+Str(T,"full");
    Label(Detail,73,596,19,Muted,3,0,646);
    Button(71,645,346,61,Done?TEXT("亲自操作学习"):TEXT("观看示范教学"),Done?"handsOn":"learn","ENTER",!Skip);
    Button(433,645,250,61,Done?TEXT("回发车区"):TEXT("跳过教学"),Done?"home":"skip","ESC",Skip);
    Button(71,717,346,56,Done?TEXT("再看一次"):TEXT("亲自操作学习"),Done?"learn":"handsOn","SPACE");
    Button(433,717,250,56,TEXT("选择教学关卡节点"),"chapters","K");
    Label(Rim()?TEXT("G920    A 确认    /    B 返回    /    VIEW 选择关卡"):TEXT("在「赛道学习准备」中选择「赛道演示」，可重新学习。"),74,821,17,Soft,2);
    if(!Done)Label(Rim()?TEXT("十字键选择    /    X 亲自操作"):TEXT("手柄    A 确认    /    B 跳过"),1525,821,17,Soft,2,1);
}

void FBoard::DrawCoach(){
    const J Guide=Obj(F,"tutorial");
    const auto Topic=Str(Guide,"stage"),Key=Str(Guide,"key");
    const bool Paused=State=="paused",Tried=Yes(Guide,"tried");
    const bool SidePanel=Yes(F,"tele")||Yes(F,"radio");
    const auto Tint=Paused?Gold:Tried?Green:Blue;
    const int Step=I(Guide,"step"),Total=I(Guide,"count");
    Gradient(Left,Top,Wide,158-Top,Fade(Ink,.84),Fade(Ink,0),true);
    Box(42,36,444,75,Fade(Ink,.89),8);Box(42,36,5,75,Tint,8);
    Label(TEXT("星辰一圈   /   新手教学"),67,62,20,White);
    Label(Paused?TEXT("暂停中"):Cn(TEXT("自动驾驶   ·   "))+Str(T,"code"),67,89,16,Soft,2);
    Label(Two(Step)+TEXT("   /   ")+Two(Total),469,73,27,Tint,3,1);
    Button(789,44,129,45,Paused?TEXT("继续"):TEXT("暂停"),"P","P",false,Paused);
    Button(930,44,223,45,TEXT("亲自操作学习"),"handsOn","ENTER");
    Button(1165,44,247,45,TEXT("选择教学关卡节点"),"chapters","K");
    Button(1424,44,135,45,TEXT("退出"),"home","ESC");
    const bool High=SidePanel||!Str(F,"subtitle").IsEmpty();
    const double W=554,X=High?1000.:42.,Y=High?128.:665.;
    Box(X,Y,W,157,RGB(0x09121c,.9f),6);
    Box(X,Y,5,157,Tint,6);
    Label(Str(Guide,"title"),X+23,Y+34,24,White,0,0,305);
    Button(X+325,Y+14,207,42,Tried?Cn(TEXT("已尝试")):Str(Guide,"action"),Key=="SPACE"?Cn(TEXT("SpaceBar")):Key,Key,false,Tried);
    Label(Str(Guide,"cue"),X+24,Y+79,19,White,2,0,W-51);
    if(Topic=="box"){
        const auto Type=Str(Guide,"tyre");
        Label(TyreName(Data,Type),X+25,Y+118,18,TireColor(Type));
        Button(X+303,Y+101,227,33,Yes(Guide,"pit")?TEXT("取消模拟进站"):TEXT("模拟进站"),"B","B",false,Yes(Guide,"pit"));
    }else if(Topic=="ers"){
        Label(TEXT("电量"),X+24,Y+117,15,Soft);
        Box(X+73,Y+114,164,6,Stroke);
        Box(X+73,Y+114,164*Sat(Num(F,"power")),6,Yes(C,"boost")?Blue:Green);
        Label(Pct(Num(F,"power")),X+253,Y+117,17,White);
        Label(TEXT("观察右下角的闪电"),X+523,Y+117,16,Blue,2,1);
    }else if(Topic=="aero"||Topic=="damage"){
        Label(TEXT("前轴载荷"),X+25,Y+117,16,Soft);
        Label(FString::Printf(TEXT("%.2f × 车重"),Num(C,"frontG")),X+117,Y+117,19,Blue,3);
        Label(TEXT("前部气动损伤  ")+Pct(Num(Obj(C,"damage"),"front")),X+522,Y+117,16,Soft,0,1);
    }else{
        Label(TEXT("油门"),X+24,Y+117,15,Soft);Label(TEXT("制动"),X+198,Y+117,15,Soft);
        Box(X+72,Y+114,106,7,Stroke);Box(X+72,Y+114,106*Sat(Num(F,"gas")),7,Green);
        Box(X+246,Y+114,106,7,Stroke);Box(X+246,Y+114,106*Sat(Num(C,"brake")),7,Red);
        Label(Dig(FMath::RoundToInt(Num(C,"v")*3.6))+TEXT(" KM/H"),X+W-24,Y+117,19,White,3,1);
    }
    for(int k=0;k<Total;k++){
        const double Len=(W-45.)/Total;
        Box(X+23+k*Len,Y+144,Len-4,3,Fade(White,.19));
        const double Fill=k<Step-1?1.:k==Step-1?Num(Guide,"progress"):0.;
        Box(X+23+k*Len,Y+144,(Len-4)*Sat(Fill),3,Tint);
    }
    DrawWheel();DrawTelemetry();DrawStatus();
}

#include "ApexMusicPanel.inl"
#include "ApexWheelPanel.inl"
#include "ApexMenus.inl"
#include "ApexAcademy.inl"
#include "ApexQualifying.inl"
#include "ApexRaceHUD.inl"
}
void FApexSession::Interface(UCanvas* Canvas)
{
    if(!Failure.IsEmpty()){Text(Canvas,Failure,50,100,24,FLinearColor::White,0,0,1200);return;}
    if(!F)return;
    FBoard UI(*this,Canvas);
    if(Photo.Active){
        if(!Photo.Path.IsEmpty()||Photo.Hidden)return;
        UI.Box(49,43,375,68,Panel);UI.Box(49,43,5,68,Red);
        UI.Label(Photo.Scenery?TEXT("参观赛场"):TEXT("摄影模式"),72,76,24);
        const TCHAR* Views[]={TEXT("观众席"),TEXT("工作站"),TEXT("维修区"),TEXT("观赛平台"),TEXT("看台视角")};
        const FString Caption=Photo.Scenery?Views[FMath::Clamp(Photo.Preset,0,4)]:Photo.Preset==0?TEXT("前侧"):Photo.Preset==1?TEXT("后侧"):Photo.Preset==2?TEXT("车轮"):TEXT("高位");
        UI.Label(Caption+TEXT("    /    ")+Dig(FMath::RoundToInt(Photo.Lens))+TEXT(" mm"),398,77,19,Soft,0,1,195);
        UI.Box(429,43,246,68,Panel);
        UI.Label(FString::Printf(TEXT("%s  曝光   %+.1f EV"),UI.Rim()?TEXT("LSB / RSB"):TEXT("Q / E"),Photo.Exposure),551,77,18,White,0,.5,222);
        UI.Button(684,43,225,68,Photo.Scenery?TEXT("回到赛车"):TEXT("参观赛场"),"F3","F3",false,Photo.Scenery);
        UI.Box(49,796,674,58,Panel);
        UI.Label(UI.Rim()?TEXT("十字键环绕   /   拨片变焦   /   踏板移动   /   VIEW 隐藏界面"):TEXT("拖动或方向键环绕　 /　 滚轮变焦　 /　 W  S 移动　 /　 F2 隐藏界面"),72,825,18,White,0,0,629);
        UI.Button(735,796,194,58,Photo.Aperture==1?TEXT("f / 5.6"):Photo.Aperture==2?TEXT("f / 2.4"):TEXT("景深关闭"),"D","D");
        UI.Button(942,796,165,58,TEXT("机位"),"C","C");
        UI.Button(1118,796,229,58,TEXT("保存照片"),"F6","F6",true);
        UI.Button(1358,796,186,58,TEXT("返回"),"F5","F5");
        if(FPlatformTime::Seconds()<Photo.NoticeUntil){
            UI.Box(772,45,771,50,Panel);
            UI.Label(Photo.Notice,1158,70,17,Photo.LastBytes>0?Green:Gold,0,.5,613);
        }
        return;
    }
    if(UI.State!="finished"&&UI.Menu.IsEmpty())UI.Visor();
    if(WheelPanel){UI.DrawWheelPanel(false);return;}
    if(Yes(Obj(F,"music"),"open")){UI.DrawMusic();return;}
    if(RimOverlay()&&!ExitPrompt){UI.DrawRimMenu();return;}
    if(HideUI)return;
    // A clean test image uses the same framing as the interactive studio.
    if(Test.Active&&UI.Menu=="garage"&&Test.Sequence.IsValidIndex(Test.Shot)&&
       Test.Sequence[Test.Shot].StartsWith("studio240_"))return;
    UI.Draw();
    if(ExitPrompt){
        Buttons.Reset();
        UI.Backdrop(Fade(Ink,.76));
        UI.Box(459,293,682,314,RGB(0x0e1725,.99f));
        UI.Box(459,293,682,4,Red);
        UI.Label(TEXT("退出游戏？"),502,361,32,White);
        UI.Label(TEXT("确认后将关闭《赛道极速》并返回桌面。"),504,422,19,Soft);
        UI.Button(503,485,282,72,TEXT("继续游戏"),"quitCancel",ExitYes?"ESC":"ENTER",!ExitYes);
        UI.Button(809,485,286,72,TEXT("退出游戏"),"quitAccept",ExitYes?"ENTER":"",ExitYes);
        UI.Label(UI.Rim()?TEXT("十字键选择    A 确认    B 取消"):TEXT("方向键选择    回车确认    Esc 取消"),800,580,14,Muted,0,.5,535);
        return;
    }
    if(WheelDock())UI.DrawWheelPanel(true);
}
