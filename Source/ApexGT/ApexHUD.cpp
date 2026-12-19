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
    void DrawTuning();
    void Visor();
    void DrawRimMenu();
    void DrawHelp();
    void DrawFinish();
    void DrawDemo();
    void DrawOptions();
    void DrawMusic();
    void DrawTelemetry();
    void DrawStatus();
    void DrawWheel();
    void DrawWheelPanel(bool Small);
    void DrawMobile();
    void Draw();
};

void FBoard::DrawOptions(){
    const auto Music=Obj(F,"music");
    const bool Enabled=Yes(Music,"on")&&!Yes(F,"muted");
    if(Hit(844,31,196,54,"F10"))Box(844,31,196,54,Panel2);
    const Col Tone=Enabled?Green:Soft;
    for(int j=0;j<5;j++){
        const double Amp=Enabled?5.+18.*S.Sound.MusicMeter[j]:6.+5.*(2-FMath::Abs(2-j));
        Box(855+j*4.7,57-Amp*.5,2.8,Amp,Tone);
    }
    Label(Enabled?Str(Music,"title"):Cn(TEXT("音乐与电台")),890,57,17,Enabled?Green:White,0,0,96);
    if(!Rim())Keycap(990,57,"F10",42,Soft);
    else RimGlyph(983,57,"RSB",48);
    if(Rim()){
        Disk({1073,57},4,S.G920.Armed?Green:Gold);
        Label(S.G920.Armed?Cn(TEXT("G920")):Cn(TEXT("松开踏板")),1088,57,17,S.G920.Armed?Green:Gold,3,0,98);
        Button(1256,31,280,49,TEXT("更多设置"),"rimMenu");
    }else{
        const bool Quiet=Yes(F,"muted");
        auto Tiny=[&](double X,const FString& Act,const FString& Key,const FString& Caption,double W){
            const bool Hot=Hit(X,32,W,49,Act);
            if(Hot)Box(X,32,W,49,Panel2);
            Label(Caption,X+10,57,16,Hot?White:Soft,2,0,W-50);
            Keycap(X+W-36,57,Key,31,Soft,23);
        };
        Tiny(1051,"quality","F1",I(F,"quality")==3?TEXT("LUMEN"):I(F,"quality")==2?TEXT("极致"):I(F,"quality")==1?TEXT("高清"):TEXT("流畅"),101);
        Tiny(1158,"F5","F5",TEXT("摄影"),86);
        Tiny(1249,"M","M",Quiet?TEXT("静音"):TEXT("声音"),82);
        Tiny(1334,"F","F",TEXT("全屏"),82);
    }
    if(!Rim()&&State=="ready"&&Menu.IsEmpty()){
        const bool Hot=Hit(1417,31,139,50,"rimMenu");
        Box(1417,31,139,50,Hot?RGB(0x354454):Panel2);
        Label(TEXT("更多设置"),1426,56,16,White,0,0,72);
        Keycap(1503,56,"ESC",42,Soft,24);
    }
}
void FBoard::DrawReady(){
    const bool Race=Mode=="race",Timed=Mode=="practice",Dyn=Str(Opt,"weather")=="dynamic";
    const auto Id=Str(T,"id"),WeatherKey=Str(Opt,"weather");
    const auto Circuit=Id=="spa"?Cn(TEXT("斯帕")):Id=="sarthe"?Cn(TEXT("勒芒 · 萨尔特")):Cn(TEXT("戴通纳"));
    const auto& Results=Arr(Obj(Data,"lapData"),Id+TEXT("/")+Str(C,"vehicle")+LapKey(Opt));
    const int Focus=I(F,"homeIndex");
    const Col Back=RGB(0x080e17),Signal=RGB(0xff273f);
    Gradient(Left,Top,Wide,181-Top,Fade(Back,.93),Fade(Back,0),true);
    Gradient(Left,Top,327-Left,Tall,Fade(Back,.976),Fade(Back,.814));
    Gradient(327,Top,405,Tall,Fade(Back,.814),Fade(Back,0));
    Gradient(Left,499,Wide,242,Fade(Back,0),Fade(Back,.952),true);
    Box(Left,741,Wide,159-Top,Fade(Back,.974));
    Box(Left,Top,Wide,102-Top,RGB(0x0b111b,.638f));
    Box(64,101,1472,1,Stroke);
    Insignia(63,56,.98);Box(280,40,1,33,Stroke);
    Label(TEXT("发车区"),305,57,20,White);
    Box(304,98,65,4,Signal,2);
    auto TopLink=[&](double X,double W,const FString& Title,const FString& Key,const FString& Hint){
        const bool Over=Hit(X,29,W,54,Key);
        if(Over){Box(X,29,W,54,Fade(White,.1),4);Box(X,98,W,3,White);}
        Label(Title,X+17,57,18,White,0,0,W-68);
        if(Rim())RimGlyph(X+W-63,57,Hint,52);
        else Keycap(X+W-56,57,Key,40,Soft,24);
    };
    TopLink(409,192,TEXT("实战演示"),"F7","X");
    TopLink(623,190,TEXT("控制设置"),"F9","VIEW");
    DrawOptions();

    // Hero view. All setup details are live, including per-car tyre and weather.
    Flag(T,66,163,40);
    Label(Str(T,"country")+TEXT("    /    ")+Str(T,"code"),124,175,20,Soft,3);
    Label(Circuit,59,250,Id=="sarthe"?64:84,White,0,0,566);
    Label(Str(T,"full"),65,316,26,Soft,1,0,560);
    Box(67,362,461,1,Stroke);
    TrackMap(T,63,381,203,119,3.1,false,true);
    Box(298,395,1,90,Stroke);
    Label(Km(Num(T,"length")),324,402,23,White,3);
    Label(Dig(Arr(T,"corners").Num())+TEXT(" 个弯道"),325,440,17,Soft);
    Label(Timed?Dig(I(Opt,"minutes"))+TEXT(" 分钟   ·   不限圈"):Race?Dig(I(Opt,"laps"))+TEXT(" 圈   ·   ")+Dig(I(Opt,"opponents"))+TEXT(" 辆对手"):TEXT("单人计时"),325,479,17,Soft);
    const auto Tyre=Str(C,"compound");
    Box(66,538,5,74,Signal,3);
    Label(Str(V,"label")+TEXT("    /    ")+HashNum(I(C,"number")),89,551,19,Soft,3);
    Disk({271,550},11,TireColor(Tyre),26);Disk({271,550},8,Ink,26);
    Label(Str(Obj(Obj(Data,"tyres"),Tyre),"letter"),271,550,12,TireColor(Tyre),1,.5);
    Label(TyreName(Data,Tyre),290,551,17,Soft);
    if(Cat(V)=="f1")Button(393,526,184,46,Obj(F,"rig")?TEXT("模拟驾驶"):TEXT("经典驾驶"),"F6","F6");
    Label(Str(V,"name"),87,593,36,White,0,0,521);
    if(Rim()){
        if(Hit(1282,603,201,44,"C"))Box(1282,603,201,44,Panel);
        RimGlyph(1316,624,"Y",29);Label(TEXT("切换视角"),1358,624,16,Soft);
    }else{
        auto View=[&](double X,const FString& Key,const FString& Name){
            const bool Hot=Hit(X,608,143,40,Key);
            Box(X,608,143,40,Hot?Panel2:Fade(Back,.63));
            Keycap(X+7,628,Key,33,White,23);Label(Name,X+48,628,15,White);
        };
        View(1238,"C",TEXT("切换视角"));View(1389,"F4",TEXT("高位 / 轮侧"));
    }

    auto Glyph=[&](int Index,double X,double Y,Col Tone){
        auto L=[&](double AX,double AY,double BX,double BY,double Weight=2.){Line({X+AX,Y+AY},{X+BX,Y+BY},Weight,Tone);};
        auto Arc=[&](double U,double D0,double Radius,double a,double b){
            for(int j=0;j<18;j++){
                const double t=a+(b-a)*j/18.,z=a+(b-a)*(j+1)/18.;
                L(U+Radius*FMath::Cos(t),D0+Radius*FMath::Sin(t),U+Radius*FMath::Cos(z),D0+Radius*FMath::Sin(z),2.);
            }
        };
        if(Index==1){
            L(-16,5,-14,-2);L(-14,-2,-7,-8);L(-7,-8,6,-8);
            L(6,-8,11,-3);L(11,-3,16,-1);L(16,-1,16,5);L(-5,5,6,5);
            L(-16,5,-13,5);L(13,5,16,5);L(-3,-7,-3,-3);L(-8,-2,8,-2);
            for(const int U:{-9,10})Arc(U,5,3.5,0,UE_TWO_PI);
        }else if(Index==2){
            L(-10,-11,-10,12);for(int y=0;y<3;y++)for(int k=0;k<5;k++)if((k+y)%2==0)Box(X-9+k*4.7,Y-11+y*4.7,4.7,4.7,Tone);
            L(-9,-11,14,-11,1.);L(-9,3,14,3,1.);
        }else if(Index==3){
            if(WeatherKey=="clear"){
                Arc(0,0,5.8,0,UE_TWO_PI);
                for(int j=0;j<8;j++){const double A1=j*UE_PI*.25;L(9*FMath::Cos(A1),9*FMath::Sin(A1),13*FMath::Cos(A1),13*FMath::Sin(A1));}
            }else{
                Arc(-8,-1,5.,1.57,4.7);Arc(-1,-4,7.,3.33,6.);Arc(7,-1,5.2,4.3,7.85);L(-8,4,7,4);
                if(WeatherKey!="overcast")for(int i=0;i<(WeatherKey=="drizzle"?2:3);i++)L(-5+i*6,8,-7+i*6,12);
            }
        }else if(Index==4){
            for(int j=0;j<3;j++){
                const int Q=j==1?4:-6+j*2;
                L(-12,-8+j*8,Q-4,-8+j*8);L(Q+4,-8+j*8,12,-8+j*8);
                Arc(Q,-8+j*8,3.,0,UE_TWO_PI);
            }
        }else{
            Arc(0,1,11.,0,UE_TWO_PI);L(0,1,5,-4);L(-3,-13,3,-13);L(0,-13,0,-10);L(-11,-7,-8,-6);
        }
    };
    const double Y=676,H=108;
    auto Tile=[&](int Index,double X,double W,const FString& Title,const FString& Note,const FString& Hint,const FString& Action){
        const bool Hot=Hit(X,Y,W,H,Action),FocusOn=Focus==Index;
        const auto Accent=Index==3&&(WeatherKey=="rain"||WeatherKey=="drizzle")?Blue:Index==3&&WeatherKey=="clear"?Gold:White;
        Box(X,Y,W,H,Hot?RGB(0x354454):FocusOn?RGB(0x2c3a49):RGB(0x151f2b,.96f));
        Box(X,Y,W,3,Hot?White:FocusOn?Signal:Fade(White,.16));
        Glyph(Index,X+31,Y+37,Accent);
        Label(Title,X+58,Y+36,20,White,0,0,W-116);
        Label(Note,X+21,Y+78,17,Soft,2,0,W-40);
        if(Rim()){
            if(FocusOn)RimGlyph(X+W-45,Y+37,"A",29);
        }else Keycap(X+W-44,Y+37,Hint,34,Soft,23);
    };
    const bool Hot=Hit(62,Y,331,H,"start");
    Box(62,Y,323,H,Hot?RGB(0xff4958):RGB(0xed1733),12);
    for(int k=0;k<3;k++)Box(69+k*7,Y+17,3,72,Fade(White,.16+.13*k),9);
    Label(Timed?TEXT("开始练习"):Race?TEXT("开始比赛"):TEXT("开始计时"),107,Y+38,30,White);
    Label(Yes(Opt,"manual")?TEXT("手动转向"):TEXT("辅助转向"),109,Y+80,17,White);
    if(Rim()){if(Focus==0)RimGlyph(308,Y+54,"A",40,White,33);}
    else Keycap(288,Y+53,"ENTER",74,White,30);
    Tile(1,408,209,TEXT("选择赛车"),Str(V,"engine"),"J","J");
    Tile(2,627,206,TEXT("选择赛道"),Circuit,"K","K");
    FString Condition=ClimateName(Opt);
    if(Dyn&&Str(Opt,"pattern")=="random")Condition+=TEXT(" · ")+Str(F,"startWeather");
    else if(Dyn)Condition=Cn(TEXT("动态 · "))+Condition;
    if(Str(Opt,"light")!="auto")Condition+=TEXT(" · ")+TimeOfDayName(Str(Opt,"light"));
    const FString LevelNote=Race?(I(Opt,"opponents")?Cn(TEXT("AI "))+AILevelName(Str(Opt,"level"))+TEXT("  ·  ")+Dig(I(Opt,"opponents"))+TEXT(" 辆"):Cn(TEXT("无 AI 对手"))):
        Yes(Obj(Opt,"tuning"),"sim")?Cn(TEXT("模拟驾驶")):Cn(TEXT("经典驾驶"));
    Tile(3,843,224,TEXT("赛道天气"),Condition,"Y","weatherMenu");
    Tile(4,1077,220,TEXT("赛前设置"),LevelNote,"G","G");
    Tile(5,1307,229,TEXT("比赛模式"),Timed?TEXT("练习赛"):Race?TEXT("正赛"):TEXT("单人计时"),"TAB","mode");
    Box(65,806,1470,1,Stroke);
    for(int j=0;j<3;j++){
        const double X=61+326*j,W=j==2?252.:307.;
        const bool Over=Hit(X,812,W,57,j==0?"L":j==1?"O":"U");
        const auto Tint=j==0?Green:j==1?Blue:Gold;
        if(Over||Focus==6+j){Box(X,812,W,57,Panel2);Box(X,866,W,3,Tint);}
        if(Rim())RimGlyph(X+10,841,Focus==6+j?"A":"_+",30,Tint);
        else Keycap(X+10,841,j==0?"L":j==1?"O":"U",30,Tint);
        Label(j==0?TEXT("神手示范"):j==1?TEXT("星辰一圈"):TEXT("新手教学"),X+55,840,19,White);
        if(j<2)Label(Dyn?Cn(TEXT("动态天气")):Clock(D(Results,j)),X+W-18,840,20,Tint,3,1,119);
    }
    Label(Rim()?TEXT("十字键选择    /    A 确认    /    踩油门发车"):TEXT("左右选择     /     回车确认     /     W 直接发车"),1534,840,17,Muted,0,1,470);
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
    Label(Done?"STAR LAP   /   COMPLETE":"STAR LAP   /   DRIVER SCHOOL",Done?1525:1294,64,19,Soft,1,1,348);
    Box(69,112,1462,1,Stroke);
    Box(72,215,47,5,Tint,2);
    Label(Done?TEXT("星辰一圈    /    教学完成"):TEXT("首次驾驶    /    星辰一圈"),72,255,23,Tint);
    Label(Done?TEXT("现在，轮到你了"):TEXT("先熟悉赛道吗？"),67,338,62,White,0,0,710);
    Label(Done?TEXT("选一段亲自驾驶，完成动作就能进入下一关。"):TEXT("跟着示范车跑一圈，听工程师讲解。"),72,432,25);
    Label(Done&&Rim()?TEXT("十字键向右查看数据，向上呼叫工程师。"):Done?TEXT("随时按 H 查看车辆数据，按 T 呼叫工程师。"):TEXT("试着切换视角，查看四轮抓地和下压力。"),72,481,23,Soft);
    Label(Done&&Rim()?TEXT("赛前设置可更换轮胎、调整辅助和天气。"):Done?TEXT("赛前按 G 可以更换轮胎、调整辅助和天气。"):
      Yes(V,"manualERS")?TEXT("还可以练习 ERS、车队电台和进站操作。"):TEXT("还可以练习车队电台和进站操作。"),72,525,23,Soft);
    const FString Detail=Str(V,"name")+TEXT("   /   ")+Str(T,"full");
    Label(Detail,73,596,19,Muted,3,0,646);
    Button(71,645,346,61,Done?TEXT("亲自操作学习"):TEXT("观看示范教学"),Done?"handsOn":"learn","ENTER",!Skip);
    Button(433,645,250,61,Done?TEXT("回发车区"):TEXT("跳过教学"),Done?"home":"skip","ESC",Skip);
    Button(71,717,346,56,Done?TEXT("再看一次"):TEXT("亲自操作学习"),Done?"learn":"handsOn","SPACE");
    Button(433,717,250,56,TEXT("选择教学关卡节点"),"chapters","K");
    Label(Rim()?TEXT("G920    A 确认    /    B 返回    /    VIEW 选择关卡"):TEXT("在发车区按 U，可以随时重新开始教学。"),74,821,17,Soft,2);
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
