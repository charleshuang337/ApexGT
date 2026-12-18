#include "ApexSession.h"
#include "Engine/GameViewportClient.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"

using namespace Apex;

void FApexSession::PhotoPreset(int Index)
{
    if(Photo.Scenery){
        Photo.Preset=(Index+5)%5;
        constexpr double Settings[][4]={{-12,9,635,37},{5,4,245,16},{16,6,793,32},{-11,23,1330,40},{18,1,740,25}};
        const auto& Defaults=Settings[Photo.Preset];
        Photo.Yaw=Defaults[0];Photo.Elev=Defaults[1];Photo.Distance=Defaults[2];Photo.Lens=Defaults[3];
        if(Photo.Preset==1&&Str(F,"track")=="daytona")Photo.Distance=276.;
        if(PC->PlayerCameraManager)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        return;
    }
    Photo.Preset=(Index+4)%4;
    const bool Open=Yes(Model,"open");
    switch(Photo.Preset){
    case 0: Photo.Yaw=34;Photo.Elev=9;Photo.Height=Open?50:63;Photo.Lens=37;Photo.Distance=Open?744:692;break;
    case 1: Photo.Yaw=-146;Photo.Elev=5;Photo.Height=Open?49:58;Photo.Lens=45;Photo.Distance=Open?792:753;break;
    case 2: Photo.Yaw=-76;Photo.Elev=8;Photo.Height=0;Photo.Lens=52;Photo.Distance=Open?273:284;break;
    case 3: Photo.Yaw=138;Photo.Elev=38;Photo.Height=80;Photo.Lens=32;Photo.Distance=1330;break;
    }
    if(PC->PlayerCameraManager)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}
void FApexSession::PhotoCommand(const FString& Key)
{
    if(!Photo.Path.IsEmpty())return;
    if(Key=="F5"||Key=="Escape"){
        if(Photo.Active){
            Photo.Active=Photo.Scenery=false;
            // The garage and podium have independent camera paths and can be
            // reached without rendering a chase frame between menu events.
            auto& PP=Cam->GetCameraComponent()->PostProcessSettings;
            PP.bOverride_DepthOfFieldFocalDistance=true;PP.DepthOfFieldFocalDistance=0;
            PP.bOverride_DepthOfFieldSensorWidth=false;PP.bOverride_DepthOfFieldFstop=false;
            Photo.Aperture=0;Photo.Exposure=0;PrevWeather=-1;
            if(Sound.Speaker)Sound.Speaker->SetPaused(false);
        }else{
            const auto State=Str(F,"state");
            if(Key!="F5"||!Str(F,"ui").IsEmpty()||Obj(Car,"crash")||Cars.IsEmpty()||
               (State!="ready"&&State!="running"&&State!="paused"))return;
            Photo.Active=true;Photo.Scenery=false;Photo.Hidden=false;Photo.LastBytes=0;Photo.Aperture=0;Photo.Exposure=0;Photo.Notice.Empty();
            PhotoPreset(0);
            if(Sound.Speaker)Sound.Speaker->SetPaused(true);
        }
        Buttons.Reset();Dragging=LookRear=false;LastCam=-1;
        return;
    }
    if(Key=="F2")Photo.Hidden=!Photo.Hidden;
    if(Key=="F3"){Photo.Scenery=!Photo.Scenery;PhotoPreset(0);Photo.Hidden=false;return;}
    if(Key=="C")PhotoPreset(Photo.Preset+1);
    if(Key=="Home"){PhotoPreset(0);Photo.Exposure=0;PrevWeather=-1;}
    if(Key=="E"||Key=="Q"){
        Photo.Exposure=FMath::Clamp(Photo.Exposure+(Key=="E"?1.:-1.)/3.,-2.,2.);
        PrevWeather=-1;
    }
    if(Key=="D")Photo.Aperture=(Photo.Aperture+1)%3;
    if(Key=="MouseScrollUp"||Key=="MouseScrollDown"){
        const double Factor=Key=="MouseScrollUp"?1.105:1./1.105;
        Photo.Lens=FMath::Clamp(Photo.Lens*Factor,18.,112.);
    }
    if(Key=="F6"&&!FScreenshotRequest::IsScreenshotRequested()){
        FString Directory=Test.Active?Test.Output:(FPaths::ProjectSavedDir()/TEXT("Photos"));
        IFileManager::Get().MakeDirectory(*Directory,true);
        const FString Name=Test.Active?TEXT("photo-test.png"):
            TEXT("ApexGT-")+FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S-"))+FGuid::NewGuid().ToString().Left(6)+TEXT(".png");
        Photo.Path=Directory/Name;
        Photo.LastBytes=0;
        if(!Test.Active)UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FApexSession::SavePhoto);
        FScreenshotRequest::RequestScreenshot(Photo.Path,false,false);
    }
}
void FApexSession::SavePhoto(int32 W,int32 H,const TArray<FColor>& Pixels)
{
    if(Photo.Path.IsEmpty())return;
    if(!Test.Active)UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
    TArray<FColor> Opaque=Pixels;
    for(auto& P:Opaque)P.A=255;
    TArray64<uint8> Data;
    FImageUtils::PNGCompressImageArray(W,H,Opaque,Data);
    const bool Saved=Data.Num()>0&&FFileHelper::SaveArrayToFile(Data,*Photo.Path);
    if(Saved)Photo.LastBytes=int32(Data.Num());
    Photo.Notice=Saved?TEXT("已保存至 Photos　/　")+FPaths::GetCleanFilename(Photo.Path):TEXT("保存失败，请检查磁盘空间和文件夹权限");
    Photo.Path.Empty();
    Photo.NoticeUntil=FPlatformTime::Seconds()+4.3;
}
