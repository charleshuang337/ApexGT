#include "ApexSession.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "Misc/FileHelper.h"
#include "Math/Float16Color.h"
#include "UnrealClient.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace Apex;

namespace {
constexpr int SideSize=64;
int SampleCount(const FString& TrackId){
    return TrackId=="trial"?6:TrackId=="sarthe"?160:TrackId=="daytona"?64:96;
}
}
void FApexSession::PaintReflections()
{
    const auto TrackId=Str(F,"track");
    const int Samples=SampleCount(TrackId);
    if(RadianceId!=TrackId){
        TrackRadiance.Reset();RadianceId=TrackId;
        TArray<uint8> Bytes;
        if(FFileHelper::LoadFileToArray(Bytes,*DataPath(TEXT("paint-")+TrackId+TEXT(".bin")))&&
           Bytes.Num()==Samples*SideSize*SideSize*6*4){
            TrackRadiance.Reset(UTexture2D::CreateTransient(SideSize*6,SideSize*Samples,
                PF_B8G8R8A8,NAME_None,TConstArrayView64<uint8>(Bytes.GetData(),Bytes.Num())));
            if(TrackRadiance.IsValid()){
                TrackRadiance->SRGB=false;TrackRadiance->NeverStream=true;
                TrackRadiance->AddressX=TA_Clamp;TrackRadiance->AddressY=TA_Clamp;
                TrackRadiance->Filter=TF_Bilinear;TrackRadiance->UpdateResource();
                UE_LOG(LogTemp,Display,TEXT("APEX REFLECTIONS %s %d road samples"),*TrackId,Samples);
            }
        }
    }
    const auto& Field=Arr(F,"cars");
    const auto Climate=Obj(F,"climate");
    const double Length=Num(Venue,"length",7004.);
    const bool Diagnostic=Test.Active&&Test.Sequence.IsValidIndex(Test.Shot)&&Test.Sequence[Test.Shot].EndsWith("noatlas");
    const bool Driving=TrackRadiance.IsValid()&&LastQuality>0&&!Diagnostic;
    const bool Parked=Photo.Active||Str(F,"state")=="ready";
    const bool Night=Yes(F,"night");
    const float Cloud=Num(Climate,"cloud"),Dusk=Num(F,"twilight"),Rain=Num(Climate,"rain");
    for(int j=0;j<Cars.Num()&&j<Field.Num();j++){
        FRig& Rig=Cars[j];
        if(!Rig.Root||Rig.Root->IsHidden())continue;
        const auto C=At(Field,j);
        const bool Live=Driving&&(j||!Parked)&&FMath::Abs(Num(C,"gap"))<167;
        const auto Along=Rig.Root->GetActorForwardVector();
        const auto Index=Wrap(Num(C,"s"),Length)*Samples/Length;
        const float Water=Sat(Num(C,"film",FMath::Max(float(Num(C,"water")),Rain*.83f)));
        const FLinearColor Motion(Num(C,"flow"),Num(C,"v"),Rain,1.f);
        const FLinearColor Info(Index,Samples,Length/Samples/50.,1.);
        const FLinearColor Air(Cloud,Water,Dusk,1.f);
        const FLinearColor Direction(Along.X,Along.Y,Along.Z,1.f);
        for(auto& M:Rig.Materials)if(M.Fx=="clearcoat"){
            if(M.LocalField!=int(Live)){
                M.LocalField=int(Live);
                if(Live)M.MID->SetTextureParameterValue("RoadField",TrackRadiance.Get());
                M.MID->SetScalarParameterValue("HasField",Live?1.f:0.f);
            }
            M.MID->SetScalarParameterValue("BodyWater",Water);
            M.MID->SetVectorParameterValue("BeadMotion",Motion);
            if(!Live){
                if(Night){
                    M.MID->SetScalarParameterValue("Reflection",Parked&&LastQuality>0?.62f:.063f+.047f*Water);
                    M.MID->SetScalarParameterValue("Polish",.094f-.041f*Water);
                }else if(Water>.001f){
                    M.MID->SetScalarParameterValue("Reflection",.46f-.096f*Cloud+.163f*Water);
                    M.MID->SetScalarParameterValue("Polish",.125f-.073f*Water);
                }
                continue;
            }
            M.MID->SetVectorParameterValue("Station",Info);
            M.MID->SetVectorParameterValue("TrackAxis",Direction);
            M.MID->SetVectorParameterValue("Air",Air);
            M.MID->SetScalarParameterValue("Reflection",Night?.09f+.056f*Water:.42f-.11f*Cloud+.242f*Water);
            M.MID->SetScalarParameterValue("Polish",.111f-.058f*Water);
        }
    }
}
// Offline recording only. The driving loop never reads the GPU back.
void FApexSession::BakeReflections(const FString& Name)
{
    const FString Key=Name.Mid(5);
    if(Key!="trial"&&Key!="spa"&&Key!="sarthe"&&Key!="daytona"){
        Failure=TEXT("Unknown environment");return;
    }
    const int Count=SampleCount(Key),K=Test.Hold++-18;
    if(K<0)return;
    const int Index=K/5,Phase=K%5;
    if(Index>=Count){
        if(!FFileHelper::SaveArrayToFile(Test.PaintData,*(Test.Output/(TEXT("paint-")+Key+TEXT(".bin"))))){
            Failure=TEXT("Could not save environment");return;
        }
        Test.Report+=FString::Printf(TEXT("PASS  %s %d stationary reflection captures\n"),*Key,Count);
        Test.PaintData.Empty();TakeShot(Name);return;
    }
    if(Phase==0){
        const double Where=Num(Venue,"length")*Index/Count;
        const char* Error=nullptr;
        const FString Request=FString::Printf(TEXT("apex.race.me.s=%.5f;"),Where);
        if(!drive_eval(VM,TCHAR_TO_UTF8(*Request),&Error)){Failure=UTF8_TO_TCHAR(Error);return;}
    }
    if(Phase==3){
        EnamelProbe->ClearHiddenComponents();
        for(auto& C:Cars)if(C.Root)EnamelProbe->HideActorComponents(C.Root);
        EnamelProbe->SetWorldLocation(Cars[0].Root->GetActorLocation()+Cars[0].Root->GetActorUpVector()*93.);
        EnamelProbe->CaptureScene();
    }
    if(Phase!=4)return;
    FRenderTarget* Target=EnamelProbe->TextureTarget->GameThread_GetRenderTargetResource();
    if(!Target){Failure=TEXT("No cube target");return;}
    const int Resolution=EnamelProbe->TextureTarget->SizeX,Factor=Resolution/SideSize;
    if(Factor<=0||Resolution%SideSize){Failure=TEXT("Invalid face size");return;}
    const int Block=6*SideSize*SideSize*4;
    if(!Index)Test.PaintData.SetNumZeroed(Count*Block);
    TArray<FFloat16Color> Pixels;
    auto Encode=[](float Linear)->uint8{
        const float R=FMath::Clamp(Linear,0.f,16.f);
        return uint8(FMath::RoundToInt(255.f*FMath::Sqrt(R/(1.f+R))));
    };
    for(int32 Face=0;Face<6;Face++){
        Pixels.Reset();
        const FReadSurfaceDataFlags Flags(RCM_MinMax,static_cast<ECubeFace>(Face));
        if(!Target->ReadFloat16Pixels(Pixels,Flags)||Pixels.Num()!=Resolution*Resolution){
            Failure=TEXT("Reflection capture size mismatch");return;
        }
        for(int y=0;y<SideSize;y++)for(int x=0;x<SideSize;x++){
            FLinearColor C=FLinearColor::Black;
            for(int v=0;v<Factor;v++)for(int u=0;u<Factor;u++)
                C+=Pixels[(y*Factor+v)*Resolution+x*Factor+u].GetFloats();
            C*=1.f/float(Factor*Factor);
            uint8* Dst=Test.PaintData.GetData()+Index*Block+(y*6*SideSize+Face*SideSize+x)*4;
            Dst[0]=Encode(C.B);Dst[1]=Encode(C.G);Dst[2]=Encode(C.R);Dst[3]=255;
        }
    }
    if(Index%16==0)UE_LOG(LogTemp,Display,TEXT("APEX ENV %s %d / %d"),*Key,Index,Count);
}
