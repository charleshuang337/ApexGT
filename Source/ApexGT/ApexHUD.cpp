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
FString Pattern(const FString& Id){return Id=="front"?TEXT("晴转雨"):Id=="clearing"?TEXT("先雨后晴"):TEXT("阵雨");}
FString Weather(const FString& Id){return Id=="dynamic"?TEXT("动态"):Id=="rain"?TEXT("雨天"):Id=="overcast"?TEXT("阴天"):TEXT("晴天");}
FString ClimateName(const J& Opt){return Str(Opt,"weather")=="dynamic"?Pattern(Str(Opt,"pattern")):Weather(Str(Opt,"weather"));}
FString LapKey(const J& Opt){return Str(Opt,"weather")=="rain"?TEXT("/rain"):TEXT("");}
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
        Flush();S.Text(Canvas,Msg,OX+SX*X,OY+SX*Y,SX*Sz,Color,Face,Align,SX*Width,Shadow);
    }
    bool Hit(double X,double Y,double W,double H,const FString& K,bool Held=false){
        if(K.IsEmpty())return false;
        FBox2D Bounds(Pt(X,Y),Pt(X+W,Y+H));
        S.Buttons.Add({Bounds,K,Held});
        return Bounds.IsInsideOrOn(S.Pointer)&&!S.Test.Active;
    }
    void Keycap(double X,double Y,FString Key,double W=28,Col Color=Soft,double H=25){
        Box(X,Y-H*.5,W,H,Fade(White,.094));Frame(X,Y-H*.5,W,H,Fade(Color,.45));
        Label(Key,X+W*.5,Y-1,14,Color,0,.5,W-6);
    }
    void Button(double X,double Y,double W,double H,const FString& Name,const FString& Act,FString Key="",bool Primary=false,bool On=false){
        bool Hover=Hit(X,Y,W,H,Act);
        auto Bg=Primary?(Hover?RGB(0xff4a56):RGB(0xe81d35)):
            Hover?RGB(0x3b4859,.98f):On?RGB(0x253449):Panel2;
        Box(X,Y,W,H,Bg,Primary?8:0);
        if(!Primary)Frame(X,Y,W,H,On?Red:Hover?Fade(White,.55):Stroke);
        if(On)Box(X,Y,4,H,Red);
        const auto K=Key.Len()>1?FMath::Max(52,Key.Len()*9+14):28;
        if(Key.IsEmpty())Label(Name,X+W*.5,Y+H*.5-1,Primary?23:18,White,0,.5,W-13);
        else{
            Label(Name,X+(Primary?28:17),Y+H*.5-1,Primary?25:18,White,0,0,W-K-(Primary?68:45));
            Keycap(X+W-K-14,Y+H*.5,Key,K,White);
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
    void DrawTrack();
    void DrawMoments();
    void DrawSetup();
    void DrawGarage();
    void DrawRace();
    void DrawTuning();
    void Visor();
    void DrawHelp();
    void DrawFinish();
    void DrawDemo();
    void DrawOptions();
    void DrawTelemetry();
    void DrawStatus();
    void DrawWheel();
    void DrawMobile();
    void Draw();
};

void FBoard::DrawOptions(){
    double X=1535;
    auto Tile=[&](FString Key,FString Name,double W){
        X-=W;
        bool Hover=Hit(X,38,W,40,Key);
        Box(X,38,W,40,Hover?RGB(0x334356):Fade(Ink,.76));
        Label(Name,X+W*.5,57,15,White,0,.5,W-12);
        X-=6;
    };
    Tile("exit",TEXT("退出"),63);
    Tile("F",TEXT("F   全屏"),87);
    Tile("M",Yes(F,"muted")?TEXT("M   静音"):TEXT("M   声音"),88);
    Tile("C",TEXT("C   视角"),89);
    Tile("F4",TEXT("F4   高位 / 轮侧"),141);
    Tile("F5",TEXT("F5   摄影"),91);
    Tile("quality",I(F,"quality")==3?TEXT("F1  LUMEN"):I(F,"quality")==2?TEXT("F1   极致"):I(F,"quality")==1?TEXT("F1   高清"):TEXT("F1   流畅"),96);
}
void FBoard::DrawReady(){
    const bool Race=Mode=="race",Dyn=Str(Opt,"weather")=="dynamic";
    const auto Id=Str(T,"id");
    const auto Circuit=Id=="spa"?Cn(TEXT("斯帕")):Id=="sarthe"?Cn(TEXT("勒芒 · 萨尔特")):Cn(TEXT("戴通纳"));
    const Col Shadow=RGB(0x070b12);
    const int Focus=I(F,"homeIndex");
    Gradient(Left,Top,Wide,168-Top,Fade(Shadow,.94),Fade(Shadow,0),true);
    Gradient(Left,Top,268-Left,Tall,Fade(Shadow,.96),Fade(Shadow,.87));
    Gradient(268,Top,483,Tall,Fade(Shadow,.87),Fade(Shadow,0));
    Gradient(Left,526,Wide,252,Fade(Shadow,0),Fade(Shadow,.95),true);
    Box(Left,778,Wide,122-Top,Fade(Shadow,.97));
    Insignia(63,55,.96);Box(260,41,1,29,Stroke);
    Label(TEXT("赛道极速"),282,54,21);
    DrawOptions();
    Button(425,38,218,40,TEXT("实战演示"),"F7","F7");
    Box(62,104,1475,1,Stroke);
    Flag(T,63,156,42);
    Label(Str(T,"country")+TEXT("     /     ")+Str(T,"code"),125,168,20,Soft,3);
    Label(Circuit,57,246,82,White,0,0,539);
    Label(Str(T,"full"),60,317,32,White,1,0,585);
    Box(64,363,84,5,Red,3);
    Label(Km(Num(T,"length"))+TEXT("     /     ")+Dig(Arr(T,"corners").Num())+TEXT(" 个弯道"),63,407,23,White,0);
    Label(Race?Dig(I(Opt,"laps"))+TEXT(" 圈     /     ")+Dig(I(Opt,"opponents"))+TEXT(" 辆对手"):TEXT("单人计时   /   无对手"),63,445,20,Soft,2);
    const double Best=Num(F,"best");
    if(Best>0)Label(TEXT("个人最快     ")+Clock(Best),63,493,22,Green,3);
    const auto& Results=Arr(Obj(Data,"lapData"),Id+TEXT("/")+Str(C,"vehicle")+LapKey(Opt));
    auto Action=[&](int Index,double X,double Width,FString Title,FString Note,FString Key,FString Control){
        constexpr double Y=687,H=105;
        const bool Hot=Hit(X,Y,Width,H,Control);
        const bool Strong=Index==0;
        const Col Fill=Strong?(Hot?RGB(0xff3b49):RGB(0xdd1534)):Hot?RGB(0x29394c):Focus==Index?RGB(0x213044):RGB(0x151e2b,.956f);
        Box(X,Y,Width,H,Fill,Strong?10.:0.);
        if(!Strong)Box(X,Y,Width,3,Focus==Index?Red:Hot?White:Stroke);
        if(Index==Focus&&Index!=0)Frame(X,Y,Width,H,White,2.);
        const double KeyW=Key.Len()>1?62.:30.;
        Label(Title,X+23,Y+35,Strong?30:23,White,0,0,Width-KeyW-53);
        Label(Note,X+23,Y+75,Strong?19:18,Strong?White:Soft,2,0,Width-40);
        Keycap(X+Width-KeyW-15,Y+36,Key,KeyW,White);
    };
    const auto ModelName=Str(V,"name");
    const FString Number=HashNum(I(C,"number"));
    Box(63,548,5,89,Red,3);
    Label(Str(V,"label")+TEXT("     /     ")+Number+TEXT("     /     ")+TyreName(Data,Str(C,"compound")),89,562,19,Soft);
    Label(ModelName,86,611,38,White,0,0,498);
    Action(0,62,326,Race?TEXT("开始比赛"):TEXT("开始计时"),Yes(Opt,"manual")?TEXT("手动转向"):TEXT("辅助转向"),"ENTER","start");
    Action(1,409,219,TEXT("选择赛车"),Str(V,"engine"),"J","J");
    Action(2,638,202,TEXT("选择赛道"),Circuit,"K","K");
    Action(3,850,232,TEXT("赛道天气"),(Dyn?Cn(TEXT("动态  ·  ")):FString())+ClimateName(Opt),"Y","weatherMenu");
    Action(4,1092,210,TEXT("赛前设置"),Yes(Obj(Opt,"tuning"),"sim")?TEXT("模拟驾驶"):TEXT("经典驾驶"),"G","G");
    Action(5,1312,225,TEXT("比赛模式"),Race?TEXT("正赛"):TEXT("单人计时"),"TAB","mode");
    for(int j=0;j<3;j++){
        const double X=61+326*j,W=j==2?252.:307.;
        const bool Hot=Hit(X,812,W,57,j==0?"L":j==1?"O":"U");
        const auto Tint=j==0?Green:j==1?Blue:Gold;
        if(Hot||Focus==6+j){Box(X,812,W,57,Panel2);Box(X,866,W,3,Tint);}
        Keycap(X+10,841,j==0?"L":j==1?"O":"U",30,Tint);
        Label(j==0?TEXT("神手示范"):j==1?TEXT("星辰一圈"):TEXT("新手教学"),X+55,840,19,White);
        if(j<2)Label(Dyn?Cn(TEXT("动态天气")):Clock(D(Results,j)),X+W-18,840,20,Tint,3,1,119);
    }
    Label(TEXT("左右选择     /     回车确认     /     W 直接发车"),1534,840,17,Muted,0,1,470);
}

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
    Label(Done?"STAR LAP   /   COMPLETE":"STAR LAP   /   DRIVER SCHOOL",1525,64,19,Soft,1,1);
    Box(69,112,1462,1,Stroke);
    Box(72,215,47,5,Tint,2);
    Label(Done?TEXT("星辰一圈    /    教学完成"):TEXT("首次驾驶    /    星辰一圈"),72,255,23,Tint);
    Label(Done?TEXT("现在，轮到你了"):TEXT("先熟悉赛道吗？"),67,338,62,White,0,0,710);
    Label(Done?TEXT("准备好后从发车格开始，自己掌握刹车和油门。"):TEXT("跟着示范车跑一圈，听工程师讲解。"),72,432,25);
    Label(Done?TEXT("随时按 H 查看车辆数据，按 T 呼叫工程师。"):TEXT("试着切换视角，查看四轮抓地和下压力。"),72,481,23,Soft);
    Label(Done?TEXT("赛前按 G 可以更换轮胎、调整辅助和天气。"):
      Yes(V,"manualERS")?TEXT("还可以练习 ERS、车队电台和进站操作。"):TEXT("还可以练习车队电台和进站操作。"),72,525,23,Soft);
    const FString Detail=Str(V,"name")+TEXT("   /   ")+Str(T,"full");
    Label(Detail,73,596,19,Muted,3,0,646);
    Button(71,667,324,72,Done?TEXT("自己驾驶"):TEXT("开始教学"),Done?"practice":"learn","ENTER",!Skip);
    Button(413,667,243,72,Done?TEXT("回发车区"):TEXT("跳过教学"),Done?"home":"skip","ESC",Skip);
    Label(Done?TEXT("按 U 再看一次"):TEXT("随时可以退出，在发车区按 U 重看。"),74,795,18,Soft,2);
    if(!Done)Label(TEXT("手柄    A 确认    /    B 跳过"),1525,795,17,Soft,2,1);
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
    Button(1128,44,125,45,Paused?TEXT("继续"):TEXT("暂停"),"P","P",false,Paused);
    Button(1265,44,148,45,TEXT("自己开"),"practice");
    Button(1424,44,135,45,TEXT("退出"),"home","ESC");
    const int W=603;
    const bool TopRight=SidePanel||!Str(F,"subtitle").IsEmpty();
    const double X=TopRight?949.:42.,Y=TopRight?129.:585.;
    Box(X,Y,W,266,RGB(0x0a111c,.948f));Box(X,Y,W,4,Tint);
    for(int k=0;k<Total;k++){
        const double Len=(W-48.)/Total;
        Box(X+24+k*Len,Y+235,Len-6,5,Fade(White,.17));
        const double Fill=k<Step-1?1.:k==Step-1?Num(Guide,"progress"):0.;
        Box(X+24+k*Len,Y+235,(Len-6)*Sat(Fill),5,Tint);
    }
    Label(Str(Guide,"title"),X+25,Y+42,29,White,0,0,W-294);
    Label(Str(Guide,"hint"),X+26,Y+101,20,White,0,0,W-55);
    Label(Str(Guide,"detail"),X+26,Y+139,18,Soft,2,0,W-55);
    Button(X+W-257,Y+18,233,48,Tried?Cn(TEXT("已尝试")):Str(Guide,"action"),Key=="SPACE"?Cn(TEXT("SpaceBar")):Key,Key,false,Tried);
    if(Topic=="box"){
        const auto Type=Str(Guide,"tyre");
        Label(TEXT("模拟预约"),X+26,Y+193,17,Soft);
        Label(TyreName(Data,Type),X+133,Y+193,19,TireColor(Type));
        Button(X+304,Y+172,233,42,Yes(Guide,"pit")?TEXT("取消模拟进站"):TEXT("模拟进站"),"B","B",false,Yes(Guide,"pit"));
    }else if(Topic=="tow"){
        Box(X+25,Y+191,254,1,Stroke);Box(X+25,Y+178,254,1,Stroke);
        Box(X+192,Y+176,41,17,White,4);
        Gradient(X+43,Y+176,144,17,Fade(Blue,.06),Fade(Blue,.73));
        Box(X+104,Y+176,39,17,Red,4);
        Label(TEXT("示意    红车利用白车身后的低阻区"),X+300,Y+185,17,Blue,0,0,W-316);
    }else if(Topic=="ers"){
        Label(TEXT("可用电量"),X+26,Y+192,17,Soft);
        Box(X+132,Y+188,224,9,Stroke);Box(X+132,Y+188,224*Sat(Num(F,"power")),9,Green);
        Label(Pct(Num(F,"power"))+(Yes(C,"boost")?TEXT("    /    正在部署"):TEXT("    /    未部署")),X+383,Y+192,20,Green);
    }else if(Topic=="aero"||Topic=="damage"){
        Label(TEXT("当前前轴气动载荷"),X+26,Y+190,18,Soft);
        Label(FString::Printf(TEXT("%.2f × 车重"),Num(C,"frontG")),X+222,Y+190,24,Blue,3);
        Label(TEXT("前翼损伤   ")+Pct(Num(Obj(C,"damage"),"front")),X+420,Y+190,18,Soft);
    }else{
        Label(TEXT("油门"),X+26,Y+191,16,Soft);
        Label(TEXT("制动"),X+237,Y+191,16,Soft);
        Box(X+79,Y+187,132,10,Stroke);Box(X+79,Y+187,132*Sat(Num(F,"gas")),10,Green);
        Box(X+289,Y+187,127,10,Stroke);Box(X+289,Y+187,127*Sat(Num(C,"brake")),10,Red);
        Label(Dig(FMath::RoundToInt(Num(C,"v")*3.6))+TEXT("   KM/H"),X+W-26,Y+190,23,White,3,1);
    }
    DrawWheel();DrawTelemetry();DrawStatus();
}

#include "ApexMenus.inl"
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
        UI.Label(TEXT("摄影模式"),72,76,24);
        const FString Caption=Photo.Preset==0?TEXT("前侧"):Photo.Preset==1?TEXT("后侧"):Photo.Preset==2?TEXT("车轮"):TEXT("高位");
        UI.Label(Caption+TEXT("    /    ")+Dig(FMath::RoundToInt(Photo.Lens))+TEXT(" mm"),398,77,19,Soft,0,1,195);
        UI.Box(429,43,246,68,Panel);
        UI.Label(FString::Printf(TEXT("Q  /  E    曝光   %+.1f EV"),Photo.Exposure),551,77,18,White,0,.5,222);
        UI.Box(49,796,674,58,Panel);
        UI.Label(TEXT("拖动或方向键环绕　 /　 滚轮变焦　 /　 W  S 移动　 /　 F2 隐藏界面"),72,825,18,White,0,0,629);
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
    if(!HideUI)UI.Draw();
}
