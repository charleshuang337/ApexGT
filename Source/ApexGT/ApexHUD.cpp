#include "ApexSession.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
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
    void DrawTrack();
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
    Gradient(Left,Top,Wide,184,Fade(Ink,.72),Fade(Ink,0),true);
    Gradient(Left,Top,208-Left,Tall,Fade(RGB(0x070c14),.97),Fade(RGB(0x070c14),.93));
    Gradient(208,Top,503,Tall,Fade(RGB(0x070c14),.93),Fade(RGB(0x070c14),0));
    Gradient(Left,660,Wide,240-Top,Fade(Ink,0),Fade(Ink,.93),true);
    Insignia(60,58);Box(272,44,1,28,Stroke);
    Label(TEXT("赛道极速"),291,57,21,White);
    DrawOptions();
    Flag(T,66,159,35);
    Label(Str(T,"country")+TEXT("     /     ")+Str(T,"code"),116,168,18,White,0);
    const auto Id=Str(T,"id");
    Label(Id=="spa"?TEXT("斯帕"):Id=="sarthe"?TEXT("勒芒 · 萨尔特"):TEXT("戴通纳"),62,231,63,White,0,0,495);
    Label(Str(T,"full"),64,293,32,White,3,0,503);
    Box(66,323,52,4,Red,3);
    const bool Race=Mode=="race";
    const FString Length=Km(Num(T,"length"));
    Label(Length+TEXT("     /     ")+Dig(Arr(T,"corners").Num())+TEXT(" 个弯道     /     ")+Dig(I(Opt,"laps"))+TEXT(" 圈     /     ")+ClimateName(Opt),66,357,20,Soft,0);
    const auto Body=Str(V,"label");
    const auto Tag=HashNum(I(C,"number"));
    Label(Body+TEXT("     /     ")+Tag,67,420,19,Red,1);
    Label(Str(V,"name"),65,460,31,White,0,0,465);
    Label(Str(V,"engine")+TEXT("    ·    ")+Dig(Arr(V,"gears").Num())+TEXT(" 速    ·    ")+TyreName(Data,Str(C,"compound")),66,501,18,Soft,2,0,488);
    Button(66,548,174,51,TEXT("选择赛车"),"J","J");
    Button(251,548,174,51,TEXT("选择赛道"),"K","K");
    Button(66,611,174,51,Race?TEXT("正赛"):TEXT("单人计时"),"mode","TAB");
    Button(251,611,174,51,TEXT("赛前设置"),"G","G");
    Button(64,693,360,70,Race?TEXT("开始比赛"):TEXT("开始计时"),"Enter","ENTER",true);
    const double Best=Num(F,"best");
    Label(Best>0?TEXT("个人最快圈   ")+Clock(Best):Race?Dig(I(Opt,"opponents"))+TEXT(" 辆对手    /    ")+(Yes(Opt,"manual")?TEXT("手动转向"):TEXT("辅助转向")):TEXT("单人计时挑战"),68,799,18,Soft,2,0,405);
    const auto& Results=Arr(Obj(Data,"lapData"),Id+TEXT("/")+Str(C,"vehicle")+LapKey(Opt));
    for(int k=0;k<2;k++){
        const double X=1012+265*k,Y=746;
        bool Hover=Hit(X,Y,248,86,k?"O":"L");
        Box(X,Y,248,86,Hover?Panel2:Fade(Ink,.84));
        Box(X,Y,248,3,k?Blue:Green);
        Label(k?TEXT("星辰一圈"):TEXT("神手示范"),X+18,Y+27,19,White);
        Keycap(X+201,Y+29,k?"O":"L");
        Label(Str(Opt,"weather")=="dynamic"?TEXT("随天气变化"):Clock(D(Results,k)),X+16,Y+60,28,k?Blue:Green,3);
        Label(k?"STAR LAP":"PRO LAP",X+229,Y+61,13,Muted,0,1);
    }
    Box(64,847,1472,1,Stroke);
    Label(TEXT("W  油门       S  制动       A / D  转向       R  回溯       H  数据       P  暂停"),66,871,16,Soft,2);
    Label(TEXT("F2  隐藏界面"),1535,871,15,Soft,2,1);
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
